// MAPS · RUN ROOMS (docs/EDITOR_SPEC.md D2, D8-D10): template list, top-down editor in E with an 8 E
// snap, live validation (lib/room_model.js), server check on save, and an isometric preview at PSP
// resolution drawn like src/game/draw_run.c draws the room.
import { History } from '../lib/history.js';
import * as R from '../lib/room_model.js';

const KIND = 'rooms';
const EXT = 300;                       // E from the centre the top-down view shows at zoom 1
const TOOLS = [
  { id: 'select', key: 'v', icon: '⬚', label: 'SEL' },
  { id: 'pillar', key: 'p', icon: '■', label: 'PILLAR' },
  { id: 'door', key: 'd', icon: '⊓', label: 'DOOR' },
  { id: 'prop', key: 'o', icon: '❖', label: 'PROP' },
  { id: 'spawn', key: 's', icon: '✕', label: 'SPAWN' },
  { id: 'erase', key: 'x', icon: '⌫', label: 'ERASE' },
];
const K_STACK = ['prop_crate_a', 'prop_crate_b', 'prop_barrel', 'prop_crate_a'];   // decor.c pillar stack
const K_OFF = [[-7, -7], [7, -7], [-7, 7], [7, 7]];
const C = {
  wall: [58, 60, 92], pillar: [70, 72, 108], outside: '#0a0b16', pink: '#ff3cc8', cyan: '#28e6ff',
  locked: '#ff323c',
};

let S = null;

export default { id: 'rooms', title: 'MAPS · RUN ROOMS', mount, unmount };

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
const rgb = (c, k = 1) => `rgb(${Math.min(255, c[0] * k) | 0},${Math.min(255, c[1] * k) | 0},${Math.min(255, c[2] * k) | 0})`;

// ------------------------------------------------------------------ assets (thumbnails and preview sprites)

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
function asset(name) {
  if (!S || !S.assets) return null;
  return S.assets.get(name) || S.assets.get(name + '_s') || null;
}
function image(a) {
  if (!a) return null;
  const rel = String(a.path || '').startsWith(a.layer + '/') ? a.path.slice(a.layer.length + 1) : a.path;
  const url = S.api.assetUrl(a.layer, rel);
  let im = S.imgs.get(url);
  if (!im) {
    im = new Image();
    im.onload = () => { S && (S.thumbsDirty = true, requestDraw()); };
    im.src = url;
    S.imgs.set(url, im);
  }
  return im.complete && im.naturalWidth ? im : null;
}
function cellOf(a, im) {
  return { cw: a.cell_w || a.w || im.naturalWidth, ch: a.cell_h || a.h || im.naturalHeight };
}
function drawThumb(cv, name) {
  const g = cv.getContext('2d');
  g.clearRect(0, 0, cv.width, cv.height);
  const a = asset(name), im = image(a);
  if (!im) {
    g.fillStyle = '#26305f'; g.fillRect(8, 8, cv.width - 16, cv.height - 16);
    g.fillStyle = '#7680b0'; g.font = '9px monospace'; g.fillText('?', cv.width / 2 - 3, cv.height / 2 + 3);
    return;
  }
  const { cw, ch } = cellOf(a, im);
  const k = Math.max(1, Math.floor(Math.min(cv.width / cw, cv.height / ch))) || 1;
  const sc = Math.min(cv.width / cw, cv.height / ch) < 1 ? Math.min(cv.width / cw, cv.height / ch) : k;
  g.imageSmoothingEnabled = false;
  g.drawImage(im, 0, 0, cw, ch, Math.round((cv.width - cw * sc) / 2), Math.round((cv.height - ch * sc) / 2), cw * sc, ch * sc);
}

// ------------------------------------------------------------------ mount

async function mount(root, ctx) {
  ensureCss();
  const meta = ctx.meta || {};
  S = {
    root, ctx, api: ctx.api, meta, L: Object.assign({}, R.DEFAULT_LIMITS, meta.limits || {}),
    names: [], name: null, doc: null, hist: null, saved: null, sel: null, hover: null, tool: 'select',
    propSprite: (meta.props || [])[0] || 'prop_crate_a', local: [], server: null, focus: null, issueSel: -1,
    view: { zoom: 1, panx: 0, pany: 0 }, drag: null, grid: true, space: false, mouse: null,
    iso: { mode: 'entry', scale: 1, markers: true, locked: false, open: true, pan: [0, 0] },
    assets: new Map(), imgs: new Map(), raf: 0, thumbsDirty: false, listeners: [],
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
  loadAssets(S.api).then((m) => { if (!S) return; S.assets = m; S.thumbsDirty = true; buildPalette(); requestDraw(); });
  await refreshList();
  if (S && S.names.length) await open(S.names[0]);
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
      h('h3', {}, 'Room templates ', h('small', {}, 'data/maps/rooms')),
      h('div', { class: 'mp-side-btns' },
        h('button', { class: 'mp-btn', title: 'New template', onclick: cmdNew }, 'New'),
        h('button', { class: 'mp-btn', title: 'Duplicate the open template (with its unsaved edits)', onclick: cmdDuplicate }, 'Dup'),
        h('button', { class: 'mp-btn', title: 'Rename the open template', onclick: cmdRename }, 'Ren'),
        h('button', { class: 'mp-btn mp-danger', title: 'Delete the open template', onclick: cmdDelete }, 'Del'))),
    S.list);

  S.toolBtns = {};
  const tools = h('div', { class: 'mp-tools' }, TOOLS.map((t) => {
    const b = h('button', { class: 'mp-tool', title: `${t.label} (${t.key.toUpperCase()})`, onclick: () => setTool(t.id) },
      h('i', {}, t.key.toUpperCase()), h('b', {}, t.icon), t.label);
    S.toolBtns[t.id] = b;
    return b;
  }), h('div', { class: 'mp-tool-sep' }),
  h('button', { class: 'mp-tool', title: 'Grid (G)', onclick: () => { S.grid = !S.grid; requestDraw(); } }, h('i', {}, 'G'), h('b', {}, '#'), 'GRID'),
  h('button', { class: 'mp-tool', title: 'Fit view (0)', onclick: resetView }, h('i', {}, '0'), h('b', {}, '⤢'), 'FIT'));

  S.title = h('span', { class: 'mp-title' }, '—');
  S.dirtyEl = h('span', { class: 'mp-dirty' });
  S.undoBtn = h('button', { class: 'mp-btn', title: 'Undo (Ctrl+Z)', onclick: undo }, '↶ Undo');
  S.redoBtn = h('button', { class: 'mp-btn', title: 'Redo (Ctrl+Y / Ctrl+Shift+Z)', onclick: redo }, '↷ Redo');
  S.saveBtn = h('button', { class: 'mp-btn mp-primary', title: 'Save and check on the server (Ctrl+S)', onclick: save }, 'Save');
  S.summary = h('span', {});
  const bar = h('div', { class: 'mp-bar' }, S.title, S.dirtyEl, h('span', { class: 'mp-grow' }), S.summary,
    S.undoBtn, S.redoBtn,
    h('button', { class: 'mp-btn', title: 'Check on the server without saving', onclick: serverCheck }, 'Check'),
    S.saveBtn);

  S.cv = h('canvas', { class: 'mp-canvas' });
  S.cv.addEventListener('mousedown', onDown);
  S.cv.addEventListener('contextmenu', (e) => e.preventDefault());
  S.cv.addEventListener('wheel', onWheel, { passive: false });
  S.stage = h('div', { class: 'mp-stage' }, S.cv);
  S.status = h('div', { class: 'mp-status' }, ' ');

  // isometric preview
  S.isoCv = h('canvas', { width: 480, height: 272, title: 'Drag to pan' });
  S.isoCv.addEventListener('mousedown', (e) => { S.drag = { type: 'isopan', x: e.clientX, y: e.clientY, pan: S.iso.pan.slice() }; e.preventDefault(); });
  const modeSel = h('select', { onchange: (e) => { S.iso.mode = e.target.value; S.iso.pan = [0, 0]; requestDraw(); } },
    h('option', { value: 'entry' }, 'Game camera at entry'),
    h('option', { value: 'centre' }, 'Game camera at centre'),
    h('option', { value: 'fit' }, 'Whole room'));
  const scaleSel = h('select', { onchange: (e) => { S.iso.scale = +e.target.value; sizeIso(); } },
    h('option', { value: 1, selected: true }, '×1 (PSP pixels)'), h('option', { value: 2 }, '×2'), h('option', { value: 3 }, '×3'));
  S.isoBox = h('div', { class: 'mp-preview' },
    S.isoCv,
    h('div', { class: 'mp-preview-side' },
      h('button', { class: 'mp-btn', title: 'Show / hide the preview (I)', onclick: () => { S.iso.open = !S.iso.open; S.isoBox.classList.toggle('mp-closed', !S.iso.open); requestDraw(); } }, 'PSP preview 480×272'),
      modeSel, scaleSel,
      h('label', {}, h('input', { type: 'checkbox', checked: true, onchange: (e) => { S.iso.markers = e.target.checked; requestDraw(); } }), ' markers'),
      h('label', {}, h('input', { type: 'checkbox', onchange: (e) => { S.iso.locked = e.target.checked; requestDraw(); } }), ' doors locked'),
      h('span', { class: 'mp-hint' }, 'Drawn like draw_run.c: floor and wall textures, pillars as crate stacks, real prop sprites. The game picks which allowed doors are used.')));
  sizeIso();
  const main = h('main', { class: 'mp-main' }, bar, S.stage, S.status, S.isoBox);

  S.fields = h('div');
  S.selBox = h('div');
  S.palette = h('div', { class: 'mp-palette' });
  S.issues = h('ul', { class: 'mp-issues' });
  S.serverIssues = h('ul', { class: 'mp-issues' });
  const props = h('aside', { class: 'mp-props' },
    h('h3', {}, 'Template'), S.fields,
    h('h3', {}, 'Selection'), S.selBox,
    h('h3', {}, 'Props ', h('small', {}, 'pick, then click the map (with V: changes the selected prop)')), S.palette,
    h('h3', {}, 'Live check ', h('small', {}, 'JS mirror of D10')), S.issues,
    h('h3', {}, 'Server check ', h('small', {}, 'on save')), S.serverIssues,
    h('h3', {}, 'Keys'),
    h('div', { class: 'mp-kbd' },
      h('b', {}, 'V'), ' select ', h('b', {}, 'P'), ' pillar ', h('b', {}, 'D'), ' door ', h('b', {}, 'O'), ' prop ', h('b', {}, 'S'), ' spawn ', h('b', {}, 'X'), ' erase', h('br'),
      h('b', {}, 'Del'), ' delete selection ', h('b', {}, '←↑→↓'), ' nudge 8 E (Shift 32)', h('br'),
      h('b', {}, 'Ctrl+D'), ' duplicate selection ', h('b', {}, 'Esc'), ' deselect', h('br'),
      h('b', {}, 'Ctrl+Z'), ' undo ', h('b', {}, 'Ctrl+Y'), ' redo ', h('b', {}, 'Ctrl+S'), ' save', h('br'),
      h('b', {}, 'G'), ' grid ', h('b', {}, 'wheel'), ' zoom ', h('b', {}, 'Space/middle drag'), ' pan ', h('b', {}, '0'), ' fit ', h('b', {}, 'I'), ' preview', h('br'),
      'Right click deletes. Drag the arena edge handles to resize (150..230, multiples of 8).'));
  setTimeout(() => setTool('select'));
  return h('div', { class: 'mp mp-rooms', tabindex: '-1' }, side, tools, main, props);
}

