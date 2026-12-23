// ASSETS tab (docs/EDITOR_SPEC.md D14): browse every packable image, play strips at game speed,
// overlays, palette, checks, hand/fix compare. Talks to the server only through ctx.api.
import { frameRects, frameAt, animRate } from '../lib/strip.js';
import { uniqueColors } from '../lib/palette.js';

export const GROUPS = ['player', 'enemy', 'boss', 'prop', 'world', 'fx', 'ui', 'xmb'];
const LAYERS = ['hand', 'fix', 'src'];

// ---------- small helpers shared with the PIXEL tab ----------
export function ensureCss() {
  if (document.querySelector('link[data-css="assets"]')) return;
  const l = document.createElement('link');
  l.rel = 'stylesheet';
  l.href = new URL('../../css/assets.css', import.meta.url).href;
  l.dataset.css = 'assets';
  document.head.appendChild(l);
}

export function el(tag, props = {}, ...kids) {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(props)) {
    if (v === undefined || v === null || v === false) continue;
    if (k === 'class') e.className = v;
    else if (k === 'style' && typeof v === 'object') Object.assign(e.style, v);
    else if (k.startsWith('on')) e.addEventListener(k.slice(2), v);
    else if (k in e && typeof v !== 'string') e[k] = v;
    else e.setAttribute(k, v === true ? '' : v);
  }
  for (const k of kids.flat()) if (k !== null && k !== undefined && k !== false) e.append(k.nodeType ? k : String(k));
  return e;
}

// "fix/player/player_idle_s.png" -> "player/player_idle_s.png" (the path below assets/<layer>/)
export function relPath(a) {
  const p = a.path || '';
  for (const l of LAYERS) if (p.startsWith(l + '/')) return p.slice(l.length + 1);
  return p;
}
export const stemOf = (a) => (a.name || relPath(a)).replace(/^.*\//, '').replace(/\.png$/i, '');

// Image -> {w, h, data} (RGBA). Alpha-0 and opaque pixels come back exactly; half-transparent ones
// may shift by premultiplication in the browser.
export function loadImageData(url) {
  return new Promise((resolve, reject) => {
    const im = new Image();
    im.onload = () => {
      const c = document.createElement('canvas');
      c.width = im.naturalWidth; c.height = im.naturalHeight;
      const g = c.getContext('2d', { willReadFrequently: true });
      g.drawImage(im, 0, 0);
      const d = g.getImageData(0, 0, c.width, c.height);
      resolve({ w: c.width, h: c.height, data: d.data, image: im });
    };
    im.onerror = () => reject(new Error('cannot load ' + url));
    im.src = url;
  });
}

export function toCanvas(img) {
  const c = document.createElement('canvas');
  c.width = img.w; c.height = img.h;
  c.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(img.data), img.w, img.h), 0, 0);
  return c;
}

const norm = (p) => { for (const l of LAYERS) if (p.startsWith(l + '/')) return p.slice(l.length + 1); return p; };
const isTexture = (a) => a.group === 'world' || stemOf(a).startsWith('tex_');
const isCharacter64 = (a) => a.cell_w === 64 && a.cell_h === 64 &&
  /^(player|punk|gunslinger|shield|razor|npc)_/.test(stemOf(a));

// gun anchors per frame: accepts [{gun:[x,y], L, R}…], {gun:[[x,y]…]} or [[x,y]…]
function anchorPoints(anchors, frame) {
  if (!anchors) return [];
  const pts = [];
  const add = (label, p) => { if (Array.isArray(p) && p.length >= 2 && typeof p[0] === 'number') pts.push({ label, x: p[0], y: p[1] }); };
  const f = Array.isArray(anchors) ? anchors[frame] : null;
  if (Array.isArray(f)) add('gun', f);
  else if (f && typeof f === 'object') for (const [k, v] of Object.entries(f)) add(k, v);
  else if (!Array.isArray(anchors) && typeof anchors === 'object')
    for (const [k, v] of Object.entries(anchors)) Array.isArray(v?.[0]) ? add(k, v[frame]) : add(k, v);
  return pts;
}

