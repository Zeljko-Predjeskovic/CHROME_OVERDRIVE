// PIXEL tab (docs/EDITOR_SPEC.md D15, D16): paint one asset frame by frame. The image size and cell
// layout never change. Saving writes assets/hand/<group>/<name>.png through ctx.api.saveHand, never fix.
import { History } from '../lib/history.js';
import {
  getPixel, setPixel, drawLine, drawRect, floodFill, mirrorX,
  copyRegion, pasteRegion, clearRegion, extractFrame, insertFrame, sameImage,
} from '../lib/raster.js';
import { frameRects, frameAt, animRate } from '../lib/strip.js';
import { toHex, parseHex, uniqueColors, pushRecent } from '../lib/palette.js';
import { ensureCss, el, relPath, stemOf, loadImageData } from './assets.js';

const TRANSPARENT = [0, 0, 0, 0];
const TOOLS = [
  ['pencil', '✎', 'B', 'Pencil (B) · right button paints the second colour · Alt+click picks'],
  ['eraser', '⌫', 'E', 'Eraser (E)'],
  ['line', '╱', 'L', 'Line (L)'],
  ['rect', '▭', 'R', 'Rectangle (R, press again for filled)'],
  ['fill', '◧', 'G', 'Flood fill (G), contiguous'],
  ['picker', '⊙', 'I', 'Colour picker (I)'],
  ['select', '⬚', 'M', 'Select (M): drag to select, drag inside to move · Ctrl+C/X/V · Del clears · Esc drops'],
];
const KEYS = { b: 'pencil', e: 'eraser', l: 'line', r: 'rect', g: 'fill', i: 'picker', m: 'select' };

// ---------- state: lives at module level so a tab switch keeps the session ----------
const S = {
  asset: null, img: null, saved: null, rects: [], frame: 0, hist: null,
  tool: 'pencil', rectFilled: false, tolerance: 0,
  primary: [255, 255, 255, 255], secondary: TRANSPARENT, recent: [],
  zoom: 8, panX: 24, panY: 24, grid: true, onion: true, light: false,
  sel: null,          // {x, y, w, h} in image coordinates (inside the current frame)
  playing: true, speed: 1, t0: 0,
  saveInfo: null,     // {rel} after a save, to offer "Build assets"
  buildLog: null,
};
let clipboard = null;   // {w, h, data}: survives frame and asset changes

let ctx, root, stageEl, canvas, statusEl, sideEl, framesEl, topEl, previewCanvas, raf = 0;
let srcCanvas = null;   // the whole image, refreshed after every change
let drag = null, spaceDown = false, listeners = [];

const dirty = () => !!(S.img && S.saved && !sameImage(S.img, S.saved));
const frameRect = () => S.rects[S.frame];
const cloneImg = (i) => ({ w: i.w, h: i.h, data: i.data.slice() });
// replaceChildren would print null/false as text
const put = (parent, ...kids) => parent.replaceChildren(...kids.flat().filter((k) => k !== null && k !== undefined && k !== false));

// ---------- opening ----------
async function openAsset(args) {
  let a = args.asset;
  if (!a) {
    const all = await ctx.api.assets();
    a = all.find((x) => x.path === args.path) || all.find((x) => relPath(x) === relPath({ path: args.path || '' }));
    if (!a) { ctx.toast('Asset not found: ' + args.path, 'error'); return; }
  }
  const layer = args.layer || a.layer;
  const im = await loadImageData(ctx.api.assetUrl(layer, relPath(a)));
  S.asset = { ...a, w: im.w, h: im.h };
  S.img = { w: im.w, h: im.h, data: new Uint8ClampedArray(im.data) };
  S.saved = cloneImg(S.img);
  S.rects = frameRects(S.asset);
  S.frame = 0; S.sel = null; S.saveInfo = null; S.buildLog = null;
  S.hist = new History(S.img.data);
  S.t0 = performance.now();
  const fr = S.rects[0];
  S.zoom = Math.max(1, Math.min(16, Math.floor(Math.min(560 / fr.w, 420 / fr.h))));
  S.panX = 24; S.panY = 24;
  refreshSource();
  render();
}

function confirmDiscard() {
  return !dirty() || confirm('The open image has unsaved changes. Discard them?');
}

async function requestOpen(args) {
  if (!args || (!args.path && !args.asset)) return;
  if (S.asset && S.img && relPath({ path: args.path || args.asset?.path || '' }) === relPath(S.asset)) { render(); return; }
  if (!confirmDiscard()) return;
  try { await openAsset(args); } catch (e) { ctx.toast(e.message, 'error'); }
}

// ---------- history ----------
function commit() {
  S.hist.push(S.img.data);
  afterChange();
}
function undo() { const d = S.hist?.undo(); if (d) { S.img.data = d; S.sel = null; afterChange(); } }
function redo() { const d = S.hist?.redo(); if (d) { S.img.data = d; S.sel = null; afterChange(); } }
function afterChange() { refreshSource(); draw(); renderFrames(); renderSide(); renderTop(); }