function sizeIso() {
  S.isoCv.style.width = 480 * S.iso.scale + 'px';
  S.isoCv.style.height = 272 * S.iso.scale + 'px';
}

// ------------------------------------------------------------------ list and file commands

async function refreshList() {
  try { S.names = ((await S.api.mapList(KIND)) || []).slice().sort(); } catch (e) { S.names = []; S.ctx.toast(`Could not list rooms: ${e.message}`, 'error'); }
  renderList();
}
function renderList() {
  S.list.innerHTML = '';
  if (!S.names.length) S.list.append(h('li', { class: 'mp-empty' }, 'No templates yet: New'));
  for (const n of S.names) {
    const li = h('li', { class: n === S.name ? 'on' : '', onclick: () => n !== S.name && open(n) }, n);
    if (n === S.name) {
      const e = S.local.filter((i) => i.level === 'error').length, w = S.local.filter((i) => i.level === 'warn').length;
      li.append(h('span', { class: `mp-badge ${e ? 'error' : w ? 'warn' : 'ok'}` }, e ? `${e}✖` : w ? `${w}!` : '✔'));
    }
    S.list.append(li);
  }
}
function dirty() { return !!(S && S.doc && R.serializeRoom(S.doc) !== S.saved); }
function leaveOk() { return !dirty() || confirm(`"${S.name}" has unsaved changes. Discard them?`); }

async function open(name) {
  if (!leaveOk()) return;
  try {
    const doc = R.normalizeRoom(await S.api.mapGet(KIND, name));
    if (!S) return;
    loadDoc(name, doc);
  } catch (e) { S.ctx.toast(`Could not open ${name}: ${e.message}`, 'error'); }
}
function loadDoc(name, doc, savedText) {
  S.name = name; S.doc = doc; S.saved = savedText ?? R.serializeRoom(doc);
  S.hist = new History(doc); S.sel = null; S.server = null; S.focus = null; S.issueSel = -1;
  resetView();
  renderAll();
}
function askName(msg, def) {
  const n = prompt(msg, def);
  if (n == null) return null;
  const v = n.trim();
  if (!R.NAME_RE.test(v)) { S.ctx.toast(`"${v}" is not a valid name: use a-z, 0-9 and _`, 'error'); return null; }
  if (S.names.includes(v)) { S.ctx.toast(`"${v}" exists already`, 'error'); return null; }
  return v;
}
async function putNew(name, doc) {
  doc = R.normalizeRoom(Object.assign(doc, { name }));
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
  const n = askName('Name of the new room template (a-z, 0-9, _):', R.uniqueName('room', S.names));
  if (n) await putNew(n, R.newRoom(n));
}
async function cmdDuplicate() {
  if (!S.doc) return;
  const n = askName('Name of the copy:', R.uniqueName(S.name + '_2', S.names));
  if (!n) return;
  // the unsaved edits go into the copy; the original stays as it is on disk
  await putNew(n, JSON.parse(JSON.stringify(S.doc)));
}
async function cmdRename() {
  if (!S.doc) return;
  const old = S.name;
  const n = askName(`Rename "${old}" to:`, old);
  if (!n) return;
  if (await putNew(n, JSON.parse(JSON.stringify(S.doc)))) {
    try { await S.api.mapDelete(KIND, old); } catch (e) { S.ctx.toast(`Saved as ${n}, but could not delete ${old}: ${e.message}`, 'warn'); }
    await refreshList();
    S.ctx.toast(`Renamed ${old} → ${n}`, 'info');
  }
}
async function cmdDelete() {
  if (!S.name) return;
  if (!confirm(`Delete the template "${S.name}"? (The server moves the file out of data/maps/rooms.)`)) return;
  const old = S.name;
  try { await S.api.mapDelete(KIND, old); } catch (e) { S.ctx.toast(`Could not delete ${old}: ${e.message}`, 'error'); return; }
  S.doc = null; S.name = null;
  await refreshList();
  if (S.names.length) await open(S.names[0]); else renderAll();
  S.ctx.toast(`Deleted ${old}`, 'info');
}

