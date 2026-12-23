// MAPS · INFILTRATION (docs/EDITOR_SPEC.md D2, D11-D13, docs/STEALTH_SPEC.md): 48 x 40 tile painter
// with guards and their patrol loops, cameras, objectives, vision cones that respect walls, live
// validation (lib/infil_model.js) and the server check on save. Generator exports gen_<seed>_<level>
// open from the list like any other level.
import { History } from '../lib/history.js';
import * as I from '../lib/infil_model.js';

const KIND = 'infil';
const TOOLS = [
  { id: 'select', key: 'v', icon: '⬚', label: 'SEL' },
  { id: 'brush', key: 'b', icon: '✎', label: 'BRUSH' },
  { id: 'rect', key: 'r', icon: '▭', label: 'RECT' },
  { id: 'line', key: 'l', icon: '╱', label: 'LINE' },
  { id: 'fill', key: 'f', icon: '◧', label: 'FILL' },
  { sep: true },
  { id: 'start', key: 't', icon: '★', label: 'START' },
  { id: 'guard', key: 'g', icon: '☻', label: 'GUARD' },
  { id: 'route', key: 'w', icon: '⟲', label: 'ROUTE' },
  { id: 'cam', key: 'c', icon: '◉', label: 'CAM' },
  { id: 'obj', key: 'o', icon: '◆', label: 'OBJ' },
  { id: 'erase', key: 'x', icon: '⌫', label: 'ERASE' },
];
const PAINT = ['brush', 'rect', 'line', 'fill'];
const TILES = [
  { ch: '#', key: '1', name: 'wall', color: '#3a4384' },
  { ch: '.', key: '2', name: 'floor', color: '#161c3a' },
  { ch: ',', key: '3', name: 'dark', color: '#0a0d1d' },
  { ch: 'D', key: '4', name: 'door', color: '#c3283a' },
  { ch: 'E', key: '5', name: 'exit', color: '#11a7b8' },
];
const OBJ_SPRITE = { terminal: 'prop_terminal', vault: 'prop_vault_door', hostage: 'npc_hostage', server: 'prop_server_rack',
  keycard: 'prop_keycard', cache: 'prop_cache' };
const OBJ_COLOR = { terminal: '#3ef2ff', vault: '#ffb02e', hostage: '#7dff8a', server: '#3ef2ff', keycard: '#ffe14a', cache: '#ffb02e' };
const GUARD_COLOR = { punk: '#ff3ea5', gunslinger: '#ffb02e' };

let S = null;

export default { id: 'infil', title: 'MAPS · INFILTRATION', mount, unmount };

// ------------------------------------------------------------------ small DOM helpers

function h(tag, attrs = {}, ...kids) {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(attrs || {})) {
    if (v === false || v == null) continue;
    if (k === 'class') e.className = v;
    else if (k === 'style') e.style.cssText = v;
    else if (k.startsWith('on')) e.addEventListener(k.slice(2), v);
    else if (k === 'value') e.value = v;
    else if (k === 'checked') e.checked = !!v;
    else e.setAttribute(k, v === true ? '' : v);
  }
  for (const c of kids.flat()) if (c != null && c !== false) e.append(c.nodeType ? c : document.createTextNode(String(c)));
  return e;
}
function ensureCss() {
  if (document.querySelector('link[data-maps-css]')) return;
  document.head.append(h('link', { rel: 'stylesheet', href: new URL('../../css/maps.css', import.meta.url).href, 'data-maps-css': '1' }));
}
const isTyping = (e) => /^(INPUT|TEXTAREA|SELECT)$/.test(e.target.tagName) || e.target.isContentEditable;
const same = (a, b) => a && b && a[0] === b[0] && a[1] === b[1];
const clone = (v) => JSON.parse(JSON.stringify(v));

async function loadAssets(api) {
  const idx = new Map();
  let list = [];
  try { list = (await api.assets()) || []; } catch { list = []; }
  const rank = { hand: 0, fix: 1, src: 2 };
  for (const a of list) {
    const stem = String(a.path || '').split('/').pop().replace(/\.png$/i, '');
    for (const key of new Set([a.name, stem])) {
      if (!key) continue;
      const old = idx.get(key);
      if (!old || (rank[a.layer] ?? 9) < (rank[old.layer] ?? 9)) idx.set(key, a);
    }
  }
  return idx;
}
function sprite(name) {
  if (!S || !S.assets) return null;
  const a = S.assets.get(name) || S.assets.get(name + '_s');
  if (!a) return null;
  const rel = String(a.path || '').startsWith(a.layer + '/') ? a.path.slice(a.layer.length + 1) : a.path;
  const url = S.api.assetUrl(a.layer, rel);
  let im = S.imgs.get(url);
  if (!im) {
    im = new Image();
    im.onload = () => { if (S) { S.thumbsDirty = true; requestDraw(); } };
    im.src = url;
    S.imgs.set(url, im);
  }
  if (!im.complete || !im.naturalWidth) return null;
  return { im, cw: a.cell_w || a.w || im.naturalWidth, ch: a.cell_h || a.h || im.naturalHeight };
}

// ------------------------------------------------------------------ mount

async function mount(root, ctx) {
  ensureCss();
  const meta = ctx.meta || {};
  S = {
    root, ctx, api: ctx.api, meta, L: Object.assign({}, I.DEFAULT_LIMITS, meta.limits || {}),
    names: [], name: null, doc: null, hist: null, saved: null, sel: null, hover: null, tool: 'brush', tile: '#',
    objKind: 'terminal', guardKind: (meta.guard_kinds || ['punk'])[0], cones: true, local: [], server: null,
    focus: null, view: { zoom: 1, panx: 0, pany: 0 }, drag: null, stroke: null, space: false, mouse: null,
    assets: new Map(), imgs: new Map(), raf: 0, thumbsDirty: false, listeners: [], derived: null,
  };
  root.innerHTML = '';
  root.append(build());
  on(document, 'keydown', onKey);
  on(document, 'keyup', (e) => { if (e.code === 'Space') S.space = false; });
  on(window, 'mouseup', onUp);
  on(window, 'mousemove', onMove);
  on(window, 'beforeunload', (e) => { if (dirty()) { e.preventDefault(); e.returnValue = ''; } });
  S.ro = new ResizeObserver(() => requestDraw());
  S.ro.observe(S.stage);
  loadAssets(S.api).then((m) => { if (!S) return; S.assets = m; S.thumbsDirty = true; requestDraw(); });
  await refreshList();
  if (S && S.names.length) await open(S.names.find((n) => !I.isGenExport(n)) || S.names[0]);
  else renderAll();
}
function unmount() {
  if (!S) return;
  for (const [t, ev, fn] of S.listeners) t.removeEventListener(ev, fn);
  if (S.ro) S.ro.disconnect();
  cancelAnimationFrame(S.raf);
  S = null;
}
function on(t, ev, fn) { t.addEventListener(ev, fn); S.listeners.push([t, ev, fn]); }

