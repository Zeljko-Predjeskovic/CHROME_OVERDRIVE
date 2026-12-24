// Dialogues (docs/CITY_SPEC.md C12-C16). DOM-free: format, text wrapping (4 lines of 38), condition
// and effect grammar, the JS mirror of the dialogue checks, the graph (edges, BFS-depth layout) and a
// simulator that plays a dialogue like the game (dialogue.c is the authority).
//
// Files are kept as read: known keys are not reordered and unknown keys (like `_layout`, the graph
// positions) stay, so load -> save gives the identical text (D101).

export const LINE_W = 38, MAX_LINES = 4, MAX_CHOICES = 4;
export const FACTIONS = ['jackals', 'machine', 'fixers', 'street'];
export const VENDOR_TYPES = ['clinic', 'weapons', 'blackmarket', 'shop'];
export const DIALOGUE_KEYS = ['format', 'id', 'speaker', 'faction', 'portrait', 'start', 'nodes'];
export const NODE_KEYS = ['text', 'if', 'do', 'choices'];
export const CHOICE_KEYS = ['text', 'goto', 'if', 'do'];
export const END = 'end';
export const ID_RE = /^[a-z0-9_]+$/;
export const NAME_RE = /^[a-z0-9_]+$/;
export const REP_MIN = -100, REP_MAX = 100;
export const LAYOUT_KEY = '_layout';
// verbs for autocomplete (the `<...>` parts are filled from the context)
export const COND_FORMS = ['flag:', '!flag:', 'rep:', 'night', 'day', 'job:none', 'job:active:', 'job:done:', 'credits>=', 'data>='];
export const EFFECT_FORMS = ['flag:+', 'flag:-', 'rep:', 'data:+', 'data:-', 'credits:+', 'credits:-', 'job:offer:', 'job:accept:',
  'open:vendor:', 'open:jobboard', 'time:+', 'shard:'];

// ------------------------------------------------------------------ format

export function newDialogue(id) {
  return {
    format: 1, id, speaker: id.toUpperCase(), faction: 'street', portrait: '',
    start: ['greet'],
    nodes: { greet: { text: '...', choices: [{ text: 'Bye.', goto: END }] } },
  };
}

export function normalizeDialogue(d) {
  d = d && typeof d === 'object' ? JSON.parse(JSON.stringify(d)) : {};
  if (!Array.isArray(d.start)) d.start = [];
  if (!d.nodes || typeof d.nodes !== 'object' || Array.isArray(d.nodes)) d.nodes = {};
  return d;
}

export function serializeDialogue(d) { return JSON.stringify(d, null, 2) + '\n'; }

/** renames a node and every goto / start that names it; keeps the node's place in the key order */
export function renameNode(d, from, to) {
  if (from === to || !d.nodes[from] || d.nodes[to]) return false;
  const nodes = {};
  for (const [k, v] of Object.entries(d.nodes)) nodes[k === from ? to : k] = v;
  d.nodes = nodes;
  d.start = d.start.map((s) => (s === from ? to : s));
  for (const n of Object.values(d.nodes)) for (const c of n.choices || []) if (c.goto === from) c.goto = to;
  if (d[LAYOUT_KEY] && d[LAYOUT_KEY][from]) { d[LAYOUT_KEY][to] = d[LAYOUT_KEY][from]; delete d[LAYOUT_KEY][from]; }
  return true;
}

export function uniqueNodeId(base, d) {
  base = (base || 'node').toLowerCase().replace(/[^a-z0-9_]+/g, '_') || 'node';
  if (!d.nodes[base] && base !== END) return base;
  const stem = base.replace(/_\d+$/, '');
  for (let i = 2; ; i++) if (!d.nodes[`${stem}_${i}`]) return `${stem}_${i}`;
}

// ------------------------------------------------------------------ text

/** word wrap like the dialogue box: explicit \n breaks, words never split (a longer word stays one line) */
export function wrapText(text, w = LINE_W) {
  const out = [];
  for (const para of String(text ?? '').split('\n')) {
    let line = '';
    for (const word of para.split(/ +/).filter((s) => s.length)) {
      if (!line) line = word;
      else if (line.length + 1 + word.length <= w) line += ' ' + word;
      else { out.push(line); line = word; }
    }
    out.push(line);
  }
  return out;
}

// ------------------------------------------------------------------ grammar

const FAC = (ctx) => (ctx && ctx.factions) || FACTIONS;