async function save() {
  if (!S.doc) return;
  const doc = R.normalizeRoom(S.doc);
  try {
    const res = await S.api.mapPut(KIND, S.name, doc);
    S.saved = R.serializeRoom(doc);
    showServer(res && res.issues);
    const e = (S.server || []).filter((i) => i.level === 'error').length;
    S.ctx.toast(`Saved ${S.name}${e ? ` with ${e} error(s): make data will refuse it` : ''}`, e ? 'warn' : 'info');
  } catch (err) { S.ctx.toast(`Save failed: ${err.message}`, 'error'); }
  renderBar();
}
async function serverCheck() {
  if (!S.doc) return;
  try { showServer(await S.api.mapCheck(KIND, R.normalizeRoom(S.doc))); } catch (e) { S.ctx.toast(`Check failed: ${e.message}`, 'error'); }
}
function showServer(list) {
  S.server = Array.isArray(list) ? list : [];
  renderIssues();
}

// ------------------------------------------------------------------ edits and history

function commit() {
  if (!S.doc) return;
  S.doc = R.normalizeRoom(S.doc);
  if (JSON.stringify(S.doc) !== JSON.stringify(S.hist.now)) S.hist.push(S.doc);
  changed();
}
function edit(fn) { if (!S.doc) return; fn(S.doc); commit(); }
function changed(fields = false) {
  S.local = S.doc ? R.validateRoom(S.doc, S.meta) : [];
  S.reach = S.doc ? R.reachability(S.doc, S.L) : null;
  if (fields) renderFields();
  renderSel(); renderIssues(); renderBar(); renderList(); renderCounts(); requestDraw();
}
function undo() { const d = S.hist && S.hist.undo(); if (d) { S.doc = R.normalizeRoom(d); S.sel = validSel(S.sel); changed(true); } }
function redo() { const d = S.hist && S.hist.redo(); if (d) { S.doc = R.normalizeRoom(d); S.sel = validSel(S.sel); changed(true); } }
function validSel(sel) {
  if (!sel || !S.doc) return null;
  const arr = sel.kind === 'door' ? S.doc.doors[sel.wall] : S.doc[sel.kind + 's'];
  return arr && sel.i < arr.length ? sel : null;
}
function objOf(sel) {
  if (!sel) return null;
  if (sel.kind === 'door') return { x: S.doc.doors[sel.wall][sel.i], y: sel.wall === 'yneg' ? -S.doc.hh : S.doc.hh };
  return S.doc[sel.kind + 's'][sel.i];
}
function removeSel(sel) {
  if (!sel) return;
  edit((d) => { if (sel.kind === 'door') d.doors[sel.wall].splice(sel.i, 1); else d[sel.kind + 's'].splice(sel.i, 1); });
  if (S.sel && S.sel.kind === sel.kind && S.sel.i === sel.i && S.sel.wall === sel.wall) S.sel = null;
  changed();
}
function nudge(dx, dy) {
  const sel = S.sel;
  if (!sel) return;
  edit((d) => {
    if (sel.kind === 'door') d.doors[sel.wall][sel.i] += dx;
    else { const o = d[sel.kind + 's'][sel.i]; o.x += dx; o.y += dy; }
  });
}
function duplicateSel() {
  const sel = S.sel;
  if (!sel || sel.kind === 'door') return;
  edit((d) => { const o = JSON.parse(JSON.stringify(d[sel.kind + 's'][sel.i])); o.x += 32; d[sel.kind + 's'].push(o); });
  S.sel = { kind: sel.kind, i: S.doc[sel.kind + 's'].length - 1 };
  changed();
}

// ------------------------------------------------------------------ panels

function renderAll() { changed(true); }

function renderBar() {
  S.title.textContent = S.name || '—';
  S.dirtyEl.textContent = dirty() ? '● unsaved' : '';
  S.undoBtn.disabled = !(S.hist && S.hist.canUndo);
  S.redoBtn.disabled = !(S.hist && S.hist.canRedo);
  S.saveBtn.disabled = !S.doc;
  const e = S.local.filter((i) => i.level === 'error').length, w = S.local.length - e;
  S.summary.innerHTML = '';
  if (S.doc) S.summary.append(h('span', { class: `mp-badge ${e ? 'error' : w ? 'warn' : 'ok'}` }, e ? `${e} error${e > 1 ? 's' : ''}` : w ? `${w} warning${w > 1 ? 's' : ''}` : 'valid'));
}

function num(label, key, step = 1, title = '') {
  return h('label', { class: 'mp-field', title }, h('span', {}, label),
    h('input', { type: 'number', step, value: S.doc[key], onchange: (e) => edit((d) => { d[key] = Math.round(+e.target.value || 0); }) }));
}
function renderFields() {
  const f = S.fields;
  f.innerHTML = '';
  if (!S.doc) { f.append(h('div', { class: 'mp-hint' }, 'Open or create a template.')); return; }
  const d = S.doc;
  const types = S.meta.room_types || ['start', 'combat', 'shop', 'elite', 'exit', 'clinic', 'weapons', 'blackmarket'];
  f.append(h('div', { class: 'mp-field' }, h('span', {}, 'name'), h('b', {}, d.name)));
  f.append(h('div', { class: 'mp-hint' }, 'types (the generator uses the template for these room types)'));
  f.append(h('div', { class: 'mp-checks' }, types.map((t) => h('label', {},
    h('input', { type: 'checkbox', checked: d.types.includes(t), onchange: (e) => edit((x) => {
      const other = x.types.filter((k) => !types.includes(k));   // unknown types stay (the check reports them)
      x.types = e.target.checked ? types.filter((k) => k === t || x.types.includes(k)).concat(other) : x.types.filter((k) => k !== t);
    }) }), t))));
  f.append(h('div', { class: 'mp-row2' }, num('tier min', 'tier_min', 1, '0 = start .. 4 = exit'), num('tier max', 'tier_max')));
  f.append(h('div', { class: 'mp-row2' },
    h('label', { class: 'mp-field', title: 'half width (x), E' }, h('span', {}, 'hw'),
      h('input', { type: 'number', step: 8, min: S.L.run_room_half_min, max: S.L.run_room_half_max, value: d.hw, onchange: (e) => edit((x) => { x.hw = R.clampHalf(+e.target.value, S.L); e.target.value = x.hw; }) })),
    h('label', { class: 'mp-field', title: 'half depth (y), E' }, h('span', {}, 'hh'),
      h('input', { type: 'number', step: 8, min: S.L.run_room_half_min, max: S.L.run_room_half_max, value: d.hh, onchange: (e) => edit((x) => { x.hh = R.clampHalf(+e.target.value, S.L); e.target.value = x.hh; }) }))));
  f.append(num('weight', 'weight', 1, 'relative chance among the fitting templates'));
  f.append(h('label', {}, h('div', { class: 'mp-hint' }, 'note for the team'),
    h('textarea', { value: d.note, onchange: (e) => edit((x) => { x.note = e.target.value; }) })));
  S.counts = h('div', { class: 'mp-hint' });
  f.append(S.counts);
  renderCounts();
}
function renderCounts() {
  const d = S.doc;
  if (!S.counts || !d) return;
  S.counts.textContent = `${d.pillars.length}/${S.L.run_pillars_max} pillars · ${d.doors.yneg.length} far + ${d.doors.ypos.length} near doors · ${d.props.length} props · ${d.spawns.length} spawns`;
}