// ---------- rendering ----------
function render() {
  if (!root) return;
  topEl = el('div', { class: 'px-top' });
  sideEl = el('aside', { class: 'px-side' });
  framesEl = el('div', { class: 'px-frames' });
  canvas = el('canvas');
  statusEl = el('div', { class: 'px-status' });
  stageEl = el('div', { class: 'px-stage' }, canvas, statusEl);
  const toolbar = el('div', { class: 'px-tools' }, TOOLS.map(([id, icon, key, title]) =>
    el('button', { class: S.tool === id ? 'on' : '', title, 'data-tool': id, onclick: () => setTool(id) }, icon, el('small', {}, key))),
  el('div', { style: { height: '8px' } }),
  el('button', { title: 'Mirror X (Shift+H): selection, else the frame', onclick: mirror }, '⇋'),
  el('button', { title: 'Undo (Ctrl+Z)', onclick: undo }, '↶'),
  el('button', { title: 'Redo (Ctrl+Y)', onclick: redo }, '↷'));
  root.replaceChildren(topEl, el('div', { class: 'px-main' }, toolbar, stageEl, sideEl), framesEl);
  if (S.saveInfo) root.insertBefore(saveBar(), root.children[1]);
  if (!S.img) { stageEl.append(emptyPicker()); renderTop(); return; }
  bindStage();
  renderTop(); renderSide(); renderFrames(); draw();
}

function emptyPicker() {
  const box = el('div', { class: 'px-empty' }, el('div', {}, 'No image open. Pick one here or use “Edit in PIXEL” in ASSETS.'));
  const sel = el('select', {}, el('option', { value: '' }, 'loading…'));
  box.append(sel);
  ctx.api.assets().then((all) => {
    sel.replaceChildren(el('option', { value: '' }, '— choose an asset —'),
      ...all.slice().sort((x, y) => (x.group + x.path).localeCompare(y.group + y.path))
        .map((a) => el('option', { value: a.path }, `${a.group} / ${stemOf(a)} (${a.layer})`)));
    sel.onchange = () => { const a = all.find((x) => x.path === sel.value); if (a) requestOpen({ path: a.path, layer: a.layer, asset: a }); };
  }).catch((e) => { sel.replaceChildren(el('option', {}, 'assets unavailable')); ctx.toast(e.message, 'error'); });
  return box;
}

function renderTop() {
  if (!topEl) return;
  const a = S.asset;
  put(topEl, 
    el('span', { class: 'name' }, a ? stemOf(a) : 'PIXEL'),
    a ? el('span', { class: 'ax-badge ' + a.layer }, a.layer) : null,
    a ? el('span', { class: 'ax-muted' }, `${a.w}×${a.h} · ${S.rects.length} frame(s) of ${S.rects[0].w}×${S.rects[0].h}`) : null,
    dirty() ? el('span', { class: 'dirty' }, '● unsaved') : null,
    el('span', { style: { flex: 1 } }),
    a ? el('label', {}, el('input', { type: 'checkbox', checked: S.grid, onchange: (e) => { S.grid = e.target.checked; draw(); } }), 'grid') : null,
    a ? el('label', {}, el('input', { type: 'checkbox', checked: S.onion, onchange: (e) => { S.onion = e.target.checked; draw(); } }), 'onion skin') : null,
    a ? el('label', {}, el('input', { type: 'checkbox', checked: S.light, onchange: (e) => { S.light = e.target.checked; draw(); } }), 'light bg') : null,
    a ? el('span', { class: 'ax-muted' }, `zoom ×${S.zoom}`) : null,
    a ? el('button', { onclick: () => zoomBy(-1), title: 'zoom out ([)' }, '−') : null,
    a ? el('button', { onclick: () => zoomBy(1), title: 'zoom in (])' }, '+') : null,
    el('span', { class: 'ax-sep' }),
    a ? el('button', { onclick: () => { if (confirmDiscard()) { S.img = null; S.asset = null; render(); } }, title: 'close and pick another asset' }, 'Open…') : null,
    a ? el('button', { class: 'primary', disabled: !dirty(), onclick: save, title: 'Save to assets/hand (Ctrl+S)' }, '💾 Save to hand') : null);
}

function saveBar() {
  const s = S.saveInfo;
  return el('div', { class: 'px-savebar' },
    el('span', {}, `Saved to assets/hand/${s.rel}.`),
    el('button', { class: 'primary', onclick: buildAssets }, '⚙ Build assets'),
    S.buildLog ? el('pre', {}, S.buildLog) : el('span', { class: 'ax-muted' }, 'make assets packs it into chrome.pak'),
    el('button', { onclick: () => { S.saveInfo = null; S.buildLog = null; render(); } }, '×'));
}

