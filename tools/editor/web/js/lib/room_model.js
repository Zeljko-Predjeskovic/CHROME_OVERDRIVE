// Run room templates (docs/EDITOR_SPEC.md D8-D10). DOM-free: format, canonical order, geometry,
// the JS mirror of the D10 checks (instant feedback; tools/mapgen/rooms.py is the authority on save)
// and the game's isometric camera for the preview (src/gfx.c gfx_camera, src/game/draw.c).

export const DEFAULT_LIMITS = {
  run_pillars_max: 8, run_room_half_min: 150, run_room_half_max: 230, run_door_half: 24,
  run_pillar_half: 16, run_entry_in: 40,
};
export const GRID = 8;          // E, the editor snap and the template grid (D9: sizes are multiples of 8)
export const BODY = 12;         // E, body radius for the reachability check (D10)
export const TIER_MAX = 4;      // RUN_TIER_MAX
export const ROOM_KEYS = ['format', 'name', 'types', 'tier_min', 'tier_max', 'weight', 'hw', 'hh', 'pillars',
  'doors', 'props', 'spawns', 'note'];
export const NAME_RE = /^[a-z0-9_]+$/;

const lim = (l) => Object.assign({}, DEFAULT_LIMITS, l || {});
const int = (v, d = 0) => (Number.isFinite(Number(v)) ? Math.round(Number(v)) : d);

export function snap(v, step = GRID) {
  return Math.floor(v / step + 0.5) * step;
}

/** the nearest allowed half size: a multiple of 8 inside min..max */
export function clampHalf(v, limits) {
  const L = lim(limits);
  const lo = Math.ceil(L.run_room_half_min / GRID) * GRID, hi = Math.floor(L.run_room_half_max / GRID) * GRID;
  return Math.min(hi, Math.max(lo, snap(v)));
}

export function resizeArena(doc, hw, hh, limits) {
  return Object.assign(clone(doc), { hw: clampHalf(hw, limits), hh: clampHalf(hh, limits) });
}

export function newRoom(name) {
  return normalizeRoom({
    format: 1, name, types: ['combat'], tier_min: 0, tier_max: TIER_MAX, weight: 1, hw: 192, hh: 176,
    pillars: [], doors: { yneg: [0], ypos: [0] }, props: [], spawns: [{ x: 0, y: -96 }], note: '',
  });
}

/** a copy in the D9 key order with defaults filled in; unknown keys are kept, after the known ones */
export function normalizeRoom(d) {
  d = d || {};
  const xy = (p) => ({ x: int(p && p.x), y: int(p && p.y) });
  const doors = d.doors || {};
  const out = {
    format: d.format ?? 1,
    name: d.name ?? '',
    types: Array.isArray(d.types) ? d.types.slice() : [],
    tier_min: int(d.tier_min, 0),
    tier_max: int(d.tier_max, TIER_MAX),
    weight: d.weight ?? 1,
    hw: int(d.hw, 192),
    hh: int(d.hh, 176),
    pillars: (d.pillars || []).map(xy),
    doors: { yneg: (doors.yneg || []).map((v) => int(v)), ypos: (doors.ypos || []).map((v) => int(v)) },
    props: (d.props || []).map((p) => ({ sprite: p.sprite ?? '', x: int(p.x), y: int(p.y), h: int(p.h) })),
    spawns: (d.spawns || []).map(xy),
    note: d.note ?? '',
  };
  for (const [k, v] of Object.entries(doors)) if (!(k in out.doors)) out.doors[k] = clone(v);
  for (const [k, v] of Object.entries(d)) if (!ROOM_KEYS.includes(k)) out[k] = clone(v);
  return out;
}

/** the file text: 2-space JSON with a trailing newline (= json.dumps(doc, indent=2, ensure_ascii=False) + "\n") */
export function serializeRoom(d) {
  return JSON.stringify(normalizeRoom(d), null, 2) + '\n';
}