function renderSel() {
  const b = S.selBox;
  b.innerHTML = '';
  const sel = S.sel = validSel(S.sel);
  if (!S.doc || !sel) { b.append(h('div', { class: 'mp-sel mp-hint' }, 'Nothing selected. Click an object with the select tool (V).')); return; }
  const box = h('div', { class: 'mp-sel' });
  const del = h('button', { class: 'mp-btn mp-danger', onclick: () => removeSel(sel) }, 'Delete');
  const coord = (label, get, set, step = 8) => h('label', { class: 'mp-field' }, h('span', {}, label),
    h('input', { type: 'number', step, value: get(), onchange: (e) => edit(() => set(Math.round(+e.target.value || 0))) }));
  if (sel.kind === 'door') {
    box.append(h('div', {}, `Door on the ${sel.wall === 'yneg' ? '-y (far)' : '+y (near)'} wall`),
      coord('x', () => S.doc.doors[sel.wall][sel.i], (v) => { S.doc.doors[sel.wall][sel.i] = v; }),
      h('div', { class: 'mp-hint' }, 'An allowed door centre; the generator places the real doors among them.'));
  } else {
    const o = S.doc[sel.kind + 's'][sel.i];
    box.append(h('div', {}, `${sel.kind} ${sel.i + 1}`));
    if (sel.kind === 'prop') {
      const props = S.meta.props || [];
      box.append(h('label', { class: 'mp-field' }, h('span', {}, 'sprite'),
        h('select', { onchange: (e) => edit(() => { o.sprite = e.target.value; }) },
          (props.includes(o.sprite) ? props : [o.sprite, ...props]).map((p) => h('option', { value: p, selected: p === o.sprite }, p)))));
    }
    box.append(h('div', { class: 'mp-row2' }, coord('x', () => o.x, (v) => { o.x = v; }), coord('y', () => o.y, (v) => { o.y = v; })));
    if (sel.kind === 'prop') box.append(coord('h', () => o.h, (v) => { o.h = v; }, 1), h('div', { class: 'mp-hint' }, 'h > 0 hangs it (signs on the wall); props have no collision.'));
  }
  box.append(h('div', { style: 'margin-top:6px' }, del));
  b.append(box);
}

function buildPalette() {
  if (!S) return;
  S.palette.innerHTML = '';
  S.thumbs = [];
  for (const p of S.meta.props || []) {
    const cv = h('canvas', { width: 44, height: 44 });
    const btn = h('button', { class: p === S.propSprite ? 'on' : '', title: p, onclick: () => pickSprite(p) }, cv, h('span', {}, p.replace(/^prop_/, '')));
    S.thumbs.push([cv, p, btn]);
    S.palette.append(btn);
  }
  if (!(S.meta.props || []).length) S.palette.append(h('div', { class: 'mp-hint' }, 'meta.props is empty.'));
  S.thumbsDirty = true;
}
function pickSprite(p) {
  S.propSprite = p;
  for (const [, n, b] of S.thumbs || []) b.classList.toggle('on', n === p);
  if (S.tool === 'select' && S.sel && S.sel.kind === 'prop') edit((d) => { d.props[S.sel.i].sprite = p; });   // re-sprite the selected one
  else setTool('prop');
}

function issueRow(i, idx, list) {
  const li = h('li', { class: `${i.level}${i.at ? ' mp-has-at' : ''}${S.focus && S.focus.list === list && S.focus.idx === idx ? ' on' : ''}` }, i.msg,
    i.at ? h('span', { class: 'mp-at' }, `  @ ${i.at[0]}, ${i.at[1]}`) : null);
  if (i.at) li.addEventListener('click', () => focusIssue(i, idx, list));
  return li;
}
function renderIssues() {
  S.issues.innerHTML = '';
  if (!S.doc) return;
  if (!S.local.length) S.issues.append(h('li', { class: 'ok' }, 'No problems found.'));
  S.local.forEach((i, k) => S.issues.append(issueRow(i, k, 'local')));
  S.serverIssues.innerHTML = '';
  if (S.server == null) S.serverIssues.append(h('li', { class: 'mp-hint' }, 'Not checked yet: Save (Ctrl+S) or Check.'));
  else if (!S.server.length) S.serverIssues.append(h('li', { class: 'ok' }, 'tools/mapgen: no problems.'));
  else S.server.forEach((i, k) => S.serverIssues.append(issueRow(i, k, 'server')));
}
function focusIssue(i, idx, list) {
  S.focus = { at: i.at, t0: performance.now(), idx, list };
  const hit = R.hitTest(S.doc, i.at[0], i.at[1], S.L);
  if (hit) S.sel = hit;
  // bring the point into view
  const [sx, sy] = w2s(i.at[0], i.at[1]);
  if (sx < 20 || sy < 20 || sx > S.cv.clientWidth - 20 || sy > S.cv.clientHeight - 20) { S.view.panx = i.at[0]; S.view.pany = i.at[1]; }
  renderSel(); renderIssues(); requestDraw();
}

function setTool(t) {
  S.tool = t;
  for (const [id, b] of Object.entries(S.toolBtns)) b.classList.toggle('on', id === t);
  S.cv.style.cursor = t === 'select' ? 'default' : t === 'erase' ? 'not-allowed' : 'crosshair';
  status();
}

// ------------------------------------------------------------------ top-down view

function xf() {
  const w = S.cv.clientWidth, hgt = S.cv.clientHeight;
  const s = Math.min(w, hgt) / (2 * EXT) * S.view.zoom;
  return { s, ox: w / 2 - S.view.panx * s, oy: hgt / 2 - S.view.pany * s };
}
function w2s(x, y) { const { s, ox, oy } = xf(); return [ox + x * s, oy + y * s]; }
function s2w(px, py) { const { s, ox, oy } = xf(); return [(px - ox) / s, (py - oy) / s]; }
function resetView() { if (!S) return; S.view = { zoom: 1, panx: 0, pany: 0 }; requestDraw(); }
function evPos(e) { const r = S.cv.getBoundingClientRect(); return [e.clientX - r.left, e.clientY - r.top]; }

function handles() {
  const d = S.doc;
  if (!d) return [];
  return [['e', d.hw, 0], ['w', -d.hw, 0], ['s', 0, d.hh], ['n', 0, -d.hh],
    ['se', d.hw, d.hh], ['sw', -d.hw, d.hh], ['ne', d.hw, -d.hh], ['nw', -d.hw, -d.hh]];
}
function handleAt(px, py) {
  for (const [id, x, y] of handles()) {
    const [sx, sy] = w2s(x, y);
    if (Math.abs(sx - px) <= 7 && Math.abs(sy - py) <= 7) return id;
  }
  return null;
}

function requestDraw() {
  if (!S || S.raf) return;
  S.raf = requestAnimationFrame(() => { if (!S) return; S.raf = 0; draw(); });
}
function draw() {
  drawTop();
  if (S.iso.open) drawIso();
  if (S.thumbsDirty && S.thumbs) { S.thumbsDirty = false; for (const [cv, p] of S.thumbs) drawThumb(cv, p); }
  if (S.focus && performance.now() - S.focus.t0 < 2400) requestDraw();
}