/** a C15 condition -> {type, ...} or {error} */
export function parseCond(s, ctx) {
  s = String(s ?? '');
  let m;
  if ((m = /^(!?)flag:([a-z0-9_]+)$/.exec(s))) return { type: 'flag', not: m[1] === '!', flag: m[2] };
  if ((m = /^rep:([a-z0-9_]+)(>=|<=|>|<)(-?\d+)$/.exec(s))) {
    if (!FAC(ctx).includes(m[1])) return { error: `unknown faction "${m[1]}"` };
    return { type: 'rep', faction: m[1], op: m[2], n: Number(m[3]) };
  }
  if (s === 'night' || s === 'day') return { type: s };
  if (s === 'job:none') return { type: 'job_none' };
  if ((m = /^job:(active|done):([a-z0-9_]+)$/.exec(s))) return { type: 'job_' + m[1], job: m[2] };
  if ((m = /^(credits|data)>=(\d+)$/.exec(s))) return { type: m[1], n: Number(m[2]) };
  return { error: `bad condition "${s}"` };
}

/** a C15 effect -> {type, ...} or {error} */
export function parseEffect(s, ctx) {
  s = String(s ?? '');
  let m;
  if ((m = /^flag:([+-])([a-z0-9_]+)$/.exec(s))) return { type: 'flag', on: m[1] === '+', flag: m[2] };
  if ((m = /^rep:([a-z0-9_]+)([+-]\d+)$/.exec(s))) {
    if (!FAC(ctx).includes(m[1])) return { error: `unknown faction "${m[1]}"` };
    return { type: 'rep', faction: m[1], n: Number(m[2]) };
  }
  if ((m = /^(data|credits):([+-]\d+)$/.exec(s))) return { type: m[1], n: Number(m[2]) };
  if ((m = /^job:(offer|accept):([a-z0-9_]+)$/.exec(s))) return { type: 'job_' + m[1], job: m[2] };
  if ((m = /^open:vendor:([a-z]+)$/.exec(s))) {
    if (!VENDOR_TYPES.includes(m[1])) return { error: `unknown vendor "${m[1]}"` };
    return { type: 'vendor', vendor: m[1] };
  }
  if (s === 'open:jobboard') return { type: 'jobboard' };
  if ((m = /^time:\+(\d+)$/.exec(s))) return { type: 'time', n: Number(m[1]) };
  if ((m = /^shard:(\d+)$/.exec(s))) return { type: 'shard', n: Number(m[1]) };
  return { error: `bad effect "${s}"` };
}

/** autocomplete: full suggestions for what was typed so far (kind 'if' or 'do') */
export function suggest(prefix, kind, ctx = {}) {
  const flags = ctx.flags || [], jobs = ctx.job_ids || [], fac = FAC(ctx);
  const all = [];
  if (kind === 'if') {
    for (const f of flags) all.push(`flag:${f}`, `!flag:${f}`);
    for (const f of fac) all.push(`rep:${f}>=10`, `rep:${f}<0`);
    all.push('night', 'day', 'job:none');
    for (const j of jobs) all.push(`job:active:${j}`, `job:done:${j}`);
    all.push('credits>=100', 'data>=10');
    for (const f of COND_FORMS) if (!all.includes(f)) all.push(f);
  } else {
    for (const f of flags) all.push(`flag:+${f}`, `flag:-${f}`);
    for (const f of fac) all.push(`rep:${f}+5`, `rep:${f}-5`);
    all.push('data:+10', 'credits:+50', 'credits:-50');
    for (const j of jobs) all.push(`job:offer:${j}`, `job:accept:${j}`);
    for (const v of VENDOR_TYPES) all.push(`open:vendor:${v}`);
    all.push('open:jobboard', 'time:+60', 'shard:0');
    for (const f of EFFECT_FORMS) if (!all.includes(f)) all.push(f);
  }
  const p = String(prefix || '');
  return all.filter((s) => s.startsWith(p) && s !== p);
}

// ------------------------------------------------------------------ graph

/** goto edges: {from, to, choice} (to may be 'end') */
export function edges(d) {
  const out = [];
  for (const [id, n] of Object.entries(d.nodes || {})) (n.choices || []).forEach((c, i) => out.push({ from: id, to: c.goto, choice: i }));
  return out;
}

export function reachableNodes(d) {
  const seen = new Set();
  const q = (d.start || []).filter((s) => d.nodes[s]);
  for (const s of q) seen.add(s);
  for (let i = 0; i < q.length; i++) {
    for (const c of d.nodes[q[i]].choices || []) {
      if (c.goto !== END && d.nodes[c.goto] && !seen.has(c.goto)) { seen.add(c.goto); q.push(c.goto); }
    }
  }
  return seen;
}