/** where the player appears: the run start (0, hh - in) and one spot inside each allowed door */
export function entrySpots(d, limits) {
  const L = lim(limits);
  const out = [{ x: 0, y: d.hh - L.run_entry_in, kind: 'start' }];
  for (const x of d.doors.yneg || []) out.push({ x, y: -d.hh + L.run_entry_in, kind: 'yneg' });
  for (const x of d.doors.ypos || []) out.push({ x, y: d.hh - L.run_entry_in, kind: 'ypos' });
  return out;
}

/** the lane in front of a door that must stay free: door width, from the wall to the entry spot + a body */
export function doorLane(d, wall, x, limits) {
  const L = lim(limits);
  const depth = L.run_entry_in + BODY;
  return wall === 'yneg'
    ? { x0: x - L.run_door_half, x1: x + L.run_door_half, y0: -d.hh, y1: -d.hh + depth }
    : { x0: x - L.run_door_half, x1: x + L.run_door_half, y0: d.hh - depth, y1: d.hh };
}

const overlap = (a, b) => a.x0 < b.x1 && b.x0 < a.x1 && a.y0 < b.y1 && b.y0 < a.y1;
const pillarBox = (p, half, grow = 0) => ({ x0: p.x - half - grow, x1: p.x + half + grow, y0: p.y - half - grow, y1: p.y + half + grow });

/** free for a body centre: inside the walls less the body, outside every pillar grown by the body */
export function walkable(d, x, y, limits) {
  const L = lim(limits);
  if (Math.abs(x) > d.hw - BODY || Math.abs(y) > d.hh - BODY) return false;
  for (const p of d.pillars) {
    if (Math.abs(x - p.x) < L.run_pillar_half + BODY && Math.abs(y - p.y) < L.run_pillar_half + BODY) return false;
  }
  return true;
}

/** BFS over the 8 E grid of body centres from the run start; returns the free points it cannot reach */
export function reachability(d, limits) {
  const L = lim(limits);
  const nx = Math.floor(d.hw / GRID), ny = Math.floor(d.hh / GRID);
  const W = 2 * nx + 1, H = 2 * ny + 1;
  const free = new Uint8Array(W * H), seen = new Uint8Array(W * H);
  for (let j = 0; j < H; j++) for (let i = 0; i < W; i++) free[j * W + i] = walkable(d, (i - nx) * GRID, (j - ny) * GRID, L) ? 1 : 0;
  // start from the free grid point nearest to the start spot
  const sx = Math.round(0 / GRID) + nx, sy = Math.round((d.hh - L.run_entry_in) / GRID) + ny;
  let start = -1, best = Infinity;
  for (let j = 0; j < H; j++) for (let i = 0; i < W; i++) {
    if (!free[j * W + i]) continue;
    const dd = (i - sx) ** 2 + (j - sy) ** 2;
    if (dd < best) { best = dd; start = j * W + i; }
  }
  const unreachable = [];
  if (start < 0) return { unreachable, startBlocked: true, W, H, nx, ny, seen };
  const q = [start]; seen[start] = 1;
  while (q.length) {
    const c = q.pop(), i = c % W, j = (c - i) / W;
    for (const [di, dj] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
      const a = i + di, b = j + dj;
      if (a < 0 || b < 0 || a >= W || b >= H) continue;
      const k = b * W + a;
      if (free[k] && !seen[k]) { seen[k] = 1; q.push(k); }
    }
  }
  for (let j = 0; j < H; j++) for (let i = 0; i < W; i++) {
    const k = j * W + i;
    if (free[k] && !seen[k]) unreachable.push([(i - nx) * GRID, (j - ny) * GRID]);
  }
  return { unreachable, startBlocked: false, W, H, nx, ny, seen };
}