// ---------- state kept across tab switches ----------
const S = {
  group: 'player', search: '', onlyIssues: false, sel: null,
  zoom: 4, playing: true, speed: 1, frame: 0, view: 'anim',   // anim | sheet | tile | compare
  grid: true, feet: true, anchors: true, light: false,
};

let ctx, root, assets = [], checks = new Map(), raf = 0, observer = null, cur = null, keyHandler = null;

function issuesOf(a) { return checks.get(norm(a.path)) || []; }
function worst(list) { return list.some((i) => i.level === 'error') ? 'error' : list.length ? 'warn' : ''; }

async function loadAll() {
  const [as, cs] = await Promise.allSettled([ctx.api.assets(), ctx.api.assetChecks()]);
  if (as.status === 'fulfilled') assets = as.value || [];
  else { assets = []; ctx.toast('Assets could not be loaded: ' + as.reason.message, 'error'); }
  checks = new Map();
  if (cs.status === 'fulfilled') for (const c of cs.value || []) {
    const k = norm(c.path || '');
    if (!checks.has(k)) checks.set(k, []);
    checks.get(k).push(c);
  } else ctx.toast('Asset checks unavailable: ' + cs.reason.message, 'warn');
}

function filtered() {
  const q = S.search.trim().toLowerCase();
  return assets.filter((a) => (q ? true : a.group === S.group) &&
    (!q || (a.name || a.path).toLowerCase().includes(q)) &&
    (!S.onlyIssues || issuesOf(a).length));
}

// ---------- rendering ----------
function render() {
  root.replaceChildren(sidebar(), gridView(), detailView());
}

function sidebar() {
  const counts = {}, iss = {};
  for (const a of assets) {
    counts[a.group] = (counts[a.group] || 0) + 1;
    if (issuesOf(a).length) iss[a.group] = (iss[a.group] || 0) + 1;
  }
  const groups = [...GROUPS, ...Object.keys(counts).filter((g) => !GROUPS.includes(g))];
  const search = el('input', { type: 'search', placeholder: 'search all groups…', value: S.search,
    oninput: (e) => { S.search = e.target.value; refreshGrid(); } });
  return el('aside', { class: 'ax-side' },
    search,
    el('h3', {}, 'Groups'),
    el('ul', { class: 'ax-groups' }, groups.map((g) => el('li', {
      class: g === S.group && !S.search ? 'sel' : '',
      onclick: () => { S.group = g; S.search = ''; render(); },
    }, el('span', {}, g), el('span', {}, el('span', { class: 'n' }, counts[g] || 0),
      iss[g] ? el('span', { class: 'iss', title: 'files with issues' }, '⚠' + iss[g]) : null)))),
    el('h3', {}, 'Filter'),
    el('label', {}, el('input', { type: 'checkbox', checked: S.onlyIssues,
      onchange: (e) => { S.onlyIssues = e.target.checked; render(); } }), 'only with issues'),
    el('div', { class: 'ax-legend' },
      el('h3', {}, 'Layers'),
      el('div', {}, el('span', { class: 'ax-badge hand' }, 'hand'), ' painted here (wins)'),
      el('div', {}, el('span', { class: 'ax-badge fix' }, 'fix'), ' fixed art'),
      el('div', {}, el('span', { class: 'ax-badge src' }, 'src'), ' raw source'),
      el('button', { onclick: async () => { await loadAll(); render(); ctx.toast('Assets reloaded'); } }, '↻ Reload')));
}

let gridEl = null, headEl = null;
function gridView() {
  headEl = el('div', { class: 'ax-gridhead' });
  gridEl = el('div', { class: 'ax-grid' });
  const wrap = el('section', { class: 'ax-gridwrap' }, headEl, gridEl);
  if (observer) observer.disconnect();
  observer = new IntersectionObserver((entries) => {
    for (const e of entries) if (e.isIntersecting) {
      const t = e.target;
      t.style.backgroundImage = `url("${t.dataset.src}")`;
      observer.unobserve(t);
    }
  }, { root: wrap, rootMargin: '200px' });
  fillGrid();
  return wrap;
}
function refreshGrid() { fillGrid(); root.querySelectorAll('.ax-groups li').forEach((li) => li.classList.toggle('sel', !S.search && li.firstChild.textContent === S.group)); }

