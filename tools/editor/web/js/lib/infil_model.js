// Infiltration levels (docs/EDITOR_SPEC.md D11-D13, docs/STEALTH_SPEC.md). DOM-free: format,
// canonical order, paint tools on the tile grid, BFS, line of sight and vision cones, and the JS mirror
// of the D13 checks (instant feedback; tools/mapgen/infil.py is the authority on save).

export const TW = 48, TH = 40, TILE = 16;
export const WALL = '#', FLOOR = '.', DARK = ',', DOOR = 'D', EXIT = 'E';
export const TILE_CHARS = [WALL, FLOOR, DARK, DOOR, EXIT];
export const LEVELS = [0, 1, 2];                 // ST_LEVELS
export const INFIL_KEYS = ['format', 'name', 'levels', 'missions', 'weight', 'tiles', 'start', 'guards', 'cams',
  'objectives', 'note'];
export const DEFAULT_LIMITS = {
  st_tw: TW, st_th: TH, st_tile: TILE, st_guards_max: 12, st_cams_max: 8, st_obj_max: 8, st_waypts: 8,
  guard_view_range: 130, guard_view_half_deg: 35, cam_view_range: 150, cam_view_half_deg: 25,
};
// S4 / st_generate: the main objectives each mission needs
export const MISSION_NEEDS = {
  codes: { terminal: 3, vault: 1 },
  rescue: { hostage: 1 },
  data: { server: 1 },
};
export const MAIN_KINDS = ['terminal', 'vault', 'hostage', 'server'];
export const CAM_SWEEP_DEG = 40;                  // S14: the camera sweeps +-40 deg around dir
export const NAME_RE = /^[a-z0-9_]+$/;

const lim = (l) => Object.assign({}, DEFAULT_LIMITS, l || {});
const pt = (p) => (Array.isArray(p) ? [Math.round(Number(p[0]) || 0), Math.round(Number(p[1]) || 0)] : [0, 0]);

export const passable = (ch) => ch === FLOOR || ch === DARK || ch === DOOR || ch === EXIT;
export const blocksSight = (ch) => ch === WALL || ch === DOOR || ch === undefined;
export const isGenExport = (name) => /^gen_\d+_\d+$/.test(name || '');

export function emptyTiles() {
  const rows = [];
  for (let y = 0; y < TH; y++) {
    let r = '';
    for (let x = 0; x < TW; x++) r += x === 0 || y === 0 || x === TW - 1 || y === TH - 1 ? WALL : FLOOR;
    rows.push(r);
  }
  return rows;
}

export function newInfil(name) {
  const g = toGrid(emptyTiles());
  g[2][TW - 3] = EXIT;
  return normalizeInfil({
    format: 1, name, levels: [0], missions: ['data'], weight: 1, tiles: fromGrid(g), start: [2, TH - 3],
    guards: [], cams: [], objectives: [{ kind: 'server', at: [24, 20] }], note: '',
  });
}

/** a copy in the D12 key order with defaults; unknown keys (e.g. "seed" of a generator export) are kept last */
export function normalizeInfil(d) {
  d = d || {};
  const out = {
    format: d.format ?? 1,
    name: d.name ?? '',
    levels: Array.isArray(d.levels) ? d.levels.slice() : [0, 1, 2],
    missions: Array.isArray(d.missions) ? d.missions.slice() : ['codes', 'rescue', 'data'],
    weight: d.weight ?? 1,
    tiles: Array.isArray(d.tiles) ? d.tiles.map(String) : emptyTiles(),
    start: pt(d.start || [2, TH - 3]),
    guards: (d.guards || []).map((g) => ({ kind: g.kind ?? 'punk', at: pt(g.at), route: (g.route || []).map(pt) })),
    cams: (d.cams || []).map((c) => ({ at: pt(c.at), dir: Math.round(Number(c.dir) || 0) })),
    objectives: (d.objectives || []).map((o) => ({ kind: o.kind ?? 'terminal', at: pt(o.at) })),
    note: d.note ?? '',
  };
  for (const [k, v] of Object.entries(d)) if (!INFIL_KEYS.includes(k)) out[k] = JSON.parse(JSON.stringify(v));
  return out;
}

/** the file text: 2-space JSON with a trailing newline (= json.dumps(doc, indent=2, ensure_ascii=False) + "\n") */
export function serializeInfil(d) {
  return JSON.stringify(normalizeInfil(d), null, 2) + '\n';
}

// ------------------------------------------------------------------ grid and paint tools