function drawTop() {
  const cv = S.cv, dpr = window.devicePixelRatio || 1;
  const w = cv.clientWidth, hgt = cv.clientHeight;
  if (!w || !hgt) return;
  if (cv.width !== Math.round(w * dpr) || cv.height !== Math.round(hgt * dpr)) { cv.width = Math.round(w * dpr); cv.height = Math.round(hgt * dpr); }
  const g = cv.getContext('2d');
  g.setTransform(dpr, 0, 0, dpr, 0, 0);
  g.imageSmoothingEnabled = false;
  g.fillStyle = '#070a16'; g.fillRect(0, 0, w, hgt);
  const d = S.doc;
  if (!d) {
    g.fillStyle = '#7680b0'; g.font = '13px monospace'; g.textAlign = 'center';
    g.fillText('No template open. Press New in the list.', w / 2, hgt / 2); g.textAlign = 'left';
    return;
  }
  const { s } = xf();
  const L = S.L;
  const rect = (x0, y0, x1, y1) => { const [a, b] = w2s(x0, y0), [c, e] = w2s(x1, y1); return [a, b, c - a, e - b]; };
  // street outside
  g.fillStyle = '#0c1024'; g.fillRect(...rect(-EXT, -EXT, EXT, EXT));
  // the largest and smallest allowed arena as guides
  g.strokeStyle = '#1b2350'; g.setLineDash([4, 4]);
  g.strokeRect(...rect(-L.run_room_half_max, -L.run_room_half_max, L.run_room_half_max, L.run_room_half_max));
  g.strokeRect(...rect(-L.run_room_half_min, -L.run_room_half_min, L.run_room_half_min, L.run_room_half_min));
  g.setLineDash([]);
  // floor
  g.fillStyle = '#151b38'; g.fillRect(...rect(-d.hw, -d.hh, d.hw, d.hh));
  if (S.grid) {
    for (let step of [8, 32]) {
      if (step * s < 5) continue;
      g.strokeStyle = step === 8 ? 'rgba(62,242,255,0.06)' : 'rgba(62,242,255,0.14)';
      g.beginPath();
      for (let x = -Math.floor(d.hw / step) * step; x <= d.hw; x += step) { const [a, b] = w2s(x, -d.hh), [, e] = w2s(x, d.hh); g.moveTo(Math.round(a) + 0.5, b); g.lineTo(Math.round(a) + 0.5, e); }
      for (let y = -Math.floor(d.hh / step) * step; y <= d.hh; y += step) { const [a, b] = w2s(-d.hw, y), [c] = w2s(d.hw, y); g.moveTo(a, Math.round(b) + 0.5); g.lineTo(c, Math.round(b) + 0.5); }
      g.stroke();
    }
    g.strokeStyle = 'rgba(255,62,165,0.25)';
    g.beginPath(); { const [a, b] = w2s(0, -d.hh), [, e] = w2s(0, d.hh); g.moveTo(a, b); g.lineTo(a, e); }
    { const [a, b] = w2s(-d.hw, 0), [c] = w2s(d.hw, 0); g.moveTo(a, b); g.lineTo(c, b); } g.stroke();
  }
  // unreachable points
  if (S.reach && S.reach.unreachable.length) {
    g.fillStyle = 'rgba(255,75,92,0.55)';
    const r = Math.max(1.5, 2.5 * s);
    for (const [x, y] of S.reach.unreachable) { const [a, b] = w2s(x, y); g.fillRect(a - r / 2, b - r / 2, r, r); }
  }
  // door lanes and entry spots
  for (const wall of ['yneg', 'ypos']) d.doors[wall].forEach((x) => {
    const ln = R.doorLane(d, wall, x, L);
    g.fillStyle = 'rgba(62,242,255,0.07)'; g.fillRect(...rect(ln.x0, ln.y0, ln.x1, ln.y1));
  });
  R.entrySpots(d, L).forEach((p, k) => {
    const [a, b] = w2s(p.x, p.y);
    const r = Math.max(4, R.BODY * s);
    g.strokeStyle = '#ffb02e'; g.lineWidth = k === 0 ? 2 : 1;
    g.beginPath(); g.arc(a, b, r, 0, Math.PI * 2); g.stroke();
    if (k === 0) { g.fillStyle = '#ffb02e'; g.font = '10px monospace'; g.fillText('ENTRY', a + r + 3, b + 3); }
  });
  g.lineWidth = 1;
  // walls with door gaps (far walls -y and -x carry the neon like the game)
  const WT = 8;
  const wallSeg = (wall, y0, y1) => {
    const xs = d.doors[wall].slice().sort((a, b) => a - b);
    let x = -d.hw - WT;
    for (let i = 0; i <= xs.length; i++) {
      const end = i < xs.length ? xs[i] - L.run_door_half : d.hw + WT;
      if (end > x) { g.fillStyle = rgb(C.wall); g.fillRect(...rect(x, y0, end, y1)); }
      if (i < xs.length) x = Math.max(x, xs[i] + L.run_door_half);
    }
  };
  wallSeg('yneg', -d.hh - WT, -d.hh);
  wallSeg('ypos', d.hh, d.hh + WT);
  g.fillStyle = rgb(C.wall);
  g.fillRect(...rect(-d.hw - WT, -d.hh, -d.hw, d.hh));
  g.fillRect(...rect(d.hw, -d.hh, d.hw + WT, d.hh));
  g.fillStyle = C.pink; g.fillRect(...rect(-d.hw - WT, -d.hh - WT, d.hw + WT, -d.hh - WT + 2));
  g.fillStyle = C.cyan; g.fillRect(...rect(-d.hw - WT, -d.hh - WT, -d.hw - WT + 2, d.hh + WT));
  // door gaps
  for (const wall of ['yneg', 'ypos']) d.doors[wall].forEach((x, i) => {
    const y0 = wall === 'yneg' ? -d.hh - WT : d.hh, y1 = y0 + WT;
    const selected = S.sel && S.sel.kind === 'door' && S.sel.wall === wall && S.sel.i === i;
    g.fillStyle = selected ? '#ffffff' : C.cyan;
    g.globalAlpha = selected ? 0.9 : 0.55;
    g.fillRect(...rect(x - L.run_door_half, y0, x + L.run_door_half, y1));
    g.globalAlpha = 1;
  });
  // pillars
  d.pillars.forEach((p) => {
    const [a, b, cw, ch] = rect(p.x - L.run_pillar_half, p.y - L.run_pillar_half, p.x + L.run_pillar_half, p.y + L.run_pillar_half);
    g.fillStyle = rgb(C.pillar); g.fillRect(a, b, cw, ch);
    g.fillStyle = rgb(C.pillar, 1.35); g.fillRect(a, b, cw, Math.max(2, ch * 0.18));
    g.strokeStyle = '#ff3ea5'; g.lineWidth = 1;
    g.strokeRect(a + 0.5, b + 0.5, cw - 1, ch - 1);
    // crate stack hint
    g.strokeStyle = 'rgba(0,0,0,0.35)'; g.beginPath(); g.moveTo(a + cw / 2, b); g.lineTo(a + cw / 2, b + ch); g.moveTo(a, b + ch / 2); g.lineTo(a + cw, b + ch / 2); g.stroke();
  });
  // props: a small sprite standing on its point
  d.props.forEach((p) => {
    const [a, b] = w2s(p.x, p.y);
    const as = asset(p.sprite), im = image(as);
    if (im) {
      const { cw, ch } = cellOf(as, im);
      const k = Math.max(0.25, s * 0.9);
      g.globalAlpha = p.h > 0 ? 0.7 : 1;
      g.drawImage(im, 0, 0, cw, ch, Math.round(a - cw * k / 2), Math.round(b - ch * k + (p.h > 0 ? 0 : cw * k / 4)), cw * k, ch * k);
      g.globalAlpha = 1;
    } else {
      g.fillStyle = '#ffb02e'; g.fillRect(a - 4, b - 4, 8, 8);
    }
    g.fillStyle = '#ffb02e'; g.fillRect(a - 1.5, b - 1.5, 3, 3);
  });
  // spawns
  d.spawns.forEach((p) => {
    const [a, b] = w2s(p.x, p.y);
    const r = Math.max(4, 7 * s);
    g.strokeStyle = '#ff4b5c'; g.lineWidth = 2;
    g.beginPath(); g.moveTo(a - r, b - r); g.lineTo(a + r, b + r); g.moveTo(a + r, b - r); g.lineTo(a - r, b + r); g.stroke();
    g.lineWidth = 1;
  });
  // selection and hover
  const outline = (sel, color, wd) => {
    const o = objOf(validSel(sel));
    if (!o) return;
    let half = 10;
    if (sel.kind === 'pillar') half = L.run_pillar_half + 2;
    if (sel.kind === 'door') half = L.run_door_half + 2;
    const [a, b, cw, ch] = rect(o.x - half, o.y - (sel.kind === 'door' ? 6 : half), o.x + half, o.y + (sel.kind === 'door' ? 6 : half));
    g.strokeStyle = color; g.lineWidth = wd; g.setLineDash(sel === S.hover ? [3, 3] : []);
    g.strokeRect(a, b, cw, ch); g.setLineDash([]); g.lineWidth = 1;
  };
  if (S.hover && !(S.sel && S.hover.kind === S.sel.kind && S.hover.i === S.sel.i)) outline(S.hover, 'rgba(255,255,255,0.5)', 1);
  if (S.sel) outline(S.sel, '#ffffff', 2);
  // resize handles
  for (const [id, x, y] of handles()) {
    const [a, b] = w2s(x, y);
    g.fillStyle = S.drag && S.drag.handle === id ? '#ffffff' : '#3ef2ff';
    g.fillRect(a - 4, b - 4, 8, 8);
    g.strokeStyle = '#0b0f1e'; g.strokeRect(a - 4.5, b - 4.5, 9, 9);
  }
  // size label
  g.fillStyle = '#7680b0'; g.font = '11px monospace';
  { const [a, b] = w2s(-d.hw, -d.hh - 8); g.fillText(`${2 * d.hw} × ${2 * d.hh} E  (hw ${d.hw}, hh ${d.hh})`, a, b - 8); }
  { const [a, b] = w2s(0, -d.hh - 8); g.fillStyle = '#ff3ea5'; g.textAlign = 'center'; g.fillText('-y FAR WALL (forward doors)', a, b - 22); }
  { const [a, b] = w2s(0, d.hh + 8); g.fillStyle = '#3ef2ff'; g.fillText('+y NEAR WALL (back doors)', a, b + 14); g.textAlign = 'left'; }
  // focused issue: pulsing ring
  if (S.focus && performance.now() - S.focus.t0 < 2400) {
    const t = (performance.now() - S.focus.t0) / 1000;
    const [a, b] = w2s(S.focus.at[0], S.focus.at[1]);
    const alpha = t < 2.4 ? 1 : 0.5;
    g.strokeStyle = `rgba(255,176,46,${alpha})`; g.lineWidth = 2;
    g.beginPath(); g.arc(a, b, 10 + 8 * Math.abs(Math.sin(t * 4)), 0, Math.PI * 2); g.stroke();
    g.beginPath(); g.moveTo(a - 16, b); g.lineTo(a - 6, b); g.moveTo(a + 6, b); g.lineTo(a + 16, b); g.moveTo(a, b - 16); g.lineTo(a, b - 6); g.moveTo(a, b + 6); g.lineTo(a, b + 16); g.stroke();
    g.lineWidth = 1;
  }
  // preview of the object about to be placed
  if (S.mouse && !S.drag && ['pillar', 'spawn', 'prop', 'door'].includes(S.tool)) {
    const [x, y] = [R.snap(S.mouse[0]), R.snap(S.mouse[1])];
    g.globalAlpha = 0.45;
    if (S.tool === 'pillar') { g.fillStyle = rgb(C.pillar, 1.4); g.fillRect(...rect(x - 16, y - 16, x + 16, y + 16)); }
    if (S.tool === 'door') { const wy = S.mouse[1] < 0 ? -d.hh - 8 : d.hh; g.fillStyle = C.cyan; g.fillRect(...rect(x - L.run_door_half, wy, x + L.run_door_half, wy + 8)); }
    if (S.tool === 'spawn' || S.tool === 'prop') { const [a, b] = w2s(x, y); g.fillStyle = S.tool === 'spawn' ? '#ff4b5c' : '#ffb02e'; g.fillRect(a - 4, b - 4, 8, 8); }
    g.globalAlpha = 1;
  }
}

