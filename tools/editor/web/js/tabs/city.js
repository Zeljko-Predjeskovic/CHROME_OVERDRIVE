// CITY (docs/CITY_SPEC.md C5-C11, C33-C35; 8.6 C90-C99): the district editor for the 160 x 160 tile
// open city. Ground painting (brush, rect, line, fill), building boxes, entities of every kind with a
// property panel per kind, life lanes, layers and a day/night preview, an isometric preview of the
// area under the cursor at the PSP's 480 x 272, live validation (lib/city_model.js, the C11 mirror)
// and the server check on save. The ground is drawn once into a 160 x 160 offscreen canvas (one pixel
// per tile) and only the changed region is redrawn, so the 25 600 tiles cost one drawImage per frame.
import { History } from '../lib/history.js';
import * as C from '../lib/city_model.js';
import { isoCamera, isoProject, isoDepth, SCR_W, SCR_H, GAME_ZOOM } from '../lib/room_model.js';
import { h, ensureCss, isTyping, clone, select, field, issueRows, issueBadge, loadAssets, imageCache, FACTION_COLOR } from '../ui/city_ui.js';

const KIND = 'city';
const TOOLS = [
  { id: 'select', key: 'v', icon: '⬚', label: 'SEL' },
  { id: 'brush', key: 'b', icon: '✎', label: 'BRUSH' },
  { id: 'rect', key: 'r', icon: '▭', label: 'RECT' },
  { id: 'line', key: 'l', icon: '╱', label: 'LINE' },
  { id: 'fill', key: 'f', icon: '◧', label: 'FILL' },
  { sep: true },
  { id: 'building', key: 'u', icon: '▦', label: 'BLDG' },
  { id: 'entity', key: 'e', icon: '◆', label: 'ENTITY' },
  { id: 'lane', key: 'n', icon: '⤳', label: 'LANE' },
  { id: 'erase', key: 'x', icon: '⌫', label: 'ERASE' },
];
const PAINT = ['brush', 'rect', 'line', 'fill'];
const GROUND_COLOR = ['#05070f', '#2b2f45', '#5d6787', '#c9cedc', '#7a6aa6', '#3d3150', '#2f6b3a', '#173f7a'];
const KIND_COLOR = { npc: '#ff3ea5', entrance: '#3ef2ff', terminal: '#7dff8a', jobboard: '#ffb02e', vendor: '#ffd36b', camera: '#ff4b5c',
  door: '#c97bff', shard: '#9ef7ff', prop: '#8b93c0', spawn: '#ffffff' };
const KIND_SPRITE = { terminal: 'prop_terminal', jobboard: 'prop_jobboard', camera: 'prop_camera', door: 'prop_door_locked', shard: 'prop_shard' };
const STYLE_COLOR = [[86, 92, 140], [120, 80, 110], [70, 110, 120], [130, 110, 80], [90, 90, 100], [60, 80, 130], [120, 70, 70], [80, 120, 90]];
const ROOF_COLOR = [[50, 54, 80], [90, 60, 70], [40, 70, 70], [110, 100, 80]];
const TEX_E = 32;                 // E covered by one ground texture image (C33; RENDER decides, see C96)
const FACADE_E = 48;              // E covered by one facade texture image across
const ISO_R = 22;                 // tiles drawn around the preview centre
const DIRS = ['0 → +x', '1 ↘', '2 ↓ +y', '3 ↙', '4 ← −x', '5 ↖', '6 ↑ −y', '7 ↗'];

let S = null;

export default { id: 'city', title: 'CITY', mount, unmount, open: openArgs, beforeLeave, get dirty() { return dirty(); } };

// ------------------------------------------------------------------ mount

async function mount(root, ctx, args) {
  ensureCss();
  const meta = ctx.meta || {};
  S = {
    root, ctx, api: ctx.api, meta, names: [], name: null, doc: null, g: null, hist: null, saved: null,
    sel: null, hover: null, tool: 'brush', ground: C.CG.SIDEWALK, brush: 0, entKind: 'npc', laneKind: 'walk', laneEdit: -1,
    local: [], server: null, focus: null, view: { zoom: 1, panx: 0, pany: 0 }, drag: null, space: false,
    layers: { ground: true, buildings: true, entities: true, lanes: true, reach: false, labels: true },
    minute: 12 * 60, pin: null, isoOpen: true, missing501: null, listeners: [], raf: 0, reach: null,
    assets: new Map(), lore: null,
  };
  S.cache = imageCache(S.api, S.assets, () => requestDraw());
  root.innerHTML = '';
  root.append(build());
  S.base = document.createElement('canvas'); S.base.width = C.TW; S.base.height = C.TH;
  S.baseCtx = S.base.getContext('2d');
  S.img = S.baseCtx.createImageData(C.TW, C.TH);
  S.reachCv = document.createElement('canvas'); S.reachCv.width = C.GW; S.reachCv.height = C.GH;
  on(document, 'keydown', onKey);
  on(document, 'keyup', (e) => { if (e.code === 'Space') S.space = false; });
  on(window, 'mouseup', onUp);
  on(window, 'mousemove', onMove);
  S.ro = new ResizeObserver(() => requestDraw());
  S.ro.observe(S.stage);
  loadAssets(S.api).then((m) => { if (!S) return; S.cache.assets = S.assets = m; changed(true); });
  S.api.dataGet('lore').then((l) => { if (S) S.lore = l && l.lore; }).catch(() => {});
  await refreshList();
  const want = args && args.name;
  if (S && S.names.length) await open(want && S.names.includes(want) ? want : S.names[0]);
  else changed(true);
  if (args) openArgs(args);
}
function unmount() {
  if (!S) return;
  for (const [t, ev, fn] of S.listeners) t.removeEventListener(ev, fn);
  if (S.ro) S.ro.disconnect();
  cancelAnimationFrame(S.raf);
  S = null;
}
function on(t, ev, fn) { t.addEventListener(ev, fn); S.listeners.push([t, ev, fn]); }
/** ctx.open('city', {name?, entity?}) selects a district and an entity */
async function openArgs(args) {
  if (!S || !args) return;
  if (args.name && args.name !== S.name && S.names.includes(args.name)) await open(args.name);
  if (args.entity && S.doc) {
    const i = S.doc.entities.findIndex((e) => e.id === args.entity);
    if (i >= 0) { S.sel = { kind: 'ent', i }; centerOn(S.doc.entities[i].x, S.doc.entities[i].y); renderSel(); requestDraw(); }
  }
}
function beforeLeave() { return true; }        // unsaved work survives a tab switch (D84)

function build() {
  S.list = h('ul', { class: 'mp-list' });
  S.mini = h('canvas', { width: C.TW, height: C.TH, title: 'Click or drag to move the view' });
  S.mini.addEventListener('mousedown', (e) => { S.drag = { mode: 'mini' }; miniPan(e); });
  const side = h('aside', { class: 'mp-side' },
    h('div', { class: 'mp-side-head' },
      h('h3', {}, 'Districts ', h('small', {}, 'data/city')),
      h('div', { class: 'mp-side-btns' },
        h('button', { class: 'mp-btn', title: 'New district', onclick: cmdNew }, 'New'),
        h('button', { class: 'mp-btn', title: 'Duplicate the open district', onclick: cmdDuplicate }, 'Dup'),
        h('button', { class: 'mp-btn', title: 'Reload from disk', onclick: () => S.name && open(S.name, true) }, 'Load'),
        h('button', { class: 'mp-btn mp-danger', title: 'Delete the open district', onclick: cmdDelete }, 'Del'))),
    S.list,
    h('div', { class: 'ct-mini' }, h('h3', {}, 'Minimap'), S.mini));

  S.toolBtns = {};
  S.groundBtns = [];
  const tools = h('div', { class: 'mp-tools' },
    TOOLS.map((t) => {
      if (t.sep) return h('div', { class: 'mp-tool-sep' });
      const b = h('button', { class: 'mp-tool', title: `${t.label} (${t.key.toUpperCase()})`, onclick: () => setTool(t.id) },
        h('i', {}, t.key.toUpperCase()), h('b', {}, t.icon), t.label);
      S.toolBtns[t.id] = b;
      return b;
    }),
    h('div', { class: 'mp-tool-sep' }),
    h('div', { class: 'ct-swatch-row' }, C.GROUND_NAMES.map((n, i) => {
      const b = h('div', { class: 'mp-swatch', title: `${n} '${C.GROUND_CHARS[i]}' (Shift+${i + 1})`, style: `background:${GROUND_COLOR[i]}`, onclick: () => setGround(i) }, `${i + 1} ${n.slice(0, 5)}`);
      S.groundBtns.push(b);
      return b;
    })),
    S.brushEl = h('div', { class: 'ct-brush', title: 'Brush size: [ and ]' }, ''),
    h('div', { class: 'mp-tool-sep' }),
    h('button', { class: 'mp-tool', title: 'Fit view (0)', onclick: resetView }, h('i', {}, '0'), h('b', {}, '⤢'), 'FIT'));

  S.title = h('span', { class: 'mp-title' }, '—');
  S.dirtyEl = h('span', { class: 'mp-dirty' });
  S.undoBtn = h('button', { class: 'mp-btn', title: 'Undo (Ctrl+Z)', onclick: undo }, '↶');
  S.redoBtn = h('button', { class: 'mp-btn', title: 'Redo (Ctrl+Y / Ctrl+Shift+Z)', onclick: redo }, '↷');
  S.saveBtn = h('button', { class: 'mp-btn mp-primary', title: 'Save and check on the server (Ctrl+S)', onclick: save }, 'Save');
  S.summary = h('span');
  S.layerBtns = {};
  const layer = (k, label, key) => {
    const b = h('button', { class: 'mp-btn', title: `${label} layer${key ? ` (${key})` : ''}`, onclick: () => toggleLayer(k) }, label);
    S.layerBtns[k] = b;
    return b;
  };
  S.clock = h('input', { type: 'range', min: 0, max: 1439, step: 30, value: S.minute, title: 'Day/night preview: the clock (N toggles day / night)',
    oninput: (e) => { S.minute = +e.target.value; renderClock(); requestDraw(); } });
  S.clockText = h('span', { class: 'ct-small' });
  const bar = h('div', { class: 'mp-bar' }, S.title, S.dirtyEl,
    h('span', { class: 'ct-layers' }, layer('ground', 'ground'), layer('buildings', 'bldg'), layer('entities', 'ents'), layer('lanes', 'lanes'),
      layer('reach', 'reach', 'G'), layer('labels', 'ids')),
    h('span', { class: 'ct-clock' }, '☀', S.clock, '☾', S.clockText),
    h('span', { class: 'mp-grow' }), S.summary, S.undoBtn, S.redoBtn,
    h('button', { class: 'mp-btn', title: 'Check on the server without saving', onclick: serverCheck }, 'Check'), S.saveBtn);
  S.cv = h('canvas', { class: 'mp-canvas' });
  S.cv.addEventListener('mousedown', onDown);
  S.cv.addEventListener('dblclick', () => { if (S.tool === 'lane') endLane(); });
  S.cv.addEventListener('contextmenu', (e) => e.preventDefault());
  S.cv.addEventListener('wheel', onWheel, { passive: false });
  S.cv.addEventListener('mouseleave', () => { S.hover = null; status(); requestDraw(); });
  S.stage = h('div', { class: 'mp-stage' }, S.cv);
  S.status = h('div', { class: 'mp-status' }, ' ');
  S.iso = h('canvas', { class: 'ct-iso', width: SCR_W, height: SCR_H });
  S.isoInfo = h('div', { class: 'mp-hint' });
  S.pinBtn = h('button', { class: 'mp-btn', title: 'Keep the preview where it is (P); off = it follows the cursor', onclick: togglePin }, 'Pin (P)');
  S.preview = h('div', { class: 'mp-preview' }, S.iso,
    h('div', { class: 'mp-preview-side' },
      h('button', { class: 'mp-btn', onclick: () => { S.isoOpen = !S.isoOpen; S.preview.classList.toggle('mp-closed', !S.isoOpen); requestDraw(); } }, 'PSP preview'),
      h('div', { class: 'mp-hint' }, '480 × 272, the game camera (yaw 45°, pitch 30°, zoom 1.45) around the cursor.'),
      S.pinBtn, S.isoInfo));
  const main = h('main', { class: 'mp-main' }, bar, S.stage, S.status, S.preview);

  S.fields = h('div');
  S.selBox = h('div');
  S.kindBox = h('div', { class: 'ct-kinds' });
  S.issues = h('ul', { class: 'mp-issues' });
  S.serverIssues = h('ul', { class: 'mp-issues' });
  S.flagList = h('datalist', { id: 'ct-city-flags' });
  const props = h('aside', { class: 'mp-props' }, S.flagList,
    h('h3', {}, 'District'), S.fields,
    h('h3', {}, 'Selection'), S.selBox,
    h('h3', {}, 'Entities ', h('small', {}, 'pick, then click the map (E)')), S.kindBox,
    h('h3', {}, 'Live check ', h('small', {}, 'JS mirror of C11')), S.issues,
    h('h3', {}, 'Server check ', h('small', {}, 'tools/mapgen/city.py')), S.serverIssues,
    h('h3', {}, 'Keys'),
    h('div', { class: 'mp-kbd' },
      h('b', {}, 'B'), ' brush ', h('b', {}, 'R'), ' rect (Shift: outline) ', h('b', {}, 'L'), ' line ', h('b', {}, 'F'), ' fill ', h('b', {}, '[ ]'), ' brush size', h('br'),
      h('b', {}, 'Shift+1-8'), ' ground; right button paints void', h('br'),
      h('b', {}, 'U'), ' building (drag) ', h('b', {}, 'E'), ' entity ', h('b', {}, 'N'), ' lane (click points, Enter/double-click ends) ', h('b', {}, 'X'), ' erase ', h('b', {}, 'V'), ' select / move / resize', h('br'),
      h('b', {}, 'G'), ' reach layer ', h('b', {}, 'Y'), ' day / night ', h('b', {}, 'P'), ' pin preview ', h('b', {}, 'Del'), ' delete ', h('b', {}, '←↑→↓'), ' nudge (Shift: fine) ', h('b', {}, 'Esc'), ' deselect', h('br'),
      h('b', {}, 'Ctrl+Z'), ' undo ', h('b', {}, 'Ctrl+Y'), ' redo ', h('b', {}, 'Ctrl+S'), ' save ', h('b', {}, 'wheel'), ' zoom ', h('b', {}, 'Space / middle drag'), ' pan ', h('b', {}, '0'), ' fit', h('br'),
      'Digits 1-9 still switch tabs.'));
  buildKinds();
  setTimeout(() => { if (S) { setTool('brush'); setGround(C.CG.SIDEWALK); renderLayers(); renderClock(); } });
  return (S.rootEl = h('div', { class: 'mp ct ct-city', tabindex: '-1' }, side, tools, main, props));
}