export const toGrid = (tiles) => tiles.map((r) => r.split(''));
export const fromGrid = (g) => g.map((r) => r.join(''));
export const inside = (x, y) => x >= 0 && y >= 0 && x < TW && y < TH;
export const at = (g, x, y) => (inside(x, y) && g[y] ? g[y][x] : undefined);

export function setTile(g, x, y, ch) {
  if (!inside(x, y) || !g[y] || g[y][x] === ch) return false;
  g[y][x] = ch;
  return true;
}

/** rectangle between two corners (any order), outline or filled, clipped to the grid */
export function paintRect(g, x0, y0, x1, y1, ch, filled) {
  const ax = Math.min(x0, x1), bx = Math.max(x0, x1), ay = Math.min(y0, y1), by = Math.max(y0, y1);
  let n = 0;
  for (let y = ay; y <= by; y++) for (let x = ax; x <= bx; x++) {
    if (filled || x === ax || x === bx || y === ay || y === by) n += setTile(g, x, y, ch);
  }
  return n;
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

export function paintLine(g, x0, y0, x1, y1, ch) {
  let n = 0;
  for (const [x, y] of linePoints(x0, y0, x1, y1)) n += setTile(g, x, y, ch);
  return n;
}

/** 4-way flood fill of the region of the same character; returns the tiles changed */
export function floodFill(g, x, y, ch) {
  const from = at(g, x, y);
  if (from === undefined || from === ch) return 0;
  const st = [[x, y]];
  let n = 0;
  while (st.length) {
    const [cx, cy] = st.pop();
    if (at(g, cx, cy) !== from) continue;
    g[cy][cx] = ch; n++;
    st.push([cx + 1, cy], [cx - 1, cy], [cx, cy + 1], [cx, cy - 1]);
  }
  return n;
}

// ------------------------------------------------------------------ reachability, sight

/** BFS steps from `from` over passable tiles (4-way); -1 = unreachable. ok(ch) overrides passable */
export function bfs(g, from, ok = passable) {
  const dist = new Int32Array(TW * TH).fill(-1);
  const [fx, fy] = from;
  if (!ok(at(g, fx, fy))) return dist;
  const q = [fy * TW + fx];
  dist[q[0]] = 0;
  for (let h = 0; h < q.length; h++) {
    const c = q[h], x = c % TW, y = (c - x) / TW;
    for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
      const a = x + dx, b = y + dy;
      if (!inside(a, b)) continue;
      const k = b * TW + a;
      if (dist[k] < 0 && ok(at(g, a, b))) { dist[k] = dist[c] + 1; q.push(k); }
    }
  }
  return dist;
}

const tileOfE = (v) => Math.floor(v / TILE);

/** line of sight between two points in E: no wall or locked door on the way (the end tiles excluded) */
export function los(g, x0, y0, x1, y1) {
  const len = Math.hypot(x1 - x0, y1 - y0);
  const steps = Math.max(1, Math.ceil(len / 2));
  const ex = tileOfE(x1), ey = tileOfE(y1), sx = tileOfE(x0), sy = tileOfE(y0);
  for (let i = 1; i < steps; i++) {
    const t = i / steps;
    const tx = tileOfE(x0 + (x1 - x0) * t), ty = tileOfE(y0 + (y1 - y0) * t);
    if ((tx === ex && ty === ey) || (tx === sx && ty === sy)) continue;
    if (blocksSight(at(g, tx, ty))) return false;
  }
  return true;
}

const center = (t) => t * TILE + TILE / 2;
const normDeg = (a) => ((a % 360) + 360) % 360;

/** the passable tiles inside a cone at tile `from` (dir degrees, 0 = +x, 90 = +y), half angle, range E, with sight */
export function coneTiles(g, from, dirDeg, halfDeg, rangeE) {
  const seen = new Set();
  const cx = center(from[0]), cy = center(from[1]);
  const r = Math.ceil(rangeE / TILE);
  for (let y = from[1] - r; y <= from[1] + r; y++) for (let x = from[0] - r; x <= from[0] + r; x++) {
    if (!passable(at(g, x, y)) || (x === from[0] && y === from[1])) continue;
    const px = center(x), py = center(y), dd = Math.hypot(px - cx, py - cy);
    if (dd > rangeE) continue;
    let diff = Math.abs(normDeg(Math.atan2(py - cy, px - cx) * 180 / Math.PI - dirDeg));
    if (diff > 180) diff = 360 - diff;
    if (diff > halfDeg) continue;
    if (los(g, cx, cy, px, py)) seen.add(y * TW + x);
  }
  return seen;
}

