// JOBS & LORE (docs/CITY_SPEC.md C17-C22, C32; 8.6 C90-C99): data/jobs.json as a list with a form per
// job (giver, kind fields, entrance, brief with its length limit, reward with rep per faction,
// conditions, repeat, hours), the story view (which job's reward flag or completion unlocks which, as
// a dependency graph) and the 12 lore shards of data/lore.json. Rules: lib/jobs_model.js.
import { History } from '../lib/history.js';
import * as J from '../lib/jobs_model.js';
import { parseCond, FACTIONS, LINE_W } from '../lib/dialogue_model.js';
import { h, ensureCss, isTyping, clone, select, field, condList, rulerText, issueRows, issueBadge, FACTION_COLOR } from '../ui/city_ui.js';

let S = null;

export default { id: 'jobs', title: 'JOBS & LORE', mount, unmount, open: openArgs, show, beforeLeave, get dirty() { return dirty(); } };

async function mount(root, ctx, args) {
  ensureCss();
  S = { root, ctx, api: ctx.api, meta: ctx.meta || {}, jobs: null, lore: null, savedJobs: null, savedLore: null, hist: null,
    sel: 0, view: 'job', local: [], loreIssues: [], server: null, listeners: [] };
  root.innerHTML = '';
  root.append(build());
  on(document, 'keydown', onKey);
  await load();
  if (args) openArgs(args);
}
function unmount() { if (!S) return; for (const [t, ev, fn] of S.listeners) t.removeEventListener(ev, fn); S = null; }
function on(t, ev, fn) { t.addEventListener(ev, fn); S.listeners.push([t, ev, fn]); }
function show() { if (S.view === 'story') renderMain(); }
function beforeLeave() { return true; }
/** ctx.open('jobs', {job?, view?}) */
function openArgs(args) {
  if (!S || !args) return;
  if (args.job && S.jobs) { const i = S.jobs.jobs.findIndex((j) => j.id === args.job); if (i >= 0) { S.sel = i; S.view = 'job'; } }
  if (args.view) S.view = args.view;
  renderAll();
}

function build() {
  S.list = h('ul', { class: 'mp-list' });
  const side = h('aside', { class: 'mp-side' },
    h('div', { class: 'mp-side-head' },
      h('h3', {}, 'Jobs ', h('small', {}, 'data/jobs.json')),
      h('div', { class: 'mp-side-btns' },
        h('button', { class: 'mp-btn', title: 'New run job', onclick: () => cmdNew('run') }, '+run'),
        h('button', { class: 'mp-btn', title: 'New infiltration job', onclick: () => cmdNew('infil') }, '+infil'),
        h('button', { class: 'mp-btn', title: 'Duplicate', onclick: cmdDup }, 'Dup'),
        h('button', { class: 'mp-btn mp-danger', title: 'Delete', onclick: cmdDel }, 'Del')),
      h('div', { class: 'mp-side-btns' },
        h('button', { class: 'mp-btn', title: 'Move up', onclick: () => move(-1) }, '↑'),
        h('button', { class: 'mp-btn', title: 'Move down', onclick: () => move(1) }, '↓'))),
    S.list);
  S.viewBtns = {};
  const vb = (id, label, key) => (S.viewBtns[id] = h('button', { class: 'mp-btn', title: `${label} (${key})`, onclick: () => { S.view = id; renderAll(); } }, label));
  S.dirtyEl = h('span', { class: 'mp-dirty' });
  S.summary = h('span');
  S.undoBtn = h('button', { class: 'mp-btn', title: 'Undo (Ctrl+Z)', onclick: undo }, '↶');
  S.redoBtn = h('button', { class: 'mp-btn', title: 'Redo (Ctrl+Y)', onclick: redo }, '↷');
  S.saveBtn = h('button', { class: 'mp-btn mp-primary', title: 'Save jobs.json and lore.json (Ctrl+S)', onclick: save }, 'Save');
  const bar = h('div', { class: 'mp-bar' }, vb('job', 'Job', 'J'), vb('story', 'Story', 'T'), vb('lore', 'Lore', 'L'), S.dirtyEl, h('span', { class: 'mp-grow' }),
    S.summary, S.undoBtn, S.redoBtn, S.saveBtn);
  S.body = h('div', { class: 'ct-form' });
  const main = h('main', { class: 'mp-main' }, bar, S.body);
  S.storyBox = h('div', { class: 'ct-story' });
  S.issues = h('ul', { class: 'mp-issues' });
  S.serverIssues = h('ul', { class: 'mp-issues' });
  const props = h('aside', { class: 'mp-props' },
    h('h3', {}, 'Story ', h('small', {}, 'reward flag / job:done → unlocks')), S.storyBox,
    h('h3', {}, 'Live check'), S.issues,
    h('h3', {}, 'Server check ', h('small', {}, 'on save')), S.serverIssues,
    h('h3', {}, 'Keys'),
    h('div', { class: 'mp-kbd' }, h('b', {}, 'J'), ' job ', h('b', {}, 'T'), ' story ', h('b', {}, 'L'), ' lore ', h('b', {}, 'Alt+↑↓'), ' next / previous job ',
      h('b', {}, 'Ctrl+Z / Y'), ' undo / redo ', h('b', {}, 'Ctrl+S'), ' save'));
  return h('div', { class: 'mp ct ct-jobs', tabindex: '-1' }, side, main, props);
}