function kinds() { return (S.meta.city && S.meta.city.ent_kinds) || C.ENT_KINDS; }
function buildKinds() {
  S.kindBox.innerHTML = '';
  for (const k of kinds()) {
    S.kindBox.append(h('button', { class: `mp-btn${k === S.entKind ? ' mp-on' : ''}`, onclick: () => { S.entKind = k; buildKinds(); setTool('entity'); } },
      h('i', { style: `background:${KIND_COLOR[k] || '#888'}` }), k));
  }
  S.kindBox.append(h('label', { class: 'mp-field', style: 'grid-column:1/-1' }, h('span', {}, 'new lanes'),
    select(C.LANE_KINDS, S.laneKind, (v) => { S.laneKind = v; })));
}

// ------------------------------------------------------------------ list and files

async function refreshList() {
  S.missing501 = null;
  try { S.names = ((await S.api.mapList(KIND)) || []).slice().sort(); }
  catch (e) {
    S.names = [];
    if (/ 501 /.test(e.message)) S.missing501 = 'tools/mapgen/city.py is not there yet (CORE writes it): districts cannot be listed, checked or saved. You can still draw a new one here.';
    else S.ctx.toast(`Could not list districts: ${e.message}`, 'error');
  }
  renderList();
}
function renderList() {
  S.list.innerHTML = '';
  if (S.missing501) S.list.append(h('li', { class: 'mp-empty' }, S.missing501));
  else if (!S.names.length) S.list.append(h('li', { class: 'mp-empty' }, 'No districts yet: New'));
  for (const n of S.names) {
    const li = h('li', { class: n === S.name ? 'on' : '', onclick: () => n !== S.name && open(n) }, n);
    if (n === S.name) li.append(h('span', { class: 'mp-badge' }, issueBadge(S.local)));
    S.list.append(li);
  }
  if (S.name && !S.names.includes(S.name)) S.list.append(h('li', { class: 'on' }, S.name, h('span', { class: 'mp-badge warn' }, 'unsaved')));
}
function dirty() { return !!(S && S.doc && C.serializeCity(S.doc) !== S.saved); }
function leaveOk() { return !dirty() || confirm(`"${S.name}" has unsaved changes. Discard them?`); }
async function open(name, force = false) {
  if (!force && !leaveOk()) return;
  if (force && dirty() && !confirm('Reload from disk and lose the unsaved changes?')) return;
  try {
    const doc = C.normalizeCity(await S.api.mapGet(KIND, name));
    if (S) loadDoc(name, doc);
  } catch (e) { S.ctx.toast(`Could not open ${name}: ${e.message}`, 'error'); }
}
function loadDoc(name, doc, saved = true) {
  S.name = name; S.doc = doc; S.saved = saved ? C.serializeCity(doc) : null;
  S.g = C.groundCodes(doc);
  S.hist = new History(doc); S.sel = null; S.server = null; S.focus = null; S.laneEdit = -1;
  paintBase();
  resetView();
  changed(true);
}
function askName(msg, def) {
  const n = prompt(msg, def);
  if (n == null) return null;
  const v = n.trim();
  if (!C.ID_RE.test(v)) { S.ctx.toast(`"${v}" is not a valid name: use a-z, 0-9 and _`, 'error'); return null; }
  if (S.names.includes(v)) { S.ctx.toast(`"${v}" exists already`, 'error'); return null; }
  return v;
}
async function cmdNew() {
  if (!leaveOk()) return;
  const n = askName('Name of the new district (a-z, 0-9, _):', C.uniqueId('district', S.names));
  if (!n) return;
  const d = C.newCity(n);
  // a starter: a plaza with a sidewalk ring, the hideout door and the spawn (C1, C2, C39)
  const g = C.groundCodes(d);
  C.paintRect(g, 70, 70, 90, 90, C.CG.SIDEWALK, true);
  C.paintRect(g, 74, 74, 86, 86, C.CG.PLAZA, true);
  C.setGround(d, g);
  d.buildings.push(C.newBuilding(72, 62, 8, 7));
  d.entities.push(Object.assign(C.newEntity('entrance', 'hideout_door', 76 * 16 + 8, 70 * 16 + 8), { target: 'hideout' }),
    C.newEntity('spawn', 'spawn', 76 * 16 + 8, 72 * 16 + 8));
  for (const e of d.entities) { delete e.a; delete e.b; }
  loadDoc(n, d, false);
  if (!S.missing501) await save();
}
async function cmdDuplicate() {
  if (!S.doc) return;
  const n = askName('Name of the copy:', C.uniqueId(S.name + '_2', S.names));
  if (!n) return;
  const d = clone(S.doc);
  if ('name' in d) d.name = n;
  loadDoc(n, d, false);
  if (!S.missing501) await save();
}
async function cmdDelete() {
  if (!S.name) return;
  if (!confirm(`Delete the district "${S.name}"? (The server moves the file to data/.trash/city.)`)) return;
  const old = S.name;
  if (S.names.includes(old)) {
    try { await S.api.mapDelete(KIND, old); } catch (e) { S.ctx.toast(`Could not delete ${old}: ${e.message}`, 'error'); return; }
  }
  S.doc = null; S.name = null; S.saved = null;
  await refreshList();
  if (S.names.length) await open(S.names[0]); else changed(true);
  S.ctx.toast(`Deleted ${old}`, 'info');
}
async function save() {
  if (!S.doc) return;
  syncGround();
  const doc = C.normalizeCity(S.doc);
  try {
    const res = await S.api.mapPut(KIND, S.name, doc);
    S.saved = C.serializeCity(doc);
    showServer(res && res.issues);
    const e = (S.server || []).filter((i) => i.level === 'error').length;
    S.ctx.toast(`Saved ${S.name}${e ? ` with ${e} error(s): make data will refuse it` : ''}`, e ? 'warn' : 'info');
    if (!S.names.includes(S.name)) await refreshList();
  } catch (err) { S.ctx.toast(`Save failed: ${err.message}`, 'error'); }
  renderBar(); renderList();
}
async function serverCheck() {
  if (!S.doc) return;
  syncGround();
  try { showServer(await S.api.mapCheck(KIND, C.normalizeCity(S.doc))); } catch (e) { S.ctx.toast(`Check failed: ${e.message}`, 'error'); }
}
function showServer(list) { S.server = Array.isArray(list) ? list : []; renderIssues(); }

// ------------------------------------------------------------------ edits

