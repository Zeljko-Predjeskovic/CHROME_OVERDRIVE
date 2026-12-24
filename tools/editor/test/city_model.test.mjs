import { test } from 'node:test';
import assert from 'node:assert/strict';
import * as C from '../web/js/lib/city_model.js';

const META = { dialogue_ids: ['vex', 'han'], sprites: ['npc_fixer_s', 'npc_han_s', 'prop_lamp', 'neon_sign_a'] };
const errs = (d, m = META) => C.validateCity(d, m).filter((i) => i.level === 'error');
const warns = (d, m = META) => C.validateCity(d, m).filter((i) => i.level === 'warn');
const has = (list, word) => list.some((i) => i.msg.includes(word));
const E = (t) => t * C.TILE + C.TILE / 2;           // tile centre in E

// a small valid district: sidewalk 20..60 x 20..60, a road row at y 40, hideout door, spawn, an npc
function city() {
  const d = C.newCity('t');
  const g = C.groundCodes(d);
  C.paintRect(g, 20, 20, 60, 60, C.codeOf('.'), true);
  C.paintRect(g, 20, 40, 60, 41, C.codeOf('='), true);
  C.setGround(d, g);
  d.buildings.push({ x: 22, y: 22, w: 6, h: 5, height: 64, style: 1, roof: 0 });
  d.entities.push(
    { id: 'hideout_door', kind: 'entrance', x: E(24), y: E(28), dir: 2, target: 'hideout' },
    { id: 'spawn', kind: 'spawn', x: E(24), y: E(30), dir: 2 },
    { id: 'vex', kind: 'npc', x: E(40), y: E(30), dir: 4, sprite: 'npc_fixer_s', dialogue: 'vex', faction: 'fixers', hours: [0, 24] },
  );
  return d;
}

test('new city: 160 rows of 160 void characters, empty lists, canonical keys', () => {
  const d = C.newCity('x');
  assert.equal(d.ground.length, 160);
  assert.ok(d.ground.every((r) => r.length === 160 && /^ +$/.test(r)));
  assert.deepEqual(Object.keys(d), ['format', 'name', 'ground', 'buildings', 'entities', 'lanes', 'note']);
  assert.equal(C.GROUND_CHARS.join(''), ' =.#:,"~');
  assert.ok(C.isBlocked(C.codeOf(' ')) && C.isBlocked(C.codeOf('~')) && !C.isBlocked(C.codeOf('=')));
});

test('a valid district has no errors', () => {
  assert.deepEqual(errs(city()), []);
});

test('round trip keeps the text, key order and unknown keys', () => {
  const d = city();
  d.zzz = { keep: [1, 2] };
  d.entities[2].mood = 'grumpy';
  d.entities[2] = Object.fromEntries([['kind', 'npc'], ...Object.entries(d.entities[2]).filter(([k]) => k !== 'kind')]);
  const text = JSON.stringify(d, null, 2) + '\n';
  const back = C.serializeCity(C.normalizeCity(JSON.parse(text)));
  assert.equal(back, text);
  // painting and unpainting gives the same file again
  const n = C.normalizeCity(JSON.parse(text));
  const g = C.groundCodes(n);
  C.paintBrush(g, 30, 30, 0, C.codeOf('~'));
  C.paintBrush(g, 30, 30, 0, C.codeOf('.'));
  C.setGround(n, g);
  assert.equal(C.serializeCity(n), text);
});

