import { test } from 'node:test';
import assert from 'node:assert/strict';
import * as R from '../web/js/lib/room_model.js';

const META = {
  room_types: ['start', 'combat', 'shop', 'elite', 'exit', 'clinic', 'weapons', 'blackmarket'],
  props: ['prop_crate_a', 'prop_crate_b', 'prop_barrel', 'prop_crate_stack'],
  limits: { run_pillars_max: 8, run_room_half_min: 150, run_room_half_max: 230, run_door_half: 24,
            run_pillar_half: 16, run_entry_in: 40 },
};
const L = META.limits;

function room(over = {}) {
  return Object.assign(R.newRoom('t'), { types: ['combat'], tier_min: 0, tier_max: 2, hw: 192, hh: 176,
    pillars: [{ x: -64, y: 32 }], doors: { yneg: [0], ypos: [0] }, spawns: [{ x: 0, y: -120 }] }, over);
}
const errs = (d) => R.validateRoom(d, META).filter((i) => i.level === 'error');
const warns = (d) => R.validateRoom(d, META).filter((i) => i.level === 'warn');
const has = (list, word) => list.some((i) => i.msg.includes(word));

test('a sane room has no issues', () => {
  assert.deepEqual(R.validateRoom(room(), META), []);
});

test('new room is valid apart from the warnings it should have', () => {
  const d = R.newRoom('fresh');
  assert.equal(d.format, 1);
  assert.equal(d.name, 'fresh');
  assert.deepEqual(errs(d), []);
});

test('snap rounds to the 8 E grid', () => {
  assert.equal(R.snap(3), 0);
  assert.equal(R.snap(4), 8);
  assert.equal(R.snap(-4), 0);
  assert.equal(R.snap(-5), -8);
  assert.equal(R.snap(17, 16), 16);
});

test('resize clamps to the allowed range on multiples of 8', () => {
  assert.deepEqual(R.clampHalf(100, L), 152);
  assert.deepEqual(R.clampHalf(300, L), 224);
  assert.deepEqual(R.clampHalf(197, L), 200);
  const d = R.resizeArena(room(), 999, 10, L);
  assert.equal(d.hw, 224); assert.equal(d.hh, 152);
});

test('size out of range or off grid is an error', () => {
  assert.ok(has(errs(room({ hw: 240 })), 'hw'));
  assert.ok(has(errs(room({ hh: 140 })), 'hh'));
  assert.ok(has(errs(room({ hw: 196 })), 'multiple of 8'));
});

test('pillar outside the arena', () => {
  assert.ok(has(errs(room({ pillars: [{ x: 184, y: 0 }] })), 'outside'));
  assert.deepEqual(errs(room({ pillars: [{ x: 176, y: 0 }] })).filter((i) => i.msg.includes('outside')), []);
});

test('overlapping pillars', () => {
  const e = errs(room({ pillars: [{ x: -64, y: 32 }, { x: -40, y: 40 }] }));
  assert.ok(has(e, 'overlaps'));
  assert.deepEqual(e.find((i) => i.msg.includes('overlaps')).at, [-40, 40]);
  assert.ok(!has(errs(room({ pillars: [{ x: -64, y: 32 }, { x: -32, y: 32 }] })), 'overlaps'));
});

test('pillar limit', () => {
  const p = [];
  for (let i = 0; i < 9; i++) p.push({ x: -160 + i * 40, y: -40 });
  assert.ok(has(errs(room({ pillars: p })), 'at most 8'));
});

test('pillar on the entry spot', () => {
  // the run start spot is (0, hh - 40); make the +y door sit elsewhere so only the spot matters
  const e = errs(room({ doors: { yneg: [0], ypos: [-96] }, pillars: [{ x: 0, y: 136 }] }));
  assert.ok(has(e, 'entry'));
});

test('pillar in front of a door', () => {
  assert.ok(has(errs(room({ pillars: [{ x: 96, y: -136 }], doors: { yneg: [96], ypos: [0] } })), 'in front of'));
  assert.ok(has(errs(room({ pillars: [{ x: -96, y: 136 }], doors: { yneg: [0], ypos: [-96] } })), 'in front of'));
  assert.ok(!has(errs(room({ pillars: [{ x: 96, y: 0 }], doors: { yneg: [96], ypos: [0] } })), 'in front of'));
});

test('door too close to a corner', () => {
  // hw 192: |pos| + 24 must leave 48 to the corner -> |pos| <= 120
  assert.ok(has(errs(room({ doors: { yneg: [128], ypos: [0] } })), 'corner'));
  assert.ok(!has(errs(room({ doors: { yneg: [120], ypos: [0] } })), 'corner'));
  assert.ok(has(errs(room({ doors: { yneg: [0], ypos: [-128] } })), 'corner'));
});

test('overlapping door gaps are an error, a wall without doors a warning', () => {
  assert.ok(has(errs(room({ doors: { yneg: [0, 32], ypos: [0] } })), 'door'));
  assert.ok(has(warns(room({ doors: { yneg: [], ypos: [0] } })), 'no door'));
});

test('unknown sprite and unknown type', () => {
  assert.ok(has(errs(room({ props: [{ sprite: 'nope', x: 0, y: 0, h: 0 }] })), 'sprite'));
  assert.ok(has(errs(room({ types: ['combat', 'disco'] })), 'type'));
  assert.ok(has(errs(room({ types: [] })), 'type'));
});