// ------------------------------------------------------------------ files

async function load() {
  S.newFiles = [];
  try { S.jobs = J.normalizeJobs(await S.api.dataGet('jobs')); S.savedJobs = J.serializeJobs(S.jobs); }
  catch (e) {
    S.jobs = J.newJobs(); S.savedJobs = null; S.newFiles.push('jobs.json');
    if (!/ 404 /.test(e.message)) S.ctx.toast(`Could not read data/jobs.json: ${e.message}`, 'error');
  }
  try { S.lore = J.normalizeLore(await S.api.dataGet('lore')); S.savedLore = J.serializeLore(S.lore); }
  catch (e) {
    S.lore = J.newLore(); S.savedLore = null; S.newFiles.push('lore.json');
    if (!/ 404 /.test(e.message)) S.ctx.toast(`Could not read data/lore.json: ${e.message}`, 'error');
  }
  S.hist = new History({ jobs: S.jobs, lore: S.lore });
  S.sel = 0;
  renderAll();
}
const jobsDirty = () => S.jobs && (S.savedJobs == null ? S.jobs.jobs.length > 0 : J.serializeJobs(S.jobs) !== S.savedJobs);
const loreDirty = () => S.lore && (S.savedLore == null ? S.lore.lore.some((t) => t) : J.serializeLore(S.lore) !== S.savedLore);
function dirty() { return !!(S && (jobsDirty() || loreDirty())); }
async function save() {
  const out = [];
  try {
    if (jobsDirty() || S.savedJobs == null) {
      const r = await S.api.dataPut('jobs', S.jobs);
      S.savedJobs = J.serializeJobs(S.jobs);
      out.push(...((r && r.issues) || []).map((i) => Object.assign({}, i, { msg: `jobs: ${i.msg}` })));
    }
    if (loreDirty() || S.savedLore == null) {
      const r = await S.api.dataPut('lore', S.lore);
      S.savedLore = J.serializeLore(S.lore);
      out.push(...((r && r.issues) || []).map((i) => Object.assign({}, i, { msg: `lore: ${i.msg}` })));
    }
    S.server = out;
    const e = out.filter((i) => i.level === 'error').length;
    S.ctx.toast(`Saved data/jobs.json and data/lore.json${e ? ` with ${e} error(s)` : ''}`, e ? 'warn' : 'info');
  } catch (err) { S.ctx.toast(`Save failed: ${err.message}`, 'error'); }
  renderAll();
}

// ------------------------------------------------------------------ edits