function syncGround() { if (S.doc && S.g) C.setGround(S.doc, S.g); }
function commit() {
  if (!S.doc) return;
  syncGround();
  if (JSON.stringify(S.doc) !== JSON.stringify(S.hist.now)) S.hist.push(S.doc);
  changed();
}
function edit(fn) { if (!S.doc) return; fn(S.doc); commit(); }
function metaForCheck() {
  const sprites = S.assets && S.assets.size ? [...S.assets.keys()] : undefined;
  return Object.assign({}, S.meta, { sprites, dialogue_ids: S.meta.dialogue_files && S.meta.dialogue_files.length ? S.meta.dialogue_ids : undefined });
}
function validate() {
  S.local = S.doc ? C.validateCity(S.doc, metaForCheck()) : [];
  S.reach = null;
  if (S.layers.reach && S.doc) computeReach();
}
function changed(fields = false) {
  validate();
  if (fields) renderFields();
  renderSel(); renderIssues(); renderBar(); renderList(); requestDraw();
}
let liveTimer = 0;
function liveChanged() {
  requestDraw();
  clearTimeout(liveTimer);
  liveTimer = setTimeout(() => { if (S && S.doc) { validate(); renderIssues(); renderBar(); requestDraw(); } }, 120);
}
function reload(d) {
  S.doc = C.normalizeCity(d);
  S.g = C.groundCodes(S.doc);
  paintBase();
  S.sel = validSel(S.sel);
  changed(true);
}
function undo() { const d = S.hist && S.hist.undo(); if (d) reload(d); }
function redo() { const d = S.hist && S.hist.redo(); if (d) reload(d); }
function validSel(sel) {
  if (!sel || !S.doc) return null;
  const d = S.doc;
  if (sel.kind === 'ent') return sel.i < d.entities.length ? sel : null;
  if (sel.kind === 'bld') return sel.i < d.buildings.length ? sel : null;
  if (sel.kind === 'lane') return sel.i < d.lanes.length ? (sel.k == null || sel.k < (d.lanes[sel.i].points || []).length ? sel : { kind: 'lane', i: sel.i }) : null;
  return null;
}
function removeSel(sel) {
  sel = validSel(sel);
  if (!sel) return;
  edit((d) => {
    if (sel.kind === 'ent') d.entities.splice(sel.i, 1);
    if (sel.kind === 'bld') d.buildings.splice(sel.i, 1);
    if (sel.kind === 'lane' && sel.k != null && d.lanes[sel.i].points.length > 2) d.lanes[sel.i].points.splice(sel.k, 1);
    else if (sel.kind === 'lane') d.lanes.splice(sel.i, 1);
  });
  S.sel = sel.kind === 'lane' && sel.k != null && S.doc.lanes[sel.i] ? { kind: 'lane', i: sel.i } : null;
  if (sel.kind === 'lane' && sel.k == null) S.laneEdit = -1;
  changed();
}
function nudge(dx, dy, fine) {
  const sel = validSel(S.sel);
  if (!sel) return;
  edit((d) => {
    if (sel.kind === 'ent') { const e = d.entities[sel.i], st = fine ? 1 : C.GRID; e.x += dx * st; e.y += dy * st; }
    if (sel.kind === 'bld') { const b = d.buildings[sel.i]; b.x += dx; b.y += dy; }
    if (sel.kind === 'lane') {
      const pts = d.lanes[sel.i].points, st = fine ? 1 : C.GRID;
      for (const [k, p] of pts.entries()) if (sel.k == null || sel.k === k) { p[0] += dx * st; p[1] += dy * st; }
    }
  });
}
/** sets entity field k (an empty value removes optional fields); a new key goes to its canonical place */
function setEnt(i, k, v) {
  edit((d) => {
    const e = d.entities[i];
    if (v === undefined || v === '' || v === null) { delete e[k]; return; }
    const isNew = !(k in e);
    e[k] = v;
    if (isNew) d.entities[i] = C.ordered(e, C.ENT_KEYS);
  });
}
function renameEnt(i, id) {
  const d = S.doc, old = d.entities[i].id;
  if (id === old) return;
  if (!C.ID_RE.test(id)) { S.ctx.toast(`"${id}" is not a valid id: a-z, 0-9, _`, 'error'); renderSel(); return; }
  if (d.entities.some((e) => e.id === id)) { S.ctx.toast(`"${id}" is used already`, 'error'); renderSel(); return; }
  let n = 0;
  edit((x) => {
    x.entities[i].id = id;
    for (const e of x.entities) if (e.target === `warp:${old}`) { e.target = `warp:${id}`; n++; }
  });
  S.ctx.toast(`Renamed ${old} → ${id}${n ? ` (${n} warp target${n > 1 ? 's' : ''} follow)` : ''}. Jobs and dialogues that name "${old}" do not follow.`, 'info');
}

// ------------------------------------------------------------------ panels

function renderBar() {
  S.title.textContent = S.name || '—';
  const dt = dirty() || (S.doc && S.saved == null);
  S.dirtyEl.textContent = dt ? '● unsaved' : '';
  S.ctx.setDirty && S.ctx.setDirty(dt);
  S.undoBtn.disabled = !(S.hist && S.hist.canUndo);
  S.redoBtn.disabled = !(S.hist && S.hist.canRedo);
  S.saveBtn.disabled = !S.doc;
  const e = S.local.filter((i) => i.level === 'error').length, w = S.local.length - e;
  S.summary.innerHTML = '';
  if (S.doc) S.summary.append(h('span', { class: `mp-badge ${e ? 'error' : w ? 'warn' : 'ok'}` }, e ? `${e} error${e > 1 ? 's' : ''}` : w ? `${w} warning${w > 1 ? 's' : ''}` : 'valid'));
}
function renderLayers() {
  for (const [k, b] of Object.entries(S.layerBtns)) b.classList.toggle('mp-on', !!S.layers[k]);
}
function toggleLayer(k) {
  S.layers[k] = !S.layers[k];
  if (k === 'reach' && S.layers.reach && S.doc) computeReach();
  renderLayers(); requestDraw();
}
function renderClock() {
  const hh = Math.floor(S.minute / 60), mm = S.minute % 60;
  S.clockText.textContent = `${String(hh).padStart(2, '0')}:${String(mm).padStart(2, '0')} ${C.isNight(S.minute) ? 'night' : 'day'}`;
  S.clock.value = S.minute;
}
function renderFields() {
  const f = S.fields;
  f.innerHTML = '';
  if (!S.doc) { f.append(h('div', { class: 'mp-hint' }, 'Open or create a district.')); return; }
  const d = S.doc, L = Object.assign({}, C.DEFAULT_LIMITS, S.meta.city && S.meta.city.limits);
  f.append(field('name', h('b', {}, d.name ?? S.name)));
  f.append(h('label', {}, h('div', { class: 'mp-hint' }, 'note for the team'),
    h('textarea', { value: d.note ?? '', onchange: (e) => edit((x) => { x.note = e.target.value; }) })));
  const n = C.summary(d);
  f.append(h('div', { class: 'mp-hint' }, `${d.buildings.length}/${L.blocks} buildings · ${d.entities.length}/${L.ents} entities · ${d.lanes.length}/${L.lanes} lanes`),
    h('div', { class: 'mp-hint' }, Object.entries(n).map(([k, v]) => `${v} ${k}`).join(' · ') || 'no entities'));
  S.flagList.innerHTML = '';
  for (const fl of S.meta.flags || []) S.flagList.append(h('option', { value: fl }), h('option', { value: '!' + fl }));
}

function numIn(v, onSet, attrs = {}) {
  return h('input', Object.assign({ type: 'number', value: v ?? '', onchange: (e) => onSet(e.target.value === '' ? undefined : Math.round(+e.target.value)) }, attrs));
}
function spriteOptions(prefixes) {
  const names = [...(S.assets ? S.assets.keys() : [])].filter((n) => prefixes.some((p) => n.startsWith(p)) && !/_[a-z]{1,2}$/.test(n.replace(/_s$/, '')));
  const set = new Set(names.concat(S.meta.props || []).filter((n) => prefixes.some((p) => n.startsWith(p))));
  return [...set].sort();
}
function renderSel() {
  const b = S.selBox;
  b.innerHTML = '';
  const sel = S.sel = validSel(S.sel);
  if (!S.doc || !sel) {
    b.append(h('div', { class: 'mp-sel mp-hint' }, 'Nothing selected. V selects; drag buildings, entities and lane points; drag a selected building\'s corner to resize.'));
    return;
  }
  const d = S.doc;
  const box = h('div', { class: 'mp-sel' });
  const del = h('button', { class: 'mp-btn mp-danger', onclick: () => removeSel(sel) }, 'Delete');
  if (sel.kind === 'bld') {
    const bl = d.buildings[sel.i];
    const set = (k) => (v) => edit((x) => { if (v === undefined) delete x.buildings[sel.i][k]; else x.buildings[sel.i][k] = v; });
    const signs = spriteOptions(['neon_sign_']);
    box.append(h('div', {}, `Building ${sel.i + 1}`),
      h('div', { class: 'mp-row2' }, field('x', numIn(bl.x, set('x'), { min: 0, max: C.TW - 1 })), field('y', numIn(bl.y, set('y'), { min: 0, max: C.TH - 1 }))),
      h('div', { class: 'mp-row2' }, field('w', numIn(bl.w, set('w'), { min: 1, max: C.TW })), field('h', numIn(bl.h, set('h'), { min: 1, max: C.TH }))),
      field('height', numIn(bl.height, set('height'), { min: 16, max: 240, step: 8 }), 'E, 16..240'),
      field('style', select([0, 1, 2, 3, 4, 5, 6, 7].map((i) => [i, `${i} tex_facade_${i}`]), bl.style, (v) => set('style')(+v)), 'facade texture set (C33)'),
      field('roof', select([0, 1, 2, 3], bl.roof, (v) => set('roof')(+v))),
      field('sign', select([['', '— none —'], ...signs.map((s) => [s, s])], bl.sign ?? '', (v) => edit((x) => {
        const o = x.buildings[sel.i];
        if (!v) delete o.sign; else { const isNew = !('sign' in o); o.sign = v; if (isNew) x.buildings[sel.i] = C.ordered(o, C.BUILDING_KEYS); }
      })), 'neon sign on the camera-facing facade (_off variant by day)'),
      h('div', { class: 'mp-hint' }, `${bl.w * 16} × ${bl.h * 16} E footprint. Drag the corner handles to resize.`));
  } else if (sel.kind === 'lane') {
    const ln = d.lanes[sel.i];
    box.append(h('div', {}, `Lane ${sel.i + 1}${S.laneEdit === sel.i ? ' (adding points: click, Enter ends)' : ''}`),
      field('kind', select(C.LANE_KINDS, ln.kind, (v) => edit((x) => { x.lanes[sel.i].kind = v; }))),
      h('label', { class: 'mp-field' }, h('span', {}, 'loop'), h('input', { type: 'checkbox', checked: !!ln.loop, onchange: (e) => edit((x) => { x.lanes[sel.i].loop = e.target.checked; }) })),
      h('div', { class: 'mp-hint' }, `${(ln.points || []).length}/${C.DEFAULT_LIMITS.lane_pts} points (E). Drive lanes are one-way along the points, on road.`),
      h('ol', { class: 'ct-pts' }, (ln.points || []).map((p, k) => h('li', { style: sel.k === k ? 'color:#fff' : '' }, `${p[0]}, ${p[1]} `,
        h('button', { class: 'mp-btn', title: 'select', onclick: () => { S.sel = { kind: 'lane', i: sel.i, k }; renderSel(); requestDraw(); } }, '◎'),
        h('button', { class: 'mp-btn mp-danger', title: 'delete point', onclick: () => removeSel({ kind: 'lane', i: sel.i, k }) }, '✕')))),
      h('button', { class: `mp-btn${S.laneEdit === sel.i ? ' mp-on' : ''}`, onclick: () => { S.laneEdit = sel.i; setTool('lane'); } }, 'Add points'));
  } else if (sel.kind === 'ent') {
    renderEntity(box, sel.i);
  }
  box.append(h('div', { style: 'margin-top:6px' }, del));
  b.append(box);
}

