// Jobs and lore (docs/CITY_SPEC.md C17-C22, C32). DOM-free: format, the JS mirror of the job checks,
// the story order (which job's reward flag or `job:done` unlocks which) and the lore list.
// Files are kept as read (known keys not reordered, unknown keys kept): load -> save is identical.
import { parseCond, wrapText, FACTIONS, LINE_W } from './dialogue_model.js';

export const JOB_KEYS = ['id', 'title', 'giver', 'kind', 'level', 'mission', 'tier', 'at', 'brief', 'reward', 'if', 'repeat', 'hours'];
export const REWARD_KEYS = ['data', 'credits', 'rep', 'flag'];
export const KINDS = ['run', 'infil'];
export const MISSIONS = ['codes', 'rescue', 'data'];
export const TIERS = [0, 1, 2, 3, 4];
export const LEVELS = [0, 1, 2];
export const TITLE_MAX = 20;                    // one job board line (C19)
export const BRIEF_LINES = 3;                   // the job card: 3 lines of 38
export const LORE_COUNT = 12, LORE_MAX = 32, LORE_LINES = 6;
export const ID_RE = /^[a-z0-9_]+$/;
export const FLAG_RE = /^[a-z0-9_]+$/;

const isInt = (v) => Number.isInteger(v);

// ------------------------------------------------------------------ format

export function newJobs() { return { format: 1, jobs: [] }; }

export function newJob(id, kind = 'run') {
  const j = { id, title: id.toUpperCase().replace(/_/g, ' ').slice(0, TITLE_MAX), giver: 'board', kind };
  if (kind === 'infil') Object.assign(j, { level: 0, mission: 'codes' });
  else j.tier = 1;
  Object.assign(j, { at: '', brief: '', reward: { data: 20, credits: 0, rep: {}, flag: `${id}_done` }, if: [], repeat: false, hours: [0, 24] });
  return j;
}

export function normalizeJobs(d) {
  d = d && typeof d === 'object' ? JSON.parse(JSON.stringify(d)) : {};
  if (d.format === undefined) d = Object.assign({ format: 1 }, d);
  if (!Array.isArray(d.jobs)) d.jobs = [];
  return d;
}
export function serializeJobs(d) { return JSON.stringify(d, null, 2) + '\n'; }

/** switches run <-> infil, putting the kind fields right after `kind` (other keys keep their place) */
export function setKind(j, kind) {
  const keep = Object.entries(j).filter(([k]) => !['level', 'mission', 'tier'].includes(k));
  const extra = kind === 'infil' ? [['level', j.level ?? 0], ['mission', j.mission ?? 'codes']] : [['tier', j.tier ?? 1]];
  for (const k of Object.keys(j)) delete j[k];
  for (const [k, v] of keep) {
    j[k] = k === 'kind' ? kind : v;
    if (k === 'kind') for (const [a, b] of extra) j[a] = b;
  }
  if (!('kind' in j)) { j.kind = kind; for (const [a, b] of extra) j[a] = b; }
  return j;
}

/** 'npc:vex' -> {type: 'npc', id: 'vex'}, 'board' -> {type: 'board'}, 'place:x' -> {type: 'place', id: 'x'} */
export function parseGiver(g) {
  const s = String(g ?? '');
  if (s === 'board') return { type: 'board' };
  const m = /^(npc|place):(.*)$/.exec(s);
  return m ? { type: m[1], id: m[2] } : { type: null };
}

// ------------------------------------------------------------------ validation