/** node positions: saved `_layout` positions win, the rest go in columns by BFS depth from the start nodes */
export function layout(d, colW = 230, rowH = 120) {
  const depth = {};
  const q = [];
  for (const s of d.start || []) if (d.nodes[s] && depth[s] === undefined) { depth[s] = 0; q.push(s); }
  for (let i = 0; i < q.length; i++) {
    for (const c of d.nodes[q[i]].choices || []) {
      if (c.goto !== END && d.nodes[c.goto] && depth[c.goto] === undefined) { depth[c.goto] = depth[q[i]] + 1; q.push(c.goto); }
    }
  }
  let maxD = Math.max(-1, ...Object.values(depth));
  for (const id of Object.keys(d.nodes)) if (depth[id] === undefined) depth[id] = maxD + 1;
  const rows = {};
  const saved = d[LAYOUT_KEY] || {};
  const pos = {};
  for (const id of Object.keys(d.nodes)) {
    const k = depth[id];
    rows[k] = (rows[k] || 0) + 1;
    const p = saved[id];
    pos[id] = Array.isArray(p) && p.length === 2 ? [p[0], p[1]] : [20 + k * colW, 20 + (rows[k] - 1) * rowH];
  }
  return pos;
}

// ------------------------------------------------------------------ validation

/** meta: {factions?, job_ids?, portraits?}. Issue = {level, msg, at: null, node?} */
export function validateDialogue(doc, meta = {}) {
  const d = normalizeDialogue(doc);
  const out = [];
  const err = (msg, node = null) => out.push({ level: 'error', msg, at: null, node });
  const warn = (msg, node = null) => out.push({ level: 'warn', msg, at: null, node });
  const jobs = Array.isArray(meta.job_ids) ? new Set(meta.job_ids) : null;
  const ctx = { factions: FAC(meta) };

  if (d.format !== 1) err(`format ${d.format}: only format 1 is known`);
  if (!ID_RE.test(String(d.id ?? ''))) err(`id "${d.id ?? ''}" must be [a-z0-9_]+`);
  if (!d.speaker) warn('no speaker name');
  else if (String(d.speaker).length > 16) warn(`speaker "${d.speaker}" is longer than 16 characters`);
  if (d.faction != null && d.faction !== '' && !ctx.factions.includes(d.faction)) err(`unknown faction "${d.faction}"`);
  if (Array.isArray(meta.portraits) && d.portrait && !meta.portraits.includes(d.portrait)) warn(`no image "${d.portrait}" yet`);
  if (!d.start.length) err('no start node');
  for (const s of d.start) if (!d.nodes[s]) err(`start node "${s}" does not exist`);
  const lastStart = d.nodes[d.start[d.start.length - 1]];
  if (lastStart && (lastStart.if || []).length) warn('the last start node has conditions: nothing may be shown');

  const checkList = (list, kind, where, node) => {
    if (list === undefined) return;
    if (!Array.isArray(list)) { err(`${where}: ${kind} must be a list`, node); return; }
    for (const s of list) {
      const p = kind === 'if' ? parseCond(s, ctx) : parseEffect(s, ctx);
      if (p.error) err(`${where}: ${kind === 'if' ? 'condition' : 'effect'} ${p.error}`, node);
      else if (p.job && jobs && !jobs.has(p.job)) err(`${where}: unknown job "${p.job}"`, node);
    }
  };
  for (const [id, n] of Object.entries(d.nodes)) {
    if (id === END) { err('node id "end" is reserved (goto end closes the dialogue)', id); continue; }
    if (!NAME_RE.test(id)) err(`node id "${id}" must be [a-z0-9_]+`, id);
    if (!n || typeof n !== 'object') { err(`node ${id} is not an object`, id); continue; }
    const lines = wrapText(n.text);
    if (!String(n.text ?? '').trim()) warn(`node ${id}: no text`, id);
    if (lines.length > MAX_LINES) err(`node ${id}: ${lines.length} lines, at most ${MAX_LINES} of ${LINE_W}`, id);
    if (lines.some((l) => l.length > LINE_W)) err(`node ${id}: a word longer than ${LINE_W} characters`, id);
    checkList(n.if, 'if', `node ${id}`, id);
    checkList(n.do, 'do', `node ${id}`, id);
    const ch = n.choices || [];
    if (!Array.isArray(ch)) { err(`node ${id}: choices must be a list`, id); continue; }
    if (ch.length > MAX_CHOICES) err(`node ${id}: ${ch.length} choices, at most ${MAX_CHOICES}`, id);
    ch.forEach((c, i) => {
      const w = `node ${id} choice ${i + 1}`;
      const t = String(c.text ?? '');
      if (!t.trim()) err(`${w}: no text`, id);
      if (t.includes('\n') || t.length > LINE_W) err(`${w}: must fit one line of ${LINE_W} characters`, id);
      if (c.goto !== END && !d.nodes[c.goto]) err(`${w}: goto "${c.goto ?? ''}" is missing`, id);
      checkList(c.if, 'if', w, id);
      checkList(c.do, 'do', w, id);
    });
    if (ch.length && ch.every((c) => (c.if || []).length)) warn(`node ${id}: every choice has a condition: the list can be empty`, id);
  }
  const reach = reachableNodes(d);
  for (const id of Object.keys(d.nodes)) if (id !== END && !reach.has(id)) warn(`node ${id} cannot be reached from a start node`, id);
  return out;
}