function renderEntity(box, i) {
  const d = S.doc, e = d.entities[i];
  const ids = d.entities.map((x) => x.id).filter((x) => x !== e.id);
  const facs = S.meta.factions || C.FACTIONS;
  const set = (k) => (v) => setEnt(i, k, v);
  box.append(h('div', {}, h('span', { style: `color:${KIND_COLOR[e.kind] || '#fff'}` }, '● '), `${e.kind} `, h('b', {}, e.id)),
    field('id', h('input', { type: 'text', value: e.id ?? '', onchange: (ev) => renameEnt(i, ev.target.value.trim()) })),
    h('div', { class: 'mp-row2' }, field('x', numIn(e.x, set('x'), { step: 8 })), field('y', numIn(e.y, set('y'), { step: 8 }))),
    field('dir', select(DIRS.map((t, k) => [k, t]), e.dir ?? 0, (v) => set('dir')(+v))));
  const t = C.parseTarget(e.target);
  const dialoguePicker = () => {
    const ids = S.meta.dialogue_ids || [];
    return h('div', {}, field('dialogue', select([['', '— none —'], ...ids.map((x) => [x, x])], e.dialogue ?? '', (v) => set('dialogue')(v || undefined))),
      h('div', { class: 'ct-row', style: 'justify-content:flex-end' },
        h('button', { class: 'ct-link', onclick: () => S.ctx.open('dialogue', { id: e.dialogue || e.id, speaker: e.id, create: !e.dialogue }) },
          e.dialogue ? `edit dialogue "${e.dialogue}" →` : `new dialogue "${e.id}" →`)));
  };
  const hours = () => {
    const hv = Array.isArray(e.hours) ? e.hours : null;
    return h('div', {},
      h('label', { class: 'mp-field', title: 'present from..to (24 = midnight; from > to wraps midnight)' }, h('span', {}, 'hours'),
        h('span', { class: 'ct-row' },
          h('input', { type: 'checkbox', checked: !!hv, onchange: (ev) => set('hours')(ev.target.checked ? [0, 24] : undefined) }),
          hv ? numIn(hv[0], (v) => set('hours')([v ?? 0, hv[1]]), { min: 0, max: 24, style: 'width:56px' }) : 'always',
          hv ? '–' : null,
          hv ? numIn(hv[1], (v) => set('hours')([hv[0], v ?? 24]), { min: 0, max: 24, style: 'width:56px' }) : null)));
  };
  const spriteField = (prefixes) => {
    const opts = spriteOptions(prefixes);
    return field('sprite', h('span', {}, h('input', { type: 'text', value: e.sprite ?? '', list: `ct-spr-${e.kind}`, onchange: (ev) => set('sprite')(ev.target.value.trim() || undefined) }),
      h('datalist', { id: `ct-spr-${e.kind}` }, opts.map((s) => h('option', { value: s })))));
  };
  switch (e.kind) {
    case 'npc':
      box.append(spriteField(['npc_']), dialoguePicker(),
        field('faction', select([['', '— none —'], ...facs.map((f) => [f, f])], e.faction ?? '', (v) => set('faction')(v || undefined), { style: `color:${FACTION_COLOR[e.faction] || '#fff'}` })),
        hours());
      break;
    case 'vendor':
      box.append(field('vendor', select(C.VENDOR_TYPES, t.arg ?? 'shop', (v) => set('target')(`vendor:${v}`))), spriteField(['npc_']), dialoguePicker(), hours());
      break;
    case 'entrance': {
      const types = (S.meta.city && S.meta.city.targets) || C.TARGET_TYPES;
      box.append(field('target', select(types, t.type, (v) => edit((x) => {
        const o = x.entities[i];
        o.target = v === 'vendor' ? 'vendor:shop' : v === 'warp' ? 'warp:' : v;
        if (v === 'run' || v === 'infil') { if (!('a' in o)) o.a = v === 'run' ? 1 : 0; if (v === 'infil' && !('b' in o)) o.b = 0; }
        if (v !== 'infil' && 'b' in o && v !== 'run') delete o.b;
        x.entities[i] = C.ordered(o, C.ENT_KEYS);
      }))));
      if (t.type === 'run') box.append(field('tier (a)', select(C.RUN_TIERS, e.a ?? 0, (v) => set('a')(+v))));
      if (t.type === 'infil') box.append(field('level (a)', select(C.INFIL_LEVELS, e.a ?? 0, (v) => set('a')(+v))),
        field('mission (b)', select(C.INFIL_MISSIONS.map((m, k) => [k, `${k} ${m}`]), e.b ?? 0, (v) => set('b')(+v))));
      if (t.type === 'vendor') box.append(field('vendor', select(C.VENDOR_TYPES, t.arg, (v) => set('target')(`vendor:${v}`))));
      if (t.type === 'warp') box.append(warpPicker(i, t, ids));
      if (t.type === 'run' || t.type === 'infil') box.append(h('div', { class: 'mp-hint' }, 'Jobs start here when their "at" names this id (JOBS tab).'));
      break;
    }
    case 'door':
      box.append(warpPicker(i, t, ids), field('RAM (a)', numIn(e.a, set('a'), { min: 0, max: 9 })));
      break;
    case 'terminal':
      box.append(field('RAM (a)', numIn(e.a, set('a'), { min: 0, max: 9 })), field('credits (b)', numIn(e.b, set('b'), { min: 0, step: 10 })),
        field('lore', loreSelect(e.lore, (v) => set('lore')(v)), 'optional lore line it shows'));
      break;
    case 'shard':
      box.append(field('lore (a)', loreSelect(e.a, (v) => set('a')(v ?? 0), false)));
      break;
    case 'prop':
      box.append(spriteField(['prop_', 'neon_sign_', 'billboard']),
        h('label', { class: 'mp-field', title: 'a billboard that flips when hacked (C30)' }, h('span', {}, 'hack'),
          h('input', { type: 'checkbox', checked: !!e.hack, onchange: (ev) => set('hack')(ev.target.checked ? true : undefined) })));
      break;
    case 'camera':
      box.append(h('div', { class: 'mp-hint' }, 'Hackable street camera (C30, C31): it sees along dir.'));
      break;
  }
  box.append(h('label', { class: 'mp-field', title: 'present only when the flag is set; !flag = only when not set' }, h('span', {}, 'flag'),
    h('input', { type: 'text', value: e.flag ?? '', list: 'ct-city-flags', placeholder: 'always', onchange: (ev) => set('flag')(ev.target.value.trim() || undefined) })));
  const present = C.presentAt(e.hours, Math.floor(S.minute / 60));
  if (!present) box.append(h('div', { class: 'mp-hint' }, `Not there at ${S.clockText.textContent} (hours).`));
}
function warpPicker(i, t, ids) {
  const opts = ids.slice().sort();
  return h('div', {}, field('warp to', select([['', '— pick —'], ...opts.map((x) => [x, x])], t.arg ?? '', (v) => setEnt(i, 'target', `warp:${v}`))),
    t.arg ? h('div', { class: 'ct-row', style: 'justify-content:flex-end' }, h('button', { class: 'ct-link', onclick: () => {
      const k = S.doc.entities.findIndex((x) => x.id === t.arg);
      if (k >= 0) { S.sel = { kind: 'ent', i: k }; centerOn(S.doc.entities[k].x, S.doc.entities[k].y); renderSel(); requestDraw(); }
    } }, `go to ${t.arg} →`)) : null);
}
function loreSelect(v, onSet, optional = true) {
  const n = Math.max(12, (S.lore || []).length);
  const opts = Array.from({ length: n }, (_, k) => [k, `${k}${S.lore && S.lore[k] ? ` · ${S.lore[k].slice(0, 26)}…` : ''}`]);
  return select(optional ? [['', '— none —'], ...opts] : opts, v ?? '', (x) => onSet(x === '' ? undefined : +x));
}

function renderIssues() {
  if (!S.doc) { S.issues.innerHTML = ''; S.serverIssues.innerHTML = ''; return; }
  issueRows(S.issues, S.local, focusIssue);
  issueRows(S.serverIssues, S.server, focusIssue, (i) => !!i.at, `tools/mapgen/city.py: no problems.`);
}
function focusIssue(i) {
  S.focus = { at: i.at, t0: performance.now() };
  const k = C.entityAt(S.doc, i.at[0], i.at[1], 4);
  if (k >= 0) S.sel = { kind: 'ent', i: k };
  else {
    const b = C.buildingAt(S.doc, Math.floor(i.at[0] / 16), Math.floor(i.at[1] / 16));
    if (b >= 0) S.sel = { kind: 'bld', i: b };
  }
  centerOn(i.at[0], i.at[1]);
  renderSel(); requestDraw();
}
function setTool(t) {
  S.tool = t;
  if (t !== 'lane') S.laneEdit = -1;
  for (const [id, b] of Object.entries(S.toolBtns)) b.classList.toggle('on', id === t);
  status(); renderSel(); requestDraw();
}
function setGround(code) {
  S.ground = code;
  S.groundBtns.forEach((b, i) => b.classList.toggle('on', i === code));
  if (!PAINT.includes(S.tool)) setTool('brush');
  renderBrush(); status();
}
function renderBrush() { if (S.brushEl) S.brushEl.textContent = `brush ${2 * S.brush + 1}×${2 * S.brush + 1}`; }
function togglePin() {
  S.pin = S.pin ? null : (S.hover ? S.hover.slice() : centreE());
  S.pinBtn.classList.toggle('mp-on', !!S.pin);
  requestDraw();
}

// ------------------------------------------------------------------ view

function xf() {
  const w = S.cv.clientWidth, hgt = S.cv.clientHeight;
  const s = Math.max(0.5, Math.min((w - 16) / C.TW, (hgt - 16) / C.TH)) * S.view.zoom;
  return { s, ox: w / 2 - (C.TW / 2 + S.view.panx) * s, oy: hgt / 2 - (C.TH / 2 + S.view.pany) * s };
}
const t2s = (tx, ty) => { const { s, ox, oy } = xf(); return [ox + tx * s, oy + ty * s]; };
const s2t = (px, py) => { const { s, ox, oy } = xf(); return [(px - ox) / s, (py - oy) / s]; };
const e2s = (x, y) => t2s(x / C.TILE, y / C.TILE);
function resetView() { if (!S) return; S.view = { zoom: 1, panx: 0, pany: 0 }; requestDraw(); }
function centerOn(x, y) {
  if (S.view.zoom < 3) S.view.zoom = 3;
  S.view.panx = x / C.TILE - C.TW / 2; S.view.pany = y / C.TILE - C.TH / 2;
}
function centreE() { const [tx, ty] = s2t(S.cv.clientWidth / 2, S.cv.clientHeight / 2); return [tx * C.TILE, ty * C.TILE]; }
function evPos(e) { const r = S.cv.getBoundingClientRect(); return [e.clientX - r.left, e.clientY - r.top]; }