/** degrees a guard looks at the start: toward its first waypoint that is not where it stands */
export function guardFacing(gd) {
  const r = gd.route || [];
  const next = r.find((p) => p[0] !== gd.at[0] || p[1] !== gd.at[1]);
  if (!next) return 0;
  return normDeg(Math.round(Math.atan2(next[1] - gd.at[1], next[0] - gd.at[0]) * 180 / Math.PI));
}

/** camera direction from a drag (tile coordinates, may be fractional), snapped to 15 degrees */
export function dirFromDrag(from, to, step = 15) {
  const a = Math.atan2(to[1] - from[1], to[0] - from[0]) * 180 / Math.PI;
  return normDeg(Math.round(a / step) * step);
}

export function wallNeighbour(g, x, y) {
  return [[1, 0], [-1, 0], [0, 1], [0, -1]].some(([dx, dy]) => at(g, x + dx, y + dy) === WALL);
}

// ------------------------------------------------------------------ D13 validation

/** meta: {infil_missions, objective_kinds, guard_kinds, limits}. Issue = {level, msg, at: [tx, ty] | null} */
export function validateInfil(doc, meta = {}) {
  const L = lim(meta.limits);
  const d = normalizeInfil(doc);
  const out = [];
  const err = (msg, p = null) => out.push({ level: 'error', msg, at: p });
  const warn = (msg, p = null) => out.push({ level: 'warn', msg, at: p });

  if (!NAME_RE.test(d.name)) err(`name "${d.name}" must be [a-z0-9_]+`);
  if (!d.levels.length) err('no level: tick at least one level');
  for (const l of d.levels) if (!LEVELS.includes(l)) err(`level ${l} must be 0..2`);
  if (!d.missions.length) err('no mission: tick at least one mission');
  const missions = meta.infil_missions || Object.keys(MISSION_NEEDS);
  for (const m of d.missions) if (!missions.includes(m)) err(`unknown mission "${m}"`);
  if (!(Number.isInteger(d.weight) && d.weight >= 1)) err(`weight ${d.weight} must be a whole number >= 1`);

  // grid shape and characters
  if (d.tiles.length !== L.st_th) { err(`${d.tiles.length} rows, need ${L.st_th}`); return out; }
  let shapeOk = true;
  d.tiles.forEach((r, y) => { if (r.length !== L.st_tw) { err(`row ${y} has ${r.length} characters, need ${L.st_tw}`, [0, y]); shapeOk = false; } });
  if (!shapeOk) return out;
  const g = toGrid(d.tiles);
  let unknown = 0, exits = [], doors = 0;
  for (let y = 0; y < TH; y++) for (let x = 0; x < TW; x++) {
    const c = g[y][x];
    if (!TILE_CHARS.includes(c)) { if (!unknown++) err(`unknown tile character "${c}"`, [x, y]); }
    if (c === EXIT) exits.push([x, y]);
    if (c === DOOR) doors++;
  }
  for (let y = 0, bad = false; y < TH && !bad; y++) for (let x = 0; x < TW; x++) {
    if ((x === 0 || y === 0 || x === TW - 1 || y === TH - 1) && g[y][x] !== WALL) { err('the border must be all wall', [x, y]); bad = true; break; }
  }
  if (!exits.length) err('no exit tile (E)');
  if (exits.length > 1) err(`${exits.length} exits, need exactly one`, exits[1]);

  // limits
  if (d.guards.length > L.st_guards_max) err(`${d.guards.length} guards: at most ${L.st_guards_max}`);
  if (d.cams.length > L.st_cams_max) err(`${d.cams.length} cameras: at most ${L.st_cams_max}`);
  if (d.objectives.length > L.st_obj_max) err(`${d.objectives.length} objectives: at most ${L.st_obj_max}`);

  // reachability from the start
  const startOk = passable(at(g, d.start[0], d.start[1]));
  if (!startOk) err('the start is not on a floor tile', d.start);
  const dist = startOk ? bfs(g, d.start) : null;
  const reach = (p) => dist && inside(p[0], p[1]) && dist[p[1] * TW + p[0]] >= 0;
  if (startOk) {
    if (exits.length && !reach(exits[0])) err('the exit cannot be reached from the start', exits[0]);
  }

  // guards
  const gk = meta.guard_kinds || ['punk', 'gunslinger'];
  d.guards.forEach((gd, i) => {
    const n = i + 1;
    if (!gk.includes(gd.kind)) err(`guard ${n}: unknown kind "${gd.kind}"`, gd.at);
    if (at(g, gd.at[0], gd.at[1]) === WALL) err(`guard ${n} stands on a wall`, gd.at);
    else if (startOk && !reach(gd.at)) err(`guard ${n} cannot be reached from the start`, gd.at);
    if (gd.route.length > L.st_waypts) err(`guard ${n}: ${gd.route.length} waypoints, at most ${L.st_waypts}`, gd.at);
    gd.route.forEach((p, k) => {
      if (startOk && !reach(p)) err(`guard ${n}: waypoint ${k + 1} cannot be reached from the start`, p);
    });
    const loop = gd.route.length > 1 ? gd.route.concat([gd.route[0]]) : [];
    for (let k = 0; k + 1 < loop.length; k++) {
      const a = loop[k], b = loop[k + 1];
      if (!los(g, center(a[0]), center(a[1]), center(b[0]), center(b[1]))) {
        warn(`guard ${n}: no straight line from waypoint ${k + 1} to ${(k + 1) % gd.route.length + 1} (it walks around)`, b);
        break;
      }
    }
  });
  // cameras
  d.cams.forEach((c, i) => {
    const ch = at(g, c.at[0], c.at[1]);
    if (!passable(ch) || ch === DOOR) err(`camera ${i + 1} must hang on a floor tile`, c.at);
    else if (!wallNeighbour(g, c.at[0], c.at[1])) err(`camera ${i + 1} is not next to a wall`, c.at);
    else {
      const rad = c.dir * Math.PI / 180;
      const ax = c.at[0] + Math.round(Math.cos(rad)), ay = c.at[1] + Math.round(Math.sin(rad));
      if (at(g, ax, ay) === WALL) warn(`camera ${i + 1} looks into a wall`, c.at);
    }
  });
  // objectives
  const ok = meta.objective_kinds || ['terminal', 'vault', 'hostage', 'server', 'keycard', 'cache'];
  const count = {};
  d.objectives.forEach((o, i) => {
    count[o.kind] = (count[o.kind] || 0) + 1;
    if (!ok.includes(o.kind)) err(`objective ${i + 1}: unknown kind "${o.kind}"`, o.at);
    if (!passable(at(g, o.at[0], o.at[1])) || at(g, o.at[0], o.at[1]) === DOOR) err(`objective ${i + 1} (${o.kind}) is not on a floor tile`, o.at);
    else if (startOk && !reach(o.at)) err(`objective ${i + 1} (${o.kind}) cannot be reached from the start`, o.at);
  });
  // mission rules: every listed mission gets its main objectives, none of the others are there
  const want = {};
  for (const m of d.missions) for (const [k, v] of Object.entries(MISSION_NEEDS[m] || {})) want[k] = Math.max(want[k] || 0, v);
  for (const m of d.missions) for (const [k, v] of Object.entries(MISSION_NEEDS[m] || {})) {
    if ((count[k] || 0) !== v) err(`mission ${m} needs ${v} ${k}${v > 1 ? 's' : ''} (has ${count[k] || 0})`);
  }
  for (const k of MAIN_KINDS) if (count[k] && !want[k]) warn(`${count[k]} ${k} but no ticked mission uses it`);
  if ((count.cache || 0) > 1) warn(`${count.cache} caches: the generator places one (S5)`);
  // S6 keycard and locked door
  const keys = d.objectives.filter((o) => o.kind === 'keycard');
  if (doors && keys.length !== 1) err(`a locked door needs exactly one keycard (has ${keys.length})`);
  if (!doors && keys.length) err('a keycard without a locked door (D)', keys[0].at);
  if (doors && keys.length === 1 && startOk) {
    const free = bfs(g, d.start, (ch) => ch === FLOOR || ch === DARK || ch === EXIT);
    const k = keys[0].at;
    if (inside(k[0], k[1]) && free[k[1] * TW + k[0]] < 0 && reach(k)) err('the keycard lies behind its own locked door', k);
  }
  return out;
}

/** the next free name like base_2 */
export function uniqueName(base, names) {
  base = (base || 'level').toLowerCase().replace(/[^a-z0-9_]+/g, '_') || 'level';
  if (!names.includes(base)) return base;
  const stem = base.replace(/_\d+$/, '');
  for (let i = 2; ; i++) if (!names.includes(`${stem}_${i}`)) return `${stem}_${i}`;
}
