// DIALOGUE (docs/CITY_SPEC.md C12-C16; 8.6 C90-C99): the dialogues in data/dialogue/<id>.json as a node
// graph (boxes, arrows for gotos, BFS-depth layout, draggable; positions kept in `_layout`), a node
// editor with the 38-character ruler and 4-line limit, condition / effect lists with autocomplete, a
// play-through preview that runs the dialogue like the game against toggled flags, reputation, time
// and jobs, the JS checks (lib/dialogue_model.js) and the server check on save.
import { History } from '../lib/history.js';
import * as D from '../lib/dialogue_model.js';
import { h, ensureCss, isTyping, clone, select, field, condList, rulerText, issueRows, issueBadge, loadAssets, imageCache, FACTION_COLOR } from '../ui/city_ui.js';

const KIND = 'dialogue';
const NODE_W = 200;
let S = null;

export default { id: 'dialogue', title: 'DIALOGUE', mount, unmount, open: openArgs, show, beforeLeave, get dirty() { return dirty(); } };

async function mount(root, ctx, args) {
  ensureCss();
  S = {
    root, ctx, api: ctx.api, meta: ctx.meta || {}, names: [], id: null, doc: null, hist: null, saved: null, node: null,
    local: [], server: null, missing501: null, listeners: [], drag: null, playOpen: true, sim: null, play: null, log: [],
    assets: new Map(),
  };
  S.cache = imageCache(S.api, S.assets, () => renderPlay());
  root.innerHTML = '';
  root.append(build());
  on(document, 'keydown', onKey);
  on(window, 'mousemove', onMove);
  on(window, 'mouseup', onUp);
  loadAssets(S.api).then((m) => { if (S) { S.cache.assets = S.assets = m; renderPlay(); } });
  resetSim();
  await refreshList();
  if (args && args.id) await openArgs(args);
  else if (S.names.length) await open(S.names[0]);
  else changed(true);
}
function unmount() {
  if (!S) return;
  for (const [t, ev, fn] of S.listeners) t.removeEventListener(ev, fn);
  clearInterval(S.typer);
  S = null;
}
function on(t, ev, fn) { t.addEventListener(ev, fn); S.listeners.push([t, ev, fn]); }
function show() { renderGraph(); }
function beforeLeave() { return true; }
/** ctx.open('dialogue', {id, speaker?, create?}) from the CITY tab */
async function openArgs(args) {
  if (!S || !args || !args.id) return;
  if (S.names.includes(args.id)) { if (args.id !== S.id) await open(args.id); return; }
  if (!leaveOk()) return;
  const d = D.newDialogue(args.id);
  if (args.speaker) d.speaker = String(args.speaker).toUpperCase();
  loadDoc(args.id, d, false);
  S.ctx.toast(`New dialogue "${args.id}": write it, then Save (Ctrl+S).`, 'info');
}

function build() {
  S.list = h('ul', { class: 'mp-list' });
  const side = h('aside', { class: 'mp-side' },
    h('div', { class: 'mp-side-head' },
      h('h3', {}, 'Dialogues ', h('small', {}, 'data/dialogue')),
      h('div', { class: 'mp-side-btns' },
        h('button', { class: 'mp-btn', onclick: cmdNew }, 'New'),
        h('button', { class: 'mp-btn', onclick: cmdDuplicate }, 'Dup'),
        h('button', { class: 'mp-btn', onclick: cmdRename }, 'Ren'),
        h('button', { class: 'mp-btn mp-danger', onclick: cmdDelete }, 'Del'))),
    S.list);
  S.title = h('span', { class: 'mp-title' }, '—');
  S.dirtyEl = h('span', { class: 'mp-dirty' });
  S.summary = h('span');
  S.undoBtn = h('button', { class: 'mp-btn', title: 'Undo (Ctrl+Z)', onclick: undo }, '↶');
  S.redoBtn = h('button', { class: 'mp-btn', title: 'Redo (Ctrl+Y)', onclick: redo }, '↷');
  S.saveBtn = h('button', { class: 'mp-btn mp-primary', title: 'Save and check on the server (Ctrl+S)', onclick: save }, 'Save');
  const bar = h('div', { class: 'mp-bar' }, S.title, S.dirtyEl, h('span', { class: 'mp-grow' }),
    h('button', { class: 'mp-btn', title: 'New node (A)', onclick: () => addNode() }, '+ node'),
    h('button', { class: 'mp-btn', title: 'Forget the dragged positions (_layout) and lay out by depth', onclick: autoLayout }, 'Auto layout'),
    S.summary, S.undoBtn, S.redoBtn, h('button', { class: 'mp-btn', onclick: serverCheck }, 'Check'), S.saveBtn);
  S.graphInner = h('div', { class: 'ct-graph-inner' });
  S.graph = h('div', { class: 'ct-graph' }, S.graphInner);
  S.graph.addEventListener('mousedown', (e) => { if (e.target === S.graph || e.target === S.graphInner) { S.node = null; renderNode(); renderGraph(); } });
  S.screen = h('div', { class: 'ct-screen', tabindex: '0', title: 'Click, then ↑/↓, × (X / Enter / Space) and ○ (O / Esc)' });
  S.screen.addEventListener('keydown', onPlayKey);
  S.playCtl = h('div', { class: 'ct-play-ctl' });
  S.playPanel = h('div', { class: 'ct-play' }, S.screen, S.playCtl);
  const main = h('main', { class: 'mp-main' }, bar, S.graph, S.playPanel);
  S.dlgFields = h('div');
  S.nodeBox = h('div');
  S.issues = h('ul', { class: 'mp-issues' });
  S.serverIssues = h('ul', { class: 'mp-issues' });
  const props = h('aside', { class: 'mp-props' },
    h('h3', {}, 'Dialogue'), S.dlgFields,
    h('h3', {}, 'Node'), S.nodeBox,
    h('h3', {}, 'Live check'), S.issues,
    h('h3', {}, 'Server check ', h('small', {}, 'tools/mapgen/dialogue.py')), S.serverIssues,
    h('h3', {}, 'Keys'),
    h('div', { class: 'mp-kbd' }, h('b', {}, 'A'), ' new node ', h('b', {}, 'Del'), ' delete node ', h('b', {}, 'Ctrl+Z / Y'), ' undo / redo ', h('b', {}, 'Ctrl+S'), ' save', h('br'),
      'Drag a node by its head. Preview: click it, then ', h('b', {}, '↑↓'), ' ', h('b', {}, 'X'), ' (×) ', h('b', {}, 'O'), ' (○).'));
  return h('div', { class: 'mp ct ct-dlg', tabindex: '-1' }, side, main, props);
}