function paintBase(x0 = 0, y0 = 0, x1 = C.TW - 1, y1 = C.TH - 1) {
  if (!S.g) return;
  const px = S.img.data;
  const rgb = GROUND_COLOR.map((c) => [parseInt(c.slice(1, 3), 16), parseInt(c.slice(3, 5), 16), parseInt(c.slice(5, 7), 16)]);
  for (let y = y0; y <= y1; y++) for (let x = x0; x <= x1; x++) {
    const code = S.g[y * C.TW + x], o = (y * C.TW + x) * 4;
    let c = rgb[code] || [255, 0, 255];
    if (code === C.CG.CROSSWALK && (x + y) & 1) c = [150, 156, 176];
    else if (code === C.CG.ROAD && ((x & 7) === 0 || (y & 7) === 0)) c = [c[0] + 6, c[1] + 6, c[2] + 10];
    px[o] = c[0]; px[o + 1] = c[1]; px[o + 2] = c[2]; px[o + 3] = 255;
  }
  S.baseCtx.putImageData(S.img, 0, 0, x0, y0, x1 - x0 + 1, y1 - y0 + 1);
}
function paintBox(b) { if (b && b.n) paintBase(b.x0, b.y0, b.x1, b.y1); }

function computeReach() {
  const sp = S.doc.entities.find((e) => e.kind === 'spawn');
  const res = C.reach(S.doc, sp ? [sp.x, sp.y] : null);
  const g = S.reachCv.getContext('2d');
  const img = g.createImageData(C.GW, C.GH);
  for (let k = 0; k < res.free.length; k++) {
    const o = k * 4;
    if (res.seen[k]) { img.data[o] = 62; img.data[o + 1] = 242; img.data[o + 2] = 255; img.data[o + 3] = 40; }
    else if (res.free[k]) { img.data[o] = 255; img.data[o + 1] = 60; img.data[o + 2] = 80; img.data[o + 3] = 150; }
  }
  g.putImageData(img, 0, 0);
  S.reach = res;
}

// ------------------------------------------------------------------ hit tests (screen pixels)

function entityHit(px, py) {
  const d = S.doc, { s } = xf();
  const r = Math.max(7, 6 * s / C.TILE);
  let best = -1, bd = Infinity;
  d.entities.forEach((e, i) => {
    const [a, b] = e2s(e.x, e.y), dd = Math.hypot(a - px, b - py);
    if (dd <= r && dd <= bd) { bd = dd; best = i; }
  });
  return best;
}
function lanePointHit(px, py) {
  const d = S.doc;
  for (let i = d.lanes.length - 1; i >= 0; i--) {
    const pts = d.lanes[i].points || [];
    for (let k = pts.length - 1; k >= 0; k--) { const [a, b] = e2s(pts[k][0], pts[k][1]); if (Math.hypot(a - px, b - py) <= 6) return { i, k }; }
  }
  return null;
}
function laneSegHit(px, py) {
  const d = S.doc;
  for (let i = d.lanes.length - 1; i >= 0; i--) {
    const pts = (d.lanes[i].points || []).map((p) => e2s(p[0], p[1]));
    const n = d.lanes[i].loop ? pts.length : pts.length - 1;
    for (let k = 0; k < n; k++) {
      const [ax, ay] = pts[k], [bx, by] = pts[(k + 1) % pts.length];
      const L2 = (bx - ax) ** 2 + (by - ay) ** 2 || 1;
      const t = Math.max(0, Math.min(1, ((px - ax) * (bx - ax) + (py - ay) * (by - ay)) / L2));
      if (Math.hypot(ax + t * (bx - ax) - px, ay + t * (by - ay) - py) <= 4) return { i, k };
    }
  }
  return null;
}
/** the resize handle of the selected building under the cursor: 'nw', 'ne', 'sw', 'se' */
function handleHit(px, py) {
  if (!S.sel || S.sel.kind !== 'bld') return null;
  const b = S.doc.buildings[S.sel.i];
  const corners = { nw: [b.x, b.y], ne: [b.x + b.w, b.y], sw: [b.x, b.y + b.h], se: [b.x + b.w, b.y + b.h] };
  for (const [k, [x, y]] of Object.entries(corners)) { const [a, c] = t2s(x, y); if (Math.abs(a - px) <= 6 && Math.abs(c - py) <= 6) return k; }
  return null;
}

// ------------------------------------------------------------------ mouse