/** meta: {factions?, npc_ids?, city_ents?: [{id, kind, target}]}. Issue = {level, msg, at: null, job} */
export function validateJobs(doc, meta = {}) {
  const d = normalizeJobs(doc);
  const out = [];
  const err = (msg, job = null) => out.push({ level: 'error', msg, at: null, job });
  const warn = (msg, job = null) => out.push({ level: 'warn', msg, at: null, job });
  const factions = meta.factions || FACTIONS;
  const npcs = Array.isArray(meta.npc_ids) ? new Set(meta.npc_ids) : null;
  const ents = Array.isArray(meta.city_ents) ? new Map(meta.city_ents.map((e) => [e.id, e])) : null;
  const ids = new Set(d.jobs.map((j) => j && j.id));
  const ctx = { factions };

  if (d.format !== 1) err(`format ${d.format}: only format 1 is known`);
  if (d.jobs.length > 64) err(`${d.jobs.length} jobs: at most 64 (WORLD_JOBS_MAX)`);
  const seen = new Set();
  d.jobs.forEach((j, i) => {
    const id = j && j.id;
    const w = `job ${id || i + 1}`;
    if (!ID_RE.test(String(id ?? ''))) err(`${w}: id must be [a-z0-9_]+`, id);
    if (seen.has(id)) err(`duplicate job id "${id}"`, id);
    seen.add(id);
    const t = String(j.title ?? '');
    if (!t.trim()) err(`${w}: no title`, id);
    if (t.length > TITLE_MAX) err(`${w}: title is ${t.length} characters, at most ${TITLE_MAX}`, id);
    const g = parseGiver(j.giver);
    if (!g.type) err(`${w}: giver "${j.giver ?? ''}" must be npc:<id>, board or place:<entity id>`, id);
    if (g.type === 'npc' && npcs && !npcs.has(g.id)) err(`${w}: unknown npc "${g.id}"`, id);
    if (g.type === 'place' && ents && !ents.has(g.id)) err(`${w}: giver place: unknown entity "${g.id}"`, id);
    if (g.type === 'place' && j.at && g.id !== j.at) warn(`${w}: a place job usually starts where it is offered (at = ${g.id})`, id);
    if (!KINDS.includes(j.kind)) err(`${w}: kind "${j.kind}" must be run or infil`, id);
    if (j.kind === 'run' && !TIERS.includes(j.tier)) err(`${w}: tier ${j.tier} must be 0..4`, id);
    if (j.kind === 'infil') {
      if (!LEVELS.includes(j.level)) err(`${w}: level ${j.level} must be 0..2`, id);
      if (!MISSIONS.includes(j.mission)) err(`${w}: mission "${j.mission}" must be codes, rescue or data`, id);
    }
    if (!j.at) err(`${w}: no entrance (at)`, id);
    else if (ents) {
      const e = ents.get(j.at);
      if (!e) err(`${w}: unknown entrance "${j.at}"`, id);
      else if (e.kind !== 'entrance') err(`${w}: "${j.at}" is a ${e.kind}, not an entrance`, id);
      else if (e.target && KINDS.includes(e.target) && e.target !== j.kind) warn(`${w}: an ${j.kind} job at a ${e.target} entrance`, id);
    }
    const br = wrapText(j.brief);
    if (!String(j.brief ?? '').trim()) warn(`${w}: no brief`, id);
    if (br.length > BRIEF_LINES || br.some((l) => l.length > LINE_W)) err(`${w}: brief needs ${br.length} lines, at most ${BRIEF_LINES} of ${LINE_W}`, id);
    const r = j.reward;
    if (!r || typeof r !== 'object') err(`${w}: no reward`, id);
    else {
      for (const k of ['data', 'credits']) if (r[k] !== undefined && !(isInt(r[k]) && r[k] >= 0)) err(`${w}: reward ${k} ${r[k]} must be a whole number >= 0`, id);
      if (r.rep !== undefined) {
        if (!r.rep || typeof r.rep !== 'object' || Array.isArray(r.rep)) err(`${w}: reward rep must be an object`, id);
        else for (const [f, v] of Object.entries(r.rep)) {
          if (!factions.includes(f)) err(`${w}: reward rep: unknown faction "${f}"`, id);
          if (!(isInt(v) && v >= -100 && v <= 100)) err(`${w}: reward rep ${f} ${v} must be -100..100`, id);
        }
      }
      if (r.flag != null && r.flag !== '' && !FLAG_RE.test(String(r.flag))) err(`${w}: reward flag "${r.flag}" must be [a-z0-9_]+`, id);
    }
    if (j.if !== undefined) {
      if (!Array.isArray(j.if)) err(`${w}: if must be a list`, id);
      else for (const c of j.if) {
        const p = parseCond(c, ctx);
        if (p.error) err(`${w}: condition ${p.error}`, id);
        else if (p.job && !ids.has(p.job)) err(`${w}: condition names unknown job "${p.job}"`, id);
      }
    }
    if (j.repeat !== undefined && typeof j.repeat !== 'boolean') err(`${w}: repeat must be true or false`, id);
    if (j.hours !== undefined && !(Array.isArray(j.hours) && j.hours.length === 2 && j.hours.every((v) => isInt(v) && v >= 0 && v <= 24))) {
      err(`${w}: hours must be [from, to] with 0..24`, id);
    }
  });
  for (const c of jobDeps(d).cycles) warn(`dependency cycle: ${c.join(' → ')} (none of them can ever be offered)`, c[0]);
  return out;
}

// ------------------------------------------------------------------ story order