function fillGrid() {
  const list = filtered();
  headEl.replaceChildren(el('span', {}, S.search ? `search “${S.search}”` : S.group), el('span', {}, `${list.length} files`));
  gridEl.replaceChildren(...list.map(card));
  if (!list.length) gridEl.append(el('div', { class: 'ax-muted' }, assets.length ? 'nothing here' : 'no assets (is the server running?)'));
}

function card(a) {
  const cw = a.cell_w || a.w, ch = a.cell_h || a.h;
  const box = 84;
  let s = Math.min(box / cw, box / ch);
  s = s >= 1 ? Math.floor(s) : s;
  const t = el('div', { style: { width: cw * s + 'px', height: ch * s + 'px', backgroundSize: `${a.w * s}px ${a.h * s}px` } });
  t.dataset.src = ctx.api.assetUrl(a.layer, relPath(a));
  observer.observe(t);
  const iss = issuesOf(a), w = worst(iss);
  return el('div', {
    class: 'ax-card' + (S.sel === a.path ? ' sel' : ''), title: a.path,
    onclick: () => select(a),
    ondblclick: () => ctx.open('pixel', { path: a.path, layer: a.layer, asset: a }),
  },
  w ? el('span', { class: 'dot ' + w, title: `${iss.length} issue(s)` }) : null,
  el('div', { class: 'ax-thumb ' + (S.light ? 'ax-check-light' : 'ax-check-dark') }, t),
  el('div', { class: 'nm' }, stemOf(a)),
  el('div', { class: 'bd' }, el('span', { class: 'ax-badge ' + a.layer }, a.layer),
    a.overridden ? el('span', { class: 'ax-badge over' }, 'hand') : null,
    (a.frames || 1) > 1 ? el('span', { class: 'ax-badge info' }, a.frames + 'f') : null));
}

async function select(a) {
  S.sel = a.path; S.frame = 0;
  gridEl.querySelectorAll('.ax-card').forEach((c) => c.classList.toggle('sel', c.title === a.path));
  cur = { a, img: null, other: null, rects: frameRects(a), rate: animRate(stemOf(a)), t0: performance.now() };
  if (!isTexture(a) && S.view === 'tile') S.view = 'anim';
  replaceDetail();
  try {
    const mine = cur;
    mine.img = await loadImageData(ctx.api.assetUrl(a.layer, relPath(a)));
    if (cur !== mine) return;
    replaceDetail();
  } catch (e) { ctx.toast(e.message, 'error'); }
}

function replaceDetail() {
  const old = root.querySelector('.ax-detail');
  const neu = detailView();
  if (old) old.replaceWith(neu); else root.append(neu);
}

async function loadCompare() {
  const mine = cur, rel = relPath(mine.a);
  mine.other = 'loading';
  for (const layer of ['fix', 'src']) {
    try {
      const im = await loadImageData(ctx.api.assetUrl(layer, rel));
      if (cur !== mine) return;
      mine.other = { layer, img: im };
      replaceDetail();
      return;
    } catch { /* try the next layer */ }
  }
  if (cur === mine) { mine.other = { layer: null }; replaceDetail(); }
}