function snapE(v, fine) { return fine ? Math.round(v) : Math.round(v / C.GRID) * C.GRID; }
function onDown(e) {
  if (!S.doc) return;
  S.rootEl.focus({ preventScroll: true });
  const [px, py] = evPos(e);
  const [tx, ty] = s2t(px, py);
  const ti = Math.floor(tx), tj = Math.floor(ty);
  const ex = tx * C.TILE, ey = ty * C.TILE;
  if (e.button === 1 || S.space || (e.button === 0 && e.altKey && !PAINT.includes(S.tool))) {
    e.preventDefault();
    S.drag = { mode: 'pan', px, py, panx: S.view.panx, pany: S.view.pany };
    return;
  }
  const right = e.button === 2;
  const code = right ? C.CG.VOID : S.ground;
  switch (S.tool) {
    case 'brush': {
      paintBox(C.paintBrush(S.g, ti, tj, S.brush, code));
      S.drag = { mode: 'brush', last: [ti, tj], code };
      liveChanged(); return;
    }
    case 'rect': case 'line': case 'building':
      S.drag = { mode: S.tool, from: [ti, tj], to: [ti, tj], code, outline: e.shiftKey };
      requestDraw(); return;
    case 'fill': {
      const b = C.floodFill(S.g, ti, tj, code);
      paintBox(b); commit();
      S.ctx.toast(`Filled ${b.n} tiles`, 'info');
      return;
    }
    case 'entity': {
      if (right) return;
      const id = C.uniqueId(S.entKind === 'spawn' ? 'spawn' : S.entKind, S.doc.entities.map((x) => x.id));
      const ent = C.newEntity(S.entKind, id, snapE(ex, e.shiftKey), snapE(ey, e.shiftKey));
      edit((d) => d.entities.push(ent));
      S.sel = { kind: 'ent', i: S.doc.entities.length - 1 };
      renderSel(); return;
    }
    case 'lane': {
      if (right) { endLane(); return; }
      const ptE = S.laneKind === 'drive' || (S.laneEdit >= 0 && S.doc.lanes[S.laneEdit] && S.doc.lanes[S.laneEdit].kind === 'drive')
        ? [ti * C.TILE + C.TILE / 2, tj * C.TILE + C.TILE / 2] : [snapE(ex), snapE(ey)];
      if (S.laneEdit >= 0 && S.doc.lanes[S.laneEdit]) {
        const max = (S.meta.city && S.meta.city.limits && S.meta.city.limits.lane_pts) || 16;
        if (S.doc.lanes[S.laneEdit].points.length >= max) { S.ctx.toast(`A lane has at most ${max} points`, 'warn'); return; }
        edit((d) => d.lanes[S.laneEdit].points.push(ptE));
      } else {
        edit((d) => d.lanes.push({ kind: S.laneKind, loop: false, points: [ptE] }));
        S.laneEdit = S.doc.lanes.length - 1;
      }
      S.sel = { kind: 'lane', i: S.laneEdit };
      renderSel(); return;
    }
    case 'erase': {
      const k = entityHit(px, py);
      if (k >= 0) { removeSel({ kind: 'ent', i: k }); return; }
      const lp = lanePointHit(px, py);
      if (lp) { removeSel({ kind: 'lane', i: lp.i, k: lp.k }); return; }
      const b = C.buildingAt(S.doc, ti, tj);
      if (b >= 0) removeSel({ kind: 'bld', i: b });
      return;
    }
    case 'select': {
      const hd = handleHit(px, py);
      if (hd) { S.drag = { mode: 'resize', corner: hd, i: S.sel.i, orig: clone(S.doc.buildings[S.sel.i]) }; return; }
      const k = entityHit(px, py);
      if (k >= 0) { S.sel = { kind: 'ent', i: k }; S.drag = { mode: 'move', from: [ex, ey], orig: clone(S.doc.entities[k]), fine: e.shiftKey }; renderSel(); requestDraw(); return; }
      const lp = lanePointHit(px, py);
      if (lp) { S.sel = { kind: 'lane', i: lp.i, k: lp.k }; S.drag = { mode: 'move', from: [ex, ey], orig: clone(S.doc.lanes[lp.i].points[lp.k]), fine: e.shiftKey }; renderSel(); requestDraw(); return; }
      const ls = laneSegHit(px, py);
      if (ls) {
        if (e.detail >= 2 && S.doc.lanes[ls.i].points.length < 16) {    // double-click on a segment inserts a point
          edit((d) => d.lanes[ls.i].points.splice(ls.k + 1, 0, [snapE(ex), snapE(ey)]));
          S.sel = { kind: 'lane', i: ls.i, k: ls.k + 1 };
        } else S.sel = { kind: 'lane', i: ls.i };
        renderSel(); requestDraw(); return;
      }
      const b = C.buildingAt(S.doc, ti, tj);
      if (b >= 0) { S.sel = { kind: 'bld', i: b }; S.drag = { mode: 'move', from: [tx, ty], orig: clone(S.doc.buildings[b]) }; renderSel(); requestDraw(); return; }
      S.sel = null; renderSel(); requestDraw();
    }
  }
}
function onMove(e) {
  if (!S || !S.doc) return;
  if (S.drag && S.drag.mode === 'mini') { miniPan(e); return; }
  const [px, py] = evPos(e);
  const [tx, ty] = s2t(px, py);
  const ti = Math.floor(tx), tj = Math.floor(ty);
  const inStage = e.target === S.cv;
  if (inStage) S.hover = [tx * C.TILE, ty * C.TILE];
  const dr = S.drag;
  if (!dr) { if (inStage) { status(); requestDraw(); } return; }
  switch (dr.mode) {
    case 'pan': { const { s } = xf(); S.view.panx = dr.panx - (px - dr.px) / s; S.view.pany = dr.pany - (py - dr.py) / s; requestDraw(); break; }
    case 'brush':
      if (dr.last[0] !== ti || dr.last[1] !== tj) { paintBox(C.paintLine(S.g, dr.last[0], dr.last[1], ti, tj, dr.code, S.brush)); dr.last = [ti, tj]; liveChanged(); }
      break;
    case 'rect': case 'line': case 'building': dr.to = [ti, tj]; dr.outline = e.shiftKey; requestDraw(); break;
    case 'move': {
      const sel = S.sel;
      if (sel.kind === 'bld') {
        const b = S.doc.buildings[sel.i];
        b.x = Math.max(0, Math.min(C.TW - b.w, dr.orig.x + Math.round(tx - dr.from[0])));
        b.y = Math.max(0, Math.min(C.TH - b.h, dr.orig.y + Math.round(ty - dr.from[1])));
      } else {
        const fine = e.shiftKey || dr.fine;
        const dx = tx * C.TILE - dr.from[0], dy = ty * C.TILE - dr.from[1];
        if (sel.kind === 'ent') {
          const en = S.doc.entities[sel.i];
          en.x = Math.max(0, Math.min(C.WE - 1, snapE(dr.orig.x + dx, fine)));
          en.y = Math.max(0, Math.min(C.HE - 1, snapE(dr.orig.y + dy, fine)));
        } else if (sel.kind === 'lane' && sel.k != null) {
          const lane = S.doc.lanes[sel.i], p = lane.points[sel.k];
          if (lane.kind === 'drive' && !fine) { p[0] = Math.floor((dr.orig[0] + dx) / C.TILE) * C.TILE + 8; p[1] = Math.floor((dr.orig[1] + dy) / C.TILE) * C.TILE + 8; }
          else { p[0] = snapE(dr.orig[0] + dx, fine); p[1] = snapE(dr.orig[1] + dy, fine); }
        }
      }
      dr.moved = true; liveChanged(); break;
    }
    case 'resize': {
      const b = S.doc.buildings[dr.i], o = dr.orig;
      let x0 = o.x, y0 = o.y, x1 = o.x + o.w, y1 = o.y + o.h;
      const rx = Math.max(0, Math.min(C.TW, Math.round(tx))), ry = Math.max(0, Math.min(C.TH, Math.round(ty)));
      if (dr.corner[1] === 'w') x0 = Math.min(rx, x1 - 1); else x1 = Math.max(rx, x0 + 1);
      if (dr.corner[0] === 'n') y0 = Math.min(ry, y1 - 1); else y1 = Math.max(ry, y0 + 1);
      Object.assign(b, { x: x0, y: y0, w: x1 - x0, h: y1 - y0 });
      dr.moved = true; liveChanged(); break;
    }
  }
}
function onUp() {
  if (!S) return;
  const dr = S.drag;
  S.drag = null;
  if (!dr || !S.doc) return;
  switch (dr.mode) {
    case 'brush': commit(); break;
    case 'rect': paintBox(C.paintRect(S.g, dr.from[0], dr.from[1], dr.to[0], dr.to[1], dr.code, !dr.outline)); commit(); break;
    case 'line': paintBox(C.paintLine(S.g, dr.from[0], dr.from[1], dr.to[0], dr.to[1], dr.code, S.brush)); commit(); break;
    case 'building': {
      const x = Math.max(0, Math.min(dr.from[0], dr.to[0])), y = Math.max(0, Math.min(dr.from[1], dr.to[1]));
      const w = Math.min(C.TW, Math.max(dr.from[0], dr.to[0]) + 1) - x, hh = Math.min(C.TH, Math.max(dr.from[1], dr.to[1]) + 1) - y;
      if (w < 1 || hh < 1) break;
      edit((d) => d.buildings.push(C.newBuilding(x, y, w, hh)));
      S.sel = { kind: 'bld', i: S.doc.buildings.length - 1 };
      renderSel();
      break;
    }
    case 'move': case 'resize': if (dr.moved) commit(); break;
  }
  requestDraw();
}
function endLane() {
  if (S.laneEdit >= 0) {
    const i = S.laneEdit;
    S.laneEdit = -1;
    if (S.doc.lanes[i] && S.doc.lanes[i].points.length < 2) S.ctx.toast('A lane needs at least 2 points', 'warn');
    S.sel = S.doc.lanes[i] ? { kind: 'lane', i } : null;
    renderSel(); requestDraw();
  }
}
function onWheel(e) {
  e.preventDefault();
  const [px, py] = evPos(e);
  const before = s2t(px, py);
  S.view.zoom = Math.min(40, Math.max(0.8, S.view.zoom * (e.deltaY < 0 ? 1.2 : 1 / 1.2)));
  const after = s2t(px, py);
  S.view.panx += before[0] - after[0]; S.view.pany += before[1] - after[1];
  requestDraw();
}
function miniPan(e) {
  const r = S.mini.getBoundingClientRect();
  const tx = (e.clientX - r.left) / r.width * C.TW, ty = (e.clientY - r.top) / r.height * C.TH;
  S.view.panx = tx - C.TW / 2; S.view.pany = ty - C.TH / 2;
  requestDraw();
}
function status() {
  if (!S.status) return;
  const t = TOOLS.find((k) => k.id === S.tool);
  let pos = '';
  if (S.hover && S.doc) {
    const [x, y] = S.hover, ti = Math.floor(x / C.TILE), tj = Math.floor(y / C.TILE);
    const code = C.inside(ti, tj) ? S.g[tj * C.TW + ti] : -1;
    const b = C.buildingAt(S.doc, ti, tj);
    pos = `  ·  tile ${ti}, ${tj}  ·  ${Math.round(x)}, ${Math.round(y)} E  ·  ${C.GROUND_NAMES[code] || 'outside'}${b >= 0 ? `  ·  building ${b + 1}` : ''}`;
  }
  const hint = { brush: `paint ${C.GROUND_NAMES[S.ground]}`, rect: 'drag a rectangle (Shift: outline)', line: 'drag a line', fill: 'fill the region',
    building: 'drag a building footprint', entity: `place ${S.entKind} (Shift: no 8 E snap)`, lane: 'click lane points; Enter or double-click ends',
    erase: 'click what to delete', select: 'pick, drag to move; corners resize a building; double-click a lane segment adds a point' }[S.tool] || '';
  S.status.textContent = `${t ? t.label : ''}: ${hint}${pos}`;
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
  const dm = /^Digit([1-8])$/.exec(e.code || '');
  if (dm && e.shiftKey) { e.preventDefault(); setGround(+dm[1] - 1); return; }
  const tool = TOOLS.find((t) => t.key === k);
  if (tool && !e.shiftKey) { setTool(tool.id); return; }
  switch (e.key) {
    case 'Delete': case 'Backspace': if (S.sel) { e.preventDefault(); removeSel(S.sel); } break;
    case 'Enter': endLane(); break;
    case 'Escape': if (S.laneEdit >= 0) endLane(); else { S.sel = null; S.focus = null; renderSel(); requestDraw(); } break;
    case 'ArrowLeft': if (S.sel) { e.preventDefault(); nudge(-1, 0, e.shiftKey); } break;
    case 'ArrowRight': if (S.sel) { e.preventDefault(); nudge(1, 0, e.shiftKey); } break;
    case 'ArrowUp': if (S.sel) { e.preventDefault(); nudge(0, -1, e.shiftKey); } break;
    case 'ArrowDown': if (S.sel) { e.preventDefault(); nudge(0, 1, e.shiftKey); } break;
    case '[': S.brush = Math.max(0, S.brush - 1); renderBrush(); requestDraw(); break;
    case ']': S.brush = Math.min(8, S.brush + 1); renderBrush(); requestDraw(); break;
    case 'g': case 'G': toggleLayer('reach'); break;
    case 'y': case 'Y': S.minute = C.isNight(S.minute) ? 12 * 60 : 22 * 60; renderClock(); requestDraw(); break;
    case 'p': case 'P': togglePin(); break;
    case '0': e.preventDefault(); resetView(); break;
    case '+': case '=': S.view.zoom = Math.min(40, S.view.zoom * 1.2); requestDraw(); break;
    case '-': S.view.zoom = Math.max(0.8, S.view.zoom / 1.2); requestDraw(); break;
  }
}

// ------------------------------------------------------------------ drawing: top view