test('paint: brush radius, rect outline/filled, line, 4-way fill and dirty boxes', () => {
  const g = C.groundCodes(C.newCity('p'));
  const road = C.codeOf('='), walk = C.codeOf('.');
  let r = C.paintBrush(g, 10, 10, 1, road);
  assert.equal(r.n, 9);
  assert.deepEqual([r.x0, r.y0, r.x1, r.y1], [9, 9, 11, 11]);
  assert.equal(C.paintBrush(g, 10, 10, 1, road).n, 0);
  r = C.paintRect(g, 30, 30, 34, 33, walk, false);
  assert.equal(r.n, 14);                                     // 5x4 outline
  assert.equal(g[31 * C.TW + 31], 0);
  r = C.paintRect(g, 34, 33, 30, 30, walk, true);
  assert.equal(r.n, 6);                                      // the inside only
  r = C.paintLine(g, 0, 0, 5, 2, road);
  assert.equal(r.n, 6);
  r = C.floodFill(g, 31, 31, road);                          // the 5x4 sidewalk box
  assert.equal(r.n, 20);
  assert.deepEqual([r.x0, r.y0, r.x1, r.y1], [30, 30, 34, 33]);
  assert.equal(C.floodFill(g, 31, 31, road).n, 0);
  assert.equal(C.paintBrush(g, -5, -5, 0, road).n, 0);       // clipped
  const big = C.floodFill(g, 100, 100, walk);                 // whole void region of 25 600 tiles minus painted
  assert.ok(big.n > 25000);
});

test('ground grid: wrong size and unknown characters are errors', () => {
  const d = city();
  d.ground[5] = d.ground[5].slice(0, 159);
  assert.ok(has(errs(d), 'row 5'));
  const e = city();
  e.ground[7] = 'X' + e.ground[7].slice(1);
  assert.ok(has(errs(e), 'unknown ground'));
  const f = city();
  f.ground.pop();
  assert.ok(has(errs(f), 'rows'));
});

test('buildings: outside the map, overlapping, bad fields', () => {
  const d = city();
  d.buildings.push({ x: 155, y: 10, w: 8, h: 2, height: 32, style: 0, roof: 0 });
  assert.ok(has(errs(d), 'outside the map'));
  const o = city();
  o.buildings.push({ x: 26, y: 24, w: 4, h: 4, height: 32, style: 0, roof: 0 });
  assert.ok(has(errs(o), 'overlaps building 1'));
  assert.equal(C.buildingsOverlap({ x: 0, y: 0, w: 2, h: 2 }, { x: 2, y: 0, w: 2, h: 2 }), false);   // touching is fine
  assert.equal(C.buildingsOverlap({ x: 0, y: 0, w: 3, h: 2 }, { x: 2, y: 1, w: 2, h: 2 }), true);
  const b = city();
  Object.assign(b.buildings[0], { height: 8, style: 9, roof: 4 });
  const list = errs(b);
  assert.ok(has(list, 'height'), JSON.stringify(list));
  assert.ok(has(list, 'style'));
  assert.ok(has(list, 'roof'));
  assert.equal(C.buildingAt(city(), 23, 23), 0);
  assert.equal(C.buildingAt(city(), 40, 40), -1);
});

test('entities: ids, kinds, sprites, dialogues, blocked tiles', () => {
  const d = city();
  d.entities.push({ id: 'vex', kind: 'prop', x: E(41), y: E(31), dir: 0, sprite: 'prop_lamp' });
  assert.ok(has(errs(d), 'duplicate id "vex"'));
  const k = city();
  k.entities.push({ id: 'what', kind: 'robot', x: E(41), y: E(31), dir: 0 });
  assert.ok(has(errs(k), 'unknown kind'));
  const s = city();
  s.entities[2].sprite = 'npc_nobody_s';
  assert.ok(has(errs(s), 'unknown sprite'));
  assert.deepEqual(errs(s, {}).filter((i) => i.msg.includes('sprite')), []);   // no list = no sprite check
  const dl = city();
  dl.entities[2].dialogue = 'nobody';
  assert.ok(has(errs(dl), 'unknown dialogue'));
  const bl = city();
  bl.entities[2].x = E(5);                                     // void
  assert.ok(has(errs(bl), 'blocked'));
  const inb = city();
  inb.entities[2].x = E(23); inb.entities[2].y = E(23);        // inside the building
  assert.ok(has(errs(inb), 'blocked'));
  const dir = city();
  dir.entities[2].dir = 8;
  assert.ok(has(errs(dir), 'dir'));
  const id = city();
  id.entities[2].id = 'Vex!';
  assert.ok(has(errs(id), 'id'));
});