// ------------------------------------------------------------------ files

async function refreshList() {
  S.missing501 = null;
  try { S.names = ((await S.api.mapList(KIND)) || []).slice().sort(); }
  catch (e) {
    S.names = [];
    if (/ 501 /.test(e.message)) S.missing501 = 'tools/mapgen/dialogue.py is not there yet (SYSTEMS writes it): dialogues cannot be listed or saved. You can still write and play one here.';
    else S.ctx.toast(`Could not list dialogues: ${e.message}`, 'error');
  }
  renderList();
}
function renderList() {
  S.list.innerHTML = '';
  if (S.missing501) S.list.append(h('li', { class: 'mp-empty' }, S.missing501));
  else if (!S.names.length) S.list.append(h('li', { class: 'mp-empty' }, 'No dialogues yet: New'));
  const names = S.names.slice();
  if (S.id && !names.includes(S.id)) names.push(S.id);
  for (const n of names) {
    const li = h('li', { class: n === S.id ? 'on' : '', onclick: () => n !== S.id && open(n) }, n);
    if (n === S.id) li.append(h('span', { class: 'mp-badge' }, issueBadge(S.local)));
    if (!S.names.includes(n)) li.append(h('span', { class: 'mp-badge warn' }, 'new'));
    S.list.append(li);
  }
}
function dirty() { return !!(S && S.doc && (S.saved == null || D.serializeDialogue(S.doc) !== S.saved)); }
function leaveOk() { return !dirty() || confirm(`Dialogue "${S.id}" has unsaved changes. Discard them?`); }
async function open(id) {
  if (!leaveOk()) return;
  try {
    const doc = D.normalizeDialogue(await S.api.mapGet(KIND, id));
    if (S) loadDoc(id, doc, true);
  } catch (e) { S.ctx.toast(`Could not open ${id}: ${e.message}`, 'error'); }
}
function loadDoc(id, doc, saved) {
  S.id = id; S.doc = doc; S.saved = saved ? D.serializeDialogue(doc) : null;
  S.hist = new History(doc); S.server = null;
  S.node = doc.start.find((s) => doc.nodes[s]) || Object.keys(doc.nodes)[0] || null;
  S.graph.scrollTo(0, 0);
  changed(true);
  restartPlay();
}
function askId(msg, def) {
  const n = prompt(msg, def);
  if (n == null) return null;
  const v = n.trim();
  if (!D.ID_RE.test(v)) { S.ctx.toast(`"${v}" is not a valid id: a-z, 0-9, _`, 'error'); return null; }
  if (S.names.includes(v)) { S.ctx.toast(`"${v}" exists already`, 'error'); return null; }
  return v;
}
async function cmdNew() {
  if (!leaveOk()) return;
  const n = askId('Id of the new dialogue (usually the npc id):', 'npc');
  if (n) loadDoc(n, D.newDialogue(n), false);
}
async function cmdDuplicate() {
  if (!S.doc) return;
  const n = askId('Id of the copy:', S.id + '_2');
  if (!n) return;
  const d = clone(S.doc); d.id = n;
  loadDoc(n, d, false);
}
async function cmdRename() {
  if (!S.doc) return;
  const old = S.id, n = askId(`Rename "${old}" to (npc entities that name it do not follow):`, old);
  if (!n) return;
  S.doc.id = n; S.id = n;
  S.saved = null;
  if (await save() && S.names.includes(old)) {
    try { await S.api.mapDelete(KIND, old); } catch (e) { S.ctx.toast(`Saved as ${n}, but could not delete ${old}: ${e.message}`, 'warn'); }
    await refreshList();
  }
}
async function cmdDelete() {
  if (!S.id) return;
  if (!confirm(`Delete the dialogue "${S.id}"? (moved to data/.trash)`)) return;
  if (S.names.includes(S.id)) {
    try { await S.api.mapDelete(KIND, S.id); } catch (e) { S.ctx.toast(`Could not delete: ${e.message}`, 'error'); return; }
  }
  S.doc = null; S.id = null; S.saved = null;
  await refreshList();
  if (S.names.length) await open(S.names[0]); else changed(true);
}
async function save() {
  if (!S.doc) return false;
  try {
    const res = await S.api.mapPut(KIND, S.id, S.doc);
    S.saved = D.serializeDialogue(S.doc);
    S.server = (res && res.issues) || [];
    const e = S.server.filter((i) => i.level === 'error').length;
    S.ctx.toast(`Saved ${S.id}${e ? ` with ${e} error(s)` : ''}`, e ? 'warn' : 'info');
    if (!S.names.includes(S.id)) await refreshList();
    renderIssues(); renderBar(); renderList();
    return true;
  } catch (err) { S.ctx.toast(`Save failed: ${err.message}`, 'error'); return false; }
}
async function serverCheck() {
  if (!S.doc) return;
  try { S.server = await S.api.mapCheck(KIND, S.doc); renderIssues(); } catch (e) { S.ctx.toast(`Check failed: ${e.message}`, 'error'); }
}