// ------------------------------------------------------------------ mouse

function onDown(e) {
  if (!S.doc) return;
  S.cv.focus && S.cv.focus();
  const [px, py] = evPos(e);
  const [wx, wy] = s2w(px, py);
  if (e.button === 1 || (e.button === 0 && S.space)) { S.drag = { type: 'pan', x: e.clientX, y: e.clientY, panx: S.view.panx, pany: S.view.pany }; e.preventDefault(); return; }
  if (e.button === 2) { const hit = R.hitTest(S.doc, wx, wy, S.L); if (hit) removeSel(hit); return; }
  if (e.button !== 0) return;
  const hd = handleAt(px, py);
  if (hd && (S.tool === 'select' || S.tool === 'pillar' || S.tool === 'spawn')) { S.drag = { type: 'resize', handle: hd, moved: false }; return; }
  const hit = R.hitTest(S.doc, wx, wy, S.L);
  const d = S.doc;
  const x = R.snap(wx), y = R.snap(wy);
  switch (S.tool) {
    case 'select':
      if (hit) { S.sel = hit; const o = objOf(hit); S.drag = { type: 'move', hit, dx: wx - o.x, dy: wy - o.y, moved: false }; }
      else { S.sel = null; S.drag = { type: 'pan', x: e.clientX, y: e.clientY, panx: S.view.panx, pany: S.view.pany }; }
      renderSel(); break;
    case 'erase': if (hit) removeSel(hit); break;
    case 'pillar': d.pillars.push({ x, y }); startNew({ kind: 'pillar', i: d.pillars.length - 1 }, wx - x, wy - y); break;
    case 'spawn': d.spawns.push({ x, y }); startNew({ kind: 'spawn', i: d.spawns.length - 1 }, wx - x, wy - y); break;
    case 'prop': d.props.push({ sprite: S.propSprite, x, y, h: 0 }); startNew({ kind: 'prop', i: d.props.length - 1 }, wx - x, wy - y); break;
    case 'door': {
      const wall = wy < 0 ? 'yneg' : 'ypos';
      d.doors[wall].push(x);
      startNew({ kind: 'door', wall, i: d.doors[wall].length - 1 }, wx - x, 0);
      break;
    }
  }
  requestDraw();
}
function startNew(sel, dx, dy) {
  S.sel = sel;
  S.drag = { type: 'move', hit: sel, dx, dy, moved: true };
  changed();
}
function onMove(e) {
  if (!S || !S.doc) return;
  const [px, py] = evPos(e);
  const [wx, wy] = s2w(px, py);
  const inCanvas = e.target === S.cv;
  S.mouse = inCanvas || S.drag ? [wx, wy] : null;
  const dg = S.drag;
  if (dg && dg.type === 'pan') {
    const { s } = xf();
    S.view.panx = dg.panx - (e.clientX - dg.x) / s; S.view.pany = dg.pany - (e.clientY - dg.y) / s;
  } else if (dg && dg.type === 'isopan') {
    S.iso.pan = [dg.pan[0] + (e.clientX - dg.x) / S.iso.scale, dg.pan[1] + (e.clientY - dg.y) / S.iso.scale];
  } else if (dg && dg.type === 'resize') {
    const d = S.doc, hd = dg.handle;
    const hw = hd.includes('e') || hd.includes('w') ? R.clampHalf(Math.abs(wx), S.L) : d.hw;
    const hh = hd.includes('n') || hd.includes('s') ? R.clampHalf(Math.abs(wy), S.L) : d.hh;
    if (hw !== d.hw || hh !== d.hh) { d.hw = hw; d.hh = hh; dg.moved = true; liveChanged(); }
  } else if (dg && dg.type === 'move') {
    const sel = dg.hit, nx = R.snap(wx - dg.dx), ny = R.snap(wy - dg.dy);
    if (sel.kind === 'door') {
      if (S.doc.doors[sel.wall][sel.i] !== nx) { S.doc.doors[sel.wall][sel.i] = nx; dg.moved = true; liveChanged(); }
    } else {
      const o = S.doc[sel.kind + 's'][sel.i];
      if (o.x !== nx || o.y !== ny) { o.x = nx; o.y = ny; dg.moved = true; liveChanged(); }
    }
  } else if (inCanvas) {
    const hv = R.hitTest(S.doc, wx, wy, S.L);
    const hd = handleAt(px, py);
    S.cv.style.cursor = hd ? (hd === 'e' || hd === 'w' ? 'ew-resize' : hd === 'n' || hd === 's' ? 'ns-resize' : hd === 'ne' || hd === 'sw' ? 'nesw-resize' : 'nwse-resize')
      : S.space ? 'grab' : S.tool === 'select' ? (hv ? 'move' : 'default') : S.tool === 'erase' ? (hv ? 'pointer' : 'not-allowed') : 'crosshair';
    if (JSON.stringify(hv) !== JSON.stringify(S.hover)) S.hover = hv;
  }
  if (inCanvas || dg) { status(wx, wy); requestDraw(); }
}
let liveTimer = 0;
function liveChanged() {
  // cheap redraw now, full validation a moment later (reachability is a BFS over ~2500 points)
  requestDraw();
  clearTimeout(liveTimer);
  liveTimer = setTimeout(() => { if (S && S.drag) { S.local = R.validateRoom(S.doc, S.meta); S.reach = R.reachability(S.doc, S.L); renderIssues(); renderBar(); requestDraw(); } }, 60);
}
function onUp() {
  if (!S || !S.drag) return;
  const dg = S.drag;
  S.drag = null;
  if (dg.moved) { commit(); if (dg.type === 'resize') renderFields(); }
  requestDraw();
}
function onWheel(e) {
  e.preventDefault();
  const [px, py] = evPos(e);
  const [wx, wy] = s2w(px, py);
  const z = Math.min(8, Math.max(0.5, S.view.zoom * (e.deltaY < 0 ? 1.15 : 1 / 1.15)));
  S.view.zoom = z;
  // keep the point under the mouse
  const [nx, ny] = s2w(px, py);
  S.view.panx += wx - nx; S.view.pany += wy - ny;
  requestDraw();
}
function status(wx, wy) {
  if (!S.status) return;
  const t = TOOLS.find((k) => k.id === S.tool);
  const pos = wx != null ? `x ${R.snap(wx)}  y ${R.snap(wy)} E` : '';
  const hint = {
    select: 'click to select, drag to move (snaps to 8 E); drag the cyan handles to resize',
    pillar: 'click to place a 32×32 pillar', door: 'click near the -y or +y wall to allow a door there',
    prop: `click to place ${S.propSprite}`, spawn: 'click to place an enemy spawn point', erase: 'click an object to delete it',
  }[S.tool];
  S.status.textContent = `${t ? t.label : ''} · ${hint}   ${pos}`;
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
  if (mod && k === 'd') { e.preventDefault(); duplicateSel(); return; }
  if (mod || e.altKey) return;
  if (e.code === 'Space') { S.space = true; e.preventDefault(); return; }
  const tool = TOOLS.find((t) => t.key === k);
  if (tool) { setTool(tool.id); return; }
  const step = e.shiftKey ? 32 : 8;
  switch (e.key) {
    case 'Delete': case 'Backspace': if (S.sel) { e.preventDefault(); removeSel(S.sel); } break;
    case 'Escape': S.sel = null; S.focus = null; renderSel(); requestDraw(); break;
    case 'ArrowLeft': if (S.sel) { e.preventDefault(); nudge(-step, 0); } break;
    case 'ArrowRight': if (S.sel) { e.preventDefault(); nudge(step, 0); } break;
    case 'ArrowUp': if (S.sel) { e.preventDefault(); nudge(0, -step); } break;
    case 'ArrowDown': if (S.sel) { e.preventDefault(); nudge(0, step); } break;
    case 'g': case 'G': S.grid = !S.grid; requestDraw(); break;
    case '0': resetView(); break;
    case '+': case '=': S.view.zoom = Math.min(8, S.view.zoom * 1.25); requestDraw(); break;
    case '-': S.view.zoom = Math.max(0.5, S.view.zoom / 1.25); requestDraw(); break;
    case 'i': case 'I': S.iso.open = !S.iso.open; S.isoBox.classList.toggle('mp-closed', !S.iso.open); requestDraw(); break;
  }
}