test('kind fields: targets, vendor types, hours, factions, flags', () => {
  const t = city();
  t.entities.push({ id: 'g', kind: 'entrance', x: E(42), y: E(30), dir: 0, target: 'warp:nowhere' });
  assert.ok(has(errs(t), 'warp to a missing entity "nowhere"'));
  const v = city();
  v.entities.push({ id: 'shop', kind: 'vendor', x: E(42), y: E(30), dir: 0, target: 'vendor:candy', sprite: 'npc_han_s' });
  assert.ok(has(errs(v), 'vendor type'));
  const x = city();
  x.entities.push({ id: 'g', kind: 'entrance', x: E(42), y: E(30), dir: 0, target: 'moon' });
  assert.ok(has(errs(x), 'target'));
  const r = city();
  r.entities.push({ id: 'g', kind: 'entrance', x: E(42), y: E(30), dir: 0, target: 'infil', a: 5, b: 3 });
  assert.ok(has(errs(r), 'infil level'));
  assert.ok(has(errs(r), 'mission'));
  const h = city();
  h.entities[2].hours = [3, 25];
  assert.ok(has(errs(h), 'hours'));
  const f = city();
  f.entities[2].faction = 'cops';
  assert.ok(has(errs(f, Object.assign({ factions: ['jackals', 'machine', 'fixers', 'street'] }, META)), 'faction'));
  const fl = city();
  fl.entities[2].flag = '!Bad Flag';
  assert.ok(has(errs(fl), 'flag'));
  fl.entities[2].flag = '!met_vex';
  assert.deepEqual(errs(fl), []);
});

test('exactly one spawn and one hideout entrance', () => {
  const d = city();
  d.entities = d.entities.filter((e) => e.kind !== 'spawn');
  assert.ok(has(errs(d), 'spawn'));
  const two = city();
  two.entities.push({ id: 'spawn2', kind: 'spawn', x: E(25), y: E(30), dir: 0 });
  assert.ok(has(errs(two), '2 spawns'));
  const noh = city();
  noh.entities[0].target = 'run';
  assert.ok(has(errs(noh), 'hideout'));
  const far = city();
  far.entities[1].x = E(55); far.entities[1].y = E(55);
  assert.ok(has(warns(far), 'far from'));
});

test('reachability BFS on the 8 E grid with a 10 E body', () => {
  const d = city();
  const g = C.groundCodes(d);
  C.paintRect(g, 70, 20, 80, 30, C.codeOf('.'), true);       // an island
  C.setGround(d, g);
  d.entities.push({ id: 'term_1', kind: 'terminal', x: E(75), y: E(25), dir: 0, a: 2, b: 50 });
  assert.ok(has(errs(d), 'term_1 cannot be reached'));
  // a flagged one is only a warning
  d.entities[3].flag = 'island_open';
  assert.ok(!has(errs(d), 'term_1'));
  assert.ok(has(warns(d), 'term_1'));
  // a warp from the reachable part makes it reachable
  delete d.entities[3].flag;
  d.entities.push({ id: 'stairs', kind: 'entrance', x: E(50), y: E(50), dir: 0, target: 'warp:pad' },
    { id: 'pad', kind: 'prop', x: E(72), y: E(22), dir: 0, sprite: 'prop_lamp' });
  assert.ok(!has(errs(d), 'term_1'), JSON.stringify(errs(d)));
  // a one-tile wide gap is too narrow for the body? 16 E gap fits 8 E grid points with 10 E body? no: 2*10 > 16
  const n = C.newCity('n');
  const ng = C.groundCodes(n);
  C.paintRect(ng, 10, 10, 20, 20, C.codeOf('.'), true);
  C.paintRect(ng, 21, 15, 30, 15, C.codeOf(','), true);      // one tile wide alley
  C.paintRect(ng, 31, 10, 40, 20, C.codeOf('.'), true);
  C.setGround(n, ng);
  const r = C.reach(n, [E(12), E(12)]);
  assert.equal(C.reachedNear(r, E(35), E(15), 0), false);
  C.paintRect(ng, 21, 14, 30, 15, C.codeOf(','), true);      // two tiles wide: fits
  C.setGround(n, ng);
  const r2 = C.reach(n, [E(12), E(12)]);
  assert.equal(C.reachedNear(r2, E(35), E(15), 0), true);
});