function renderSide() {
  if (!sideEl || !S.img) return;
  const proj = ctx.meta?.palette || [];
  const { colors } = uniqueColors(S.img.data);
  const pairEl = el('div', { class: 'px-pair', title: 'X swaps' },
    el('div', { class: 'p ' + (S.primary[3] === 0 ? 'ax-check-dark' : ''), style: S.primary[3] ? { background: toHex(S.primary) } : {} }),
    el('div', { class: 's ' + (S.secondary[3] === 0 ? 'ax-check-dark' : ''), style: S.secondary[3] ? { background: toHex(S.secondary) } : {} }));
  const picker = el('input', { type: 'color', value: toHex(S.primary[3] ? S.primary : [255, 255, 255]).slice(0, 7),
    oninput: (e) => pickColor(parseHex(e.target.value), 0) });
  const hexIn = el('input', { value: S.primary[3] ? toHex(S.primary) : 'transparent', size: 9,
    onchange: (e) => { const c = parseHex(e.target.value); if (c) pickColor(c, 0); else ctx.toast('not a colour: ' + e.target.value, 'warn'); } });
  const sw = (hex) => {
    const c = parseHex(hex);
    return el('button', { title: hex + ' · left: primary, right: second', class: sameAs(c, S.primary) ? 'cur' : '',
      style: { background: hex }, onclick: () => pickColor(c, 0),
      oncontextmenu: (e) => { e.preventDefault(); pickColor(c, 1); } });
  };
  const alphaBtn = el('button', { class: 'alpha ax-check-dark' + (S.primary[3] === 0 ? ' cur' : ''), title: 'transparent (index 0)',
    onclick: () => pickColor(TRANSPARENT, 0), oncontextmenu: (e) => { e.preventDefault(); pickColor(TRANSPARENT, 1); } });

  const rate = animRate(stemOf(S.asset));
  previewCanvas = el('canvas');
  put(sideEl, 
    el('h3', {}, 'Colour'),
    el('div', { class: 'px-colors' }, pairEl, el('div', { style: { display: 'grid', gap: '4px' } }, picker, hexIn)),
    el('div', { class: 'ax-row', style: { marginTop: '4px' } },
      el('button', { onclick: swapColors, title: 'swap (X)' }, '⇄ swap'),
      el('button', { onclick: () => pickColor(TRANSPARENT, 0), title: 'paint transparent' }, '◌ alpha')),
    toolOptions(),
    S.recent.length ? el('h3', {}, 'Recent') : null,
    S.recent.length ? el('div', { class: 'px-pal' }, S.recent.map(sw)) : null,
    el('h3', {}, `Image · ${colors.length} colours`),
    el('div', { class: 'px-pal' }, alphaBtn, colors.slice(0, 256).map((c) => sw(c.hex))),
    el('h3', {}, `Project palette · ${proj.length}`),
    proj.length ? el('div', { class: 'px-pal' }, proj.map((h) => sw(h.toLowerCase()))) : el('div', { class: 'ax-muted' }, 'no palette in /api/meta'),
    S.rects.length > 1 ? el('h3', {}, `Preview · ${rate.ticks} ticks/frame ${rate.mode}${rate.source === 'estimate' ? ' (est.)' : ''}`) : el('h3', {}, 'Preview'),
    el('div', { class: 'px-preview ' + (S.light ? 'ax-check-light' : 'ax-check-dark') }, previewCanvas),
    S.rects.length > 1 ? el('div', { class: 'ax-row', style: { marginTop: '4px' } },
      el('button', { onclick: () => { S.playing = !S.playing; S.t0 = performance.now(); renderSide(); } }, S.playing ? '❚❚ pause' : '▶ play'),
      el('select', { onchange: (e) => { S.speed = +e.target.value; S.t0 = performance.now(); } },
        [0.125, 0.25, 0.5, 1, 2].map((v) => el('option', { value: v, selected: v === S.speed }, v === 1 ? '1× game' : v + '×')))) : null,
    el('h3', {}, 'Keys'),
    el('div', { class: 'px-help' },
      ...[['B', 'pencil'], ['E', 'eraser'], ['L', 'line'], ['R', 'rect (again: filled)'], ['G', 'fill'], ['I', 'picker'], ['M', 'select'],
        ['X', 'swap colours'], ['[ ]', 'zoom / wheel'], ['Space+drag', 'pan'], ['Shift+H', 'mirror X'], [', .', 'frame'],
        ['O', 'onion skin'], ['Shift+G', 'grid'], ['Ctrl+Z/Y', 'undo/redo'], ['Ctrl+C/X/V', 'copy/cut/paste'], ['Ctrl+S', 'save']]
        .map(([k, t]) => el('div', {}, el('kbd', {}, k), ' ', t))));
  drawPreview(true);
}