test('tier range and weight', () => {
  assert.ok(has(errs(room({ tier_min: 3, tier_max: 1 })), 'tier'));
  assert.ok(has(errs(room({ tier_max: 5 })), 'tier'));
  assert.ok(has(errs(room({ weight: 0 })), 'weight'));
});

test('a closed-off pocket is unreachable', () => {
  // a ring of 8 touching pillars around (96, 0): its middle is free but nobody gets in
  const ring = [];
  for (const dx of [-32, 0, 32]) for (const dy of [-32, 0, 32]) if (dx || dy) ring.push({ x: 96 + dx, y: dy });
  const r = R.reachability(room({ pillars: ring }), L);
  assert.ok(r.unreachable.some(([x, y]) => x === 96 && y === 0));
  // a row of pillars across the whole room splits it
  const wall = [];
  for (let x = -176; x <= 176; x += 32) wall.push({ x, y: 0 });
  const d = room({ pillars: wall });
  assert.ok(R.reachability(d, L).unreachable.length > 0);
  const e = R.validateRoom(d, { ...META, limits: { ...L, run_pillars_max: 99 } });
  assert.ok(has(e, 'reach'));
  assert.ok(e.find((i) => i.msg.includes('reach')).at);
});

test('a gap of 32 E lets the 12 E body through', () => {
  const wall = [];
  for (let x = -176; x <= 176; x += 32) if (x !== 16) wall.push({ x, y: 0 });
  // removed a pillar: gap 32 + ... -> passable
  const d = room({ pillars: wall });
  assert.equal(R.reachability(d, L).unreachable.length, 0);
});

test('warnings: combat without spawns, open room above tier 2', () => {
  assert.ok(has(warns(room({ spawns: [] })), 'spawn'));
  assert.ok(!has(warns(room({ spawns: [], types: ['shop'] })), 'spawn'));
  assert.ok(has(warns(room({ pillars: [], tier_max: 3 })), 'open'));
  assert.ok(!has(warns(room({ pillars: [], tier_max: 2 })), 'open'));
});

test('spawn inside a pillar or outside is an error', () => {
  assert.ok(has(errs(room({ spawns: [{ x: -64, y: 32 }] })), 'spawn'));
  assert.ok(has(errs(room({ spawns: [{ x: 300, y: 0 }] })), 'spawn'));
});

test('entry spots: the run start plus one per allowed door', () => {
  const s = R.entrySpots(room({ doors: { yneg: [-96, 96], ypos: [0] } }), L);
  assert.deepEqual(s.map((p) => [p.x, p.y]), [[0, 136], [-96, -136], [96, -136], [0, 136]]);
});

test('serialisation: canonical key order, 2-space JSON, newline, extra keys kept last', () => {
  const text = R.serializeRoom(room({ note: 'hi' }));
  const keys = Object.keys(JSON.parse(text));
  assert.deepEqual(keys, ['format', 'name', 'types', 'tier_min', 'tier_max', 'weight', 'hw', 'hh', 'pillars',
    'doors', 'props', 'spawns', 'note']);
  assert.ok(text.endsWith('}\n'));
  const scrambled = { note: 'x', zzz: 1, spawns: [], hh: 160, format: 1, name: 'a', doors: { ypos: [0], yneg: [8] },
    props: [{ y: 1, h: 0, x: 2, sprite: 'prop_barrel' }] };
  const n = R.normalizeRoom(scrambled);
  assert.deepEqual(Object.keys(n).slice(-2), ['note', 'zzz']);
  assert.deepEqual(Object.keys(n.doors), ['yneg', 'ypos']);
  assert.deepEqual(Object.keys(n.props[0]), ['sprite', 'x', 'y', 'h']);
});

test('round trip: load -> save gives the identical text', () => {
  const text = R.serializeRoom(room({ props: [{ sprite: 'prop_barrel', x: 200, y: -190, h: 0 }], note: 'ü' }));
  assert.equal(R.serializeRoom(R.normalizeRoom(JSON.parse(text))), text);
  assert.equal(text, JSON.stringify(JSON.parse(text), null, 2) + '\n');
});

test('hit test finds pillars, props, spawns and doors', () => {
  const d = room({ props: [{ sprite: 'prop_barrel', x: 100, y: 100, h: 0 }] });
  assert.deepEqual(R.hitTest(d, -60, 36, L), { kind: 'pillar', i: 0 });
  assert.deepEqual(R.hitTest(d, 102, 98, L), { kind: 'prop', i: 0 });
  assert.deepEqual(R.hitTest(d, 0, -118, L), { kind: 'spawn', i: 0 });
  assert.deepEqual(R.hitTest(d, 4, -176, L), { kind: 'door', wall: 'yneg', i: 0 });
  assert.equal(R.hitTest(d, 150, -20, L), null);
});

test('isometric projection matches gfx_camera (yaw 45, pitch 30)', () => {
  const cam = R.isoCamera(0, 0, 1.45);
  const [sx, sy] = R.isoProject(cam, 0, 0, 0);
  assert.deepEqual([sx, sy], [240, 136]);
  // the camera looks toward -x/-y: +x goes right and down the screen, -y goes up
  const [ax, ay] = R.isoProject(cam, 100, 0, 0);
  assert.ok(ax > 240 && ay > 136);
  const [bx, by] = R.isoProject(cam, 0, -100, 0);
  assert.ok(bx > 240 && by < 136);
  const [, hy] = R.isoProject(cam, 0, 0, 10);
  assert.ok(Math.abs(136 - hy - 10 * 1.45 * Math.cos(Math.PI / 6)) < 1e-9);
});
