// The open city district (docs/CITY_SPEC.md C5-C11, C34). DOM-free: format, paint tools on the
// 160 x 160 ground grid (a Uint8Array of CityGround codes, 25 600 tiles), buildings, entities, lanes,
// reachability on the 8 E grid with a 10 E body (warps followed), and the JS mirror of C11
// (instant feedback; tools/mapgen/city.py is the authority on save).
//
// Files are kept as they were read: known keys are not reordered and unknown keys stay, so
// load -> save gives the identical text (D101). New objects get the canonical order below.

export const TILE = 16, TW = 160, TH = 160;
export const GRID = 8, BODY = 10;                        // C11 reachability grid and body radius, E
export const REACH = 36;                                 // CITY_REACH: interact reach, E
export const HACK_REACH = 48;
export const WE = TW * TILE, HE = TH * TILE;             // 2560 E
// CityGround order (src/city/city.h): the character's index is the code
export const GROUND_CHARS = [' ', '=', '.', '#', ':', ',', '"', '~'];
export const GROUND_NAMES = ['void', 'road', 'sidewalk', 'crosswalk', 'plaza', 'alley', 'park', 'water'];
export const CG = { VOID: 0, ROAD: 1, SIDEWALK: 2, CROSSWALK: 3, PLAZA: 4, ALLEY: 5, PARK: 6, WATER: 7 };
export const ENT_KINDS = ['npc', 'entrance', 'terminal', 'jobboard', 'vendor', 'camera', 'door', 'shard', 'prop', 'spawn'];
// C8 fields per kind, in file order after id, kind, x, y, dir ("flag" is allowed on every kind, last)
export const KIND_FIELDS = {
  npc: ['sprite', 'dialogue', 'faction', 'hours'],
  entrance: ['target', 'a', 'b'],
  terminal: ['a', 'b', 'lore'],
  jobboard: [],
  vendor: ['target', 'sprite', 'dialogue', 'hours'],
  camera: [],
  door: ['target', 'a'],
  shard: ['a'],
  prop: ['sprite', 'hack'],
  spawn: [],
};
export const ENT_KEYS = ['id', 'kind', 'x', 'y', 'dir', 'sprite', 'dialogue', 'faction', 'hours', 'target', 'a', 'b', 'lore', 'hack', 'flag'];
export const CITY_KEYS = ['format', 'name', 'ground', 'buildings', 'entities', 'lanes', 'note'];
export const BUILDING_KEYS = ['x', 'y', 'w', 'h', 'height', 'style', 'roof', 'sign'];
export const LANE_KEYS = ['kind', 'loop', 'points'];
export const VENDOR_TYPES = ['clinic', 'weapons', 'blackmarket', 'shop'];
export const TARGET_TYPES = ['hideout', 'run', 'infil', 'vendor', 'warp'];
export const INFIL_MISSIONS = ['codes', 'rescue', 'data'];          // b = index
export const FACTIONS = ['jackals', 'machine', 'fixers', 'street'];  // C12
export const LANE_KINDS = ['walk', 'drive'];
export const RUN_TIERS = [0, 1, 2, 3, 4];
export const INFIL_LEVELS = [0, 1, 2];
export const DEFAULT_LIMITS = { blocks: 160, ents: 192, lanes: 48, lane_pts: 16 };
export const MUST_REACH = ['npc', 'entrance', 'vendor', 'jobboard', 'terminal'];
export const SPAWN_NEAR = 96;                            // E: "near hideout_door" (warning past this)
export const ID_RE = /^[a-z0-9_]+$/;
export const FLAG_RE = /^!?[a-z0-9_]+$/;
export const NIGHT_FROM = 20, NIGHT_TO = 6;

const lim = (m) => Object.assign({}, DEFAULT_LIMITS, (m && m.city && m.city.limits) || {});
export const codeOf = (ch) => GROUND_CHARS.indexOf(ch);
export const isBlocked = (code) => code === CG.VOID || code === CG.WATER || code < 0;
export const inside = (x, y) => x >= 0 && y >= 0 && x < TW && y < TH;
const isInt = (v) => Number.isInteger(v);

// ------------------------------------------------------------------ format

export function emptyGround() { return Array.from({ length: TH }, () => ' '.repeat(TW)); }