/** the D10 checks. meta: {room_types, props, limits}. Issue = {level, msg, at: [x, y] E | null} */
export function validateRoom(doc, meta = {}) {
  const L = lim(meta.limits);
  const d = normalizeRoom(doc);
  const out = [];
  const err = (msg, at = null) => out.push({ level: 'error', msg, at });
  const warn = (msg, at = null) => out.push({ level: 'warn', msg, at });

  if (!NAME_RE.test(d.name)) err(`name "${d.name}" must be [a-z0-9_]+`);
  // types
  if (!d.types.length) err('no room type: tick at least one type');
  const types = meta.room_types;
  for (const t of d.types) if (types && !types.includes(t)) err(`unknown room type "${t}"`);
  // tiers, weight
  if (d.tier_min < 0 || d.tier_max > TIER_MAX || d.tier_min > d.tier_max) err(`tier range ${d.tier_min}..${d.tier_max} must lie in 0..${TIER_MAX} with min <= max`);
  if (!(Number.isInteger(d.weight) && d.weight >= 1)) err(`weight ${d.weight} must be a whole number >= 1`);
  // size
  let sizeOk = true;
  for (const k of ['hw', 'hh']) {
    const v = d[k];
    if (v < L.run_room_half_min || v > L.run_room_half_max) { err(`${k} ${v} out of range ${L.run_room_half_min}..${L.run_room_half_max}`); sizeOk = false; }
    else if (v % GRID) { err(`${k} ${v} must be a multiple of 8`); sizeOk = false; }
  }
  // doors
  for (const wall of ['yneg', 'ypos']) {
    const xs = d.doors[wall];
    const y = wall === 'yneg' ? -d.hh : d.hh;
    if (!xs.length) warn(`no door allowed on the ${wall === 'yneg' ? '-y (far)' : '+y (near)'} wall`);
    xs.forEach((x, i) => {
      if (d.hw - (Math.abs(x) + L.run_door_half) < 2 * L.run_door_half) err(`door at x ${x} on ${wall} leaves less than the door width to a corner`, [x, y]);
      for (let j = 0; j < i; j++) if (Math.abs(xs[j] - x) < 2 * L.run_door_half) err(`door at x ${x} on ${wall} overlaps the door at x ${xs[j]}`, [x, y]);
    });
  }
  // pillars
  const ph = L.run_pillar_half;
  if (d.pillars.length > L.run_pillars_max) err(`${d.pillars.length} pillars: at most ${L.run_pillars_max}`);
  const spots = entrySpots(d, L);
  d.pillars.forEach((p, i) => {
    const at = [p.x, p.y], box = pillarBox(p, ph);
    if (Math.abs(p.x) + ph > d.hw || Math.abs(p.y) + ph > d.hh) err(`pillar ${i + 1} is outside the arena`, at);
    for (let j = 0; j < i; j++) {
      const q = d.pillars[j];
      if (Math.abs(q.x - p.x) < 2 * ph && Math.abs(q.y - p.y) < 2 * ph) err(`pillar ${i + 1} overlaps pillar ${j + 1}`, at);
    }
    const s = spots[0];
    if (overlap(box, { x0: s.x - BODY, x1: s.x + BODY, y0: s.y - BODY, y1: s.y + BODY })) err(`pillar ${i + 1} is on the entry spot`, at);
    for (const wall of ['yneg', 'ypos']) for (const x of d.doors[wall]) {
      if (overlap(box, doorLane(d, wall, x, L))) err(`pillar ${i + 1} is in front of the ${wall} door at x ${x}`, at);
    }
  });
  // spawns
  d.spawns.forEach((s, i) => {
    if (!walkable(d, s.x, s.y, L)) err(`spawn ${i + 1} is outside the arena or inside a pillar`, [s.x, s.y]);
  });
  // props
  d.props.forEach((p, i) => {
    if (meta.props && !meta.props.includes(p.sprite)) err(`prop ${i + 1}: unknown sprite "${p.sprite}"`, [p.x, p.y]);
  });
  // reachability (only meaningful for a sane size)
  if (sizeOk) {
    const r = reachability(d, L);
    if (r.startBlocked) err('the entry spot is blocked', [0, d.hh - L.run_entry_in]);
    else if (r.unreachable.length) err(`${r.unreachable.length} floor points cannot be reached from the entry with a 12 E body`, r.unreachable[0]);
    else {
      for (const s of spots.slice(1)) if (!walkable(d, s.x, s.y, L)) err(`the entry spot of the ${s.kind} door at x ${s.x} is blocked`, [s.x, s.y]);
    }
  }
  // warnings
  if (d.types.includes('combat') && !d.spawns.length) warn('combat room without spawn points: the old spawn rule is used');
  if (!d.pillars.length && d.tier_max > 2) warn('very open room (no pillar) above tier 2');
  return out;
}