function build() {
  S.list = h('ul', { class: 'mp-list' });
  const side = h('aside', { class: 'mp-side' },
    h('div', { class: 'mp-side-head' },
      h('h3', {}, 'Infiltration ', h('small', {}, 'data/maps/infil')),
      h('div', { class: 'mp-side-btns' },
        h('button', { class: 'mp-btn', title: 'New level', onclick: cmdNew }, 'New'),
        h('button', { class: 'mp-btn', title: 'Duplicate the open level (with its unsaved edits). Use it to turn a gen_ export into your own level.', onclick: cmdDuplicate }, 'Dup'),
        h('button', { class: 'mp-btn', title: 'Rename the open level', onclick: cmdRename }, 'Ren'),
        h('button', { class: 'mp-btn mp-danger', title: 'Delete the open level', onclick: cmdDelete }, 'Del')),
      h('div', { class: 'mp-hint', style: 'margin-top:6px' }, 'gen_<seed>_<level> = a level exported from the generator: open it, then Dup to make it yours.')),
    S.list);

  S.toolBtns = {};
  S.tileBtns = {};
  const tools = h('div', { class: 'mp-tools' },
    TOOLS.map((t) => {
      if (t.sep) return h('div', { class: 'mp-tool-sep' });
      const b = h('button', { class: 'mp-tool', title: `${t.label} (${t.key.toUpperCase()})`, onclick: () => setTool(t.id) },
        h('i', {}, t.key.toUpperCase()), h('b', {}, t.icon), t.label);
      S.toolBtns[t.id] = b;
      return b;
    }),
    h('div', { class: 'mp-tool-sep' }),
    TILES.map((t) => {
      const b = h('div', { class: 'mp-swatch', title: `${t.name} '${t.ch}' (${t.key})`, style: `background:${t.color}`, onclick: () => setTile(t.ch) }, `${t.key} ${t.name}`);
      S.tileBtns[t.ch] = b;
      return b;
    }),
    h('div', { class: 'mp-tool-sep' }),
    S.coneBtn = h('button', { class: 'mp-tool on', title: 'Vision cones (K)', onclick: toggleCones }, h('i', {}, 'K'), h('b', {}, '◭'), 'CONES'),
    h('button', { class: 'mp-tool', title: 'Fit view (0)', onclick: resetView }, h('i', {}, '0'), h('b', {}, '⤢'), 'FIT'));

  S.title = h('span', { class: 'mp-title' }, '—');
  S.dirtyEl = h('span', { class: 'mp-dirty' });
  S.undoBtn = h('button', { class: 'mp-btn', title: 'Undo (Ctrl+Z)', onclick: undo }, '↶ Undo');
  S.redoBtn = h('button', { class: 'mp-btn', title: 'Redo (Ctrl+Y / Ctrl+Shift+Z)', onclick: redo }, '↷ Redo');
  S.saveBtn = h('button', { class: 'mp-btn mp-primary', title: 'Save and check on the server (Ctrl+S)', onclick: save }, 'Save');
  S.summary = h('span');
  const bar = h('div', { class: 'mp-bar' }, S.title, S.dirtyEl, h('span', { class: 'mp-grow' }), S.summary, S.undoBtn, S.redoBtn,
    h('button', { class: 'mp-btn', title: 'Check on the server without saving', onclick: serverCheck }, 'Check'), S.saveBtn);
  S.cv = h('canvas', { class: 'mp-canvas' });
  S.cv.addEventListener('mousedown', onDown);
  S.cv.addEventListener('contextmenu', (e) => e.preventDefault());
  S.cv.addEventListener('wheel', onWheel, { passive: false });
  S.stage = h('div', { class: 'mp-stage' }, S.cv);
  S.status = h('div', { class: 'mp-status' }, ' ');
  const main = h('main', { class: 'mp-main' }, bar, S.stage, S.status);

  S.fields = h('div');
  S.selBox = h('div');
  S.objPal = h('div', { class: 'mp-palette' });
  S.issues = h('ul', { class: 'mp-issues' });
  S.serverIssues = h('ul', { class: 'mp-issues' });
  const props = h('aside', { class: 'mp-props' },
    h('h3', {}, 'Level'), S.fields,
    h('h3', {}, 'Selection'), S.selBox,
    h('h3', {}, 'Objectives ', h('small', {}, 'pick, then click the map (with V: changes the selected one)')), S.objPal,
    h('h3', {}, 'Live check ', h('small', {}, 'JS mirror of D13')), S.issues,
    h('h3', {}, 'Server check ', h('small', {}, 'on save')), S.serverIssues,
    h('h3', {}, 'Keys'),
    h('div', { class: 'mp-kbd' },
      h('b', {}, 'B'), ' brush ', h('b', {}, 'R'), ' rectangle (Shift: outline) ', h('b', {}, 'L'), ' line ', h('b', {}, 'F'), ' flood fill', h('br'),
      h('b', {}, '1-5'), ' wall / floor / dark / door / exit; right button paints floor (wall when floor is picked)', h('br'),
      h('b', {}, 'T'), ' start ', h('b', {}, 'G'), ' guard (then click its route) ', h('b', {}, 'W'), ' add waypoints to the selected guard ', h('b', {}, 'Enter'), ' finish', h('br'),
      h('b', {}, 'C'), ' camera (drag sets the direction) ', h('b', {}, 'O'), ' objective ', h('b', {}, 'X'), ' erase ', h('b', {}, 'V'), ' select / move', h('br'),
      h('b', {}, 'K'), ' cones ', h('b', {}, 'Del'), ' delete selection ', h('b', {}, '←↑→↓'), ' move 1 tile ', h('b', {}, 'Esc'), ' deselect', h('br'),
      h('b', {}, 'Ctrl+Z'), ' undo ', h('b', {}, 'Ctrl+Y'), ' redo ', h('b', {}, 'Ctrl+S'), ' save ', h('b', {}, 'wheel'), ' zoom ', h('b', {}, 'Space drag'), ' pan ', h('b', {}, '0'), ' fit'));
  buildObjPalette();
  setTimeout(() => { setTool('brush'); setTile('#'); });
  return h('div', { class: 'mp mp-infil', tabindex: '-1' }, side, tools, main, props);
}

function buildObjPalette() {
  S.objPal.innerHTML = '';
  S.objThumbs = [];
  for (const k of S.meta.objective_kinds || Object.keys(OBJ_SPRITE)) {
    const cv = h('canvas', { width: 44, height: 44 });
    const b = h('button', { class: k === S.objKind ? 'on' : '', title: k, onclick: () => pickObj(k) }, cv, h('span', {}, k));
    S.objThumbs.push([cv, k, b]);
    S.objPal.append(b);
  }
  S.objPal.append(h('div', { class: 'mp-hint', style: 'grid-column:1/-1' },
    'codes: 3 terminals + vault · rescue: hostage · data: server · a locked door needs a keycard · cache optional'));
}
function pickObj(k) {
  S.objKind = k;
  for (const [, n, b] of S.objThumbs) b.classList.toggle('on', n === k);
  const sel = S.sel;
  if (S.tool === 'select' && sel && sel.kind === 'obj') edit((d) => { d.objectives[sel.i].kind = k; });   // re-kind the selected one
  else setTool('obj');
}
function drawThumbs() {
  for (const [cv, k] of S.objThumbs || []) {
    const g = cv.getContext('2d');
    g.clearRect(0, 0, cv.width, cv.height);
    drawObjIcon(g, k, cv.width / 2, cv.height / 2, 40);
  }
}

// ------------------------------------------------------------------ list and files