// ------------------------------------------------------------------ edits

function commit() {
  if (JSON.stringify(S.doc) !== JSON.stringify(S.hist.now)) S.hist.push(S.doc);
  changed();
}
function edit(fn) { if (!S.doc) return; fn(S.doc); commit(); }
function checkMeta() {
  const m = { factions: S.meta.factions };
  if ((S.meta.job_ids || []).length) m.job_ids = S.meta.job_ids;
  m.portraits = S.assets && S.assets.size ? [...S.assets.keys()] : undefined;
  return m;
}
function changed(all = false) {
  S.local = S.doc ? D.validateDialogue(S.doc, checkMeta()) : [];
  if (S.node && S.doc && !S.doc.nodes[S.node]) S.node = null;
  renderBar(); renderList(); renderGraph(); renderIssues(); renderNode();
  if (all) renderDlgFields();
  renderPlayCtl();
}
function undo() { const d = S.hist && S.hist.undo(); if (d) { S.doc = D.normalizeDialogue(d); changed(true); } }
function redo() { const d = S.hist && S.hist.redo(); if (d) { S.doc = D.normalizeDialogue(d); changed(true); } }
function ctxLists() {
  const f = new Set(S.meta.flags || []);
  if (S.doc) { const x = D.flagsOf(S.doc); for (const a of x.set) f.add(a); for (const a of x.read) f.add(a); }
  return { flags: [...f].sort(), factions: S.meta.factions || D.FACTIONS, job_ids: S.meta.job_ids || [] };
}
function addNode(from) {
  if (!S.doc) return null;
  const id = D.uniqueNodeId(from ? `${from}_next` : 'node', S.doc);
  edit((d) => {
    d.nodes[id] = { text: '...', choices: [{ text: 'Bye.', goto: D.END }] };
    if (!d.start.length) d.start.push(id);
    if (from && d[D.LAYOUT_KEY] && d[D.LAYOUT_KEY][from]) { const p = d[D.LAYOUT_KEY][from]; d[D.LAYOUT_KEY][id] = [p[0] + 240, p[1] + 40]; }
  });
  S.node = id;
  changed();
  return id;
}
function deleteNode(id) {
  if (!S.doc || !S.doc.nodes[id]) return;
  const refs = D.edges(S.doc).filter((e) => e.to === id && e.from !== id).length;
  if (refs && !confirm(`${refs} choice(s) go to "${id}". Delete it anyway (they then point nowhere)?`)) return;
  edit((d) => {
    delete d.nodes[id];
    d.start = d.start.filter((s) => s !== id);
    if (d[D.LAYOUT_KEY]) delete d[D.LAYOUT_KEY][id];
  });
  S.node = null;
  changed();
}
function autoLayout() { if (S.doc && S.doc[D.LAYOUT_KEY]) edit((d) => { delete d[D.LAYOUT_KEY]; }); }

// ------------------------------------------------------------------ panels