/** the flags a dialogue (or a list of if/do lists) reads and writes */
export function flagsOf(d) {
  const set = new Set(), read = new Set();
  const scan = (list, kind) => {
    for (const s of list || []) {
      const p = kind === 'if' ? parseCond(s) : parseEffect(s);
      if (p.type === 'flag' && p.flag) (kind === 'if' ? read : set).add(p.flag);
    }
  };
  for (const n of Object.values(d.nodes || {})) {
    scan(n.if, 'if'); scan(n.do, 'do');
    for (const c of n.choices || []) { scan(c.if, 'if'); scan(c.do, 'do'); }
  }
  return { set, read };
}

// ------------------------------------------------------------------ simulator

/** the world state the preview plays against */
export function newSim(o = {}) {
  const rep = {};
  for (const f of o.factions || FACTIONS) rep[f] = 0;
  Object.assign(rep, o.rep || {});
  return {
    flags: new Set(o.flags || []), rep, minute: o.minute ?? 12 * 60, day: o.day ?? 0,
    job: o.job ?? null, done: new Set(o.done || []), credits: o.credits ?? 0, data: o.data ?? 0,
    shards: new Set(o.shards || []), offered: o.offered ?? null,
  };
}
const night = (s) => { const h = Math.floor(s.minute / 60) % 24; return h >= 20 || h < 6; };

export function condHolds(cond, s) {
  const p = parseCond(cond, { factions: Object.keys(s.rep) });
  switch (p.type) {
    case 'flag': return s.flags.has(p.flag) !== p.not;
    case 'rep': {
      const v = s.rep[p.faction] || 0;
      return p.op === '>=' ? v >= p.n : p.op === '<=' ? v <= p.n : p.op === '>' ? v > p.n : v < p.n;
    }
    case 'night': return night(s);
    case 'day': return !night(s);
    case 'job_none': return !s.job;
    case 'job_active': return s.job === p.job;
    case 'job_done': return s.done.has(p.job);
    case 'credits': return s.credits >= p.n;
    case 'data': return s.data >= p.n;
  }
  return false;                       // a bad condition never holds
}
export const condsHold = (list, s) => (list || []).every((c) => condHolds(c, s));

/** applies one effect to the state; returns an event for the UI ({type: offer|accept|vendor|jobboard|shard}) or null */
export function applyEffect(eff, s) {
  const p = parseEffect(eff, { factions: Object.keys(s.rep) });
  switch (p.type) {
    case 'flag': if (p.on) s.flags.add(p.flag); else s.flags.delete(p.flag); return null;
    case 'rep': s.rep[p.faction] = Math.max(REP_MIN, Math.min(REP_MAX, (s.rep[p.faction] || 0) + p.n)); return null;
    case 'data': s.data = Math.max(0, s.data + p.n); return null;
    case 'credits': s.credits = Math.max(0, s.credits + p.n); return null;
    case 'job_offer': s.offered = p.job; return { type: 'offer', job: p.job };
    case 'job_accept': s.job = p.job; return { type: 'accept', job: p.job };
    case 'vendor': return { type: 'vendor', vendor: p.vendor };
    case 'jobboard': return { type: 'jobboard' };
    case 'time': {
      const t = s.minute + p.n;
      s.day += Math.floor(t / 1440); s.minute = t % 1440; return null;
    }
    case 'shard': s.shards.add(p.n); return { type: 'shard', n: p.n };
  }
  return null;
}
const applyAll = (list, s) => (list || []).map((e) => applyEffect(e, s)).filter(Boolean);

/** the first start node whose `if` holds, or null */
export function startNode(d, s) {
  for (const id of d.start || []) if (d.nodes[id] && condsHold(d.nodes[id].if, s)) return id;
  return null;
}
/** indexes of the choices shown (their `if` holds) */
export function visibleChoices(node, s) {
  const out = [];
  (node && node.choices || []).forEach((c, i) => { if (condsHold(c.if, s)) out.push(i); });
  return out;
}
/** entering a node runs its `do` */
export function enter(d, s, id) {
  const n = d.nodes[id];
  return { node: id, events: n ? applyAll(n.do, s) : [] };
}
/** picking choice i of node id runs the choice's `do`; returns {next, events} (next = 'end' closes) */
export function choose(d, s, id, i) {
  const c = (d.nodes[id] && d.nodes[id].choices || [])[i];
  if (!c) return { next: END, events: [] };
  const events = applyAll(c.do, s);
  return { next: d.nodes[c.goto] ? c.goto : END, events };
}