function detailView() {
  if (!cur) return el('section', { class: 'ax-detail empty' }, el('div', {}, 'Pick an asset. Double-click opens it in PIXEL.'));
  const a = cur.a, iss = issuesOf(a), n = cur.rects.length;
  const tex = isTexture(a);
  const views = [['anim', n > 1 ? '▶ Animation' : 'Frame'], ['sheet', 'Sheet'], ...(tex ? [['tile', 'Tile 3×3']] : []),
    ...(a.overridden || a.layer === 'hand' ? [['compare', 'Compare hand ↔ fix']] : [])];
  const btn = (label, on, fn, title) => el('button', { class: on ? 'on' : '', onclick: fn, title }, label);
  const tog = (key, label) => el('label', {}, el('input', { type: 'checkbox', checked: S[key],
    onchange: (e) => { S[key] = e.target.checked; replaceDetail(); } }), label);

  const head = el('div', { class: 'ax-dhead' },
    el('div', { class: 'title' }, stemOf(a)),
    el('div', { class: 'ax-row' },
      el('span', { class: 'ax-badge ' + a.layer, title: 'the layer that wins when packing' }, a.layer),
      a.overridden ? el('span', { class: 'ax-badge over', title: 'assets/hand overrides the fix file' }, 'overridden by hand') : null,
      el('span', { class: 'ax-muted' }, `${a.w}×${a.h}`),
      a.cell_w ? el('span', { class: 'ax-muted' }, `cell ${a.cell_w}×${a.cell_h}`) : null,
      el('span', { class: 'ax-muted' }, `${n} frame${n === 1 ? '' : 's'}`),
      n > 1 ? el('span', { class: 'ax-muted', title: cur.rate.source === 'anim.c' ? 'from src/game/anim.c' : 'not a fixed rate in anim.c: estimate' },
        `${cur.rate.ticks} ticks/frame ${cur.rate.mode}${cur.rate.source === 'estimate' ? ' (est.)' : ''}`) : null),
    el('div', { class: 'ax-muted', style: { marginTop: '3px', wordBreak: 'break-all' } }, 'assets/' + a.path));

  const zoomBtns = [1, 2, 3, 4, 6, 8].map((z) => btn('×' + z, S.zoom === z, () => { S.zoom = z; replaceDetail(); }));
  const tools = el('div', { class: 'ax-dtools' },
    el('div', { class: 'ax-row' }, ...views.map(([v, l]) => btn(l, S.view === v, () => {
      S.view = v; if (v === 'compare' && !cur.other) loadCompare(); replaceDetail();
    }))),
    el('div', { class: 'ax-row' }, el('span', { class: 'ax-muted' }, 'zoom'), ...zoomBtns, el('span', { class: 'ax-sep' }),
      btn(S.light ? '☀ light' : '☾ dark', false, () => { S.light = !S.light; replaceDetail(); root.querySelectorAll('.ax-thumb').forEach((t) => { t.classList.toggle('ax-check-light', S.light); t.classList.toggle('ax-check-dark', !S.light); }); }, 'checkerboard background')),
    n > 1 && S.view !== 'sheet' ? el('div', { class: 'ax-row' },
      btn(S.playing ? '❚❚' : '▶', false, () => { S.playing = !S.playing; cur.t0 = performance.now(); replaceDetail(); }, 'play / pause (space)'),
      btn('◀', false, () => step(-1), 'previous frame (,)'),
      el('span', { class: 'ax-frameno' }, `${S.frame + 1} / ${n}`),
      btn('▶', false, () => step(1), 'next frame (.)'),
      el('span', { class: 'ax-muted' }, 'speed'),
      el('select', { onchange: (e) => { S.speed = +e.target.value; cur.t0 = performance.now(); } },
        [0.125, 0.25, 0.5, 1, 2].map((v) => el('option', { value: v, selected: v === S.speed }, v === 1 ? '1× game' : v + '×')))) : null,
    el('div', { class: 'ax-row' }, el('span', { class: 'ax-muted' }, 'overlays'), tog('grid', 'cell grid'),
      isCharacter64(a) ? tog('feet', 'feet 58 / centre 32') : null,
      a.anchors || stemOf(a).startsWith('weapon_') ? tog('anchors', 'gun anchors') : null));

  const stage = el('div', { class: 'ax-stage' });
  const stageWrap = el('div', { class: 'ax-stagewrap ' + (S.light ? 'ax-check-light' : 'ax-check-dark') }, stage);
  if (!cur.img) stage.append(el('div', { class: 'ax-muted' }, 'loading…'));
  else buildStage(stage);

  const foot = el('div', { class: 'ax-dfoot' },
    el('div', { class: 'ax-row' },
      el('button', { class: 'primary', onclick: () => ctx.open('pixel', { path: a.path, layer: a.layer, asset: a }) }, '✎ Edit in PIXEL'),
      a.layer === 'hand' ? el('button', { class: 'danger', onclick: () => revert(a) }, '↺ Revert hand edit') : null),
    el('h3', {}, `Checks (${iss.length})`),
    iss.length ? el('ul', { class: 'ax-issues' }, iss.map((i) => el('li', {}, el('span', { class: 'ax-badge ' + (i.level === 'error' ? 'error' : 'warn') }, i.level), i.msg)))
      : el('div', { class: 'ax-muted' }, 'no issues'),
    paletteView());
  return el('section', { class: 'ax-detail' }, head, tools, stageWrap, foot);
}