function renderBar() {
  S.title.textContent = S.id ? `${S.id}${S.doc && S.doc.speaker ? ` · ${S.doc.speaker}` : ''}` : '—';
  S.dirtyEl.textContent = dirty() ? '● unsaved' : '';
  S.ctx.setDirty && S.ctx.setDirty(dirty());
  S.undoBtn.disabled = !(S.hist && S.hist.canUndo);
  S.redoBtn.disabled = !(S.hist && S.hist.canRedo);
  S.saveBtn.disabled = !S.doc;
  S.summary.innerHTML = '';
  if (S.doc) S.summary.append(issueBadge(S.local), ` ${Object.keys(S.doc.nodes).length} nodes `);
}
function renderDlgFields() {
  const f = S.dlgFields;
  f.innerHTML = '';
  if (!S.doc) { f.append(h('div', { class: 'mp-hint' }, 'Open or create a dialogue.')); return; }
  const d = S.doc;
  const facs = S.meta.factions || D.FACTIONS;
  const portraits = [...(S.assets ? S.assets.keys() : [])].filter((n) => n.startsWith('portrait_'));
  f.append(field('id', h('b', {}, d.id ?? S.id), 'the file name; Ren renames'),
    field('speaker', h('input', { type: 'text', value: d.speaker ?? '', onchange: (e) => edit((x) => { x.speaker = e.target.value; }) })),
    field('faction', select([['', '— none —'], ...facs.map((x) => [x, x])], d.faction ?? '', (v) => edit((x) => { if (v) x.faction = v; else delete x.faction; }),
      { style: `color:${FACTION_COLOR[d.faction] || '#fff'}` })),
    field('portrait', h('span', {}, h('input', { type: 'text', value: d.portrait ?? '', list: 'ct-dlg-portraits', placeholder: 'portrait_<name> (64 × 64)',
      onchange: (e) => edit((x) => { x.portrait = e.target.value.trim(); }) }), h('datalist', { id: 'ct-dlg-portraits' }, portraits.map((p) => h('option', { value: p }))))),
    h('div', { class: 'mp-hint' }, 'start: the first node whose if holds opens the dialogue'));
  const ol = h('ol', { class: 'ct-pts' });
  d.start.forEach((s, k) => ol.append(h('li', {}, h('button', { class: 'ct-link', onclick: () => selectNode(s) }, s), ' ',
    h('button', { class: 'mp-btn', title: 'earlier', disabled: k === 0, onclick: () => edit((x) => { [x.start[k - 1], x.start[k]] = [x.start[k], x.start[k - 1]]; }) }, '↑'),
    h('button', { class: 'mp-btn mp-danger', title: 'remove from start', onclick: () => edit((x) => { x.start.splice(k, 1); }) }, '✕'))));
  f.append(ol, field('+ start', select([['', '— add a node —'], ...Object.keys(d.nodes).filter((n) => !d.start.includes(n))], '', (v) => { if (v) edit((x) => x.start.push(v)); })));
}
function selectNode(id) { S.node = id; renderNode(); renderGraph(); }
function renderNode() {
  const b = S.nodeBox;
  b.innerHTML = '';
  if (!S.doc || !S.node || !S.doc.nodes[S.node]) { b.append(h('div', { class: 'mp-sel mp-hint' }, 'Click a node in the graph, or + node.')); return; }
  const id = S.node, n = S.doc.nodes[id];
  const cx = ctxLists();
  const parseC = (s) => D.parseCond(s, cx), parseE = (s) => D.parseEffect(s, cx);
  const setList = (k) => (list) => edit((d) => { const o = d.nodes[id]; if (list.length) o[k] = list; else if (k in o && k !== 'choices') delete o[k]; });
  const box = h('div', { class: 'mp-sel' });
  const ids = Object.keys(S.doc.nodes);
  box.append(field('node id', h('input', { type: 'text', value: id, onchange: (e) => {
    const v = e.target.value.trim();
    if (!D.NAME_RE.test(v) || v === D.END) { S.ctx.toast(`"${v}" is not a valid node id`, 'error'); renderNode(); return; }
    edit((d) => { if (D.renameNode(d, id, v)) S.node = v; });
  } })));
  if (S.doc.start.includes(id)) box.append(h('div', { class: 'mp-hint' }, `start node #${S.doc.start.indexOf(id) + 1}`));
  box.append(h('div', { class: 'mp-hint' }, `text (at most ${D.MAX_LINES} lines of ${D.LINE_W})`),
    rulerText(n.text, D.MAX_LINES, (v) => edit((d) => { d.nodes[id].text = v; })),
    h('div', { class: 'mp-hint' }, 'if (the node is used as a start only when all hold)'), condList(n.if, 'if', cx, setList('if'), { parse: parseC }),
    h('div', { class: 'mp-hint' }, 'do (runs when the node opens)'), condList(n.do, 'do', cx, setList('do'), { parse: parseE }),
    h('div', { class: 'mp-hint' }, `choices (${(n.choices || []).length}/${D.MAX_CHOICES}; none = × closes)`));
  const chs = h('div', { class: 'ct-choices-ed' });
  (n.choices || []).forEach((c, i) => {
    const setC = (fn) => edit((d) => fn(d.nodes[id].choices[i]));
    const gotoOpts = [[D.END, 'end'], ...ids.map((x) => [x, x]), ['__new', '+ new node…']];
    chs.append(h('div', {},
      h('div', { class: 'ct-row' }, h('b', {}, `${i + 1}`), h('span', { class: 'ct-grow' }),
        h('button', { class: 'mp-btn', disabled: i === 0, title: 'up', onclick: () => edit((d) => { const a = d.nodes[id].choices; [a[i - 1], a[i]] = [a[i], a[i - 1]]; }) }, '↑'),
        h('button', { class: 'mp-btn', disabled: i === n.choices.length - 1, title: 'down', onclick: () => edit((d) => { const a = d.nodes[id].choices; [a[i + 1], a[i]] = [a[i], a[i + 1]]; }) }, '↓'),
        h('button', { class: 'mp-btn mp-danger', title: 'delete choice', onclick: () => edit((d) => { d.nodes[id].choices.splice(i, 1); }) }, '✕')),
      rulerText(c.text, 1, (v) => setC((o) => { o.text = v; })),
      field('goto', select(gotoOpts, c.goto ?? D.END, (v) => {
        if (v === '__new') { const nid = addNode(id); if (nid) edit((d) => { d.nodes[id].choices[i].goto = nid; }); S.node = id; renderNode(); return; }
        setC((o) => { o.goto = v; });
      })),
      c.goto && c.goto !== D.END && S.doc.nodes[c.goto] ? h('div', { class: 'ct-row', style: 'justify-content:flex-end' }, h('button', { class: 'ct-link', onclick: () => selectNode(c.goto) }, `go to ${c.goto} →`)) : null,
      h('div', { class: 'mp-hint' }, 'if (hidden unless all hold)'), condList(c.if, 'if', cx, (l) => setC((o) => { if (l.length) o.if = l; else delete o.if; }), { parse: parseC }),
      h('div', { class: 'mp-hint' }, 'do'), condList(c.do, 'do', cx, (l) => setC((o) => { if (l.length) o.do = l; else delete o.do; }), { parse: parseE })));
  });
  box.append(chs,
    h('div', { class: 'ct-row' },
      h('button', { class: 'mp-btn', disabled: (n.choices || []).length >= D.MAX_CHOICES, onclick: () => edit((d) => { const o = d.nodes[id]; if (!o.choices) o.choices = []; o.choices.push({ text: '...', goto: D.END }); }) }, '+ choice'),
      h('button', { class: 'mp-btn', onclick: () => { S.play = { node: id, typed: 0, sel: 0, ended: false }; logEvents(D.enter(S.doc, S.sim, id).events); startTyping(); S.screen.focus(); } }, 'Play from here'),
      h('span', { class: 'ct-grow' }),
      h('button', { class: 'mp-btn mp-danger', onclick: () => deleteNode(id) }, 'Delete node')));
  b.append(box);
}
function renderIssues() {
  if (!S.doc) { S.issues.innerHTML = ''; S.serverIssues.innerHTML = ''; return; }
  const pick = (i) => { if (i.node && S.doc.nodes[i.node]) { selectNode(i.node); scrollToNode(i.node); } };
  issueRows(S.issues, S.local, pick, (i) => !!i.node);
  issueRows(S.serverIssues, S.server, pick, (i) => !!(i.node && S.doc.nodes[i.node]), 'tools/mapgen/dialogue.py: no problems.');
}