async function refreshList() {
  try { S.names = ((await S.api.mapList(KIND)) || []).slice().sort((a, b) => (I.isGenExport(a) - I.isGenExport(b)) || a.localeCompare(b)); }
  catch (e) { S.names = []; S.ctx.toast(`Could not list levels: ${e.message}`, 'error'); }
  renderList();
}
function renderList() {
  S.list.innerHTML = '';
  if (!S.names.length) S.list.append(h('li', { class: 'mp-empty' }, 'No levels yet: New'));
  for (const n of S.names) {
    const li = h('li', { class: n === S.name ? 'on' : '', onclick: () => n !== S.name && open(n) }, n);
    if (I.isGenExport(n)) li.append(h('span', { class: 'mp-badge gen', title: 'exported from the generator' }, 'GEN'));
    else if (n === S.name) {
      const e = S.local.filter((i) => i.level === 'error').length, w = S.local.length - e;
      li.append(h('span', { class: `mp-badge ${e ? 'error' : w ? 'warn' : 'ok'}` }, e ? `${e}✖` : w ? `${w}!` : '✔'));
    }
    S.list.append(li);
  }
}
function dirty() { return !!(S && S.doc && I.serializeInfil(S.doc) !== S.saved); }
function leaveOk() { return !dirty() || confirm(`"${S.name}" has unsaved changes. Discard them?`); }
async function open(name) {
  if (!leaveOk()) return;
  try {
    const doc = I.normalizeInfil(await S.api.mapGet(KIND, name));
    if (!doc.name) doc.name = name;
    if (S) loadDoc(name, doc);
  } catch (e) { S.ctx.toast(`Could not open ${name}: ${e.message}`, 'error'); }
}
function loadDoc(name, doc) {
  S.name = name; S.doc = doc; S.saved = I.serializeInfil(doc);
  S.hist = new History(doc); S.sel = null; S.server = null; S.focus = null;
  resetView();
  changed(true);
}
function askName(msg, def) {
  const n = prompt(msg, def);
  if (n == null) return null;
  const v = n.trim();
  if (!I.NAME_RE.test(v)) { S.ctx.toast(`"${v}" is not a valid name: use a-z, 0-9 and _`, 'error'); return null; }
  if (S.names.includes(v)) { S.ctx.toast(`"${v}" exists already`, 'error'); return null; }
  return v;
}
async function putNew(name, doc) {
  doc = I.normalizeInfil(Object.assign(doc, { name }));
  try {
    const res = await S.api.mapPut(KIND, name, doc);
    await refreshList();
    loadDoc(name, doc);
    showServer(res && res.issues);
    return true;
  } catch (e) { S.ctx.toast(`Could not save ${name}: ${e.message}`, 'error'); return false; }
}
async function cmdNew() {
  if (!leaveOk()) return;
  const n = askName('Name of the new level (a-z, 0-9, _):', I.uniqueName('level', S.names));
  if (n) await putNew(n, I.newInfil(n));
}
async function cmdDuplicate() {
  if (!S.doc) return;
  const base = I.isGenExport(S.name) ? 'level_' + S.name.replace(/^gen_/, '') : S.name + '_2';
  const n = askName('Name of the copy:', I.uniqueName(base, S.names));
  if (n) await putNew(n, clone(S.doc));
}
async function cmdRename() {
  if (!S.doc) return;
  const old = S.name;
  const n = askName(`Rename "${old}" to:`, old);
  if (!n) return;
  if (await putNew(n, clone(S.doc))) {
    try { await S.api.mapDelete(KIND, old); } catch (e) { S.ctx.toast(`Saved as ${n}, but could not delete ${old}: ${e.message}`, 'warn'); }
    await refreshList();
    S.ctx.toast(`Renamed ${old} → ${n}`, 'info');
  }
}
async function cmdDelete() {
  if (!S.name) return;
  if (!confirm(`Delete the level "${S.name}"? (The server moves the file out of data/maps/infil.)`)) return;
  const old = S.name;
  try { await S.api.mapDelete(KIND, old); } catch (e) { S.ctx.toast(`Could not delete ${old}: ${e.message}`, 'error'); return; }
  S.doc = null; S.name = null;
  await refreshList();
  if (S.names.length) await open(S.names[0]); else changed(true);
  S.ctx.toast(`Deleted ${old}`, 'info');
}
async function save() {
  if (!S.doc) return;
  const doc = I.normalizeInfil(S.doc);
  try {
    const res = await S.api.mapPut(KIND, S.name, doc);
    S.saved = I.serializeInfil(doc);
    showServer(res && res.issues);
    const e = (S.server || []).filter((i) => i.level === 'error').length;
    S.ctx.toast(`Saved ${S.name}${e ? ` with ${e} error(s): make data will refuse it` : ''}`, e ? 'warn' : 'info');
  } catch (err) { S.ctx.toast(`Save failed: ${err.message}`, 'error'); }
  renderBar();
}
async function serverCheck() {
  if (!S.doc) return;
  try { showServer(await S.api.mapCheck(KIND, I.normalizeInfil(S.doc))); } catch (e) { S.ctx.toast(`Check failed: ${e.message}`, 'error'); }
}
function showServer(list) { S.server = Array.isArray(list) ? list : []; renderIssues(); }

// ------------------------------------------------------------------ edits

function commit() {
  if (!S.doc) return;
  S.doc = I.normalizeInfil(S.doc);
  if (JSON.stringify(S.doc) !== JSON.stringify(S.hist.now)) S.hist.push(S.doc);
  changed();
}
function edit(fn) { if (!S.doc) return; fn(S.doc); commit(); }
function changed(fields = false) {
  S.local = S.doc ? I.validateInfil(S.doc, S.meta) : [];
  derive();
  if (fields) renderFields();
  renderSel(); renderIssues(); renderBar(); renderList(); renderCounts(); requestDraw();
}
/** grid, reachability and the cones, recomputed after each edit */
function derive() {
  const d = S.doc;
  if (!d || d.tiles.length !== I.TH || d.tiles.some((r) => r.length !== I.TW)) { S.derived = null; return; }
  const g = I.toGrid(d.tiles);
  const dist = I.passable(I.at(g, d.start[0], d.start[1])) ? I.bfs(g, d.start) : null;
  const L = S.L;
  const guardCones = S.cones ? d.guards.map((gd) => I.coneTiles(g, gd.at, I.guardFacing(gd), L.guard_view_half_deg, L.guard_view_range)) : [];
  const camCones = S.cones ? d.cams.map((c) => I.coneTiles(g, c.at, c.dir, L.cam_view_half_deg, L.cam_view_range)) : [];
  const camSweeps = S.cones ? d.cams.map((c) => I.coneTiles(g, c.at, c.dir, L.cam_view_half_deg + I.CAM_SWEEP_DEG, L.cam_view_range)) : [];
  S.derived = { g, dist, guardCones, camCones, camSweeps };
}
let deriveTimer = 0;
function liveChanged() {
  requestDraw();
  clearTimeout(deriveTimer);
  deriveTimer = setTimeout(() => { if (S && S.doc) { S.local = I.validateInfil(S.doc, S.meta); derive(); renderIssues(); renderBar(); requestDraw(); } }, 50);
}
function undo() { const d = S.hist && S.hist.undo(); if (d) { S.doc = I.normalizeInfil(d); S.sel = validSel(S.sel); changed(true); } }
function redo() { const d = S.hist && S.hist.redo(); if (d) { S.doc = I.normalizeInfil(d); S.sel = validSel(S.sel); changed(true); } }
function validSel(sel) {
  if (!sel || !S.doc) return null;
  const d = S.doc;
  if (sel.kind === 'start') return sel;
  if (sel.kind === 'guard') return sel.i < d.guards.length ? sel : null;
  if (sel.kind === 'wp') return sel.i < d.guards.length && sel.k < d.guards[sel.i].route.length ? sel : null;
  if (sel.kind === 'cam' || sel.kind === 'camdir') return sel.i < d.cams.length ? sel : null;
  if (sel.kind === 'obj') return sel.i < d.objectives.length ? sel : null;
  return null;
}
function posOf(sel) {
  const d = S.doc;
  switch (sel && sel.kind) {
    case 'start': return d.start;
    case 'guard': return d.guards[sel.i].at;
    case 'wp': return d.guards[sel.i].route[sel.k];
    case 'cam': case 'camdir': return d.cams[sel.i].at;
    case 'obj': return d.objectives[sel.i].at;
  }
  return null;
}
/** moves an object to a tile; a guard takes its first waypoint along when it stood on it */
function moveTo(d, sel, p) {
  switch (sel.kind) {
    case 'start': d.start = p.slice(); break;
    case 'guard': {
      const gd = d.guards[sel.i];
      if (gd.route.length && same(gd.route[0], gd.at)) gd.route[0] = p.slice();
      gd.at = p.slice(); break;
    }
    case 'wp': {
      const gd = d.guards[sel.i];
      if (sel.k === 0 && same(gd.at, gd.route[0])) gd.at = p.slice();   // the first waypoint is where it stands
      gd.route[sel.k] = p.slice(); break;
    }
    case 'cam': d.cams[sel.i].at = p.slice(); break;
    case 'obj': d.objectives[sel.i].at = p.slice(); break;
  }
}
function removeSel(sel) {
  sel = validSel(sel);
  if (!sel || sel.kind === 'start') return;
  edit((d) => {
    if (sel.kind === 'guard') d.guards.splice(sel.i, 1);
    if (sel.kind === 'wp') d.guards[sel.i].route.splice(sel.k, 1);
    if (sel.kind === 'cam' || sel.kind === 'camdir') d.cams.splice(sel.i, 1);
    if (sel.kind === 'obj') d.objectives.splice(sel.i, 1);
  });
  S.sel = sel.kind === 'wp' ? { kind: 'guard', i: sel.i } : null;
  changed();
}
function nudge(dx, dy) {
  const sel = validSel(S.sel);
  if (!sel || sel.kind === 'camdir') return;
  const p = posOf(sel);
  edit((d) => moveTo(d, sel, [p[0] + dx, p[1] + dy]));
}