function paletteView() {
  if (!cur.img) return null;
  const { colors, transparent } = uniqueColors(cur.img.data);
  const proj = new Set((ctx.meta?.palette || []).map((h) => h.toLowerCase()));
  const off = proj.size ? colors.filter((c) => !proj.has(c.hex.slice(0, 7))).length : 0;
  return el('div', {},
    el('h3', {}, `Palette · ${colors.length} colours` + (off ? ` · ${off} not in project palette` : '')),
    el('div', { class: 'ax-swatches' }, colors.slice(0, 256).map((c) => el('span', {
      class: 'ax-sw' + (proj.size && !proj.has(c.hex.slice(0, 7)) ? ' off' : ''), title: `${c.hex} · ${c.count} px` + (proj.size && !proj.has(c.hex.slice(0, 7)) ? ' · not in the project palette' : ''),
    }, el('i', { style: { background: c.hex } }), c.count)),
    transparent ? el('span', { class: 'ax-sw', title: 'transparent pixels' }, el('i', { class: 'ax-check-dark', style: { backgroundSize: '8px 8px' } }), transparent) : null));
}

async function revert(a) {
  if (!confirm(`Revert the hand edit of ${relPath(a)}?\nThe file moves to assets/hand/.trash/ and the fix version is used again.`)) return;
  try {
    await ctx.api.revertHand(relPath(a));
    ctx.toast('Hand edit reverted: ' + relPath(a));
    await loadAll();
    const again = assets.find((x) => relPath(x) === relPath(a));
    cur = null; render();
    if (again) select(again);
  } catch (e) { ctx.toast(e.message, 'error'); }
}

// ---------- stage drawing ----------
let canvases = [];
function buildStage(stage) {
  canvases = [];
  const a = cur.a;
  if (S.view === 'compare') {
    const o = cur.other;
    stage.append(figure(`${a.layer} (wins)`, cur.img));
    if (!o || o === 'loading') stage.append(el('div', { class: 'ax-muted' }, 'loading the other layer…'));
    else if (!o.img) stage.append(el('div', { class: 'ax-muted' }, 'no fix or src version of this file'));
    else stage.append(figure(o.layer, o.img));
  } else stage.append(figure(null, cur.img));
  drawAll();
}

function figure(caption, img) {
  const c = el('canvas');
  canvases.push({ c, img, src: toCanvas(img) });
  return el('figure', {}, caption ? el('figcaption', {}, caption) : null, c);
}

function step(d) {
  const n = cur.rects.length;
  S.playing = false;
  S.frame = (S.frame + d + n) % n;
  replaceDetail();
}

function drawAll() {
  for (const v of canvases) drawOne(v);
}

function drawOne({ c, img, src }) {
  const a = cur.a, z = S.zoom;
  const g = c.getContext('2d');
  const r = cur.rects[S.frame] || cur.rects[0];
  if (S.view === 'sheet') {
    sizeCanvas(c, img.w * z, img.h * z);
    g.clearRect(0, 0, c.width, c.height);
    g.imageSmoothingEnabled = false;
    g.drawImage(src, 0, 0, img.w * z, img.h * z);
    cur.rects.forEach((q, i) => overlays(g, a, q.x * z, q.y * z, z, i));
    if (S.grid && a.cell_w) {
      g.strokeStyle = '#3ef2ff66'; g.lineWidth = 1;
      for (let x = 0; x <= img.w; x += a.cell_w) line(g, x * z + 0.5, 0, x * z + 0.5, img.h * z);
      for (let y = 0; y <= img.h; y += a.cell_h) line(g, 0, y * z + 0.5, img.w * z, y * z + 0.5);
    }
  } else if (S.view === 'tile') {
    sizeCanvas(c, img.w * z * 3, img.h * z * 3);
    g.imageSmoothingEnabled = false;
    g.clearRect(0, 0, c.width, c.height);
    for (let ty = 0; ty < 3; ty++) for (let tx = 0; tx < 3; tx++) g.drawImage(src, tx * img.w * z, ty * img.h * z, img.w * z, img.h * z);
    if (S.grid) { g.strokeStyle = '#ff3ea566'; g.strokeRect(img.w * z + 0.5, img.h * z + 0.5, img.w * z, img.h * z); }
  } else {
    sizeCanvas(c, r.w * z, r.h * z);
    g.imageSmoothingEnabled = false;
    g.clearRect(0, 0, c.width, c.height);
    g.drawImage(src, r.x, r.y, r.w, r.h, 0, 0, r.w * z, r.h * z);
    overlays(g, a, 0, 0, z, S.frame);
    if (S.grid && r.w * z > 0) { g.strokeStyle = '#3ef2ff55'; g.strokeRect(0.5, 0.5, r.w * z - 1, r.h * z - 1); }
  }
}