export function newCity(name) {
  return { format: 1, name, ground: emptyGround(), buildings: [], entities: [], lanes: [], note: '' };
}

/** the document with missing lists filled in; key order and unknown keys are kept */
export function normalizeCity(d) {
  d = d && typeof d === 'object' ? JSON.parse(JSON.stringify(d)) : {};
  if (d.format === undefined) d = Object.assign({ format: 1 }, d);
  if (!Array.isArray(d.ground)) d.ground = emptyGround();
  for (const k of ['buildings', 'entities', 'lanes']) if (!Array.isArray(d[k])) d[k] = [];
  return d;
}

/** the file text: 2-space JSON and a newline (= json.dumps(doc, indent=2, ensure_ascii=False) + "\n") */
export function serializeCity(d) { return JSON.stringify(d, null, 2) + '\n'; }

/** an object with the known keys in `order` first (as given), then the rest */
export function ordered(obj, order) {
  const out = {};
  for (const k of order) if (k in obj) out[k] = obj[k];
  for (const [k, v] of Object.entries(obj)) if (!(k in out)) out[k] = v;
  return out;
}

export function newEntity(kind, id, x, y) {
  const e = { id, kind, x: Math.round(x), y: Math.round(y), dir: 2 };
  switch (kind) {
    case 'npc': Object.assign(e, { sprite: 'npc_fixer_s', dialogue: '', faction: 'street', hours: [0, 24] }); break;
    case 'entrance': Object.assign(e, { target: 'run', a: 1, b: 0 }); break;
    case 'terminal': Object.assign(e, { a: 2, b: 50 }); break;
    case 'vendor': Object.assign(e, { target: 'vendor:shop', sprite: 'npc_merchant_s' }); break;
    case 'door': Object.assign(e, { target: 'warp:', a: 2 }); break;
    case 'shard': Object.assign(e, { a: 0 }); break;
    case 'prop': Object.assign(e, { sprite: 'prop_lamp' }); break;
  }
  if (e.dialogue === '') delete e.dialogue;
  return e;
}

export function newBuilding(x, y, w, h) {
  return { x, y, w, h, height: 64, style: 0, roof: 0 };
}

/** the next free id like base_2 */
export function uniqueId(base, ids) {
  base = (base || 'ent').toLowerCase().replace(/[^a-z0-9_]+/g, '_') || 'ent';
  const have = new Set(ids);
  if (!have.has(base)) return base;
  const stem = base.replace(/_\d+$/, '');
  for (let i = 2; ; i++) if (!have.has(`${stem}_${i}`)) return `${stem}_${i}`;
}

/** 'warp:metro' -> {type: 'warp', arg: 'metro'}; 'run' -> {type: 'run', arg: null} */
export function parseTarget(t) {
  const s = String(t ?? '');
  const i = s.indexOf(':');
  return i < 0 ? { type: s, arg: null } : { type: s.slice(0, i), arg: s.slice(i + 1) };
}

// ------------------------------------------------------------------ ground grid

/** the ground as a Uint8Array of codes (unknown characters become 255) */
export function groundCodes(d) {
  const g = new Uint8Array(TW * TH);
  const rows = d.ground || [];
  for (let y = 0; y < TH; y++) {
    const r = rows[y] || '';
    for (let x = 0; x < TW; x++) {
      const c = GROUND_CHARS.indexOf(r[x] ?? ' ');
      g[y * TW + x] = c < 0 ? 255 : c;
    }
  }
  return g;
}

/** writes the codes back as 160 strings (only rows that changed get new strings) */
export function setGround(d, g) {
  const rows = d.ground && d.ground.length === TH ? d.ground.slice() : emptyGround();
  for (let y = 0; y < TH; y++) {
    let r = '';
    for (let x = 0; x < TW; x++) { const c = g[y * TW + x]; r += c < GROUND_CHARS.length ? GROUND_CHARS[c] : '?'; }
    if (rows[y] !== r) rows[y] = r;
  }
  d.ground = rows;
}