// ------------------------------------------------------------------ graph

function renderGraph() {
  const inner = S.graphInner;
  inner.innerHTML = '';
  if (!S.doc) { inner.append(h('div', { class: 'mp-hint', style: 'padding:20px' }, S.missing501 || 'Open or create a dialogue.')); return; }
  const d = S.doc;
  S.pos = D.layout(d);
  const reach = D.reachableNodes(d);
  const bad = new Set(S.local.filter((i) => i.level === 'error' && i.node).map((i) => i.node));
  const live = S.play && !S.play.ended ? S.play.node : null;
  let maxX = 600, maxY = 300;
  S.boxes = {};
  const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
  inner.append(svg);
  for (const [id, n] of Object.entries(d.nodes)) {
    const [x, y] = S.pos[id];
    const head = h('div', { class: 'ct-node-head' }, id,
      d.start.includes(id) ? h('span', { class: 'mp-badge ok' }, `start ${d.start.indexOf(id) + 1}`) : null,
      !reach.has(id) ? h('span', { class: 'mp-badge warn' }, 'unreached') : null);
    head.addEventListener('mousedown', (e) => { e.preventDefault(); S.drag = { id, sx: e.clientX, sy: e.clientY, x, y, moved: false }; });
    const box = h('div', { class: `ct-node${id === S.node ? ' on' : ''}${bad.has(id) ? ' ct-err' : ''}${reach.has(id) ? '' : ' ct-dead'}${id === live ? ' ct-live' : ''}`,
      style: `left:${x}px;top:${y}px`, onclick: () => { if (!S.dragJustMoved) selectNode(id); } }, head,
      (n.if || []).length ? h('div', { class: 'ct-node-cond' }, 'if ' + n.if.join(' & ')) : null,
      h('div', { class: 'ct-node-text' }, D.wrapText(n.text).join('\n')),
      (n.do || []).length ? h('div', { class: 'ct-node-do' }, 'do ' + n.do.join(', ')) : null);
    const rows = [];
    (n.choices || []).forEach((c, i) => {
      const r = h('div', { class: 'ct-choice' }, `${i + 1}. ${c.text}`, (c.if || []).length ? h('span', { class: 'ct-small', title: c.if.join(' & ') }, '?') : null, h('b', {}, `→ ${c.goto}`));
      rows.push(r); box.append(r);
    });
    inner.append(box);
    S.boxes[id] = { box, rows };
  }
  // auto-placed boxes (no saved position) stack in their column without overlapping, now that they have heights
  const saved = d[D.LAYOUT_KEY] || {};
  const cols = {};
  for (const id of Object.keys(d.nodes)) if (!saved[id]) (cols[S.pos[id][0]] = cols[S.pos[id][0]] || []).push(id);
  for (const ids of Object.values(cols)) {
    let y = -Infinity;
    for (const id of ids.sort((a, b) => S.pos[a][1] - S.pos[b][1])) {
      const box = S.boxes[id].box;
      if (S.pos[id][1] < y) { S.pos[id][1] = y; box.style.top = y + 'px'; }
      y = S.pos[id][1] + box.offsetHeight + 24;
    }
  }
  // arrows after layout (the boxes have their heights now)
  const paths = [];
  for (const [id, { box, rows }] of Object.entries(S.boxes)) {
    const bx = box.offsetLeft, by = box.offsetTop;
    maxX = Math.max(maxX, bx + NODE_W + 80); maxY = Math.max(maxY, by + box.offsetHeight + 40);
    (d.nodes[id].choices || []).forEach((c, i) => {
      const r = rows[i];
      const x0 = bx + NODE_W, y0 = by + r.offsetTop + r.offsetHeight / 2;
      if (c.goto === D.END || !S.boxes[c.goto]) {
        const col = c.goto === D.END ? '#7680b0' : '#ff4b5c';
        paths.push(`<path d="M${x0} ${y0} h18" stroke="${col}" fill="none"/><circle cx="${x0 + 22}" cy="${y0}" r="4" fill="${col}"/>`);
        return;
      }
      const t = S.boxes[c.goto].box, x1 = t.offsetLeft, y1 = t.offsetTop + 11;
      const back = x1 <= x0;
      const dx = Math.max(40, Math.abs(x1 - x0) / 2);
      const dpath = back ? `M${x0} ${y0} C${x0 + 60} ${y0} ${x1 - 60} ${y1} ${x1} ${y1}` : `M${x0} ${y0} C${x0 + dx} ${y0} ${x1 - dx} ${y1} ${x1} ${y1}`;
      const col = id === S.node || c.goto === S.node ? '#ff3ea5' : (c.if || []).length ? '#ffb02e' : '#3ef2ff';
      paths.push(`<path d="${dpath}" stroke="${col}" stroke-width="1.5" fill="none" opacity="0.85" marker-end="url(#ct-arr)"/>`);
    });
  }
  svg.setAttribute('width', maxX); svg.setAttribute('height', maxY);
  svg.innerHTML = `<defs><marker id="ct-arr" viewBox="0 0 8 8" refX="7" refY="4" markerWidth="7" markerHeight="7" orient="auto"><path d="M0 0 L8 4 L0 8 z" fill="#c9d3ff"/></marker></defs>${paths.join('')}`;
  inner.style.width = maxX + 'px'; inner.style.height = maxY + 'px';
}
function scrollToNode(id) {
  const b = S.boxes && S.boxes[id];
  if (b) S.graph.scrollTo({ left: Math.max(0, b.box.offsetLeft - 60), top: Math.max(0, b.box.offsetTop - 40), behavior: 'smooth' });
}
function onMove(e) {
  if (!S || !S.drag) return;
  const dr = S.drag;
  const nx = Math.max(0, Math.round((dr.x + e.clientX - dr.sx) / 10) * 10), ny = Math.max(0, Math.round((dr.y + e.clientY - dr.sy) / 10) * 10);
  if (Math.abs(e.clientX - dr.sx) + Math.abs(e.clientY - dr.sy) > 3) dr.moved = true;
  if (!dr.moved) return;
  dr.nx = nx; dr.ny = ny;
  const b = S.boxes[dr.id];
  if (b) { b.box.style.left = nx + 'px'; b.box.style.top = ny + 'px'; }
}
function onUp() {
  if (!S || !S.drag) return;
  const dr = S.drag;
  S.drag = null;
  if (!dr.moved) return;
  S.dragJustMoved = true;
  setTimeout(() => { if (S) S.dragJustMoved = false; }, 0);
  edit((d) => {
    if (!d[D.LAYOUT_KEY]) d[D.LAYOUT_KEY] = {};
    // keep every node where it is shown now, so dragging one does not move the others
    for (const [id, p] of Object.entries(S.pos)) if (!d[D.LAYOUT_KEY][id]) d[D.LAYOUT_KEY][id] = p.slice();
    d[D.LAYOUT_KEY][dr.id] = [dr.nx, dr.ny];
  });
}
function onKey(e) {
  if (!S || !S.root.isConnected || S.root.offsetParent === null) return;
  const mod = e.ctrlKey || e.metaKey, k = e.key.toLowerCase();
  if (mod && k === 's') { e.preventDefault(); save(); return; }
  if (isTyping(e) || e.target === S.screen) return;
  if (mod && k === 'z' && !e.shiftKey) { e.preventDefault(); undo(); return; }
  if (mod && (k === 'y' || (k === 'z' && e.shiftKey))) { e.preventDefault(); redo(); return; }
  if (mod || e.altKey) return;
  if (k === 'a') { addNode(); return; }
  if ((e.key === 'Delete' || e.key === 'Backspace') && S.node) { e.preventDefault(); deleteNode(S.node); }
}