// ------------------------------------------------------------------ panels

function renderAll() { changed(true); }
function renderBar() {
  S.title.textContent = S.name ? S.name + (I.isGenExport(S.name) ? '  (generator export)' : '') : '—';
  S.dirtyEl.textContent = dirty() ? '● unsaved' : '';
  S.undoBtn.disabled = !(S.hist && S.hist.canUndo);
  S.redoBtn.disabled = !(S.hist && S.hist.canRedo);
  S.saveBtn.disabled = !S.doc;
  const e = S.local.filter((i) => i.level === 'error').length, w = S.local.length - e;
  S.summary.innerHTML = '';
  if (S.doc) S.summary.append(h('span', { class: `mp-badge ${e ? 'error' : w ? 'warn' : 'ok'}` }, e ? `${e} error${e > 1 ? 's' : ''}` : w ? `${w} warning${w > 1 ? 's' : ''}` : 'valid'));
}
function renderFields() {
  const f = S.fields;
  f.innerHTML = '';
  if (!S.doc) { f.append(h('div', { class: 'mp-hint' }, 'Open or create a level.')); return; }
  const d = S.doc;
  const missions = S.meta.infil_missions || Object.keys(I.MISSION_NEEDS);
  const toggle = (key, all, v) => (e) => edit((x) => {
    const other = x[key].filter((k) => !all.includes(k));
    x[key] = e.target.checked ? all.filter((k) => k === v || x[key].includes(k)).concat(other) : x[key].filter((k) => k !== v);
  });
  f.append(h('div', { class: 'mp-field' }, h('span', {}, 'name'), h('b', {}, d.name)));
  f.append(h('div', { class: 'mp-hint' }, 'levels (floors of an infiltration it may be used for)'));
  f.append(h('div', { class: 'mp-checks' }, I.LEVELS.map((l) => h('label', { title: `level ${l}` },
    h('input', { type: 'checkbox', checked: d.levels.includes(l), onchange: toggle('levels', I.LEVELS, l) }), `floor ${l + 1}`))));
  f.append(h('div', { class: 'mp-hint' }, 'missions'));
  f.append(h('div', { class: 'mp-checks' }, missions.map((m) => h('label', {},
    h('input', { type: 'checkbox', checked: d.missions.includes(m), onchange: toggle('missions', missions, m) }), m))));
  f.append(h('label', { class: 'mp-field', title: 'relative chance among the fitting levels' }, h('span', {}, 'weight'),
    h('input', { type: 'number', step: 1, min: 1, value: d.weight, onchange: (e) => edit((x) => { x.weight = Math.round(+e.target.value || 0); }) })));
  f.append(h('label', {}, h('div', { class: 'mp-hint' }, 'note for the team'),
    h('textarea', { value: d.note, onchange: (e) => edit((x) => { x.note = e.target.value; }) })));
  S.counts = h('div', { class: 'mp-hint' });
  f.append(S.counts);
  renderCounts();
}
function renderCounts() {
  const d = S.doc;
  if (!S.counts || !d) return;
  const L = S.L;
  const n = {};
  for (const o of d.objectives) n[o.kind] = (n[o.kind] || 0) + 1;
  const need = d.missions.map((m) => {
    const ok = Object.entries(I.MISSION_NEEDS[m] || {}).every(([k, v]) => (n[k] || 0) === v);
    return `${m} ${ok ? '✔' : '✖'}`;
  }).join('  ');
  S.counts.textContent = `${d.guards.length}/${L.st_guards_max} guards · ${d.cams.length}/${L.st_cams_max} cams · ${d.objectives.length}/${L.st_obj_max} objectives · ${need}`;
}
function renderSel() {
  const b = S.selBox;
  b.innerHTML = '';
  const sel = S.sel = validSel(S.sel);
  if (!S.doc || !sel) { b.append(h('div', { class: 'mp-sel mp-hint' }, 'Nothing selected. Pick with V (select); G places a guard, then click its route.')); return; }
  const d = S.doc;
  const box = h('div', { class: 'mp-sel' });
  const tileInputs = (get, set) => h('div', { class: 'mp-row2' },
    h('label', { class: 'mp-field' }, h('span', {}, 'x'), h('input', { type: 'number', min: 0, max: I.TW - 1, value: get()[0], onchange: (e) => edit(() => set([Math.round(+e.target.value), get()[1]])) })),
    h('label', { class: 'mp-field' }, h('span', {}, 'y'), h('input', { type: 'number', min: 0, max: I.TH - 1, value: get()[1], onchange: (e) => edit(() => set([get()[0], Math.round(+e.target.value)])) })));
  const del = h('button', { class: 'mp-btn mp-danger', onclick: () => removeSel(sel) }, 'Delete');
  if (sel.kind === 'start') {
    box.append(h('div', {}, 'Start'), tileInputs(() => d.start, (p) => { d.start = p; }));
  } else if (sel.kind === 'guard' || sel.kind === 'wp') {
    const gd = d.guards[sel.i];
    const kinds = S.meta.guard_kinds || ['punk', 'gunslinger'];
    box.append(h('div', {}, `Guard ${sel.i + 1}`),
      h('label', { class: 'mp-field' }, h('span', {}, 'kind'), h('select', { onchange: (e) => edit(() => { gd.kind = e.target.value; }) },
        (kinds.includes(gd.kind) ? kinds : [gd.kind, ...kinds]).map((k) => h('option', { value: k, selected: k === gd.kind }, k)))),
      tileInputs(() => gd.at, (p) => moveTo(d, { kind: 'guard', i: sel.i }, p)),
      h('div', { class: 'mp-hint' }, `patrol loop: ${gd.route.length}/${S.L.st_waypts} waypoints (the last one walks back to the first)`),
      h('ol', { style: 'margin:4px 0 4px 18px;padding:0' }, gd.route.map((p, k) => h('li', { style: sel.kind === 'wp' && sel.k === k ? 'color:#fff' : '' },
        `${p[0]}, ${p[1]} `,
        h('button', { class: 'mp-btn', title: 'select', onclick: () => { S.sel = { kind: 'wp', i: sel.i, k }; renderSel(); requestDraw(); } }, '◎'),
        h('button', { class: 'mp-btn mp-danger', title: 'delete waypoint', onclick: () => removeSel({ kind: 'wp', i: sel.i, k }) }, '✕')))),
      h('div', { style: 'display:flex;gap:6px' },
        h('button', { class: `mp-btn${S.tool === 'route' ? ' mp-on' : ''}`, onclick: () => setTool('route') }, 'Add waypoints (W)'),
        h('button', { class: 'mp-btn', onclick: () => edit(() => { gd.route = [gd.at.slice()]; }) }, 'Clear route')));
  } else if (sel.kind === 'cam' || sel.kind === 'camdir') {
    const c = d.cams[sel.i];
    box.append(h('div', {}, `Camera ${sel.i + 1}`), tileInputs(() => c.at, (p) => { c.at = p; }),
      h('label', { class: 'mp-field' }, h('span', {}, 'dir °'), h('input', { type: 'number', step: 15, value: c.dir, onchange: (e) => edit(() => { c.dir = ((Math.round(+e.target.value) % 360) + 360) % 360; }) })),
      h('div', { class: 'mp-hint' }, `0 = +x (right), 90 = +y (down). Sweeps ±${I.CAM_SWEEP_DEG}°, cone ${2 * S.L.cam_view_half_deg}° / ${S.L.cam_view_range} E. Drag the dot to turn it.`));
  } else if (sel.kind === 'obj') {
    const o = d.objectives[sel.i];
    const kinds = S.meta.objective_kinds || Object.keys(OBJ_SPRITE);
    box.append(h('div', {}, `Objective ${sel.i + 1}`),
      h('label', { class: 'mp-field' }, h('span', {}, 'kind'), h('select', { onchange: (e) => edit(() => { o.kind = e.target.value; }) },
        (kinds.includes(o.kind) ? kinds : [o.kind, ...kinds]).map((k) => h('option', { value: k, selected: k === o.kind }, k)))),
      tileInputs(() => o.at, (p) => { o.at = p; }));
  }
  if (sel.kind !== 'start') box.append(h('div', { style: 'margin-top:6px' }, del));
  b.append(box);
}
function issueRow(i, idx, list) {
  const on = S.focus && S.focus.list === list && S.focus.idx === idx;
  const li = h('li', { class: `${i.level}${i.at ? ' mp-has-at' : ''}${on ? ' on' : ''}` }, i.msg, i.at ? h('span', { class: 'mp-at' }, `  @ ${i.at[0]}, ${i.at[1]}`) : null);
  if (i.at) li.addEventListener('click', () => focusIssue(i, idx, list));
  return li;
}
function renderIssues() {
  S.issues.innerHTML = '';
  S.serverIssues.innerHTML = '';
  if (!S.doc) return;
  if (!S.local.length) S.issues.append(h('li', { class: 'ok' }, 'No problems found.'));
  S.local.forEach((i, k) => S.issues.append(issueRow(i, k, 'local')));
  if (S.server == null) S.serverIssues.append(h('li', { class: 'mp-hint' }, 'Not checked yet: Save (Ctrl+S) or Check.'));
  else if (!S.server.length) S.serverIssues.append(h('li', { class: 'ok' }, 'tools/mapgen: no problems.'));
  else S.server.forEach((i, k) => S.serverIssues.append(issueRow(i, k, 'server')));
}
function focusIssue(i, idx, list) {
  S.focus = { at: i.at, t0: performance.now(), idx, list };
  const hit = hitAt(i.at[0], i.at[1], null);
  if (hit) S.sel = hit;
  const [sx, sy] = t2s(i.at[0] + 0.5, i.at[1] + 0.5);
  if (sx < 10 || sy < 10 || sx > S.cv.clientWidth - 10 || sy > S.cv.clientHeight - 10) { S.view.panx = i.at[0] + 0.5 - I.TW / 2; S.view.pany = i.at[1] + 0.5 - I.TH / 2; }
  renderSel(); renderIssues(); requestDraw();
}
function setTool(t) {
  if (t === 'guard' && S.tool === 'guard') {   // G again: the next guard kind
    const kinds = S.meta.guard_kinds || ['punk', 'gunslinger'];
    S.guardKind = kinds[(kinds.indexOf(S.guardKind) + 1) % kinds.length];
    S.ctx.toast(`New guards: ${S.guardKind}`, 'info');
  }
  if (t === 'route' && !(S.sel && (S.sel.kind === 'guard' || S.sel.kind === 'wp'))) {
    if (S.doc && S.doc.guards.length) S.sel = { kind: 'guard', i: S.doc.guards.length - 1 };
    else { S.ctx.toast('Place a guard first (G), then click its route.', 'info'); t = 'guard'; }
  }
  S.tool = t;
  for (const [id, b] of Object.entries(S.toolBtns)) b.classList.toggle('on', id === t);
  status();
  renderSel();
  requestDraw();
}
function setTile(ch) {
  S.tile = ch;
  for (const [c, b] of Object.entries(S.tileBtns)) b.classList.toggle('on', c === ch);
  if (!PAINT.includes(S.tool)) setTool('brush');
  status();
}
function toggleCones() {
  S.cones = !S.cones;
  S.coneBtn.classList.toggle('on', S.cones);
  derive(); requestDraw();
}