function toolOptions() {
  if (S.tool === 'rect') return el('div', {}, el('h3', {}, 'Rectangle'), el('div', { class: 'ax-row' },
    el('button', { class: S.rectFilled ? '' : 'on', onclick: () => { S.rectFilled = false; renderSide(); } }, '▭ outline'),
    el('button', { class: S.rectFilled ? 'on' : '', onclick: () => { S.rectFilled = true; renderSide(); } }, '■ filled')));
  if (S.tool === 'fill') return el('div', {}, el('h3', {}, 'Fill'), el('div', { class: 'ax-row' },
    el('label', { title: '0 = only exactly the same colour' }, 'tolerance', el('input', { type: 'number', min: 0, max: 255, value: S.tolerance, style: { width: '60px' },
      onchange: (e) => { S.tolerance = Math.max(0, Math.min(255, +e.target.value || 0)); } })),
    el('button', { class: S.tolerance === 0 ? 'on' : '', onclick: () => { S.tolerance = 0; renderSide(); } }, 'exact (0)')),
  el('div', { class: 'ax-muted' }, 'contiguous, stays inside the frame'));
  if (S.tool === 'select') return el('div', {}, el('h3', {}, 'Selection'), el('div', { class: 'ax-row' },
    el('button', { onclick: () => clip('copy') }, 'copy'), el('button', { onclick: () => clip('cut') }, 'cut'),
    el('button', { onclick: () => clip('paste'), disabled: !clipboard }, 'paste'),
    el('button', { onclick: () => { S.sel = null; draw(); } }, 'drop')));
  return null;
}

function renderFrames() {
  if (!framesEl || !S.img) return;
  const n = S.rects.length;
  const items = S.rects.map((r, i) => {
    const s = Math.max(1, Math.min(4, Math.floor(48 / Math.max(r.w, r.h)))) || 1;
    const c = el('canvas', { width: r.w * s, height: r.h * s });
    const g = c.getContext('2d'); g.imageSmoothingEnabled = false;
    g.drawImage(srcCanvas, r.x, r.y, r.w, r.h, 0, 0, r.w * s, r.h * s);
    return el('div', { class: 'px-frame ' + (i === S.frame ? 'sel ' : '') + (S.light ? 'ax-check-light' : 'ax-check-dark'), onclick: () => gotoFrame(i) }, c, String(i + 1));
  });
  put(framesEl, el('span', { class: 'ax-muted' }, 'frames'), ...items, el('span', { class: 'ax-sep' }),
    n > 1 ? el('button', { title: 'copy this frame onto the next one', onclick: duplicateFrame }, '⧉ dup → next') : null,
    el('button', { class: 'danger', title: 'make this frame transparent', onclick: clearFrame }, '✕ clear frame'),
    n > 1 ? el('button', { title: 'copy the whole frame', onclick: () => { clipboard = extractFrame(S.img, frameRect()); ctx.toast('Frame copied'); renderSide(); } }, 'copy frame') : null,
    n > 1 ? el('button', { title: 'paste the copied frame here', disabled: !clipboard, onclick: pasteFrame }, 'paste frame') : null);
}

function refreshSource() {
  if (!S.img) return;
  if (!srcCanvas) srcCanvas = document.createElement('canvas');
  if (srcCanvas.width !== S.img.w || srcCanvas.height !== S.img.h) { srcCanvas.width = S.img.w; srcCanvas.height = S.img.h; }
  srcCanvas.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(S.img.data), S.img.w, S.img.h), 0, 0);
}

function draw() {
  if (!canvas || !S.img) return;
  const r = frameRect(), z = S.zoom, W = r.w * z, H = r.h * z;
  if (canvas.width !== W) canvas.width = W;
  if (canvas.height !== H) canvas.height = H;
  canvas.style.left = S.panX + 'px'; canvas.style.top = S.panY + 'px';
  canvas.className = S.light ? 'ax-check-light' : 'ax-check-dark';
  const g = canvas.getContext('2d');
  g.imageSmoothingEnabled = false;
  g.clearRect(0, 0, W, H);
  if (S.onion && S.rects.length > 1) {
    const prev = S.rects[S.frame - 1], next = S.rects[S.frame + 1];
    if (prev) { g.globalAlpha = 0.28; g.drawImage(srcCanvas, prev.x, prev.y, prev.w, prev.h, 0, 0, W, H); }
    if (next) { g.globalAlpha = 0.14; g.drawImage(srcCanvas, next.x, next.y, next.w, next.h, 0, 0, W, H); }
    g.globalAlpha = 1;
  }
  g.drawImage(srcCanvas, r.x, r.y, r.w, r.h, 0, 0, W, H);
  if (drag?.floating) {   // selection being moved
    const f = drag.floating;
    const tmp = document.createElement('canvas'); tmp.width = f.w; tmp.height = f.h;
    tmp.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(f.data), f.w, f.h), 0, 0);
    g.drawImage(tmp, (drag.fx - r.x) * z, (drag.fy - r.y) * z, f.w * z, f.h * z);
  }
  if (S.grid && z >= 4) {
    g.strokeStyle = z >= 8 ? '#ffffff1c' : '#ffffff12'; g.lineWidth = 1; g.beginPath();
    for (let x = 1; x < r.w; x++) { g.moveTo(x * z + 0.5, 0); g.lineTo(x * z + 0.5, H); }
    for (let y = 1; y < r.h; y++) { g.moveTo(0, y * z + 0.5); g.lineTo(W, y * z + 0.5); }
    g.stroke();
    if (r.w === 64 && r.h === 64 && /^(player|punk|gunslinger|shield|razor|npc)_/.test(stemOf(S.asset))) {
      g.strokeStyle = '#ffb02e55'; g.beginPath(); g.moveTo(0, 58 * z + 0.5); g.lineTo(W, 58 * z + 0.5);
      g.moveTo(32 * z + 0.5, 0); g.lineTo(32 * z + 0.5, H); g.stroke();
    }
  }
  const sel = drag?.selRect || S.sel;
  if (sel) {
    const x = drag?.floating ? drag.fx : sel.x, y = drag?.floating ? drag.fy : sel.y;
    g.setLineDash([4, 3]); g.strokeStyle = '#3ef2ff'; g.lineWidth = 1;
    g.strokeRect((x - r.x) * z + 0.5, (y - r.y) * z + 0.5, sel.w * z - 1, sel.h * z - 1);
    g.setLineDash([]);
  }
  g.strokeStyle = '#3ef2ff44'; g.strokeRect(0.5, 0.5, W - 1, H - 1);
}