function commit() {
  const now = { jobs: S.jobs, lore: S.lore };
  if (JSON.stringify(now) !== JSON.stringify(S.hist.now)) S.hist.push(now);
  renderAll();
}
function edit(fn) { fn(S.jobs, S.lore); commit(); }
function restore(st) { if (!st) return; S.jobs = J.normalizeJobs(st.jobs); S.lore = J.normalizeLore(st.lore); S.sel = Math.min(S.sel, Math.max(0, S.jobs.jobs.length - 1)); renderAll(); }
function undo() { restore(S.hist.undo()); }
function redo() { restore(S.hist.redo()); }
function cmdNew(kind) {
  const ids = S.jobs.jobs.map((j) => j.id);
  let id = 'job'; for (let i = 1; ids.includes(id); i++) id = `job_${i + 1}`;
  const n = prompt('Id of the new job (a-z, 0-9, _):', id);
  if (n == null) return;
  const v = n.trim();
  if (!J.ID_RE.test(v) || ids.includes(v)) { S.ctx.toast(`"${v}" is not a free valid id`, 'error'); return; }
  edit((d) => d.jobs.splice(S.sel + 1, 0, J.newJob(v, kind)));
  S.sel = Math.min(S.sel + 1, S.jobs.jobs.length - 1); S.view = 'job'; renderAll();
}
function cmdDup() {
  const j = S.jobs.jobs[S.sel];
  if (!j) return;
  const c = clone(j);
  const ids = S.jobs.jobs.map((x) => x.id);
  let id = `${j.id}_2`; for (let i = 3; ids.includes(id); i++) id = `${j.id}_${i}`;
  c.id = id;
  edit((d) => d.jobs.splice(S.sel + 1, 0, c));
  S.sel++; renderAll();
}
function cmdDel() {
  const j = S.jobs.jobs[S.sel];
  if (!j || !confirm(`Delete job "${j.id}"?`)) return;
  edit((d) => d.jobs.splice(S.sel, 1));
  S.sel = Math.max(0, Math.min(S.sel, S.jobs.jobs.length - 1)); renderAll();
}
function move(dir) {
  const i = S.sel, k = i + dir;
  if (!S.jobs.jobs[i] || !S.jobs.jobs[k]) return;
  edit((d) => { [d.jobs[i], d.jobs[k]] = [d.jobs[k], d.jobs[i]]; });
  S.sel = k; renderAll();
}
function renameJob(i, v) {
  const old = S.jobs.jobs[i].id;
  if (v === old) return;
  if (!J.ID_RE.test(v) || S.jobs.jobs.some((j) => j.id === v)) { S.ctx.toast(`"${v}" is not a free valid id`, 'error'); renderMain(); return; }
  let n = 0;
  edit((d) => {
    d.jobs[i].id = v;
    for (const j of d.jobs) if (Array.isArray(j.if)) j.if = j.if.map((c) => { const r = c.replace(new RegExp(`^job:(active|done):${old}$`), `job:$1:${v}`); if (r !== c) n++; return r; });
  });
  S.ctx.toast(`Renamed ${old} → ${v}${n ? ` (${n} condition${n > 1 ? 's' : ''} follow)` : ''}. Dialogues that name "${old}" do not follow.`, 'info');
}

// ------------------------------------------------------------------ render

