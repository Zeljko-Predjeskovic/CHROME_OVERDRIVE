// Strips and animation timing (docs/EDITOR_SPEC.md D14, D15). DOM-free.
// Frames sit in cells of cell_w x cell_h, row by row (tools/sprite_pack/spec.py). The timing mirrors
// the rows of src/game/anim.c: the game runs at 60 ticks per second.

export const GAME_HZ = 60;
const REST_TICKS = 30;   // preview pause on the last frame of hold / once animations before restarting

function cellsFit(a) {
  if (!a.cell_w || !a.cell_h) return 0;
  return Math.floor(a.w / a.cell_w) * Math.floor(a.h / a.cell_h);
}

export function frameCount(a) {
  const fit = cellsFit(a);
  if (!fit) return 1;
  return a.frames ? Math.min(a.frames, fit) : fit;
}

// [{x, y, w, h}] of every frame
export function frameRects(a) {
  if (!cellsFit(a)) return [{ x: 0, y: 0, w: a.w, h: a.h }];
  const cols = Math.floor(a.w / a.cell_w), n = frameCount(a), out = [];
  for (let i = 0; i < n; i++)
    out.push({ x: (i % cols) * a.cell_w, y: Math.floor(i / cols) * a.cell_h, w: a.cell_w, h: a.cell_h });
  return out;
}

const DIRECTIONAL = ['player_', 'punk_', 'gunslinger_', 'drone_', 'shield_', 'razor_', 'miniboss_', 'boss_',
  'npc_', 'weapon_'];
const DIRS = ['s', 'se', 'e', 'ne', 'n'];

// file stem (or file name) -> name without the direction suffix (spec.py parse)
export function baseName(stem) {
  stem = stem.replace(/^.*\//, '').replace(/\.png$/i, '');
  if (DIRECTIONAL.some((p) => stem.startsWith(p))) {
    const i = stem.lastIndexOf('_');
    if (i > 0 && DIRS.includes(stem.slice(i + 1))) return stem.slice(0, i);
  }
  return stem;
}

// animation set prefixes of anim.c (longest first)
const SETS = ['drone_mini', 'drone', 'miniboss', 'boss_p1', 'boss_p2', 'boss_p3', 'player', 'punk', 'gunslinger',
  'razor', 'shield', 'npc_merchant', 'npc_cyberdoc', 'npc_fixer', 'npc_hostage'];

// set-specific rows of anim.c (they win), then the ANY rows. [action, mode, ticks per frame]
const SET_ROWS = {
  drone: { fly: ['loop', 4], low: ['loop', 4] },
  boss: { walk: ['loop', 6], run: ['loop', 6], death: ['hold', 6], phase: ['hold', 8] },
  miniboss: { walk: ['loop', 6], run: ['loop', 6] },
  shield: { block: ['hold', 3] },
};
const ANY_ROWS = {
  idle: ['loop', 8], run: ['loop', 5], walk: ['loop', 5], aim: ['loop', 10], hack: ['loop', 8],
  low: ['loop', 4], fly: ['loop', 4], od: ['loop', 6],
  guard: ['hold', 3], block: ['hold', 3], parry: ['hold', 5], death: ['hold', 6],
};
// actions spread over the move's length (M_SPREAD): no fixed rate, an estimate for the preview
const SPREAD_TICKS = 4;
const FX_TICKS = 3;
const OTHER_TICKS = 8;

export function animRate(stem) {
  const name = baseName(stem);
  const set = SETS.find((s) => name === s || name.startsWith(s + '_'));
  if (set) {
    const action = name === set ? 'idle' : name.slice(set.length + 1);
    const family = set.startsWith('drone') ? 'drone' : set.startsWith('boss_') ? 'boss' : set;
    const row = (SET_ROWS[family] || {})[action] || ANY_ROWS[action];
    if (row) return { mode: row[0], ticks: row[1], source: 'anim.c' };
    if (set.startsWith('npc_')) return { mode: 'loop', ticks: ANY_ROWS.idle[1], source: 'anim.c' };
    return { mode: 'once', ticks: SPREAD_TICKS, source: 'estimate' };
  }
  if (name.startsWith('fx_')) return { mode: 'loop', ticks: FX_TICKS, source: 'estimate' };
  return { mode: 'loop', ticks: OTHER_TICKS, source: 'estimate' };
}

// frame index shown after `ms` milliseconds of preview at `speed` (1 = game speed)
export function frameAt(ms, n, rate, speed = 1) {
  if (n <= 1) return 0;
  const ticks = Math.max(1, rate.ticks || 1);
  const t = Math.floor((ms * speed * GAME_HZ) / 1000 + 1e-9);
  if (rate.mode === 'loop') return Math.floor(t / ticks) % n;
  const cycle = n * ticks + REST_TICKS;
  return Math.min(n - 1, Math.floor((t % cycle) / ticks));
}