function requestDraw() {
  if (!S || S.raf) return;
  S.raf = requestAnimationFrame(() => { if (!S) return; S.raf = 0; draw(); });
}
function draw() {
  const cv = S.cv, dpr = window.devicePixelRatio || 1;
  const w = cv.clientWidth, hgt = cv.clientHeight;
  if (!w || !hgt) return;
  if (cv.width !== Math.round(w * dpr) || cv.height !== Math.round(hgt * dpr)) { cv.width = Math.round(w * dpr); cv.height = Math.round(hgt * dpr); }
  const g = cv.getContext('2d');
  g.setTransform(dpr, 0, 0, dpr, 0, 0);
  g.imageSmoothingEnabled = false;
  g.fillStyle = '#03040a'; g.fillRect(0, 0, w, hgt);
  const d = S.doc;
  drawMini();
  if (!d) {
    g.fillStyle = '#7680b0'; g.font = '13px monospace'; g.textAlign = 'center';
    g.fillText('No district open. Press New in the list.', w / 2, hgt / 2); g.textAlign = 'left';
    drawIso();
    return;
  }
  const { s, ox, oy } = xf();
  const hour = Math.floor(S.minute / 60), night = C.isNight(S.minute);
  // ground: one drawImage of the 160 x 160 tile image
  if (S.layers.ground) g.drawImage(S.base, ox, oy, C.TW * s, C.TH * s);
  else { g.strokeStyle = '#263063'; g.strokeRect(ox, oy, C.TW * s, C.TH * s); }
  if (s >= 10) {
    g.strokeStyle = 'rgba(62,242,255,0.06)'; g.beginPath();
    const [a0, b0] = s2t(0, 0), [a1, b1] = s2t(w, hgt);
    for (let x = Math.max(0, Math.floor(a0)); x <= Math.min(C.TW, Math.ceil(a1)); x++) { const sx = Math.round(ox + x * s) + 0.5; g.moveTo(sx, Math.max(0, oy)); g.lineTo(sx, Math.min(hgt, oy + C.TH * s)); }
    for (let y = Math.max(0, Math.floor(b0)); y <= Math.min(C.TH, Math.ceil(b1)); y++) { const sy = Math.round(oy + y * s) + 0.5; g.moveTo(Math.max(0, ox), sy); g.lineTo(Math.min(w, ox + C.TW * s), sy); }
    g.stroke();
  }
  if (S.layers.reach && S.reach) {
    g.imageSmoothingEnabled = false;
    g.drawImage(S.reachCv, ox - s / 4, oy - s / 4, C.GW * s / 2, C.GH * s / 2);
  }
  // buildings
  if (S.layers.buildings) d.buildings.forEach((b, i) => {
    const [a, c] = t2s(b.x, b.y);
    const col = STYLE_COLOR[b.style] || [120, 120, 120];
    const k = 0.55 + Math.min(1, (b.height || 16) / 240) * 0.45;
    g.fillStyle = `rgba(${col[0] * k | 0},${col[1] * k | 0},${col[2] * k | 0},0.92)`;
    g.fillRect(a, c, b.w * s, b.h * s);
    g.strokeStyle = night ? '#ffd36b' : '#8b93c0'; g.lineWidth = 1; g.strokeRect(a + 0.5, c + 0.5, b.w * s - 1, b.h * s - 1);
    g.fillStyle = 'rgba(0,0,0,0.25)'; g.fillRect(a, c + b.h * s - Math.min(b.h * s, s * 0.4), b.w * s, Math.min(b.h * s, s * 0.4));   // the camera-facing side
    if (b.sign) { g.fillStyle = night ? '#ff3ea5' : '#7a3060'; g.fillRect(a + b.w * s / 2 - s * 0.6, c + b.h * s - s * 0.25, s * 1.2, Math.max(2, s * 0.2)); }
    if (s * b.w >= 34 && S.layers.labels) { g.fillStyle = '#fff'; g.font = '10px monospace'; g.fillText(`${b.height}`, a + 3, c + 11); }
    if (S.sel && S.sel.kind === 'bld' && S.sel.i === i) {
      g.strokeStyle = '#ff3ea5'; g.lineWidth = 2; g.strokeRect(a, c, b.w * s, b.h * s); g.lineWidth = 1;
      g.fillStyle = '#ff3ea5';
      for (const [x, y] of [[b.x, b.y], [b.x + b.w, b.y], [b.x, b.y + b.h], [b.x + b.w, b.y + b.h]]) { const [p, q] = t2s(x, y); g.fillRect(p - 4, q - 4, 8, 8); }
    }
  });
  // lanes
  if (S.layers.lanes) d.lanes.forEach((ln, i) => {
    const pts = (ln.points || []).map((p) => e2s(p[0], p[1]));
    if (!pts.length) return;
    const on = S.sel && S.sel.kind === 'lane' && S.sel.i === i;
    g.strokeStyle = ln.kind === 'drive' ? (on ? '#ffd36b' : 'rgba(255,176,46,0.8)') : (on ? '#b6ffbf' : 'rgba(125,255,138,0.7)');
    g.lineWidth = on ? 2.5 : 1.5;
    g.setLineDash(ln.kind === 'walk' ? [5, 4] : []);
    g.beginPath(); pts.forEach(([a, b], k) => (k ? g.lineTo(a, b) : g.moveTo(a, b))); if (ln.loop) g.closePath(); g.stroke();
    g.setLineDash([]);
    // direction arrows on each segment
    const n = ln.loop ? pts.length : pts.length - 1;
    for (let k = 0; k < n; k++) {
      const [ax, ay] = pts[k], [bx, by] = pts[(k + 1) % pts.length];
      const mx = (ax + bx) / 2, my = (ay + by) / 2, an = Math.atan2(by - ay, bx - ax);
      if (Math.hypot(bx - ax, by - ay) < 18) continue;
      g.beginPath(); g.moveTo(mx + Math.cos(an) * 5, my + Math.sin(an) * 5);
      g.lineTo(mx + Math.cos(an + 2.5) * 5, my + Math.sin(an + 2.5) * 5); g.lineTo(mx + Math.cos(an - 2.5) * 5, my + Math.sin(an - 2.5) * 5);
      g.closePath(); g.fillStyle = g.strokeStyle; g.fill();
    }
    pts.forEach(([a, b], k) => {
      g.fillStyle = on && S.sel.k === k ? '#fff' : g.strokeStyle;
      g.fillRect(a - (on ? 3 : 2), b - (on ? 3 : 2), on ? 6 : 4, on ? 6 : 4);
    });
    g.lineWidth = 1;
  });
  // entities
  if (S.layers.entities) {
    const r = Math.max(3, 5 * s / C.TILE);
    d.entities.forEach((e, i) => {
      const [a, b] = e2s(e.x, e.y);
      if (a < -40 || b < -40 || a > w + 40 || b > hgt + 40) return;
      const present = C.presentAt(e.hours, hour);
      g.globalAlpha = present ? 1 : 0.35;
      const col = KIND_COLOR[e.kind] || '#888';
      g.fillStyle = col;
      if (e.kind === 'entrance' || e.kind === 'door') { g.fillRect(a - r, b - r, 2 * r, 2 * r); }
      else if (e.kind === 'shard' || e.kind === 'terminal') { g.beginPath(); g.moveTo(a, b - r * 1.2); g.lineTo(a + r * 1.2, b); g.lineTo(a, b + r * 1.2); g.lineTo(a - r * 1.2, b); g.closePath(); g.fill(); }
      else { g.beginPath(); g.arc(a, b, r, 0, Math.PI * 2); g.fill(); }
      if (e.flag) { g.strokeStyle = '#ffb02e'; g.setLineDash([2, 2]); g.beginPath(); g.arc(a, b, r + 3, 0, Math.PI * 2); g.stroke(); g.setLineDash([]); }
      // facing
      const an = (e.dir || 0) * Math.PI / 4;
      g.strokeStyle = '#000'; g.lineWidth = 1.5; g.beginPath(); g.moveTo(a, b); g.lineTo(a + Math.cos(an) * r * 1.6, b + Math.sin(an) * r * 1.6); g.stroke(); g.lineWidth = 1;
      if (e.kind === 'npc' && e.faction) { g.fillStyle = FACTION_COLOR[e.faction] || '#fff'; g.fillRect(a - r, b + r + 1, 2 * r, 2); }
      if (S.layers.labels && s >= 4) { g.fillStyle = '#e8ecff'; g.font = '10px monospace'; g.fillText(e.id, a + r + 3, b - r); }
      g.globalAlpha = 1;
      if (S.sel && S.sel.kind === 'ent' && S.sel.i === i) {
        g.strokeStyle = '#ff3ea5'; g.lineWidth = 2; g.beginPath(); g.arc(a, b, r + 5, 0, Math.PI * 2); g.stroke(); g.lineWidth = 1;
        if (C.MUST_REACH.includes(e.kind)) { g.strokeStyle = 'rgba(62,242,255,0.35)'; g.beginPath(); g.arc(a, b, C.REACH * s / C.TILE, 0, Math.PI * 2); g.stroke(); }
        const t = C.parseTarget(e.target);
        if (t.type === 'warp') {
          const to = d.entities.find((x) => x.id === t.arg);
          if (to) { const [p, q] = e2s(to.x, to.y); g.strokeStyle = '#c97bff'; g.setLineDash([6, 4]); g.beginPath(); g.moveTo(a, b); g.lineTo(p, q); g.stroke(); g.setLineDash([]); }
        }
      }
    });
  }
  // tool ghosts
  const dr = S.drag;
  if (dr && (dr.mode === 'rect' || dr.mode === 'building')) {
    const x0 = Math.min(dr.from[0], dr.to[0]), y0 = Math.min(dr.from[1], dr.to[1]), x1 = Math.max(dr.from[0], dr.to[0]) + 1, y1 = Math.max(dr.from[1], dr.to[1]) + 1;
    const [a, b] = t2s(x0, y0);
    g.strokeStyle = dr.mode === 'building' ? '#ff3ea5' : '#ffb02e'; g.lineWidth = 2; g.strokeRect(a, b, (x1 - x0) * s, (y1 - y0) * s); g.lineWidth = 1;
    g.fillStyle = '#fff'; g.font = '11px monospace'; g.fillText(`${x1 - x0} × ${y1 - y0}`, a + 4, b - 4);
  }
  if (dr && dr.mode === 'line') {
    g.fillStyle = 'rgba(255,176,46,0.5)';
    for (const [x, y] of C.linePoints(dr.from[0], dr.from[1], dr.to[0], dr.to[1])) { const [a, b] = t2s(x - S.brush, y - S.brush); g.fillRect(a, b, (2 * S.brush + 1) * s, (2 * S.brush + 1) * s); }
  }
  if (S.hover && (S.tool === 'brush' || S.tool === 'line') && !dr) {
    const ti = Math.floor(S.hover[0] / C.TILE), tj = Math.floor(S.hover[1] / C.TILE);
    const [a, b] = t2s(ti - S.brush, tj - S.brush);
    g.strokeStyle = GROUND_COLOR[S.ground] === '#05070f' ? '#ff4b5c' : '#fff'; g.strokeRect(a + 0.5, b + 0.5, (2 * S.brush + 1) * s - 1, (2 * S.brush + 1) * s - 1);
  }
  if (S.tool === 'lane' && S.laneEdit >= 0 && S.hover && d.lanes[S.laneEdit]) {
    const pts = d.lanes[S.laneEdit].points, last = pts[pts.length - 1];
    if (last) { const [a, b] = e2s(last[0], last[1]), [p, q] = e2s(S.hover[0], S.hover[1]); g.strokeStyle = 'rgba(255,255,255,0.5)'; g.setLineDash([3, 3]); g.beginPath(); g.moveTo(a, b); g.lineTo(p, q); g.stroke(); g.setLineDash([]); }
  }
  // the preview's area
  const pc = S.pin || S.hover;
  if (pc && S.isoOpen) {
    const [a, b] = e2s(pc[0], pc[1]);
    g.strokeStyle = S.pin ? 'rgba(255,176,46,0.8)' : 'rgba(255,255,255,0.25)';
    g.beginPath(); g.ellipse(a, b, 12 * s, 7 * s, 0, 0, Math.PI * 2); g.stroke();
  }
  // focused issue pulse
  if (S.focus) {
    const age = (performance.now() - S.focus.t0) / 1000;
    if (age < 2.5) {
      const [a, b] = e2s(S.focus.at[0], S.focus.at[1]);
      g.strokeStyle = `rgba(255,75,92,${1 - age / 2.5})`; g.lineWidth = 3; g.beginPath(); g.arc(a, b, 10 + age * 14, 0, Math.PI * 2); g.stroke(); g.lineWidth = 1;
      requestDraw();
    }
  }
  if (night) { g.fillStyle = 'rgba(10,20,80,0.18)'; g.fillRect(0, 0, w, hgt); }
  drawIso();
}

function drawMini() {
  const m = S.mini.getContext('2d');
  m.imageSmoothingEnabled = false;
  m.fillStyle = '#05070f'; m.fillRect(0, 0, C.TW, C.TH);
  if (!S.doc) return;
  m.drawImage(S.base, 0, 0);
  m.fillStyle = 'rgba(200,205,255,0.55)';
  for (const b of S.doc.buildings) m.fillRect(b.x, b.y, b.w, b.h);
  for (const e of S.doc.entities) { m.fillStyle = KIND_COLOR[e.kind] || '#fff'; m.fillRect(Math.floor(e.x / C.TILE), Math.floor(e.y / C.TILE), 1, 1); }
  const [a0, b0] = s2t(0, 0), [a1, b1] = s2t(S.cv.clientWidth, S.cv.clientHeight);
  m.strokeStyle = '#ff3ea5'; m.lineWidth = 1; m.strokeRect(a0 + 0.5, b0 + 0.5, a1 - a0, b1 - b0);
}

// ------------------------------------------------------------------ drawing: the PSP preview (C33, C34)