function drawPreview(force) {
  if (!previewCanvas || !S.img) return;
  const n = S.rects.length;
  const f = S.playing && n > 1 ? frameAt(performance.now() - S.t0, n, animRate(stemOf(S.asset)), S.speed) : S.frame;
  if (!force && previewCanvas.dataset.f === String(f) && previewCanvas.dataset.v === String(S.hist?.past.length)) return;
  previewCanvas.dataset.f = f; previewCanvas.dataset.v = S.hist?.past.length;
  const r = S.rects[f], s = Math.max(1, Math.min(4, Math.floor(220 / Math.max(r.w, r.h)))) || 1;
  if (previewCanvas.width !== r.w * s) previewCanvas.width = r.w * s;
  if (previewCanvas.height !== r.h * s) previewCanvas.height = r.h * s;
  const g = previewCanvas.getContext('2d'); g.imageSmoothingEnabled = false;
  g.clearRect(0, 0, previewCanvas.width, previewCanvas.height);
  g.drawImage(srcCanvas, r.x, r.y, r.w, r.h, 0, 0, r.w * s, r.h * s);
}

function loop() {
  raf = requestAnimationFrame(loop);
  drawPreview(false);
}

// ---------- tools ----------
function setTool(t) {
  if (t === 'rect' && S.tool === 'rect') S.rectFilled = !S.rectFilled;
  if (t !== 'select') S.sel = null;
  S.tool = t;
  root?.querySelectorAll('.px-tools button[data-tool]').forEach((b) => b.classList.toggle('on', b.dataset.tool === t));
  renderSide(); draw();
}

function pickColor(c, slot) {
  if (!c) return;
  if (slot) S.secondary = c; else S.primary = c;
  if (c[3]) S.recent = pushRecent(S.recent, toHex(c), 16);
  renderSide();
}
function swapColors() { [S.primary, S.secondary] = [S.secondary, S.primary]; renderSide(); }
const sameAs = (a, b) => a && b && (a[3] === 0 ? b[3] === 0 : a[0] === b[0] && a[1] === b[1] && a[2] === b[2] && a[3] === b[3]);

function toImage(e) {
  const b = canvas.getBoundingClientRect(), r = frameRect();
  const lx = Math.floor((e.clientX - b.left) / S.zoom), ly = Math.floor((e.clientY - b.top) / S.zoom);
  return { x: r.x + lx, y: r.y + ly, inFrame: lx >= 0 && ly >= 0 && lx < r.w && ly < r.h, lx, ly };
}
const inSel = (p) => S.sel && p.x >= S.sel.x && p.y >= S.sel.y && p.x < S.sel.x + S.sel.w && p.y < S.sel.y + S.sel.h;

function bindStage() {
  stageEl.addEventListener('contextmenu', (e) => e.preventDefault());
  stageEl.addEventListener('wheel', (e) => {
    e.preventDefault();
    const b = stageEl.getBoundingClientRect();
    zoomBy(e.deltaY < 0 ? 1 : -1, e.clientX - b.left, e.clientY - b.top);
  }, { passive: false });
  stageEl.addEventListener('pointerdown', onDown);
  stageEl.addEventListener('pointermove', onMove);
  stageEl.addEventListener('pointerup', onUp);
  stageEl.addEventListener('pointercancel', onUp);
  stageEl.addEventListener('pointerleave', () => { if (statusEl) statusEl.textContent = ''; });
}