// ------------------------------------------------------------------ view

function xf() {
  const w = S.cv.clientWidth, hgt = S.cv.clientHeight;
  const s = Math.max(4, Math.floor(Math.min((w - 16) / I.TW, (hgt - 16) / I.TH))) * S.view.zoom;
  return { s, ox: w / 2 - (I.TW / 2 + S.view.panx) * s, oy: hgt / 2 - (I.TH / 2 + S.view.pany) * s };
}
function t2s(tx, ty) { const { s, ox, oy } = xf(); return [ox + tx * s, oy + ty * s]; }
function s2t(px, py) { const { s, ox, oy } = xf(); return [(px - ox) / s, (py - oy) / s]; }
function resetView() { if (!S) return; S.view = { zoom: 1, panx: 0, pany: 0 }; requestDraw(); }
function evPos(e) { const r = S.cv.getBoundingClientRect(); return [e.clientX - r.left, e.clientY - r.top]; }
function camHandle(c) {
  const r = c.dir * Math.PI / 180;
  return [c.at[0] + 0.5 + Math.cos(r) * 2.2, c.at[1] + 0.5 + Math.sin(r) * 2.2];
}

/** what is on tile (tx, ty); fx, fy = the exact tile position for the camera handles */
function hitAt(tx, ty, f) {
  const d = S.doc;
  if (!d) return null;
  if (f) {
    const { s } = xf();
    for (let i = d.cams.length - 1; i >= 0; i--) {
      const [hx, hy] = camHandle(d.cams[i]);
      if (Math.hypot(hx - f[0], hy - f[1]) * s <= 7) return { kind: 'camdir', i };
    }
  }
  const p = [tx, ty];
  const gsel = S.sel && (S.sel.kind === 'guard' || S.sel.kind === 'wp') ? S.sel.i : -1;
  if (gsel >= 0 && gsel < d.guards.length) {
    const r = d.guards[gsel].route;
    for (let k = r.length - 1; k >= 0; k--) if (same(r[k], p) && !(k === 0 && same(d.guards[gsel].at, p))) return { kind: 'wp', i: gsel, k };
  }
  for (let i = d.guards.length - 1; i >= 0; i--) if (same(d.guards[i].at, p)) return { kind: 'guard', i };
  for (let i = d.cams.length - 1; i >= 0; i--) if (same(d.cams[i].at, p)) return { kind: 'cam', i };
  for (let i = d.objectives.length - 1; i >= 0; i--) if (same(d.objectives[i].at, p)) return { kind: 'obj', i };
  if (same(d.start, p)) return { kind: 'start' };
  for (let i = d.guards.length - 1; i >= 0; i--) {
    const r = d.guards[i].route;
    for (let k = r.length - 1; k >= 0; k--) if (same(r[k], p)) return { kind: 'wp', i, k };
  }
  return null;
}

// ------------------------------------------------------------------ drawing