/** what lies under (x, y) E: spawn, prop, pillar, door; or null */
export function hitTest(d, x, y, limits) {
  const L = lim(limits);
  for (let i = d.spawns.length - 1; i >= 0; i--) if (Math.hypot(d.spawns[i].x - x, d.spawns[i].y - y) <= 8) return { kind: 'spawn', i };
  for (let i = d.props.length - 1; i >= 0; i--) if (Math.hypot(d.props[i].x - x, d.props[i].y - y) <= 10) return { kind: 'prop', i };
  for (let i = d.pillars.length - 1; i >= 0; i--) {
    const p = d.pillars[i];
    if (Math.abs(p.x - x) <= L.run_pillar_half && Math.abs(p.y - y) <= L.run_pillar_half) return { kind: 'pillar', i };
  }
  for (const wall of ['yneg', 'ypos']) {
    const wy = wall === 'yneg' ? -d.hh : d.hh;
    if (Math.abs(y - wy) > 12) continue;
    const xs = d.doors[wall];
    for (let i = 0; i < xs.length; i++) if (Math.abs(xs[i] - x) <= L.run_door_half) return { kind: 'door', wall, i };
  }
  return null;
}

/** the next free name like base_2 */
export function uniqueName(base, names) {
  base = (base || 'room').toLowerCase().replace(/[^a-z0-9_]+/g, '_') || 'room';
  if (!names.includes(base)) return base;
  const stem = base.replace(/_\d+$/, '');
  for (let i = 2; ; i++) if (!names.includes(`${stem}_${i}`)) return `${stem}_${i}`;
}

// ------------------------------------------------------------------ isometric camera (src/gfx.c)

export const SCR_W = 480, SCR_H = 272;
export const GAME_ZOOM = 1.45, CAM_YAW_DEG = 45, PITCH_DEG = 30;

/** the rows of gfx_camera's view transform: eye = M * (x, h, y, 1) */
export function isoCamera(cx, cy, zoom = GAME_ZOOM, yawDeg = CAM_YAW_DEG, pitchDeg = PITCH_DEG) {
  const ya = yawDeg * Math.PI / 180, pa = pitchDeg * Math.PI / 180;
  const cyw = Math.cos(ya), syw = Math.sin(ya), cp = Math.cos(pa), sp = Math.sin(pa);
  const m = [
    [zoom * cyw, 0, -zoom * syw],
    [-zoom * sp * syw, zoom * cp, -zoom * sp * cyw],
    [cp * syw, sp, cp * cyw],
  ];
  return m.map((r) => [r[0], r[1], r[2], -(r[0] * cx + r[2] * cy)]);
}

/** gfx_project: world (x, y on the ground, h up) -> PSP screen pixels */
export function isoProject(m, x, y, h) {
  const ex = m[0][0] * x + m[0][1] * h + m[0][2] * y + m[0][3];
  const ey = m[1][0] * x + m[1][1] * h + m[1][2] * y + m[1][3];
  return [SCR_W / 2 + ex, SCR_H / 2 - ey];
}

/** eye depth (bigger = nearer the camera), for painter's sorting */
export function isoDepth(m, x, y, h) {
  return m[2][0] * x + m[2][1] * h + m[2][2] * y + m[2][3];
}

function clone(v) { return v === undefined ? undefined : JSON.parse(JSON.stringify(v)); }