function onDown(e) {
  if (!S.img) return;
  stageEl.setPointerCapture(e.pointerId);
  if (spaceDown || e.button === 1) {
    drag = { pan: true, sx: e.clientX, sy: e.clientY, px: S.panX, py: S.panY };
    stageEl.classList.add('panning');
    return;
  }
  const p = toImage(e), r = frameRect();
  const color = e.button === 2 ? S.secondary : S.primary;
  let tool = S.tool;
  if (e.altKey && (tool === 'pencil' || tool === 'fill' || tool === 'line' || tool === 'rect')) tool = 'picker';
  if (tool === 'picker') {
    if (p.inFrame) pickColor(getPixel(S.img, p.x, p.y), e.button === 2 ? 1 : 0);
    return;
  }
  if (tool === 'fill') {
    if (p.inFrame && floodFill(S.img, p.x, p.y, color, { tolerance: S.tolerance, clip: r })) { usedColor(color); commit(); }
    return;
  }
  if (tool === 'pencil' || tool === 'eraser') {
    const c = tool === 'eraser' ? TRANSPARENT : color;
    drag = { tool, c, last: p, changed: setPixel(S.img, p.x, p.y, c, r) };
    refreshSource(); draw();
    return;
  }
  if (tool === 'line' || tool === 'rect') {
    drag = { tool, c: color, start: p, base: S.img.data.slice() };
    shapePreview(p);
    return;
  }
  if (tool === 'select') {
    if (inSel(p)) {
      const f = copyRegion(S.img, S.sel);
      drag = { tool, move: true, start: p, base: S.img.data.slice(), floating: f, fx: S.sel.x, fy: S.sel.y, ox: S.sel.x, oy: S.sel.y };
      clearRegion(S.img, S.sel);
      refreshSource(); draw();
    } else {
      S.sel = null;
      drag = { tool, start: clampToFrame(p), selRect: null };
      draw();
    }
  }
}

function onMove(e) {
  if (!S.img) return;
  const p = toImage(e);
  if (statusEl) statusEl.textContent = p.inFrame ? `x ${p.lx} y ${p.ly}  ·  frame ${S.frame + 1}/${S.rects.length}  ·  ${hexAt(p)}` : `frame ${S.frame + 1}/${S.rects.length}`;
  if (!drag) return;
  if (drag.pan) {
    S.panX = drag.px + e.clientX - drag.sx; S.panY = drag.py + e.clientY - drag.sy;
    canvas.style.left = S.panX + 'px'; canvas.style.top = S.panY + 'px';
    return;
  }
  const r = frameRect();
  if (drag.tool === 'pencil' || drag.tool === 'eraser') {
    if (drawLine(S.img, drag.last.x, drag.last.y, p.x, p.y, drag.c, r)) drag.changed = true;
    drag.last = p;
    refreshSource(); draw();
  } else if (drag.tool === 'line' || drag.tool === 'rect') {
    shapePreview(p, e.shiftKey);
  } else if (drag.tool === 'select') {
    if (drag.move) {
      drag.fx = drag.ox + p.x - drag.start.x; drag.fy = drag.oy + p.y - drag.start.y;
      draw();
    } else {
      const q = clampToFrame(p), a = drag.start;
      drag.selRect = { x: Math.min(a.x, q.x), y: Math.min(a.y, q.y), w: Math.abs(q.x - a.x) + 1, h: Math.abs(q.y - a.y) + 1 };
      draw();
    }
  }
}

function onUp(e) {
  if (!drag) return;
  const d = drag; drag = null;
  stageEl.classList.remove('panning');
  if (d.pan) return;
  const r = frameRect();
  if (d.tool === 'pencil' || d.tool === 'eraser') {
    if (d.changed) { if (d.tool === 'pencil') usedColor(d.c); commit(); }
  } else if (d.tool === 'line' || d.tool === 'rect') {
    shapePreview(toImage(e), e.shiftKey);
    if (!sameImage(S.img, { w: S.img.w, h: S.img.h, data: d.base })) { usedColor(d.c); commit(); }
  } else if (d.tool === 'select') {
    if (d.move) {
      pasteRegion(S.img, d.floating, d.fx, d.fy, { over: true, clip: r });
      const nx = Math.max(r.x, d.fx), ny = Math.max(r.y, d.fy);
      const nw = Math.min(r.x + r.w, d.fx + d.floating.w) - nx, nh = Math.min(r.y + r.h, d.fy + d.floating.h) - ny;
      S.sel = nw > 0 && nh > 0 ? { x: nx, y: ny, w: nw, h: nh } : null;
      if (d.fx !== d.ox || d.fy !== d.oy) commit();
      else { S.img.data = d.base; refreshSource(); draw(); }
    } else {
      S.sel = d.selRect && (d.selRect.w > 1 || d.selRect.h > 1) ? d.selRect : null;
      draw();
    }
  }
}