function requestDraw() {
  if (!S || S.raf) return;
  S.raf = requestAnimationFrame(() => { if (!S) return; S.raf = 0; draw(); });
}
function drawObjIcon(g, kind, cx, cy, size) {
  const sp = sprite(OBJ_SPRITE[kind] || kind);
  if (sp) {
    const k = Math.min(size / sp.cw, size / sp.ch);
    const sc = k >= 1 ? Math.floor(k) : k;
    g.imageSmoothingEnabled = false;
    g.drawImage(sp.im, 0, 0, sp.cw, sp.ch, Math.round(cx - sp.cw * sc / 2), Math.round(cy - sp.ch * sc / 2), sp.cw * sc, sp.ch * sc);
    return;
  }
  g.fillStyle = OBJ_COLOR[kind] || '#fff';
  g.beginPath(); g.moveTo(cx, cy - size / 2.6); g.lineTo(cx + size / 2.6, cy); g.lineTo(cx, cy + size / 2.6); g.lineTo(cx - size / 2.6, cy); g.closePath(); g.fill();
  g.fillStyle = '#0b0f1e'; g.font = `${Math.max(8, size / 3) | 0}px monospace`; g.textAlign = 'center'; g.textBaseline = 'middle';
  g.fillText(kind[0].toUpperCase(), cx, cy + 1); g.textAlign = 'left'; g.textBaseline = 'alphabetic';
}
function draw() {
  const cv = S.cv, dpr = window.devicePixelRatio || 1;
  const w = cv.clientWidth, hgt = cv.clientHeight;
  if (S.thumbsDirty) { S.thumbsDirty = false; drawThumbs(); }
  if (!w || !hgt) return;
  if (cv.width !== Math.round(w * dpr) || cv.height !== Math.round(hgt * dpr)) { cv.width = Math.round(w * dpr); cv.height = Math.round(hgt * dpr); }
  const g = cv.getContext('2d');
  g.setTransform(dpr, 0, 0, dpr, 0, 0);
  g.imageSmoothingEnabled = false;
  g.fillStyle = '#070a16'; g.fillRect(0, 0, w, hgt);
  const d = S.doc;
  if (!d) { g.fillStyle = '#7680b0'; g.font = '13px monospace'; g.textAlign = 'center'; g.fillText('No level open. Press New in the list.', w / 2, hgt / 2); g.textAlign = 'left'; return; }
  const { s } = xf();
  const D = S.derived;
  const rows = d.tiles;
  const tileAt = (x, y) => (rows[y] ? rows[y][x] : undefined);
  // tiles
  for (let y = 0; y < Math.min(rows.length, I.TH + 4); y++) for (let x = 0; x < (rows[y] || '').length; x++) {
    const ch = rows[y][x];
    const [a, b] = t2s(x, y);
    const t = TILES.find((k) => k.ch === ch);
    if (!t) { g.fillStyle = '#ff00ff'; g.fillRect(a, b, s, s); continue; }
    if (ch === '.') g.fillStyle = (x + y) & 1 ? '#161c3a' : '#141a36';
    else g.fillStyle = t.color;
    g.fillRect(a, b, s + 0.5, s + 0.5);
    if (ch === '#') {
      // a lit face toward the floor below, like walls seen from above-front
      if (tileAt(x, y + 1) && tileAt(x, y + 1) !== '#') { g.fillStyle = '#4f5ba6'; g.fillRect(a, b + s * 0.62, s + 0.5, s * 0.38 + 0.5); }
      if (tileAt(x, y - 1) && tileAt(x, y - 1) !== '#') { g.fillStyle = '#6c7ad0'; g.fillRect(a, b, s + 0.5, Math.max(1, s * 0.12)); }
    } else if (ch === ',') {
      g.fillStyle = 'rgba(120,130,200,0.18)'; g.fillRect(a + s * 0.25, b + s * 0.25, Math.max(1, s * 0.12), Math.max(1, s * 0.12)); g.fillRect(a + s * 0.65, b + s * 0.6, Math.max(1, s * 0.12), Math.max(1, s * 0.12));
    } else if (ch === 'D') {
      g.fillStyle = '#ff6b78';
      for (let k = 1; k < 4; k++) g.fillRect(a + s * k / 4 - 0.5, b + 2, 1, s - 4);
    } else if (ch === 'E') {
      g.strokeStyle = '#3ef2ff'; g.lineWidth = 2; g.strokeRect(a + 2, b + 2, s - 4, s - 4); g.lineWidth = 1;
      g.fillStyle = '#e6fdff'; g.font = `bold ${Math.max(7, s * 0.6) | 0}px monospace`; g.textAlign = 'center'; g.textBaseline = 'middle';
      g.fillText('E', a + s / 2, b + s / 2 + 1); g.textAlign = 'left'; g.textBaseline = 'alphabetic';
    }
  }
  // grid lines
  if (s >= 8) {
    g.strokeStyle = 'rgba(62,242,255,0.05)'; g.beginPath();
    for (let x = 0; x <= I.TW; x++) { const [a, b] = t2s(x, 0), [, e] = t2s(x, I.TH); g.moveTo(Math.round(a) + 0.5, b); g.lineTo(Math.round(a) + 0.5, e); }
    for (let y = 0; y <= I.TH; y++) { const [a, b] = t2s(0, y), [c] = t2s(I.TW, y); g.moveTo(a, Math.round(b) + 0.5); g.lineTo(c, Math.round(b) + 0.5); }
    g.stroke();
    g.strokeStyle = 'rgba(62,242,255,0.12)'; g.beginPath();
    for (let x = 0; x <= I.TW; x += 6) { const [a, b] = t2s(x, 0), [, e] = t2s(x, I.TH); g.moveTo(Math.round(a) + 0.5, b); g.lineTo(Math.round(a) + 0.5, e); }
    for (let y = 0; y <= I.TH; y += 5) { const [a, b] = t2s(0, y), [c] = t2s(I.TW, y); g.moveTo(a, Math.round(b) + 0.5); g.lineTo(c, Math.round(b) + 0.5); }
    g.stroke();
  }
  if (D) {
    // floor the start cannot reach
    if (D.dist) {
      g.strokeStyle = 'rgba(255,75,92,0.55)'; g.beginPath();
      for (let y = 0; y < I.TH; y++) for (let x = 0; x < I.TW; x++) {
        if (I.passable(D.g[y][x]) && D.dist[y * I.TW + x] < 0) { const [a, b] = t2s(x, y); g.moveTo(a, b + s); g.lineTo(a + s, b); g.moveTo(a, b + s / 2); g.lineTo(a + s / 2, b); g.moveTo(a + s / 2, b + s); g.lineTo(a + s, b + s / 2); }
      }
      g.stroke();
    }
    // cones (S19: guards white, cameras red)
    const paintSet = (set, color) => { g.fillStyle = color; for (const k of set) { const x = k % I.TW, y = (k - x) / I.TW; const [a, b] = t2s(x, y); g.fillRect(a, b, s + 0.5, s + 0.5); } };
    D.camSweeps.forEach((set) => paintSet(set, 'rgba(255,60,80,0.08)'));
    D.camCones.forEach((set) => paintSet(set, 'rgba(255,60,80,0.22)'));
    D.guardCones.forEach((set, i) => paintSet(set, S.sel && (S.sel.kind === 'guard' || S.sel.kind === 'wp') && S.sel.i === i ? 'rgba(255,255,255,0.26)' : 'rgba(255,255,255,0.13)'));
  }
  const C = (p) => t2s(p[0] + 0.5, p[1] + 0.5);
  // guard routes
  d.guards.forEach((gd, i) => {
    const selected = S.sel && (S.sel.kind === 'guard' || S.sel.kind === 'wp') && S.sel.i === i;
    const col = GUARD_COLOR[gd.kind] || '#ff3ea5';
    const r = gd.route;
    if (r.length > 1) {
      g.strokeStyle = col; g.globalAlpha = selected ? 0.95 : 0.45; g.lineWidth = selected ? 2 : 1.5;
      g.setLineDash([6, 4]);
      g.beginPath(); r.concat([r[0]]).forEach((p, k) => { const [a, b] = C(p); k ? g.lineTo(a, b) : g.moveTo(a, b); }); g.stroke();
      g.setLineDash([]);
      // arrow heads in the middle of each leg
      for (let k = 0; k < r.length; k++) {
        const [a, b] = C(r[k]), [c, e] = C(r[(k + 1) % r.length]);
        const ang = Math.atan2(e - b, c - a), mx = (a + c) / 2, my = (b + e) / 2;
        if (Math.hypot(c - a, e - b) < 12) continue;
        g.fillStyle = col; g.beginPath(); g.moveTo(mx + Math.cos(ang) * 6, my + Math.sin(ang) * 6);
        g.lineTo(mx + Math.cos(ang + 2.5) * 6, my + Math.sin(ang + 2.5) * 6); g.lineTo(mx + Math.cos(ang - 2.5) * 6, my + Math.sin(ang - 2.5) * 6); g.fill();
      }
      g.globalAlpha = 1; g.lineWidth = 1;
    }
    r.forEach((p, k) => {
      const [a, b] = C(p);
      const on = S.sel && S.sel.kind === 'wp' && S.sel.i === i && S.sel.k === k;
      g.fillStyle = on ? '#ffffff' : selected ? col : 'rgba(255,255,255,0.35)';
      const rr = Math.max(3, s * (selected ? 0.32 : 0.2));
      g.beginPath(); g.arc(a, b, rr, 0, Math.PI * 2); g.fill();
      if (selected && s >= 10) { g.fillStyle = '#0b0f1e'; g.font = `${Math.max(7, s * 0.4) | 0}px monospace`; g.textAlign = 'center'; g.textBaseline = 'middle'; g.fillText(String(k + 1), a, b + 0.5); g.textAlign = 'left'; g.textBaseline = 'alphabetic'; }
    });
  });
  // cameras
  d.cams.forEach((c, i) => {
    const [a, b] = C(c.at);
    const [hx, hy] = t2s(...camHandle(c));
    const on = S.sel && (S.sel.kind === 'cam' || S.sel.kind === 'camdir') && S.sel.i === i;
    g.strokeStyle = '#ff5064'; g.lineWidth = on ? 2 : 1.2;
    g.beginPath(); g.moveTo(a, b); g.lineTo(hx, hy); g.stroke(); g.lineWidth = 1;
    const sp = sprite('prop_camera');
    if (sp && s >= 10) { const k = s / sp.cw * 1.1; g.drawImage(sp.im, 0, 0, sp.cw, sp.ch, Math.round(a - sp.cw * k / 2), Math.round(b - sp.ch * k / 2), sp.cw * k, sp.ch * k); }
    else { g.fillStyle = '#ff5064'; g.fillRect(a - s * 0.3, b - s * 0.3, s * 0.6, s * 0.6); }
    g.fillStyle = on ? '#ffffff' : '#ff5064';
    g.beginPath(); g.arc(hx, hy, on ? 5 : 3.5, 0, Math.PI * 2); g.fill();
  });
  // objectives
  d.objectives.forEach((o) => { const [a, b] = C(o.at); drawObjIcon(g, o.kind, a, b - s * 0.15, s * 1.5); });
  // guards
  d.guards.forEach((gd) => {
    const [a, b] = C(gd.at);
    const col = GUARD_COLOR[gd.kind] || '#ff3ea5';
    const f = I.guardFacing(gd) * Math.PI / 180;
    g.fillStyle = col; g.beginPath(); g.arc(a, b, Math.max(4, s * 0.38), 0, Math.PI * 2); g.fill();
    g.strokeStyle = '#ffffff'; g.lineWidth = 2; g.beginPath(); g.moveTo(a, b); g.lineTo(a + Math.cos(f) * s * 0.6, b + Math.sin(f) * s * 0.6); g.stroke(); g.lineWidth = 1;
    if (s >= 10) { g.fillStyle = '#0b0f1e'; g.font = `bold ${Math.max(7, s * 0.45) | 0}px monospace`; g.textAlign = 'center'; g.textBaseline = 'middle'; g.fillText(gd.kind === 'gunslinger' ? 'G' : 'P', a, b + 0.5); g.textAlign = 'left'; g.textBaseline = 'alphabetic'; }
  });
  // start
  { const [a, b] = C(d.start); g.strokeStyle = '#ffb02e'; g.lineWidth = 2; g.beginPath(); g.arc(a, b, Math.max(5, s * 0.45), 0, Math.PI * 2); g.stroke(); g.lineWidth = 1;
    g.fillStyle = '#ffb02e'; g.font = `bold ${Math.max(8, s * 0.5) | 0}px monospace`; g.textAlign = 'center'; g.textBaseline = 'middle'; g.fillText('S', a, b + 0.5); g.textAlign = 'left'; g.textBaseline = 'alphabetic'; }
  // selection
  const sel = validSel(S.sel);
  if (sel && sel.kind !== 'camdir') { const p = posOf(sel); const [a, b] = t2s(p[0], p[1]); g.strokeStyle = '#ffffff'; g.lineWidth = 2; g.strokeRect(a - 1, b - 1, s + 2, s + 2); g.lineWidth = 1; }
  // stroke preview / hover cell
  if (S.mouse && !S.drag) {
    const [tx, ty] = S.mouse.map(Math.floor);
    if (I.inside(tx, ty)) {
      const [a, b] = t2s(tx, ty);
      g.strokeStyle = PAINT.includes(S.tool) ? (TILES.find((k) => k.ch === S.tile) || {}).color || '#fff' : 'rgba(255,255,255,0.6)';
      if (PAINT.includes(S.tool)) g.strokeStyle = '#ffb02e';
      g.strokeRect(a + 0.5, b + 0.5, s - 1, s - 1);
    }
  }
  // focused issue
  if (S.focus && performance.now() - S.focus.t0 < 2400) {
    const t = (performance.now() - S.focus.t0) / 1000;
    const [a, b] = C(S.focus.at);
    g.strokeStyle = `rgba(255,176,46,${t < 2.4 ? 1 : 0.5})`; g.lineWidth = 2;
    g.beginPath(); g.arc(a, b, s * 0.8 + 6 * Math.abs(Math.sin(t * 4)), 0, Math.PI * 2); g.stroke(); g.lineWidth = 1;
    if (t < 2.4) requestDraw();
  }
}