const box = () => ({ n: 0, x0: Infinity, y0: Infinity, x1: -Infinity, y1: -Infinity });
function put(g, x, y, code, b) {
  if (!inside(x, y)) return;
  const k = y * TW + x;
  if (g[k] === code) return;
  g[k] = code; b.n++;
  if (x < b.x0) b.x0 = x; if (y < b.y0) b.y0 = y; if (x > b.x1) b.x1 = x; if (y > b.y1) b.y1 = y;
}

/** square brush of radius r (r = 0: one tile). Returns {n, x0, y0, x1, y1}: the tiles changed and their box */
export function paintBrush(g, x, y, r, code) {
  const b = box();
  for (let j = y - r; j <= y + r; j++) for (let i = x - r; i <= x + r; i++) put(g, i, j, code, b);
  return b;
}

export function paintRect(g, x0, y0, x1, y1, code, filled) {
  const ax = Math.min(x0, x1), bx = Math.max(x0, x1), ay = Math.min(y0, y1), by = Math.max(y0, y1);
  const b = box();
  for (let y = ay; y <= by; y++) for (let x = ax; x <= bx; x++) {
    if (filled || x === ax || x === bx || y === ay || y === by) put(g, x, y, code, b);
  }
  return b;
}

/** Bresenham line, both ends included */
export function linePoints(x0, y0, x1, y1) {
  const out = [];
  const dx = Math.abs(x1 - x0), dy = -Math.abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
  let e = dx + dy;
  for (;;) {
    out.push([x0, y0]);
    if (x0 === x1 && y0 === y1) break;
    const e2 = 2 * e;
    if (e2 >= dy) { e += dy; x0 += sx; }
    if (e2 <= dx) { e += dx; y0 += sy; }
  }
  return out;
}

export function paintLine(g, x0, y0, x1, y1, code, r = 0) {
  const b = box();
  for (const [x, y] of linePoints(x0, y0, x1, y1)) {
    for (let j = y - r; j <= y + r; j++) for (let i = x - r; i <= x + r; i++) put(g, i, j, code, b);
  }
  return b;
}

/** 4-way flood fill of the region of the same code */
export function floodFill(g, x, y, code) {
  const b = box();
  if (!inside(x, y)) return b;
  const from = g[y * TW + x];
  if (from === code) return b;
  const st = [y * TW + x];
  while (st.length) {
    const k = st.pop();
    if (g[k] !== from) continue;
    const cx = k % TW, cy = (k - cx) / TW;
    put(g, cx, cy, code, b);
    if (cx + 1 < TW) st.push(k + 1);
    if (cx > 0) st.push(k - 1);
    if (cy + 1 < TH) st.push(k + TW);
    if (cy > 0) st.push(k - TW);
  }
  return b;
}

// ------------------------------------------------------------------ buildings

export const buildingsOverlap = (a, b) => a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
export const buildingInside = (b) => isInt(b.x) && isInt(b.y) && isInt(b.w) && isInt(b.h) && b.w >= 1 && b.h >= 1 &&
  b.x >= 0 && b.y >= 0 && b.x + b.w <= TW && b.y + b.h <= TH;

/** index of the (topmost = last) building covering tile (tx, ty), -1 */
export function buildingAt(d, tx, ty) {
  for (let i = d.buildings.length - 1; i >= 0; i--) {
    const b = d.buildings[i];
    if (tx >= b.x && ty >= b.y && tx < b.x + b.w && ty < b.y + b.h) return i;
  }
  return -1;
}

/** tiles that block a body: blocked ground or under a building */
export function blockedTiles(d, g = groundCodes(d)) {
  const out = new Uint8Array(TW * TH);
  for (let k = 0; k < out.length; k++) out[k] = isBlocked(g[k]) || g[k] >= GROUND_CHARS.length ? 1 : 0;
  for (const b of d.buildings) {
    for (let y = Math.max(0, b.y); y < Math.min(TH, b.y + b.h); y++) for (let x = Math.max(0, b.x); x < Math.min(TW, b.x + b.w); x++) out[y * TW + x] = 1;
  }
  return out;
}

const tileOf = (v) => Math.floor(v / TILE);
export function blockedAt(bt, x, y) {
  const tx = tileOf(x), ty = tileOf(y);
  return !inside(tx, ty) || bt[ty * TW + tx] === 1;
}

// ------------------------------------------------------------------ reachability (C11)