function shapePreview(p, shift) {
  const d = drag, r = frameRect();
  S.img.data.set(d.base);
  let x1 = p.x, y1 = p.y;
  if (shift && d.tool === 'line') {   // snap to 0/45/90 degrees
    const dx = x1 - d.start.x, dy = y1 - d.start.y;
    if (Math.abs(dx) > 2 * Math.abs(dy)) y1 = d.start.y;
    else if (Math.abs(dy) > 2 * Math.abs(dx)) x1 = d.start.x;
    else { const m = Math.max(Math.abs(dx), Math.abs(dy)); x1 = d.start.x + Math.sign(dx) * m; y1 = d.start.y + Math.sign(dy) * m; }
  }
  if (shift && d.tool === 'rect') {   // square
    const m = Math.max(Math.abs(x1 - d.start.x), Math.abs(y1 - d.start.y));
    x1 = d.start.x + Math.sign(x1 - d.start.x || 1) * m; y1 = d.start.y + Math.sign(y1 - d.start.y || 1) * m;
  }
  if (d.tool === 'line') drawLine(S.img, d.start.x, d.start.y, x1, y1, d.c, r);
  else drawRect(S.img, d.start.x, d.start.y, x1, y1, d.c, S.rectFilled, r);
  refreshSource(); draw();
}

function clampToFrame(p) {
  const r = frameRect();
  return { x: Math.max(r.x, Math.min(r.x + r.w - 1, p.x)), y: Math.max(r.y, Math.min(r.y + r.h - 1, p.y)) };
}
function hexAt(p) { const c = getPixel(S.img, p.x, p.y); return !c ? '' : c[3] === 0 ? 'transparent' : toHex(c); }
function usedColor(c) { if (c[3]) { S.recent = pushRecent(S.recent, toHex(c), 16); } }

function mirror() {
  if (!S.img) return;
  mirrorX(S.img, S.sel || frameRect());
  commit();
}

function clip(op) {
  if (!S.img) return;
  const area = S.sel || frameRect();
  if (op === 'copy' || op === 'cut') {
    clipboard = copyRegion(S.img, area);
    if (op === 'cut') { clearRegion(S.img, area); commit(); }
    ctx.toast(`${op === 'cut' ? 'Cut' : 'Copied'} ${area.w}×${area.h}`);
    renderSide();
  } else if (op === 'paste') {
    if (!clipboard) return;
    const r = frameRect();
    const x = S.sel ? S.sel.x : r.x, y = S.sel ? S.sel.y : r.y;
    pasteRegion(S.img, clipboard, x, y, { clip: r });
    const w = Math.min(clipboard.w, r.x + r.w - x), h = Math.min(clipboard.h, r.y + r.h - y);
    S.sel = w > 0 && h > 0 ? { x, y, w, h } : null;
    if (S.tool !== 'select') { S.tool = 'select'; root.querySelectorAll('.px-tools button[data-tool]').forEach((b) => b.classList.toggle('on', b.dataset.tool === 'select')); }
    commit();
  }
}

function gotoFrame(i) {
  if (!S.img) return;
  const n = S.rects.length;
  const old = frameRect();
  const next = (i + n) % n;
  if (S.sel) {   // keep the selection at the same place inside the new frame
    const r = S.rects[next];
    S.sel = { ...S.sel, x: S.sel.x - old.x + r.x, y: S.sel.y - old.y + r.y };
  }
  S.frame = next;
  draw(); renderFrames();
  if (!S.playing) drawPreview(true);
}

function duplicateFrame() {
  const n = S.rects.length;
  if (n < 2) return;
  const to = (S.frame + 1) % n;
  insertFrame(S.img, extractFrame(S.img, frameRect()), S.rects[to]);
  commit();
  ctx.toast(`Frame ${S.frame + 1} copied onto frame ${to + 1}`);
  gotoFrame(to);
}
function clearFrame() { clearRegion(S.img, frameRect()); commit(); }
function pasteFrame() {
  if (!clipboard) return;
  const r = frameRect();
  if (clipboard.w === r.w && clipboard.h === r.h) insertFrame(S.img, clipboard, r);
  else pasteRegion(S.img, clipboard, r.x, r.y, { clip: r });
  commit();
}

function zoomBy(d, cx, cy) {
  if (!S.img) return;
  const steps = [1, 2, 3, 4, 6, 8, 10, 12, 16, 20, 24, 32];
  let i = steps.indexOf(S.zoom);
  if (i < 0) i = steps.findIndex((z) => z > S.zoom) - 1;
  const nz = steps[Math.max(0, Math.min(steps.length - 1, i + d))];
  if (nz === S.zoom) return;
  if (cx === undefined) { const b = stageEl.getBoundingClientRect(); cx = b.width / 2; cy = b.height / 2; }
  // keep the pixel under the cursor where it is
  S.panX = Math.round(cx - ((cx - S.panX) * nz) / S.zoom);
  S.panY = Math.round(cy - ((cy - S.panY) * nz) / S.zoom);
  S.zoom = nz;
  draw(); renderTop();
}