function checkMeta() {
  const m = { factions: S.meta.factions };
  if ((S.meta.city_maps || []).length) { m.npc_ids = S.meta.npc_ids; m.city_ents = S.meta.city_ents; }
  return m;
}
function renderAll() {
  if (!S) return;
  S.local = J.validateJobs(S.jobs, checkMeta());
  S.loreIssues = J.validateLore(S.lore);
  for (const [id, b] of Object.entries(S.viewBtns)) b.classList.toggle('mp-on', id === S.view);
  const dt = dirty();
  S.dirtyEl.textContent = dt ? '● unsaved' : S.newFiles.length ? `(${S.newFiles.join(', ')} not there yet)` : '';
  S.ctx.setDirty && S.ctx.setDirty(dt);
  S.undoBtn.disabled = !S.hist.canUndo; S.redoBtn.disabled = !S.hist.canRedo;
  S.summary.innerHTML = '';
  S.summary.append(issueBadge(S.local.concat(S.loreIssues)), ` ${S.jobs.jobs.length} jobs `);
  renderList(); renderMain(); renderStory(S.storyBox, true); renderIssues();
}
function renderList() {
  S.list.innerHTML = '';
  if (!S.jobs.jobs.length) S.list.append(h('li', { class: 'mp-empty' }, 'No jobs yet: +run / +infil'));
  S.jobs.jobs.forEach((j, i) => {
    const mine = S.local.filter((x) => x.job === j.id);
    S.list.append(h('li', { class: i === S.sel ? 'on' : '', onclick: () => { S.sel = i; if (S.view === 'lore') S.view = 'job'; renderAll(); } },
      h('span', { class: `ct-kindtag ${j.kind}` }, j.kind === 'infil' ? `I${j.level ?? '?'}` : `R${j.tier ?? '?'}`), ' ', j.id,
      h('span', { class: 'mp-badge' }, issueBadge(mine))));
  });
}
function renderMain() {
  const b = S.body;
  b.innerHTML = '';
  if (S.view === 'lore') return renderLore(b);
  if (S.view === 'story') {
    b.append(h('h3', {}, 'Story ', h('small', {}, 'columns = how many jobs must be done first; arrows = reward flag or job:done')));
    const big = h('div', { class: 'ct-story', style: 'max-height:none' });
    b.append(big);
    renderStory(big, false);
    return;
  }
  const j = S.jobs.jobs[S.sel];
  if (!j) { b.append(h('div', { class: 'mp-hint' }, 'No job selected.')); return; }
  renderJob(b, j, S.sel);
}