function sizeCanvas(c, w, h) { if (c.width !== w) c.width = w; if (c.height !== h) c.height = h; }
function line(g, x0, y0, x1, y1) { g.beginPath(); g.moveTo(x0, y0); g.lineTo(x1, y1); g.stroke(); }

function overlays(g, a, ox, oy, z, frame) {
  if (S.feet && isCharacter64(a)) {
    g.strokeStyle = '#ffb02ecc'; g.lineWidth = 1;
    line(g, ox, oy + 58 * z + z / 2, ox + 64 * z, oy + 58 * z + z / 2);           // feet row 58
    g.strokeStyle = '#ff3ea5aa';
    line(g, ox + 32 * z + 0.5, oy, ox + 32 * z + 0.5, oy + 64 * z);              // centre column 32
  }
  if (!S.anchors) return;
  const pts = anchorPoints(a.anchors, frame);
  if (stemOf(a).startsWith('weapon_')) pts.push({ label: 'grip', x: 16, y: 8 });
  for (const p of pts) {
    const x = ox + p.x * z + z / 2, y = oy + p.y * z + z / 2, k = Math.max(3, z);
    g.strokeStyle = p.label === 'gun' || p.label === 'grip' ? '#3ef2ff' : '#ffffffaa';
    g.lineWidth = 1;
    line(g, x - k, y, x + k, y); line(g, x, y - k, x, y + k);
    if (z >= 3) { g.fillStyle = g.strokeStyle; g.font = '9px monospace'; g.fillText(p.label, x + k + 1, y - 2); }
  }
}

function tick(now) {
  raf = requestAnimationFrame(tick);
  if (!cur || !cur.img || !S.playing || S.view === 'sheet' || S.view === 'tile') return;
  const n = cur.rects.length;
  if (n <= 1) return;
  const f = frameAt(now - cur.t0, n, cur.rate, S.speed);
  if (f !== S.frame) {
    S.frame = f;
    drawAll();
    const no = root.querySelector('.ax-frameno');
    if (no) no.textContent = `${f + 1} / ${n}`;
  }
}

function onKey(e) {
  if (!cur || /^(INPUT|SELECT|TEXTAREA)$/.test(e.target.tagName)) return;
  if (e.key === ' ') { e.preventDefault(); S.playing = !S.playing; cur.t0 = performance.now(); replaceDetail(); }
  else if (e.key === ',' || e.key === 'ArrowLeft') step(-1);
  else if (e.key === '.' || e.key === 'ArrowRight') step(1);
  else if (/^[1-8]$/.test(e.key)) { S.zoom = +e.key; replaceDetail(); }
  else if (e.key === 'Enter') ctx.open('pixel', { path: cur.a.path, layer: cur.a.layer, asset: cur.a });
}

export default {
  id: 'assets',
  title: 'ASSETS',
  async mount(r, c) {
    ensureCss();
    root = r; ctx = c;
    root.classList.add('ax-root');
    root.replaceChildren(el('div', { class: 'ax-muted', style: { padding: '20px' } }, 'loading assets…'));
    await loadAll();
    if (root !== r) return;
    cur = null;
    render();
    const again = S.sel && assets.find((a) => a.path === S.sel);
    if (again) select(again);
    keyHandler = onKey;
    document.addEventListener('keydown', keyHandler);
    raf = requestAnimationFrame(tick);
  },
  unmount() {
    cancelAnimationFrame(raf);
    if (keyHandler) document.removeEventListener('keydown', keyHandler);
    if (observer) observer.disconnect();
    if (root) root.classList.remove('ax-root');
    root = null; cur = null; keyHandler = null;
  },
};