// ------------------------------------------------------------------ isometric preview (draw_run.c)

function wallTexture(d) {
  const t = d.types[0];
  if (t === 'shop') return 'tex_wall_concrete_b';
  if (t === 'clinic') return 'tex_wall_facility_a';
  if (t === 'elite' || t === 'exit') return 'tex_wall_concrete_a';
  return 'tex_wall_brick_a';
}
function pattern(g, name) {
  for (const n of [name].concat(name.startsWith('tex_floor') ? ['tex_floor_asphalt_b', 'tex_floor_asphalt_c', 'tex_floor_concrete_a'] : ['tex_wall_brick_a', 'tex_wall_concrete_a'])) {
    const a = asset(n), im = image(a);
    if (im) return { pat: g.createPattern(im, 'repeat'), w: im.naturalWidth, h: im.naturalHeight };
  }
  return null;
}

function drawIso() {
  const g = S.isoCv.getContext('2d');
  g.setTransform(1, 0, 0, 1, 0, 0);
  g.imageSmoothingEnabled = false;
  g.fillStyle = C.outside; g.fillRect(0, 0, R.SCR_W, R.SCR_H);
  const d = S.doc;
  if (!d) return;
  const L = S.L, WT = 8, FAR = 16, NEAR = 5;
  // camera
  let zoom = R.GAME_ZOOM, cx = 0, cy = 0, off = [0, 0];
  if (S.iso.mode === 'entry') cy = d.hh - L.run_entry_in;
  if (S.iso.mode === 'fit') {
    const m1 = R.isoCamera(0, 0, 1);
    let x0 = Infinity, y0 = Infinity, x1 = -Infinity, y1 = -Infinity;
    for (const [x, y, hh] of [[-1, -1, FAR], [1, -1, FAR], [-1, 1, FAR], [1, 1, 0], [-1, -1, 0], [1, 1, NEAR]]) {
      const [sx, sy] = R.isoProject(m1, x * (d.hw + WT), y * (d.hh + WT), hh);
      x0 = Math.min(x0, sx); x1 = Math.max(x1, sx); y0 = Math.min(y0, sy); y1 = Math.max(y1, sy);
    }
    zoom = Math.min((R.SCR_W - 16) / (x1 - x0), (R.SCR_H - 40) / (y1 - y0));
    // screen = centre + zoom * (screen at zoom 1 - centre): put the box's middle in the middle
    off = [-zoom * ((x0 + x1) / 2 - R.SCR_W / 2), 8 - zoom * ((y0 + y1) / 2 - R.SCR_H / 2)];
  }
  off = [off[0] + S.iso.pan[0], off[1] + S.iso.pan[1]];
  const m = R.isoCamera(cx, cy, zoom);
  const sc = zoom / R.GAME_ZOOM;                       // sprites are 1:1 at the game's zoom
  const P = (x, y, hh) => { const [sx, sy] = R.isoProject(m, x, y, hh); return [sx + off[0], sy + off[1]]; };
  const planeXY = () => g.setTransform(m[0][0], -m[1][0], m[0][2], -m[1][2], R.SCR_W / 2 + m[0][3] + off[0], R.SCR_H / 2 - m[1][3] + off[1]);
  const poly = (pts, fill) => { g.beginPath(); pts.forEach(([x, y, hh], i) => { const [a, b] = P(x, y, hh); i ? g.lineTo(a, b) : g.moveTo(a, b); }); g.closePath(); g.fillStyle = fill; g.fill(); };
  const box = (x, y, w, dd, hh, col) => {
    const xa = x - w / 2, xb = x + w / 2, ya = y - dd / 2, yb = y + dd / 2;
    poly([[xa, yb, 0], [xb, yb, 0], [xb, yb, hh], [xa, yb, hh]], rgb(col, 1.0));   // +y face
    poly([[xb, ya, 0], [xb, yb, 0], [xb, yb, hh], [xb, ya, hh]], rgb(col, 0.72));  // +x face
    poly([[xa, ya, hh], [xb, ya, hh], [xb, yb, hh], [xa, yb, hh]], rgb(col, 1.3)); // top
  };
  const sprite = (name, x, y, hh) => {
    const npc = name.startsWith('npc_');
    const a = asset(name), im = image(a);
    if (!im) return false;
    const { cw, ch } = cellOf(a, im);
    const anc = Array.isArray(a.anchor) ? a.anchor : npc ? [32, 58] : [cw / 2, ch - 1];
    const lift = npc || hh > 0 ? 0 : cw / 4;
    const [sx, sy] = P(x, y, hh);
    g.drawImage(im, 0, 0, cw, ch, Math.round(sx - anc[0] * sc), Math.round(sy + (-(anc[1] + 1) + lift) * sc), Math.round(cw * sc), Math.round(ch * sc));
    return true;
  };

  // floor (the floor texture runs at 64 texels per 44 E, like A10)
  g.save();
  planeXY();
  const fl = pattern(g, 'tex_floor_asphalt_b');
  if (fl) { fl.pat.setTransform(new DOMMatrix().scale(44 / 64)); g.fillStyle = fl.pat; } else g.fillStyle = '#1d2238';
  g.fillRect(-d.hw, -d.hh, 2 * d.hw, 2 * d.hh);
  if (!fl) {
    g.strokeStyle = 'rgba(62,242,255,0.12)'; g.lineWidth = 0.6;
    for (let x = -d.hw; x <= d.hw; x += 40) { g.beginPath(); g.moveTo(x, -d.hh); g.lineTo(x, d.hh); g.stroke(); }
    for (let y = -d.hh; y <= d.hh; y += 40) { g.beginPath(); g.moveTo(-d.hw, y); g.lineTo(d.hw, y); g.stroke(); }
  }
  // door thresholds (open) on the floor
  const pulse = 0.6 + 0.4 * Math.sin(performance.now() / 1000 * 9);
  if (!S.iso.locked) for (const wall of ['yneg', 'ypos']) for (const x of d.doors[wall]) {
    const y = wall === 'yneg' ? -d.hh - WT : d.hh;
    g.fillStyle = `rgba(40,230,255,${(0.78 * pulse).toFixed(2)})`; g.fillRect(x - L.run_door_half, y, 2 * L.run_door_half, WT);
  }
  if (S.iso.markers) {
    g.lineWidth = 2;
    for (const s of d.spawns) { g.strokeStyle = 'rgba(255,75,92,0.9)'; g.beginPath(); g.moveTo(s.x - 6, s.y - 6); g.lineTo(s.x + 6, s.y + 6); g.moveTo(s.x + 6, s.y - 6); g.lineTo(s.x - 6, s.y + 6); g.stroke(); }
    const e = R.entrySpots(d, L)[0];
    g.strokeStyle = 'rgba(255,176,46,0.9)'; g.beginPath(); g.arc(e.x, e.y, R.BODY, 0, Math.PI * 2); g.stroke();
  }
  g.restore();

  // wall segments of a y wall (between the door gaps)
  const segs = (wall) => {
    const xs = d.doors[wall].slice().sort((a, b) => a - b), out = [];
    let x = -d.hw - WT;
    for (let i = 0; i <= xs.length; i++) {
      const end = i < xs.length ? xs[i] - L.run_door_half : d.hw + WT;
      if (end > x) out.push([x, end]);
      if (i < xs.length) x = Math.max(x, xs[i] + L.run_door_half);
    }
    return out;
  };
  // far walls (-y and -x), textured on the room-facing faces
  for (const [a, b] of segs('yneg')) box((a + b) / 2, -d.hh - WT / 2, b - a, WT, FAR, C.wall);
  box(-d.hw - WT / 2, 0, WT, 2 * d.hh, FAR, C.wall);
  const wt = pattern(g, wallTexture(d));
  if (wt) {
    const k = 44 / 64;
    const pm = new DOMMatrix([k, 0, 0, -k, 0, wt.h * k]);
    // -y wall face (x, h) at y = -hh
    g.save();
    g.setTransform(m[0][0], -m[1][0], m[0][1], -m[1][1], R.SCR_W / 2 + m[0][2] * -d.hh + m[0][3] + off[0], R.SCR_H / 2 - (m[1][2] * -d.hh + m[1][3]) + off[1]);
    wt.pat.setTransform(pm); g.fillStyle = wt.pat;
    for (const [a, b] of segs('yneg')) { const x0 = Math.max(a, -d.hw), x1 = Math.min(b, d.hw); if (x1 > x0) { g.fillRect(x0, 0, x1 - x0, FAR); g.fillStyle = 'rgba(0,0,0,0.2)'; g.fillRect(x0, 0, x1 - x0, FAR); g.fillStyle = wt.pat; } }
    g.restore();
    // -x wall face (y, h) at x = -hw
    g.save();
    g.setTransform(m[0][2], -m[1][2], m[0][1], -m[1][1], R.SCR_W / 2 + m[0][0] * -d.hw + m[0][3] + off[0], R.SCR_H / 2 - (m[1][0] * -d.hw + m[1][3]) + off[1]);
    wt.pat.setTransform(pm); g.fillStyle = wt.pat;
    g.fillRect(-d.hh, 0, 2 * d.hh, FAR);
    g.fillStyle = 'rgba(0,0,0,0.4)'; g.fillRect(-d.hh, 0, 2 * d.hh, FAR);
    g.restore();
  }
  // neon strips on top of the far walls
  g.lineWidth = Math.max(1, 2 * sc);
  g.strokeStyle = C.pink; g.beginPath(); g.moveTo(...P(-d.hw - WT, -d.hh - WT + 1, FAR + 0.3)); g.lineTo(...P(d.hw + WT, -d.hh - WT + 1, FAR + 0.3)); g.stroke();
  g.strokeStyle = C.cyan; g.beginPath(); g.moveTo(...P(-d.hw - WT + 1, -d.hh - WT, FAR + 0.3)); g.lineTo(...P(-d.hw - WT + 1, d.hh + WT, FAR + 0.3)); g.stroke();
  g.lineWidth = 1;

  // objects, far to near
  const items = [];
  const add = (x, y, fn) => items.push({ z: R.isoDepth(m, x, y, 0), fn });
  if (S.iso.locked) for (const wall of ['yneg', 'ypos']) for (const x of d.doors[wall]) {
    const y = wall === 'yneg' ? -d.hh - WT / 2 : d.hh + WT / 2;
    add(x, y, () => box(x, y, 2 * L.run_door_half, 2, wall === 'yneg' ? 12 : 4, [255, 50, 60]));
  }
  d.pillars.forEach((p) => {
    const ok = K_STACK.every((n) => asset(n) && image(asset(n)));
    if (!ok) { add(p.x, p.y, () => box(p.x, p.y, 2 * L.run_pillar_half, 2 * L.run_pillar_half, 34, C.pillar)); return; }
    K_STACK.forEach((n, k) => { const x = p.x + K_OFF[k][0], y = p.y + K_OFF[k][1]; add(x, y, () => sprite(n, x, y, 0)); });
  });
  d.props.forEach((p) => add(p.x, p.y, () => { if (!sprite(p.sprite, p.x, p.y, p.h)) box(p.x, p.y, 12, 12, 12, [255, 62, 165]); }));
  items.sort((a, b) => a.z - b.z).forEach((it) => it.fn());

  // near walls (+y and +x), low so the player stays visible
  for (const [a, b] of segs('ypos')) box((a + b) / 2, d.hh + WT / 2, b - a, WT, NEAR, C.wall);
  box(d.hw + WT / 2, 0, WT, 2 * d.hh, NEAR, C.wall);

  // HUD-ish label
  g.setTransform(1, 0, 0, 1, 0, 0);
  g.fillStyle = '#ff3cc8'; g.font = '8px monospace';
  g.fillText(`${d.name.toUpperCase()}  ${(d.types[0] || '').toUpperCase()}  T${d.tier_min}-${d.tier_max}`, 6, 11);
  if (S.iso.mode !== 'fit') { g.fillStyle = 'rgba(255,255,255,0.35)'; g.fillText('zoom 1.45 = game', 6, R.SCR_H - 6); }
  if (!S.iso.locked && d.doors.yneg.length + d.doors.ypos.length) requestDrawSoon();
}
let soon = 0;
// the open door thresholds pulse like in the game: only the preview is redrawn, and only while visible
function requestDrawSoon() {
  if (!soon) soon = setTimeout(() => { soon = 0; if (S && S.iso.open && S.root.offsetParent !== null) drawIso(); }, 120);
}