function renderJob(b, j, i) {
  const set = (k) => (v) => edit((d) => { if (v === undefined) delete d.jobs[i][k]; else d.jobs[i][k] = v; });
  const facs = S.meta.factions || FACTIONS;
  const ents = S.meta.city_ents || [];
  const g = J.parseGiver(j.giver);
  const flags = S.meta.flags || [];
  const cx = { flags, factions: facs, job_ids: S.jobs.jobs.map((x) => x.id) };
  const sec = h('section');
  sec.append(h('h3', {}, `Job ${i + 1}: ${j.id}`),
    field('id', h('input', { type: 'text', value: j.id ?? '', onchange: (e) => renameJob(i, e.target.value.trim()) })),
    field('title', rulerText(j.title, 1, (v) => set('title')(v), { width: J.TITLE_MAX }), `one job board line, at most ${J.TITLE_MAX}`));
  // giver
  const giverTarget = g.type === 'npc'
    ? select([['', '— pick —'], ...(S.meta.npc_ids || []).map((x) => [x, x])], g.id ?? '', (v) => set('giver')(`npc:${v}`))
    : g.type === 'place'
      ? select([['', '— pick —'], ...ents.filter((e) => e.kind === 'entrance').map((e) => [e.id, `${e.id} (${e.target || '?'})`])], g.id ?? '', (v) => set('giver')(`place:${v}`))
      : null;
  sec.append(field('giver', h('span', { class: 'ct-row' },
    select([['npc', 'npc'], ['board', 'job board'], ['place', 'place']], g.type || 'board', (v) => set('giver')(v === 'board' ? 'board' : `${v}:`)), giverTarget,
    g.type === 'npc' && g.id ? h('button', { class: 'ct-link', onclick: () => {
      const e = ents.find((x) => x.id === g.id);
      S.ctx.open('dialogue', { id: (e && e.dialogue) || g.id });
    } }, 'dialogue →') : null), 'npc:<id> (offered in its dialogue with job:offer), board (C19) or place:<entrance> (offers itself when entered)'));
  // kind
  sec.append(field('kind', select(J.KINDS, j.kind, (v) => edit((d) => J.setKind(d.jobs[i], v)))));
  if (j.kind === 'run') sec.append(field('tier', select(J.TIERS, j.tier ?? 1, (v) => set('tier')(+v))));
  if (j.kind === 'infil') sec.append(field('level', select(J.LEVELS, j.level ?? 0, (v) => set('level')(+v))), field('mission', select(J.MISSIONS, j.mission ?? 'codes', (v) => set('mission')(v))));
  const entrances = ents.filter((e) => e.kind === 'entrance');
  const atE = ents.find((e) => e.id === j.at);
  sec.append(field('at', h('span', { class: 'ct-row' },
    entrances.length ? select([['', '— pick —'], ...entrances.map((e) => [e.id, `${e.id} (${e.target || '?'})`])], j.at ?? '', (v) => set('at')(v))
      : h('input', { type: 'text', value: j.at ?? '', placeholder: 'entrance id (no district yet)', onchange: (e) => set('at')(e.target.value.trim()) }),
    atE ? h('button', { class: 'ct-link', onclick: () => S.ctx.open('city', { name: atE.city, entity: atE.id }) }, 'map →') : null), 'the entrance where the mission starts (C18)'));
  sec.append(h('div', { class: 'mp-hint' }, `brief (the job card: ${J.BRIEF_LINES} lines of ${LINE_W})`), rulerText(j.brief, J.BRIEF_LINES, (v) => set('brief')(v)));
  // reward
  const r = j.reward || {};
  const setR = (k, v) => edit((d) => { const o = d.jobs[i]; if (!o.reward) o.reward = {}; if (v === undefined) delete o.reward[k]; else o.reward[k] = v; });
  const num = (v, onSet) => h('input', { type: 'number', value: v ?? '', onchange: (e) => onSet(e.target.value === '' ? undefined : Math.round(+e.target.value)) });
  sec.append(h('h3', {}, 'Reward ', h('small', {}, 'on top of the normal DATA when won (C22)')),
    h('div', { class: 'mp-row2' }, field('data', num(r.data, (v) => setR('data', v))), field('credits', num(r.credits, (v) => setR('credits', v)))),
    h('div', { class: 'mp-hint' }, 'reputation per faction (empty = no change)'),
    h('div', { class: 'ct-repgrid' }, facs.map((f) => h('label', { class: 'mp-field', style: `color:${FACTION_COLOR[f] || '#fff'}` }, h('span', {}, f),
      num((r.rep || {})[f], (v) => edit((d) => { const o = d.jobs[i]; if (!o.reward) o.reward = {}; if (!o.reward.rep) o.reward.rep = {}; if (v === undefined || v === 0) delete o.reward.rep[f]; else o.reward.rep[f] = v; }))))),
    field('flag', h('span', {}, h('input', { type: 'text', value: r.flag ?? '', list: 'ct-job-flags', placeholder: 'set when won', onchange: (e) => setR('flag', e.target.value.trim() || undefined) }),
      h('datalist', { id: 'ct-job-flags' }, flags.map((f) => h('option', { value: f })))), 'set when the mission is won; other jobs can need it'));
  sec.append(h('h3', {}, 'Offered when'), h('div', { class: 'mp-hint' }, 'if (C15 conditions, all must hold)'),
    condList(j.if, 'if', cx, (l) => set('if')(l), { parse: (s) => parseCond(s, cx) }),
    h('label', { class: 'mp-field', title: 'repeat: true comes back the next day (C21)' }, h('span', {}, 'repeat'),
      h('input', { type: 'checkbox', checked: !!j.repeat, onchange: (e) => set('repeat')(e.target.checked) })));
  const hv = Array.isArray(j.hours) ? j.hours : [0, 24];
  sec.append(field('hours', h('span', { class: 'ct-row' },
    num(hv[0], (v) => set('hours')([v ?? 0, hv[1]])), '–', num(hv[1], (v) => set('hours')([hv[0], v ?? 24]))), 'offered from..to (0..24)'));
  const deps = J.jobDeps(S.jobs);
  const needs = deps.edges.filter((e) => e.to === j.id), opens = deps.edges.filter((e) => e.from === j.id);
  sec.append(h('h3', {}, 'Story'),
    h('div', { class: 'mp-hint' }, needs.length ? `needs: ${needs.map((e) => `${e.from} (${e.via})`).join(', ')}` : 'needs nothing: open from the start'),
    h('div', { class: 'mp-hint' }, opens.length ? `unlocks: ${opens.map((e) => e.to).join(', ')}` : 'unlocks no other job'));
  const unknown = Object.keys(j).filter((k) => !J.JOB_KEYS.includes(k));
  if (unknown.length) sec.append(h('div', { class: 'mp-hint' }, `other keys kept as they are: ${unknown.join(', ')}`));
  b.append(sec);
}