function tint(minute) {
  const hr = minute / 60;
  if (hr >= 6 && hr < 17) return [255, 246, 232];          // warm day
  if (hr >= 17 && hr < 20) return [255, 190, 140];         // dusk
  if (hr >= 5 && hr < 6) return [190, 170, 200];           // dawn
  return [80, 96, 176];                                     // deep blue night
}
function drawIso() {
  if (!S.isoOpen) return;
  const g = S.iso.getContext('2d');
  g.setTransform(1, 0, 0, 1, 0, 0);
  g.imageSmoothingEnabled = false;
  g.fillStyle = '#05070f'; g.fillRect(0, 0, SCR_W, SCR_H);
  const d = S.doc;
  if (!d) return;
  const c = S.pin || S.hover || (S.sel && S.sel.kind === 'ent' ? [d.entities[S.sel.i].x, d.entities[S.sel.i].y] : null) ||
    (() => { const sp = d.entities.find((e) => e.kind === 'spawn'); return sp ? [sp.x, sp.y] : [C.WE / 2, C.HE / 2]; })();
  const [cx, cy] = c;
  const m = isoCamera(cx, cy, GAME_ZOOM);
  const P = (x, y, hh) => isoProject(m, x, y, hh);
  const night = C.isNight(S.minute), hour = Math.floor(S.minute / 60);
  const missing = new Set();
  const tex = (name) => { const t = S.cache.get(name); if (!t) missing.add(name); return t; };
  const poly = (pts, fill) => { g.beginPath(); pts.forEach(([x, y, hh], i) => { const [a, b] = P(x, y, hh); i ? g.lineTo(a, b) : g.moveTo(a, b); }); g.closePath(); g.fillStyle = fill; g.fill(); };
  const ti0 = Math.max(0, Math.floor(cx / C.TILE) - ISO_R), ti1 = Math.min(C.TW - 1, Math.floor(cx / C.TILE) + ISO_R);
  const tj0 = Math.max(0, Math.floor(cy / C.TILE) - ISO_R), tj1 = Math.min(C.TH - 1, Math.floor(cy / C.TILE) + ISO_R);

  // ground: per ground kind, one textured path of its tiles in the floor plane
  g.save();
  g.setTransform(m[0][0], -m[1][0], m[0][2], -m[1][2], SCR_W / 2 + m[0][3], SCR_H / 2 - m[1][3]);
  for (let code = 1; code < C.GROUND_CHARS.length; code++) {
    g.beginPath();
    let any = false;
    for (let j = tj0; j <= tj1; j++) for (let i = ti0; i <= ti1; i++) if (S.g[j * C.TW + i] === code) { g.rect(i * C.TILE, j * C.TILE, C.TILE + 0.3, C.TILE + 0.3); any = true; }
    if (!any) continue;
    const t = tex(`tex_city_${C.GROUND_NAMES[code]}`);
    if (t) { const p = g.createPattern(t.im, 'repeat'); p.setTransform(new DOMMatrix().scale(TEX_E / t.im.naturalWidth)); g.fillStyle = p; }
    else g.fillStyle = GROUND_COLOR[code];
    g.fill();
    if (!t && code === C.CG.CROSSWALK) { g.strokeStyle = 'rgba(255,255,255,0.5)'; g.lineWidth = 2; g.stroke(); }
  }
  g.restore();

  // buildings and sprites, back to front
  const items = [];
  const add = (x, y, fn) => items.push({ z: isoDepth(m, x, y, 0), fn });
  for (const b of d.buildings) {
    if (b.x > ti1 + 4 || b.x + b.w < ti0 - 4 || b.y > tj1 + 4 || b.y + b.h < tj0 - 4) continue;
    add((b.x + b.w) * C.TILE, (b.y + b.h) * C.TILE, () => drawBuilding(g, m, P, poly, b, night, tex));
  }
  const present = (e) => C.presentAt(e.hours, hour);
  for (const e of d.entities) {
    if (Math.abs(e.x - cx) > ISO_R * C.TILE + 32 || Math.abs(e.y - cy) > ISO_R * C.TILE + 32) continue;
    add(e.x, e.y, () => {
      g.globalAlpha = present(e) ? (e.flag ? 0.75 : 1) : 0.25;
      const name = e.sprite || KIND_SPRITE[e.kind];
      if (!(name && spriteAt(g, P, name, e.x, e.y, 0, tex))) marker(g, P, e);
      g.globalAlpha = 1;
    });
  }
  if (S.hover && !S.pin) add(cx, cy, () => { if (!spriteAt(g, P, 'player_idle_s', cx, cy, 0, tex)) { g.fillStyle = '#3ef2ff'; const [a, b] = P(cx, cy, 0); g.fillRect(a - 3, b - 18, 6, 18); } });
  items.sort((a, b) => a.z - b.z).forEach((it) => it.fn());

  // day / night tint (C34)
  const t = tint(S.minute);
  g.globalCompositeOperation = 'multiply';
  g.fillStyle = `rgb(${t[0]},${t[1]},${t[2]})`; g.fillRect(0, 0, SCR_W, SCR_H);
  g.globalCompositeOperation = 'source-over';
  if (night) {   // lit windows and signs glow after the tint
    g.globalCompositeOperation = 'lighter';
    for (const it of S.glow || []) it();
    g.globalCompositeOperation = 'source-over';
  }
  S.glow = [];
  g.fillStyle = '#ff3cc8'; g.font = '8px monospace';
  g.fillText(`${String(d.name || S.name).toUpperCase()}  ${String(hour).padStart(2, '0')}:${String(S.minute % 60).padStart(2, '0')}  ${Math.round(cx)},${Math.round(cy)} E`, 6, 11);
  S.isoInfo.textContent = missing.size ? `Graybox for ${missing.size} missing image${missing.size > 1 ? 's' : ''} (ART): ${[...missing].slice(0, 8).join(', ')}${missing.size > 8 ? ' …' : ''}` : 'All textures and sprites found.';
}
function spriteAt(g, P, name, x, y, hh, tex) {
  const t = tex(name);
  if (!t) return false;
  const npc = name.startsWith('npc_') || name.startsWith('player_') || name.startsWith('civ_');
  const anc = Array.isArray(t.a.anchor) ? t.a.anchor : npc ? [32, 58] : [t.cw / 2, t.ch - 1];
  const lift = npc || hh > 0 ? 0 : t.cw / 4;
  const [sx, sy] = P(x, y, hh);
  g.drawImage(t.im, 0, 0, t.cw, t.ch, Math.round(sx - anc[0]), Math.round(sy - anc[1] - 1 + lift), t.cw, t.ch);
  return true;
}
function marker(g, P, e) {
  const [a, b] = P(e.x, e.y, 0);
  const col = KIND_COLOR[e.kind] || '#888';
  const hgt = e.kind === 'npc' || e.kind === 'vendor' ? 26 : e.kind === 'spawn' ? 4 : 14;
  g.fillStyle = 'rgba(0,0,0,0.35)'; g.beginPath(); g.ellipse(a, b, 7, 3.5, 0, 0, Math.PI * 2); g.fill();
  g.fillStyle = col; g.fillRect(a - 4, b - hgt, 8, hgt);
  g.fillStyle = '#0b0f1e'; g.font = '7px monospace'; g.textAlign = 'center'; g.fillText(e.kind[0].toUpperCase(), a, b - hgt + 7); g.textAlign = 'left';
}
function drawBuilding(g, m, P, poly, b, night, tex) {
  const xa = b.x * C.TILE, xb = (b.x + b.w) * C.TILE, ya = b.y * C.TILE, yb = (b.y + b.h) * C.TILE, H = b.height || 32;
  const col = STYLE_COLOR[b.style] || [110, 110, 120], roof = ROOF_COLOR[b.roof] || ROOF_COLOR[0];
  const rgb = (c, k) => `rgb(${Math.min(255, c[0] * k) | 0},${Math.min(255, c[1] * k) | 0},${Math.min(255, c[2] * k) | 0})`;
  const fac = tex(`tex_facade_${b.style}_${night ? 'night' : 'day'}`);
  // +y face (x, h) at y = yb, +x face (y, h) at x = xb
  const faces = [
    { pts: [[xa, yb, 0], [xb, yb, 0], [xb, yb, H], [xa, yb, H]], k: 1.0, len: xb - xa, tf: [m[0][0], -m[1][0], m[0][1], -m[1][1], SCR_W / 2 + m[0][2] * yb + m[0][3], SCR_H / 2 - (m[1][2] * yb + m[1][3])], u0: xa },
    { pts: [[xb, ya, 0], [xb, yb, 0], [xb, yb, H], [xb, ya, H]], k: 0.72, len: yb - ya, tf: [m[0][2], -m[1][2], m[0][1], -m[1][1], SCR_W / 2 + m[0][0] * xb + m[0][3], SCR_H / 2 - (m[1][0] * xb + m[1][3])], u0: ya },
  ];
  for (const f of faces) {
    poly(f.pts, rgb(col, f.k));
    g.save();
    g.setTransform(...f.tf);
    if (fac) {
      const s = FACADE_E / fac.im.naturalWidth;
      const p = g.createPattern(fac.im, 'repeat');
      p.setTransform(new DOMMatrix([s, 0, 0, -s, 0, fac.im.naturalHeight * s]));
      g.fillStyle = p; g.fillRect(f.u0, 0, f.len, H);
      if (f.k < 1) { g.fillStyle = 'rgba(0,0,0,0.28)'; g.fillRect(f.u0, 0, f.len, H); }
    } else {
      // graybox windows: dark by day, lit at night (C33, C34)
      for (let hh = 10; hh + 8 < H; hh += 16) for (let u = f.u0 + 5; u + 7 < f.u0 + f.len; u += 12) {
        const lit = night && ((u * 7 + hh * 13 + b.x * 3) % 5) < 3;
        g.fillStyle = lit ? '#ffd36b' : 'rgba(10,14,30,0.6)';
        g.fillRect(u, hh, 6, 8);
        if (lit) { const tf = f.tf.slice(); const uu = u, h2 = hh; (S.glow = S.glow || []).push(() => { g.save(); g.setTransform(...tf); g.fillStyle = 'rgba(255,200,90,0.55)'; g.fillRect(uu, h2, 6, 8); g.restore(); }); }
      }
    }
    g.restore();
  }
  poly([[xa, ya, H], [xb, ya, H], [xb, yb, H], [xa, yb, H]], rgb(roof, 1.25));
  if (b.sign) {
    const on = tex(b.sign), off = S.cache.get(b.sign + '_off');
    const im = night ? on : (off || on);
    const [sx, sy] = P((xa + xb) / 2, yb, Math.min(H - 6, 40));
    if (im) {
      g.drawImage(im.im, 0, 0, im.cw, im.ch, Math.round(sx - im.cw / 2), Math.round(sy - im.ch / 2), im.cw, im.ch);
      if (night) (S.glow = S.glow || []).push(() => g.drawImage(im.im, 0, 0, im.cw, im.ch, Math.round(sx - im.cw / 2), Math.round(sy - im.ch / 2), im.cw, im.ch));
    } else {
      g.fillStyle = night ? '#ff3ea5' : '#6a2a55'; g.fillRect(sx - 14, sy - 4, 28, 8);
      if (night) (S.glow = S.glow || []).push(() => { g.fillStyle = 'rgba(255,62,165,0.6)'; g.fillRect(sx - 16, sy - 6, 32, 12); });
    }
  }
}