export const GW = WE / GRID + 1, GH = HE / GRID + 1;     // grid points at multiples of 8 E

/** a body of radius BODY at (x, y) E touches no blocked tile (box test, like the room grid) */
export function bodyFree(bt, x, y, r = BODY) {
  const tx0 = tileOf(x - r), tx1 = tileOf(x + r - 1e-6), ty0 = tileOf(y - r), ty1 = tileOf(y + r - 1e-6);
  for (let ty = ty0; ty <= ty1; ty++) for (let tx = tx0; tx <= tx1; tx++) {
    if (!inside(tx, ty) || bt[ty * TW + tx]) return false;
  }
  return true;
}

/** the free grid point nearest to (x, y) within `maxR` E, or -1 */
export function nearestFree(free, x, y, maxR = 24) {
  const gx = Math.round(x / GRID), gy = Math.round(y / GRID), R = Math.ceil(maxR / GRID);
  let best = -1, bd = Infinity;
  for (let j = gy - R; j <= gy + R; j++) for (let i = gx - R; i <= gx + R; i++) {
    if (i < 0 || j < 0 || i >= GW || j >= GH || !free[j * GW + i]) continue;
    const dd = Math.hypot(i * GRID - x, j * GRID - y);
    if (dd <= maxR && dd < bd) { bd = dd; best = j * GW + i; }
  }
  return best;
}

/** BFS from `from` [x, y] E over free grid points (4 neighbours). Warps (entrance and door entities
 *  with target warp:<id>) in reach of a reached point continue at their target. Returns
 *  {seen: Uint8Array(GW*GH), free, bt} */
export function reach(d, from, opts = {}) {
  const bt = opts.bt || blockedTiles(d);
  const free = new Uint8Array(GW * GH);
  for (let j = 0; j < GH; j++) for (let i = 0; i < GW; i++) free[j * GW + i] = bodyFree(bt, i * GRID, j * GRID) ? 1 : 0;
  const seen = new Uint8Array(GW * GH);
  const q = [];
  const seed = (x, y) => {
    const k = nearestFree(free, x, y);
    if (k >= 0 && !seen[k]) { seen[k] = 1; q.push(k); }
  };
  if (from) seed(from[0], from[1]);
  const warps = (d.entities || []).filter((e) => (e.kind === 'entrance' || e.kind === 'door') && parseTarget(e.target).type === 'warp')
    .map((e) => ({ e, to: (d.entities || []).find((t) => t.id === parseTarget(e.target).arg), used: false }))
    .filter((w) => w.to);
  let h = 0;
  for (;;) {
    for (; h < q.length; h++) {
      const c = q[h], i = c % GW, j = (c - i) / GW;
      if (i + 1 < GW) step(c + 1);
      if (i > 0) step(c - 1);
      if (j + 1 < GH) step(c + GW);
      if (j > 0) step(c - GW);
    }
    let more = false;
    for (const w of warps) {
      if (w.used || !reachedNear({ seen }, w.e.x, w.e.y, REACH)) continue;
      w.used = true; more = true;
      seed(w.to.x, w.to.y);
    }
    if (!more) break;
  }
  return { seen, free, bt };
  function step(k) { if (!seen[k] && free[k]) { seen[k] = 1; q.push(k); } }
}

/** some reached grid point lies within r E of (x, y) (r = 0: the nearest grid point) */
export function reachedNear(res, x, y, r) {
  r = Math.max(r, GRID * 0.75);
  const R = Math.ceil(r / GRID), gx = Math.round(x / GRID), gy = Math.round(y / GRID);
  for (let j = gy - R; j <= gy + R; j++) for (let i = gx - R; i <= gx + R; i++) {
    if (i < 0 || j < 0 || i >= GW || j >= GH) continue;
    if (res.seen[j * GW + i] && Math.hypot(i * GRID - x, j * GRID - y) <= r) return true;
  }
  return false;
}

// ------------------------------------------------------------------ entities, time

export function entityAt(d, x, y, r) {
  let best = -1, bd = Infinity;
  d.entities.forEach((e, i) => {
    const dd = Math.hypot(e.x - x, e.y - y);
    if (dd <= r && dd <= bd) { bd = dd; best = i; }
  });
  return best;
}
export const idsOfKind = (d, kind) => d.entities.filter((e) => e.kind === kind).map((e) => e.id);