function renderStory(box, small) {
  box.innerHTML = '';
  const dep = J.jobDeps(S.jobs);
  if (!S.jobs.jobs.length) { box.append(h('div', { class: 'mp-hint', style: 'padding:8px' }, 'No jobs yet.')); return; }
  const W = small ? 120 : 190, H = small ? 30 : 48, GX = small ? 40 : 70, GY = small ? 10 : 18;
  const col = {}, pos = {};
  for (const id of dep.order) { const d = dep.depth[id] ?? 0; col[d] = (col[d] || 0) + 1; pos[id] = [10 + d * (W + GX), 10 + (col[d] - 1) * (H + GY)]; }
  const maxX = Math.max(...Object.values(pos).map((p) => p[0])) + W + 10, maxY = Math.max(...Object.values(pos).map((p) => p[1])) + H + 10;
  const cyc = new Set(dep.cycles.flat().concat(dep.left || []));
  const esc = (s) => String(s ?? '').replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' })[c]);
  let svg = `<svg xmlns="http://www.w3.org/2000/svg" width="${maxX}" height="${maxY}"><defs><marker id="ct-sarr${small ? 's' : ''}" viewBox="0 0 8 8" refX="7" refY="4" markerWidth="6" markerHeight="6" orient="auto"><path d="M0 0 L8 4 L0 8 z" fill="#3ef2ff"/></marker></defs>`;
  for (const e of dep.edges) {
    const a = pos[e.from], c = pos[e.to];
    if (!a || !c) continue;
    const x0 = a[0] + W, y0 = a[1] + H / 2, x1 = c[0], y1 = c[1] + H / 2;
    const bad = cyc.has(e.from) && cyc.has(e.to);
    svg += `<path d="M${x0} ${y0} C${x0 + GX / 2} ${y0} ${x1 - GX / 2} ${y1} ${x1} ${y1}" stroke="${bad ? '#ff4b5c' : '#3ef2ff'}" fill="none" opacity="0.8" marker-end="url(#ct-sarr${small ? 's' : ''})"><title>${esc(e.via)}</title></path>`;
    if (!small) svg += `<text x="${(x0 + x1) / 2}" y="${(y0 + y1) / 2 - 3}" fill="#7680b0" font-size="9" text-anchor="middle">${esc(e.via.replace(/^flag:/, ''))}</text>`;
  }
  S.jobs.jobs.forEach((j, i) => {
    const p = pos[j.id];
    if (!p) return;
    const on = i === S.sel, bad = cyc.has(j.id) || S.local.some((x) => x.job === j.id && x.level === 'error');
    const stroke = on ? '#ff3ea5' : bad ? '#ff4b5c' : j.kind === 'infil' ? '#3ef2ff' : '#ffb02e';
    svg += `<g class="ct-sj" data-i="${i}"><rect x="${p[0]}" y="${p[1]}" width="${W}" height="${H}" rx="4" fill="#111733" stroke="${stroke}" stroke-width="${on ? 2 : 1}"/>`;
    svg += `<text x="${p[0] + 6}" y="${p[1] + (small ? 13 : 16)}" fill="#fff" font-size="${small ? 9 : 11}">${esc(String(j.title || j.id).slice(0, small ? 18 : 26))}</text>`;
    svg += `<text x="${p[0] + 6}" y="${p[1] + (small ? 25 : 32)}" fill="#7680b0" font-size="${small ? 8 : 9}">${esc(`${j.kind === 'infil' ? `infil L${j.level}` : `run T${j.tier}`} · ${j.giver || '?'}`)}</text>`;
    if (!small && j.repeat) svg += `<text x="${p[0] + W - 14}" y="${p[1] + 16}" fill="#7dff8a" font-size="10">↻</text>`;
    if (!small) svg += `<text x="${p[0] + 6}" y="${p[1] + 44}" fill="#ffb02e" font-size="8">${esc(j.reward && j.reward.flag ? '⚑ ' + j.reward.flag : '')}</text>`;
    svg += '</g>';
  });
  svg += '</svg>';
  box.innerHTML = svg;
  box.querySelectorAll('g.ct-sj').forEach((el) => el.addEventListener('click', () => { S.sel = +el.dataset.i; if (!small) S.view = 'job'; renderAll(); }));
  if (dep.cycles.length) box.append(h('div', { class: 'mp-hint', style: 'color:#ff4b5c;padding:4px' }, `cycle: ${dep.cycles.map((c) => c.join(' → ')).join('; ')}`));
}