// ------------------------------------------------------------------ mouse

function tileOf(e) { const [px, py] = evPos(e); const f = s2t(px, py); return { f, t: [Math.floor(f[0]), Math.floor(f[1])] }; }
function onDown(e) {
  if (!S.doc) return;
  const { f, t } = tileOf(e);
  if (e.button === 1 || (e.button === 0 && S.space)) { S.drag = { type: 'pan', x: e.clientX, y: e.clientY, panx: S.view.panx, pany: S.view.pany }; e.preventDefault(); return; }
  const d = S.doc;
  if (PAINT.includes(S.tool) && (e.button === 0 || e.button === 2)) {
    if (!S.derived) { S.ctx.toast('The grid is not 48 × 40: fix it in the file first.', 'error'); return; }
    if (!I.inside(t[0], t[1])) return;
    const ch = e.button === 2 ? (S.tile === '.' ? '#' : '.') : S.tile;
    const grid = I.toGrid(d.tiles);
    if (ch === 'E') {   // exactly one exit: placing one moves it
      for (let y = 0; y < I.TH; y++) for (let x = 0; x < I.TW; x++) if (grid[y][x] === 'E') grid[y][x] = '.';
      I.setTile(grid, t[0], t[1], 'E');
      d.tiles = I.fromGrid(grid); commit(); return;
    }
    if (S.tool === 'fill') { if (I.floodFill(grid, t[0], t[1], ch)) { d.tiles = I.fromGrid(grid); commit(); } return; }
    S.drag = { type: 'paint', tool: S.tool, ch, start: t, last: t, base: I.toGrid(d.tiles), grid, moved: false };
    if (S.tool === 'brush') { I.setTile(grid, t[0], t[1], ch); d.tiles = I.fromGrid(grid); S.drag.moved = true; }
    paintPreview(t, e.shiftKey);
    liveChanged();
    return;
  }
  if (e.button === 2) { const hit = hitAt(t[0], t[1], f); if (hit) removeSel(hit); return; }
  if (e.button !== 0 || !I.inside(t[0], t[1])) return;
  const hit = hitAt(t[0], t[1], f);
  switch (S.tool) {
    case 'select':
      S.sel = hit;
      if (hit) S.drag = hit.kind === 'camdir' ? { type: 'camdir', i: hit.i, moved: false } : { type: 'move', sel: hit, moved: false };
      else S.drag = { type: 'pan', x: e.clientX, y: e.clientY, panx: S.view.panx, pany: S.view.pany };
      renderSel(); break;
    case 'erase': if (hit) removeSel(hit); break;
    case 'start': d.start = t.slice(); S.sel = { kind: 'start' }; S.drag = { type: 'move', sel: S.sel, moved: true }; changed(); break;
    case 'guard':
      d.guards.push({ kind: S.guardKind, at: t.slice(), route: [t.slice()] });
      S.sel = { kind: 'guard', i: d.guards.length - 1 };
      S.drag = { type: 'move', sel: S.sel, moved: true };
      changed();
      S.afterUp = () => setTool('route');
      break;
    case 'route': {
      const sel = validSel(S.sel);
      if (!sel) { setTool('guard'); return; }
      if (hit && hit.kind === 'wp' && hit.i === sel.i) { S.sel = hit; S.drag = { type: 'move', sel: hit, moved: false }; renderSel(); break; }
      const gd = d.guards[sel.i];
      gd.route.push(t.slice());
      const wp = { kind: 'wp', i: sel.i, k: gd.route.length - 1 };
      S.sel = wp; S.drag = { type: 'move', sel: wp, moved: true };
      changed();
      break;
    }
    case 'cam': {
      if (hit && (hit.kind === 'cam' || hit.kind === 'camdir')) { S.sel = hit; S.drag = { type: 'camdir', i: hit.i, moved: false }; renderSel(); break; }
      const g = S.derived ? S.derived.g : I.toGrid(d.tiles);
      let dir = 0;   // look away from a neighbouring wall
      for (const [dx, dy, a] of [[0, -1, 90], [0, 1, 270], [-1, 0, 0], [1, 0, 180]]) if (I.at(g, t[0] + dx, t[1] + dy) === '#') { dir = a; break; }
      d.cams.push({ at: t.slice(), dir });
      S.sel = { kind: 'cam', i: d.cams.length - 1 };
      S.drag = { type: 'camdir', i: d.cams.length - 1, moved: true };
      changed();
      break;
    }
    case 'obj':
      if (hit && hit.kind === 'obj') { S.sel = hit; S.drag = { type: 'move', sel: hit, moved: false }; renderSel(); break; }
      d.objectives.push({ kind: S.objKind, at: t.slice() });
      S.sel = { kind: 'obj', i: d.objectives.length - 1 };
      S.drag = { type: 'move', sel: S.sel, moved: true };
      changed();
      break;
  }
  requestDraw();
}
function paintPreview(t, outline) {
  const dg = S.drag;
  if (dg.tool === 'brush') {
    if (!same(t, dg.last)) { I.paintLine(dg.grid, dg.last[0], dg.last[1], t[0], t[1], dg.ch); dg.last = t; dg.moved = true; }
  } else {
    dg.grid = dg.base.map((r) => r.slice());
    if (dg.tool === 'rect') I.paintRect(dg.grid, dg.start[0], dg.start[1], t[0], t[1], dg.ch, !outline);
    else I.paintLine(dg.grid, dg.start[0], dg.start[1], t[0], t[1], dg.ch);
    dg.moved = true;
  }
  S.doc.tiles = I.fromGrid(dg.grid);
}
function onMove(e) {
  if (!S || !S.doc) return;
  const inCanvas = e.target === S.cv;
  const { f, t } = tileOf(e);
  S.mouse = inCanvas || S.drag ? f : null;
  const dg = S.drag;
  if (dg && dg.type === 'pan') {
    const { s } = xf();
    S.view.panx = dg.panx - (e.clientX - dg.x) / s; S.view.pany = dg.pany - (e.clientY - dg.y) / s;
  } else if (dg && dg.type === 'paint') {
    const c = [Math.max(0, Math.min(I.TW - 1, t[0])), Math.max(0, Math.min(I.TH - 1, t[1]))];
    paintPreview(c, e.shiftKey);
    liveChanged();
  } else if (dg && dg.type === 'move') {
    const c = [Math.max(0, Math.min(I.TW - 1, t[0])), Math.max(0, Math.min(I.TH - 1, t[1]))];
    if (!same(posOf(dg.sel), c)) { moveTo(S.doc, dg.sel, c); dg.moved = true; liveChanged(); }
  } else if (dg && dg.type === 'camdir') {
    const c = S.doc.cams[dg.i];
    const dir = I.dirFromDrag([c.at[0] + 0.5, c.at[1] + 0.5], f);
    if (Math.hypot(f[0] - c.at[0] - 0.5, f[1] - c.at[1] - 0.5) > 0.6 && dir !== c.dir) { c.dir = dir; dg.moved = true; liveChanged(); }
  } else if (inCanvas) {
    const hv = hitAt(t[0], t[1], f);
    S.cv.style.cursor = S.space ? 'grab' : PAINT.includes(S.tool) ? 'crosshair' : hv ? (hv.kind === 'camdir' ? 'alias' : S.tool === 'erase' ? 'pointer' : 'move') : S.tool === 'select' ? 'default' : 'crosshair';
  }
  if (inCanvas || dg) { status(t); requestDraw(); }
}
function onUp() {
  if (!S || !S.drag) return;
  const dg = S.drag;
  S.drag = null;
  if (dg.moved) commit();
  if (S.afterUp) { const fn = S.afterUp; S.afterUp = null; fn(); }
  requestDraw();
}
function onWheel(e) {
  e.preventDefault();
  const [px, py] = evPos(e);
  const before = s2t(px, py);
  S.view.zoom = Math.min(6, Math.max(0.5, S.view.zoom * (e.deltaY < 0 ? 1.2 : 1 / 1.2)));
  const after = s2t(px, py);
  S.view.panx += before[0] - after[0]; S.view.pany += before[1] - after[1];
  requestDraw();
}
function status(t) {
  if (!S.status) return;
  const tool = TOOLS.find((k) => k.id === S.tool);
  const hints = {
    select: 'click to select, drag to move; drag a camera dot to turn it', brush: 'paint; right button paints floor',
    rect: 'drag a filled rectangle (Shift: outline)', line: 'drag a line', fill: 'flood fill the region',
    start: 'click to set the start', guard: `click to place a ${S.guardKind} (G again: other kind), then click its waypoints`,
    route: 'click to add waypoints to the selected guard (Enter / Esc when done); drag points to move them; right click deletes',
    cam: 'click a floor tile next to a wall, drag to aim', obj: `click to place a ${S.objKind}`, erase: 'click an object to delete it',
  };
  let pos = '';
  if (t && I.inside(t[0], t[1]) && S.doc && S.doc.tiles[t[1]]) {
    const ch = S.doc.tiles[t[1]][t[0]];
    pos = `tile ${t[0]}, ${t[1]}  '${ch}' ${(TILES.find((k) => k.ch === ch) || { name: '?' }).name}  ·  ${t[0] * I.TILE}, ${t[1] * I.TILE} E`;
  }
  const tileName = PAINT.includes(S.tool) ? ` [${(TILES.find((k) => k.ch === S.tile) || {}).name}]` : '';
  S.status.textContent = `${tool ? tool.label : ''}${tileName} · ${hints[S.tool] || ''}   ${pos}`;
}