test('drive lanes must stay on the road, walk lanes anywhere passable; lane limits', () => {
  const d = city();
  d.lanes.push({ kind: 'drive', loop: false, points: [[E(22), E(40)], [E(58), E(40)]] });
  assert.deepEqual(errs(d), []);
  d.lanes[0].points.push([E(58), E(30)]);
  assert.ok(has(errs(d), 'off road'));
  const w = city();
  w.lanes.push({ kind: 'walk', loop: true, points: [[E(22), E(30)]] });
  assert.ok(has(errs(w), 'at least 2'));
  w.lanes[0].points = Array.from({ length: 17 }, (_, i) => [E(30 + i), E(30)]);
  assert.ok(has(errs(w), '16'));
  const k = city();
  k.lanes.push({ kind: 'fly', loop: false, points: [[E(22), E(30)], [E(30), E(30)]] });
  assert.ok(has(errs(k), 'kind'));
});

test('limits: buildings, entities, lanes', () => {
  const d = city();
  for (let i = 0; i < 161; i++) d.buildings.push({ x: i % 160, y: 100 + Math.floor(i / 160), w: 1, h: 1, height: 16, style: 0, roof: 0 });
  assert.ok(has(errs(d), 'buildings: at most 160'));
  const e = city();
  for (let i = 0; i < 190; i++) e.entities.push({ id: `p${i}`, kind: 'prop', x: E(30), y: E(30), dir: 0, sprite: 'prop_lamp' });
  assert.ok(has(errs(e), 'entities: at most 192'));
});

test('entity fields per kind and defaults for new entities', () => {
  assert.deepEqual(C.KIND_FIELDS.npc, ['sprite', 'dialogue', 'faction', 'hours']);
  assert.deepEqual(C.KIND_FIELDS.entrance, ['target', 'a', 'b']);
  const e = C.newEntity('vendor', 'v1', 100, 120);
  assert.deepEqual(Object.keys(e).slice(0, 5), ['id', 'kind', 'x', 'y', 'dir']);
  assert.equal(e.target, 'vendor:shop');
  assert.equal(C.uniqueId('term', ['term', 'term_2']), 'term_3');
  assert.deepEqual(C.parseTarget('warp:metro'), { type: 'warp', arg: 'metro' });
  assert.deepEqual(C.parseTarget('run'), { type: 'run', arg: null });
});

test('entityAt picks the nearest within a radius; ids of a kind', () => {
  const d = city();
  assert.equal(C.entityAt(d, E(40) + 3, E(30), 8), 2);
  assert.equal(C.entityAt(d, E(45), E(45), 8), -1);
  assert.deepEqual(C.idsOfKind(d, 'npc'), ['vex']);
});

test('night: 20:00 to 06:00; hours present with midnight wrap', () => {
  assert.equal(C.isNight(20 * 60), true);
  assert.equal(C.isNight(5 * 60 + 59), true);
  assert.equal(C.isNight(6 * 60), false);
  assert.equal(C.presentAt([0, 24], 13), true);
  assert.equal(C.presentAt([20, 4], 23), true);
  assert.equal(C.presentAt([20, 4], 2), true);
  assert.equal(C.presentAt([20, 4], 12), false);
  assert.equal(C.presentAt(undefined, 12), true);
});