function renderLore(b) {
  const sec = h('section', { class: 'ct-lore' });
  sec.append(h('h3', {}, 'Lore ', h('small', {}, `data/lore.json: ${S.lore.lore.length} shards (C32: 12); shard entities pick them by index a`)));
  S.lore.lore.forEach((t, i) => {
    sec.append(h('div', { class: 'ct-lore-row' }, h('b', {}, String(i)),
      rulerText(t, J.LORE_LINES, (v) => edit((d, l) => { l.lore[i] = v; })),
      h('div', {}, h('button', { class: 'mp-btn', title: 'up', disabled: i === 0, onclick: () => edit((d, l) => { [l.lore[i - 1], l.lore[i]] = [l.lore[i], l.lore[i - 1]]; }) }, '↑'),
        h('button', { class: 'mp-btn mp-danger', title: 'delete (later shards move up one index)', onclick: () => { if (confirm(`Delete shard ${i}? Later shards move up one index.`)) edit((d, l) => { l.lore.splice(i, 1); }); } }, '✕'))));
  });
  sec.append(h('button', { class: 'mp-btn', disabled: S.lore.lore.length >= J.LORE_MAX, onclick: () => edit((d, l) => { l.lore.push(''); }) }, '+ shard'));
  b.append(sec);
}
function renderIssues() {
  const pick = (i) => {
    if (i.shard != null) { S.view = 'lore'; renderAll(); return; }
    const k = S.jobs.jobs.findIndex((j) => j.id === i.job);
    if (k >= 0) { S.sel = k; S.view = 'job'; renderAll(); }
  };
  issueRows(S.issues, S.local.concat(S.loreIssues), pick, (i) => i.job != null || i.shard != null);
  issueRows(S.serverIssues, S.server, () => {}, () => false, 'tools/mapgen: no problems (or no jobs module yet).');
}
function onKey(e) {
  if (!S || !S.root.isConnected || S.root.offsetParent === null) return;
  const mod = e.ctrlKey || e.metaKey, k = e.key.toLowerCase();
  if (mod && k === 's') { e.preventDefault(); save(); return; }
  if (isTyping(e)) return;
  if (mod && k === 'z' && !e.shiftKey) { e.preventDefault(); undo(); return; }
  if (mod && (k === 'y' || (k === 'z' && e.shiftKey))) { e.preventDefault(); redo(); return; }
  if (e.altKey && (e.key === 'ArrowUp' || e.key === 'ArrowDown')) {
    e.preventDefault();
    S.sel = Math.max(0, Math.min(S.jobs.jobs.length - 1, S.sel + (e.key === 'ArrowUp' ? -1 : 1))); renderAll(); return;
  }
  if (mod || e.altKey) return;
  if (k === 'j') { S.view = 'job'; renderAll(); }
  if (k === 't') { S.view = 'story'; renderAll(); }
  if (k === 'l') { S.view = 'lore'; renderAll(); }
}