/** edges from a job to the jobs its reward flag (flag:x) or its completion (job:done:id) unlocks;
 *  order = a topological order (file order among equals), depth = longest chain before a job */
export function jobDeps(doc) {
  const jobs = (doc.jobs || []).filter((j) => j && j.id);
  const byFlag = new Map();
  for (const j of jobs) if (j.reward && j.reward.flag) {
    if (!byFlag.has(j.reward.flag)) byFlag.set(j.reward.flag, []);
    byFlag.get(j.reward.flag).push(j.id);
  }
  const ids = new Set(jobs.map((j) => j.id));
  const edges = [];
  for (const j of jobs) for (const c of j.if || []) {
    const p = parseCond(c, { factions: FACTIONS.concat(['_']) });
    if (p.type === 'flag' && !p.not) for (const from of byFlag.get(p.flag) || []) if (from !== j.id) edges.push({ from, to: j.id, via: c });
    if (p.type === 'job_done' && ids.has(p.job) && p.job !== j.id) edges.push({ from: p.job, to: j.id, via: c });
  }
  const indeg = new Map(jobs.map((j) => [j.id, 0]));
  for (const e of edges) indeg.set(e.to, indeg.get(e.to) + 1);
  const depth = {};
  const order = [];
  const done = new Set();
  for (;;) {
    const next = jobs.find((j) => !done.has(j.id) && indeg.get(j.id) === 0);
    if (!next) break;
    done.add(next.id); order.push(next.id);
    depth[next.id] = Math.max(0, ...edges.filter((e) => e.to === next.id).map((e) => (depth[e.from] ?? -1) + 1));
    for (const e of edges) if (e.from === next.id) indeg.set(e.to, indeg.get(e.to) - 1);
  }
  // what is left sits on a cycle (or behind one): find the cycles for the report
  const left = jobs.filter((j) => !done.has(j.id)).map((j) => j.id);
  const cycles = [];
  const onCycle = new Set();
  for (const start of left) {
    if (onCycle.has(start)) continue;
    const path = [], seenP = new Set();
    const dfs = (n) => {
      if (seenP.has(n)) {
        const k = path.indexOf(n);
        if (k >= 0) { const c = path.slice(k).concat([n]); cycles.push(c); c.forEach((x) => onCycle.add(x)); return true; }
        return false;
      }
      seenP.add(n); path.push(n);
      for (const e of edges) if (e.from === n && left.includes(e.to) && dfs(e.to)) return true;
      path.pop();
      return false;
    };
    dfs(start);
  }
  let d0 = Math.max(-1, ...Object.values(depth)) + 1;
  for (const id of left) { depth[id] = d0; order.push(id); }
  return { order, depth, edges, cycles, left };
}

// ------------------------------------------------------------------ lore (C32)

export function newLore() { return { format: 1, lore: Array.from({ length: LORE_COUNT }, () => '') }; }
export function normalizeLore(d) {
  d = d && typeof d === 'object' ? JSON.parse(JSON.stringify(d)) : {};
  if (d.format === undefined) d = Object.assign({ format: 1 }, d);
  if (!Array.isArray(d.lore)) d.lore = [];
  return d;
}
export function serializeLore(d) { return JSON.stringify(d, null, 2) + '\n'; }

export function validateLore(doc) {
  const d = normalizeLore(doc);
  const out = [];
  if (d.format !== 1) out.push({ level: 'error', msg: `format ${d.format}: only format 1 is known`, at: null });
  if (d.lore.length > LORE_MAX) out.push({ level: 'error', msg: `${d.lore.length} shards, at most ${LORE_MAX}`, at: null });
  if (d.lore.length !== LORE_COUNT) out.push({ level: 'warn', msg: `${d.lore.length} shards; the district has ${LORE_COUNT} (C32)`, at: null });
  const empty = d.lore.map((t, i) => (typeof t === 'string' && !t.trim() ? i + 1 : 0)).filter(Boolean);
  if (empty.length) out.push({ level: 'warn', msg: `empty shard${empty.length > 1 ? 's' : ''}: ${empty.join(', ')}`, at: null, shard: empty[0] - 1 });
  d.lore.forEach((t, i) => {
    if (typeof t !== 'string') { out.push({ level: 'error', msg: `shard ${i + 1}: must be text`, at: null, shard: i }); return; }
    const l = wrapText(t);
    if (l.length > LORE_LINES || l.some((x) => x.length > LINE_W)) out.push({ level: 'error', msg: `shard ${i + 1}: ${l.length} lines, at most ${LORE_LINES} of ${LINE_W}`, at: null, shard: i });
  });
  return out;
}