// ------------------------------------------------------------------ keys

function onKey(e) {
  if (!S || !S.root.isConnected || S.root.offsetParent === null) return;
  const mod = e.ctrlKey || e.metaKey;
  const k = e.key.toLowerCase();
  if (mod && k === 's') { e.preventDefault(); save(); return; }
  if (isTyping(e)) return;
  if (mod && k === 'z' && !e.shiftKey) { e.preventDefault(); undo(); return; }
  if (mod && (k === 'y' || (k === 'z' && e.shiftKey))) { e.preventDefault(); redo(); return; }
  if (mod || e.altKey) return;
  if (e.code === 'Space') { S.space = true; e.preventDefault(); return; }
  const tool = TOOLS.find((t) => t.key === k);
  if (tool) { setTool(tool.id); return; }
  const tile = TILES.find((t) => t.key === e.key);
  if (tile) { setTile(tile.ch); return; }
  switch (e.key) {
    case 'Delete': case 'Backspace': if (S.sel) { e.preventDefault(); removeSel(S.sel); } break;
    case 'Escape': case 'Enter':
      if (S.tool === 'route') { setTool('select'); break; }
      if (e.key === 'Escape') { S.sel = null; S.focus = null; renderSel(); requestDraw(); }
      break;
    case 'ArrowLeft': if (S.sel) { e.preventDefault(); nudge(-1, 0); } break;
    case 'ArrowRight': if (S.sel) { e.preventDefault(); nudge(1, 0); } break;
    case 'ArrowUp': if (S.sel) { e.preventDefault(); nudge(0, -1); } break;
    case 'ArrowDown': if (S.sel) { e.preventDefault(); nudge(0, 1); } break;
    case 'k': case 'K': toggleCones(); break;
    case '0': resetView(); break;
    case '+': case '=': S.view.zoom = Math.min(6, S.view.zoom * 1.2); requestDraw(); break;
    case '-': S.view.zoom = Math.max(0.5, S.view.zoom / 1.2); requestDraw(); break;
  }
}