export const isNight = (minute) => { const h = Math.floor(minute / 60) % 24; return h >= NIGHT_FROM || h < NIGHT_TO; };
/** hours [from, to]: present when from <= hour < to; from > to wraps midnight; missing = always */
export function presentAt(hours, hour) {
  if (!Array.isArray(hours) || hours.length !== 2) return true;
  const [a, b] = hours;
  if (a === b || (a === 0 && b === 24)) return true;
  return a < b ? hour >= a && hour < b : hour >= a || hour < b;
}

// ------------------------------------------------------------------ C11 validation

/** meta: {dialogue_ids?, sprites?, factions?, city: {limits}}. Issue = {level, msg, at: [x, y] E | null} */
export function validateCity(doc, meta = {}) {
  const L = lim(meta);
  const d = normalizeCity(doc);
  const out = [];
  const err = (msg, p = null) => out.push({ level: 'error', msg, at: p });
  const warn = (msg, p = null) => out.push({ level: 'warn', msg, at: p });
  const tc = (tx, ty) => [tx * TILE + TILE / 2, ty * TILE + TILE / 2];
  const factions = meta.factions || FACTIONS;
  const sprites = Array.isArray(meta.sprites) ? new Set(meta.sprites) : null;
  const dialogues = Array.isArray(meta.dialogue_ids) ? new Set(meta.dialogue_ids) : null;

  if (d.format !== 1) err(`format ${d.format}: only format 1 is known`);
  if (d.name !== undefined && !ID_RE.test(String(d.name))) err(`name "${d.name}" must be [a-z0-9_]+`);

  // ground
  let groundOk = true;
  if (d.ground.length !== TH) { err(`the ground has ${d.ground.length} rows, need ${TH}`); groundOk = false; }
  else {
    let unknown = 0;
    d.ground.forEach((r, y) => {
      if (typeof r !== 'string' || r.length !== TW) { err(`ground row ${y} has ${String(r).length} characters, need ${TW}`, tc(0, y)); groundOk = false; return; }
      for (let x = 0; x < TW; x++) if (!GROUND_CHARS.includes(r[x]) && !unknown++) err(`unknown ground character "${r[x]}"`, tc(x, y));
    });
    if (unknown) groundOk = false;
  }
  const g = groundCodes(d);

  // buildings
  if (d.buildings.length > L.blocks) err(`${d.buildings.length} buildings: at most ${L.blocks}`);
  d.buildings.forEach((b, i) => {
    const n = i + 1, at = tc((b.x | 0) + ((b.w | 0) >> 1), (b.y | 0) + ((b.h | 0) >> 1));
    if (!buildingInside(b)) err(`building ${n} is outside the map or has a bad size`, at);
    if (!(isInt(b.height) && b.height >= 16 && b.height <= 240)) err(`building ${n}: height ${b.height} must be 16..240 E`, at);
    if (!(isInt(b.style) && b.style >= 0 && b.style <= 7)) err(`building ${n}: style ${b.style} must be 0..7`, at);
    if (!(isInt(b.roof) && b.roof >= 0 && b.roof <= 3)) err(`building ${n}: roof ${b.roof} must be 0..3`, at);
    if (b.sign != null && sprites && !sprites.has(b.sign)) err(`building ${n}: unknown sign sprite "${b.sign}"`, at);
    for (let j = 0; j < i; j++) if (buildingsOverlap(b, d.buildings[j])) { err(`building ${n} overlaps building ${j + 1}`, at); break; }
  });

  // entities
  const bt = blockedTiles(d, g);
  if (d.entities.length > L.ents) err(`${d.entities.length} entities: at most ${L.ents}`);
  const ids = new Map();
  d.entities.forEach((e) => { if (e && e.id != null) ids.set(e.id, (ids.get(e.id) || 0) + 1); });
  const dupSeen = new Set();
  let spawns = [], hideouts = [];
  d.entities.forEach((e, i) => {
    const at = [e.x, e.y];
    const nm = `${e.kind || 'entity'} ${e.id ?? i + 1}`;
    if (!ID_RE.test(String(e.id ?? ''))) err(`entity ${i + 1}: id "${e.id ?? ''}" must be [a-z0-9_]+`, at);
    if (ids.get(e.id) > 1 && !dupSeen.has(e.id)) { dupSeen.add(e.id); err(`duplicate id "${e.id}"`, at); }
    if (!ENT_KINDS.includes(e.kind)) { err(`${e.id}: unknown kind "${e.kind}"`, at); return; }
    if (!isInt(e.x) || !isInt(e.y) || e.x < 0 || e.y < 0 || e.x >= WE || e.y >= HE) { err(`${nm}: position outside the map`, null); return; }
    if (!(isInt(e.dir) && e.dir >= 0 && e.dir <= 7)) err(`${nm}: dir ${e.dir} must be 0..7`, at);
    if (blockedAt(bt, e.x, e.y)) err(`${nm} stands on a blocked tile`, at);
    if (e.flag != null && !FLAG_RE.test(String(e.flag))) err(`${nm}: flag "${e.flag}" must be [a-z0-9_]+ with an optional leading !`, at);
    if (e.sprite != null && sprites && !sprites.has(e.sprite)) err(`${nm}: unknown sprite "${e.sprite}"`, at);
    if (e.dialogue != null && e.dialogue !== '' && dialogues && !dialogues.has(e.dialogue)) err(`${nm}: unknown dialogue "${e.dialogue}"`, at);
    if (e.hours != null && !(Array.isArray(e.hours) && e.hours.length === 2 && e.hours.every((v) => isInt(v) && v >= 0 && v <= 24))) err(`${nm}: hours must be [from, to] with 0..24`, at);
    if (e.faction != null && !factions.includes(e.faction)) err(`${nm}: unknown faction "${e.faction}"`, at);
    const t = parseTarget(e.target);
    if (e.kind === 'npc' && !e.sprite) err(`${nm}: an npc needs a sprite`, at);
    if (e.kind === 'prop' && !e.sprite) err(`${nm}: a prop needs a sprite`, at);
    if (e.kind === 'entrance') {
      if (!TARGET_TYPES.includes(t.type)) err(`${nm}: target "${e.target}" must be hideout, run, infil, vendor:<type> or warp:<id>`, at);
      if (t.type === 'hideout') hideouts.push(e);
      if (t.type === 'run' && !RUN_TIERS.includes(e.a ?? 0)) err(`${nm}: run tier a = ${e.a} must be 0..4`, at);
      if (t.type === 'infil') {
        if (!INFIL_LEVELS.includes(e.a ?? 0)) err(`${nm}: infil level a = ${e.a} must be 0..2`, at);
        if (!(isInt(e.b ?? 0) && (e.b ?? 0) >= 0 && (e.b ?? 0) < INFIL_MISSIONS.length)) err(`${nm}: infil mission b = ${e.b} must be 0 codes, 1 rescue or 2 data`, at);
      }
    }
    if (e.kind === 'vendor' && t.type !== 'vendor') err(`${nm}: target must be vendor:<${VENDOR_TYPES.join('|')}>`, at);
    if (e.kind === 'door' && t.type !== 'warp') err(`${nm}: target must be warp:<entity id>`, at);
    if (t.type === 'vendor' && (e.kind === 'entrance' || e.kind === 'vendor') && !VENDOR_TYPES.includes(t.arg)) err(`${nm}: unknown vendor type "${t.arg}"`, at);
    if (t.type === 'warp' && (e.kind === 'entrance' || e.kind === 'door') && !ids.has(t.arg)) err(`${nm}: warp to a missing entity "${t.arg}"`, at);
    if (t.type === 'warp' && t.arg === e.id) err(`${nm}: warps to itself`, at);
    if ((e.kind === 'terminal' || e.kind === 'door') && !(isInt(e.a ?? 0) && (e.a ?? 0) >= 0 && (e.a ?? 0) <= 9)) err(`${nm}: RAM cost a = ${e.a} must be 0..9`, at);
    if (e.kind === 'terminal' && !(isInt(e.b ?? 0) && (e.b ?? 0) >= 0)) err(`${nm}: credits b = ${e.b} must be >= 0`, at);
    if (e.kind === 'shard' && !(isInt(e.a) && e.a >= 0 && e.a < 32)) err(`${nm}: lore index a = ${e.a} must be 0..31`, at);
    if (e.kind === 'terminal' && e.lore != null && !(isInt(e.lore) && e.lore >= 0 && e.lore < 32)) err(`${nm}: lore ${e.lore} must be 0..31`, at);
    if (e.kind === 'spawn') spawns.push(e);
  });
  if (spawns.length !== 1) err(spawns.length ? `${spawns.length} spawns, need exactly one` : 'no spawn entity', spawns[1] ? [spawns[1].x, spawns[1].y] : null);
  if (hideouts.length !== 1) err(hideouts.length ? `${hideouts.length} hideout entrances, need exactly one` : 'no hideout entrance (an entrance with target hideout)', hideouts[1] ? [hideouts[1].x, hideouts[1].y] : null);
  if (spawns.length === 1 && hideouts.length === 1 && Math.hypot(spawns[0].x - hideouts[0].x, spawns[0].y - hideouts[0].y) > SPAWN_NEAR) {
    warn(`the spawn is far from the hideout door (${Math.round(Math.hypot(spawns[0].x - hideouts[0].x, spawns[0].y - hideouts[0].y))} E > ${SPAWN_NEAR} E)`, [spawns[0].x, spawns[0].y]);
  }

  // lanes
  if (d.lanes.length > L.lanes) err(`${d.lanes.length} lanes: at most ${L.lanes}`);
  d.lanes.forEach((ln, i) => {
    const n = i + 1, pts = Array.isArray(ln.points) ? ln.points : [];
    const at0 = pts[0] ? [pts[0][0], pts[0][1]] : null;
    if (!LANE_KINDS.includes(ln.kind)) err(`lane ${n}: kind "${ln.kind}" must be walk or drive`, at0);
    if (typeof ln.loop !== 'boolean') err(`lane ${n}: loop must be true or false`, at0);
    if (pts.length < 2) err(`lane ${n}: at least 2 points`, at0);
    if (pts.length > L.lane_pts) err(`lane ${n}: ${pts.length} points, at most ${L.lane_pts}`, at0);
    pts.forEach((p, k) => {
      if (!Array.isArray(p) || !isInt(p[0]) || !isInt(p[1]) || p[0] < 0 || p[1] < 0 || p[0] >= WE || p[1] >= HE) { err(`lane ${n}: point ${k + 1} outside the map`, at0); return; }
      const c = g[tileOf(p[1]) * TW + tileOf(p[0])];
      if (ln.kind === 'drive' && c !== CG.ROAD && c !== CG.CROSSWALK) err(`lane ${n}: drive point ${k + 1} is off road`, [p[0], p[1]]);
      if (ln.kind === 'walk' && blockedAt(bt, p[0], p[1])) warn(`lane ${n}: walk point ${k + 1} is on a blocked tile`, [p[0], p[1]]);
    });
  });

  // reachability from the spawn (only when the grid is sound)
  if (groundOk && spawns.length === 1) {
    const r = reach(d, [spawns[0].x, spawns[0].y], { bt });
    if (!reachedNear(r, spawns[0].x, spawns[0].y, 0)) err('no room to stand at the spawn (10 E body)', [spawns[0].x, spawns[0].y]);
    else {
      for (const e of d.entities) {
        if (!ENT_KINDS.includes(e.kind) || !isInt(e.x) || !isInt(e.y)) continue;
        const must = MUST_REACH.includes(e.kind), soft = e.kind === 'door' || e.kind === 'shard';
        if (!must && !soft) continue;
        if (reachedNear(r, e.x, e.y, REACH)) continue;
        const msg = `${e.kind} ${e.id} cannot be reached from the spawn`;
        if (must && e.flag == null) err(msg, [e.x, e.y]);
        else warn(msg + (e.flag != null ? ` (flag ${e.flag}: make sure a door or warp leads there)` : ''), [e.x, e.y]);
      }
    }
  }
  return out;
}

/** everything a drawn tile needs to know about the district, for the view */
export function summary(d) {
  const n = {};
  for (const e of d.entities) n[e.kind] = (n[e.kind] || 0) + 1;
  return n;
}