// ---------- save ----------
async function save() {
  if (!S.img || !dirty()) return;
  const a = S.asset, rel = relPath(a);
  if (S.img.w !== a.w || S.img.h !== a.h) { ctx.toast('Size changed: not saved', 'error'); return; }
  const c = document.createElement('canvas');
  c.width = S.img.w; c.height = S.img.h;
  c.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(S.img.data), S.img.w, S.img.h), 0, 0);
  try {
    const blob = await new Promise((res, rej) => c.toBlob((b) => (b ? res(b) : rej(new Error('PNG encoding failed'))), 'image/png'));
    const bytes = new Uint8Array(await blob.arrayBuffer());
    await ctx.api.saveHand(rel, bytes);
    S.saved = cloneImg(S.img);
    S.asset = { ...S.asset, layer: 'hand', overridden: true, path: 'hand/' + rel };
    S.saveInfo = { rel }; S.buildLog = null;
    ctx.toast('Saved to assets/hand/' + rel);
    render();
  } catch (e) { ctx.toast('Save failed: ' + e.message, 'error'); }
}

async function buildAssets() {
  S.buildLog = 'running make assets…'; render();
  try {
    const r = await ctx.api.build('assets');
    S.buildLog = (r.ok ? 'OK\n' : 'FAILED\n') + (r.log || '');
    ctx.toast(r.ok ? 'Assets built' : 'make assets failed', r.ok ? 'info' : 'error');
  } catch (e) { S.buildLog = e.message; ctx.toast(e.message, 'error'); }
  render();
}

// ---------- keys ----------
function onKey(e) {
  if (/^(INPUT|SELECT|TEXTAREA)$/.test(e.target.tagName) && e.target.type !== 'checkbox') return;
  const k = e.key.toLowerCase(), mod = e.ctrlKey || e.metaKey;
  if (mod) {
    if (k === 'z' && !e.shiftKey) { e.preventDefault(); undo(); }
    else if (k === 'y' || (k === 'z' && e.shiftKey)) { e.preventDefault(); redo(); }
    else if (k === 's') { e.preventDefault(); save(); }
    else if (k === 'c') { if (S.img) { e.preventDefault(); clip('copy'); } }
    else if (k === 'x') { if (S.img) { e.preventDefault(); clip('cut'); } }
    else if (k === 'v') { if (S.img) { e.preventDefault(); clip('paste'); } }
    else if (k === 'a') { if (S.img) { e.preventDefault(); S.sel = { ...frameRect() }; setTool('select'); } }
    return;
  }
  if (!S.img || e.altKey) return;
  if (e.key === ' ') { e.preventDefault(); if (!spaceDown) { spaceDown = true; stageEl?.classList.add('panning'); } return; }
  if (e.shiftKey && k === 'h') { e.preventDefault(); mirror(); return; }
  if (e.shiftKey && k === 'g') { S.grid = !S.grid; draw(); renderTop(); return; }
  if (KEYS[k] && !e.shiftKey) { e.preventDefault(); setTool(KEYS[k]); return; }
  if (k === 'x') swapColors();
  else if (e.key === '[' || e.key === '-') zoomBy(-1);
  else if (e.key === ']' || e.key === '+' || e.key === '=') zoomBy(1);
  else if (e.key === ',' || e.key === 'ArrowLeft') gotoFrame(S.frame - 1);
  else if (e.key === '.' || e.key === 'ArrowRight') gotoFrame(S.frame + 1);
  else if (k === 'o') { S.onion = !S.onion; draw(); renderTop(); }
  else if (e.key === 'Escape') { S.sel = null; draw(); }
  else if ((e.key === 'Delete' || e.key === 'Backspace') && S.sel) { e.preventDefault(); clearRegion(S.img, S.sel); commit(); }
}
function onKeyUp(e) { if (e.key === ' ') { spaceDown = false; stageEl?.classList.remove('panning'); } }
function onBeforeUnload(e) { if (dirty()) { e.preventDefault(); e.returnValue = ''; } }

function listen(target, type, fn) { target.addEventListener(type, fn); listeners.push([target, type, fn]); }

// one page-level guard for unsaved edits (they stay in memory across tab switches)
if (typeof window !== 'undefined') window.addEventListener('beforeunload', onBeforeUnload);

const tab = {
  id: 'pixel',
  title: 'PIXEL',
  // args may come as the third parameter or as ctx.args (EDITOR_SPEC D2 `open(tabId, args)`)
  async mount(r, c, args) {
    ensureCss();
    root = r; ctx = c;
    root.classList.add('px-root');
    listen(document, 'keydown', onKey);
    listen(document, 'keyup', onKeyUp);
    raf = requestAnimationFrame(loop);
    render();
    const a = args || c.args;
    if (a) await requestOpen(a);
  },
  // the shell may call this when the tab is already mounted and ASSETS sends another file
  open(args) { return requestOpen(args); },
  // the shell may ask before it switches away: false = stay
  beforeLeave() { return true; },   // edits stay in memory across tab switches; the page unload asks
  get dirty() { return dirty(); },
  unmount() {
    cancelAnimationFrame(raf);
    for (const [t, ty, fn] of listeners) t.removeEventListener(ty, fn);
    listeners = [];
    if (root) root.classList.remove('px-root');
    root = null; canvas = null; stageEl = null; sideEl = null; framesEl = null; topEl = null; previewCanvas = null; drag = null; spaceDown = false;
  },
};
export default tab;