// ------------------------------------------------------------------ play-through preview (C16)

function resetSim() {
  S.sim = D.newSim({ factions: S.meta.factions || D.FACTIONS });
  S.log = [];
}
function restartPlay() {
  if (!S.doc) { S.play = null; renderPlay(); return; }
  const start = D.startNode(S.doc, S.sim);
  S.log = S.log.slice(-20);
  if (!start) { S.play = { node: null, ended: true, why: 'no start node holds' }; renderPlay(); renderGraph(); return; }
  S.play = { node: start, typed: 0, sel: 0, ended: false };
  logEvents(D.enter(S.doc, S.sim, start).events);
  startTyping();
}
function logEvents(evs) {
  for (const ev of evs) {
    const t = ev.type === 'offer' ? `JOB CARD: ${ev.job} offered` : ev.type === 'accept' ? `job ${ev.job} accepted (active)` : ev.type === 'vendor' ? `opens the ${ev.vendor} vendor screen`
      : ev.type === 'jobboard' ? 'opens the job board' : ev.type === 'shard' ? `shard ${ev.n} found` : JSON.stringify(ev);
    S.log.push(t);
  }
  renderPlayCtl();
}
function startTyping() {
  clearInterval(S.typer);
  const node = S.play && S.doc.nodes[S.play.node];
  if (!node) return;
  const full = D.wrapText(node.text).join('\n').length;
  S.typer = setInterval(() => {
    if (!S || !S.play || S.play.ended) { clearInterval(S && S.typer); return; }
    S.play.typed = Math.min(full, S.play.typed + 2);
    if (S.play.typed >= full) clearInterval(S.typer);
    renderPlay();
  }, 33);
  renderPlay(); renderGraph();
}
function cross() {   // ×
  const p = S.play;
  if (!p || p.ended) { restartPlay(); return; }
  const node = S.doc.nodes[p.node];
  const full = D.wrapText(node.text).join('\n').length;
  if (p.typed < full) { p.typed = full; clearInterval(S.typer); renderPlay(); return; }
  const vis = D.visibleChoices(node, S.sim);
  if (!vis.length) { endPlay('the node has no choice left: × closes'); return; }
  const r = D.choose(S.doc, S.sim, p.node, vis[Math.min(p.sel, vis.length - 1)]);
  logEvents(r.events);
  if (r.next === D.END) { endPlay('goto end'); return; }
  S.play = { node: r.next, typed: 0, sel: 0, ended: false };
  logEvents(D.enter(S.doc, S.sim, r.next).events);
  startTyping();
}
function endPlay(why) { S.play = { node: null, ended: true, why }; clearInterval(S.typer); renderPlay(); renderGraph(); renderPlayCtl(); }
function onPlayKey(e) {
  if (!S.play) return;
  const k = e.key.toLowerCase();
  if (k === 'arrowup' || k === 'arrowdown') {
    e.preventDefault();
    const node = S.doc.nodes[S.play.node];
    const n = node ? D.visibleChoices(node, S.sim).length : 0;
    if (n) S.play.sel = (S.play.sel + (k === 'arrowup' ? n - 1 : 1)) % n;
    renderPlay();
  } else if (k === 'x' || k === 'enter' || k === ' ') { e.preventDefault(); cross(); }
  else if (k === 'o' || k === 'escape' || k === 'backspace') {   // ○ backs out of a choice list (= end)
    e.preventDefault();
    const node = S.doc.nodes[S.play.node];
    if (node && D.visibleChoices(node, S.sim).length) endPlay('○ backed out (end)');
  }
}
function renderPlay() {
  const sc = S.screen;
  if (!sc) return;
  sc.innerHTML = '';
  const night = S.sim && (Math.floor(S.sim.minute / 60) >= 20 || Math.floor(S.sim.minute / 60) < 6);
  sc.classList.toggle('ct-night', !!night);
  if (!S.doc) return;
  const hhmm = `${String(Math.floor(S.sim.minute / 60)).padStart(2, '0')}:${String(S.sim.minute % 60).padStart(2, '0')}`;
  sc.append(h('div', { class: 'ct-hud' }, `${hhmm}  DAY ${S.sim.day + 1}  ${S.sim.job ? 'JOB ' + S.sim.job.toUpperCase() : ''}  ${S.sim.credits} CR  ${S.sim.data} DATA`));
  const p = S.play;
  if (!p || p.ended) {
    sc.append(h('div', { class: 'ct-ended' }, h('div', { style: 'text-align:center' }, `— dialogue closed${p && p.why ? ` (${p.why})` : ''} —`, h('br'), h('br'),
      h('button', { class: 'mp-btn mp-primary', onclick: () => { restartPlay(); sc.focus(); } }, '▶ Talk again (×)'))));
    return;
  }
  const node = S.doc.nodes[p.node];
  const text = D.wrapText(node.text).join('\n').slice(0, p.typed);
  const pName = S.doc.portrait;
  const pic = pName ? S.cache.get(pName) : null;
  const portrait = pName ? h('div', { class: 'ct-portrait' }) : null;
  if (portrait) {
    if (pic) { const cv = h('canvas', { width: 64, height: 64 }); const g = cv.getContext('2d'); g.imageSmoothingEnabled = false; g.drawImage(pic.im, 0, 0, pic.cw, pic.ch, 0, 0, 64, 64); portrait.append(cv); }
    else portrait.append(h('span', {}, pName));
  }
  const box = h('div', { class: `ct-box${portrait ? '' : ' ct-noportrait'}` }, portrait,
    h('div', { class: 'ct-speaker', style: `color:${FACTION_COLOR[S.doc.faction] || '#3ef2ff'}` }, String(S.doc.speaker || '').toUpperCase()),
    h('div', { class: 'ct-boxtext' }, text + (p.typed < D.wrapText(node.text).join('\n').length ? '▌' : '')));
  sc.append(box);
  const full = p.typed >= D.wrapText(node.text).join('\n').length;
  const vis = D.visibleChoices(node, S.sim);
  if (full && vis.length) {
    if (p.sel >= vis.length) p.sel = 0;
    sc.append(h('div', { class: 'ct-boxchoices' }, vis.map((ci, k) => h('div', { class: k === p.sel ? 'on' : '', onclick: () => { p.sel = k; cross(); } }, node.choices[ci].text))));
  } else if (full) box.append(h('div', { class: 'ct-small', style: 'text-align:right' }, '× close'));
}
function renderPlayCtl() {
  const c = S.playCtl;
  if (!c) return;
  c.innerHTML = '';
  const s = S.sim;
  const cx = ctxLists();
  const redraw = () => { renderPlay(); renderGraph(); };
  c.append(h('div', { class: 'ct-row' },
    h('button', { class: 'mp-btn mp-primary', onclick: () => { restartPlay(); S.screen.focus(); } }, '▶ Restart'),
    h('button', { class: 'mp-btn', title: 'flags, rep, jobs and money back to a fresh world', onclick: () => { resetSim(); restartPlay(); renderPlayCtl(); } }, 'Reset world'),
    h('button', { class: 'mp-btn', onclick: () => { S.playOpen = !S.playOpen; S.playPanel.classList.toggle('mp-closed', !S.playOpen); } }, S.playOpen ? 'Hide' : 'Show')),
  h('label', { class: 'ct-rep' }, h('span', {}, 'time'), h('input', { type: 'range', min: 0, max: 1410, step: 30, value: s.minute, oninput: (e) => { s.minute = +e.target.value; redraw(); renderTime(); } }),
    S.timeEl = h('span', {})));
  const renderTime = () => { S.timeEl.textContent = `${String(Math.floor(s.minute / 60)).padStart(2, '0')}h`; };
  renderTime();
  for (const f of cx.factions) {
    const val = h('span', {}, String(s.rep[f] ?? 0));
    c.append(h('label', { class: 'ct-rep', style: `color:${FACTION_COLOR[f] || '#fff'}` }, h('span', {}, f),
      h('input', { type: 'range', min: -100, max: 100, step: 5, value: s.rep[f] ?? 0, oninput: (e) => { s.rep[f] = +e.target.value; val.textContent = e.target.value; redraw(); } }), val));
  }
  c.append(field('active job', select([['', '— none —'], ...cx.job_ids], s.job ?? '', (v) => { s.job = v || null; redraw(); })));
  if (cx.job_ids.length) c.append(h('div', { class: 'mp-hint' }, 'done jobs'), h('div', { class: 'mp-checks' }, cx.job_ids.map((j) => h('label', {},
    h('input', { type: 'checkbox', checked: s.done.has(j), onchange: (e) => { if (e.target.checked) s.done.add(j); else s.done.delete(j); redraw(); } }), j))));
  c.append(h('div', { class: 'mp-row2' },
    field('CR', h('input', { type: 'number', value: s.credits, onchange: (e) => { s.credits = Math.max(0, +e.target.value | 0); redraw(); } })),
    field('DATA', h('input', { type: 'number', value: s.data, onchange: (e) => { s.data = Math.max(0, +e.target.value | 0); redraw(); } }))));
  c.append(h('div', { class: 'mp-hint' }, 'flags'), h('div', { class: 'mp-checks' }, cx.flags.length ? cx.flags.map((f) => h('label', {},
    h('input', { type: 'checkbox', checked: s.flags.has(f), onchange: (e) => { if (e.target.checked) s.flags.add(f); else s.flags.delete(f); redraw(); } }), f)) : h('span', { class: 'mp-hint' }, 'none used yet')));
  c.append(h('div', { class: 'ct-log' }, S.log.length ? S.log.slice(-8).map((l) => h('div', {}, '» ' + l)) : 'effects show here'));
}
