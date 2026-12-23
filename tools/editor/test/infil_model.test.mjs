import { test } from 'node:test';
import assert from 'node:assert/strict';
import * as I from '../web/js/lib/infil_model.js';

const META = {
  infil_missions: ['codes', 'rescue', 'data'],
  objective_kinds: ['terminal', 'vault', 'hostage', 'server', 'keycard', 'cache'],
  guard_kinds: ['punk', 'gunslinger'],
  limits: { st_tw: 48, st_th: 40, st_tile: 16, st_guards_max: 12, st_cams_max: 8, st_obj_max: 8, st_waypts: 8,
            guard_view_range: 130, guard_view_half_deg: 35, cam_view_range: 150, cam_view_half_deg: 25 },
};
const errs = (d) => I.validateInfil(d, META).filter((i) => i.level === 'error');
const has = (list, word) => list.some((i) => i.msg.includes(word));

function doc(over = {}) {
  return Object.assign(I.newInfil('t'), over);
}
// edits the tiles of a doc through the grid helpers
function paint(d, fn) {
  const g = I.toGrid(d.tiles);
  fn(g);
  d.tiles = I.fromGrid(g);
  return d;
}

test('a new level is 48 x 40, walled, and valid', () => {
  const d = I.newInfil('fresh');
  assert.equal(d.tiles.length, 40);
  assert.ok(d.tiles.every((r) => r.length === 48));
  assert.equal(d.tiles[0], '#'.repeat(48));
  assert.deepEqual(I.validateInfil(d, META), []);
});

test('wrong grid size and unknown characters', () => {
  assert.ok(has(errs(doc({ tiles: I.newInfil('x').tiles.slice(1) })), 'rows'));
  const d = doc(); d.tiles = d.tiles.slice(); d.tiles[5] = d.tiles[5].slice(0, 47);
  assert.ok(has(errs(d), 'row 5'));
  const e = paint(doc(), (g) => { g[5][5] = 'x'; });
  assert.ok(has(errs(e), 'unknown'));
  assert.deepEqual(errs(e).find((i) => i.msg.includes('unknown')).at, [5, 5]);
});

test('border must be wall', () => {
  const d = paint(doc(), (g) => { g[0][10] = '.'; });
  const e = errs(d).find((i) => i.msg.includes('border'));
  assert.deepEqual(e.at, [10, 0]);
});

test('exactly one exit', () => {
  assert.ok(has(errs(paint(doc(), (g) => { g[2][45] = '.'; })), 'no exit'));
  assert.ok(has(errs(paint(doc(), (g) => { g[3][3] = 'E'; })), 'exits'));
});

test('reachability: start, exit, objectives, waypoints', () => {
  // wall off the right part with a full column of wall at x = 30
  const cut = (d) => paint(d, (g) => { for (let y = 0; y < 40; y++) g[y][30] = '#'; });
  const e = errs(cut(doc()));
  assert.ok(has(e, 'exit') && has(e, 'reach'));
  // a locked door in the cut makes it reachable again (doors count as passable)
  const d2 = cut(doc());
  paint(d2, (g) => { g[20][30] = 'D'; });
  d2.objectives.push({ kind: 'keycard', at: [5, 30] });
  assert.ok(!has(errs(d2), 'reach'));
  // a guard waypoint in a sealed box
  const d3 = paint(doc(), (g) => { for (const [x, y] of [[9, 9], [10, 9], [11, 9], [9, 10], [11, 10], [9, 11], [10, 11], [11, 11]]) g[y][x] = '#'; });
  d3.guards = [{ kind: 'punk', at: [5, 5], route: [[5, 5], [10, 10]] }];
  const e3 = errs(d3).find((i) => i.msg.includes('waypoint'));
  assert.deepEqual(e3.at, [10, 10]);
});

test('start on a wall is an error', () => {
  assert.ok(has(errs(doc({ start: [0, 0] })), 'start'));
});

test('BFS distances on the tile grid', () => {
  const g = I.toGrid(I.newInfil('x').tiles);
  const dist = I.bfs(g, [1, 1]);
  assert.equal(dist[1 * 48 + 1], 0);
  assert.equal(dist[1 * 48 + 5], 4);
  assert.equal(dist[5 * 48 + 5], 8);
  assert.equal(dist[0], -1);
});

test('mission objective counts', () => {
  const codes = doc({ missions: ['codes'], objectives: [] });
  assert.ok(has(errs(codes), 'codes'));
  codes.objectives = [1, 2, 3].map((i) => ({ kind: 'terminal', at: [5 + i, 5] })).concat([{ kind: 'vault', at: [20, 20] }]);
  assert.deepEqual(errs(codes), []);
  codes.objectives.pop();
  assert.ok(has(errs(codes), 'vault'));
  const two = doc({ missions: ['rescue', 'data'], objectives: [{ kind: 'hostage', at: [5, 5] }] });
  assert.ok(has(errs(two), 'server'));
  two.objectives.push({ kind: 'server', at: [6, 6] });
  assert.deepEqual(errs(two), []);
  assert.ok(has(errs(doc({ missions: [] })), 'mission'));
  assert.ok(has(errs(doc({ missions: ['heist'] })), 'mission'));
});

test('keycard needed exactly when there is a locked door, and reachable without it', () => {
  const d = paint(doc(), (g) => { g[20][20] = 'D'; });
  assert.ok(has(errs(d), 'keycard'));
  d.objectives.push({ kind: 'keycard', at: [5, 5] });
  assert.ok(!has(errs(d), 'keycard'));
  const k = doc(); k.objectives.push({ kind: 'keycard', at: [5, 5] });
  assert.ok(has(errs(k), 'keycard'));
  // keycard locked away behind its own door
  const b = paint(doc(), (g) => { for (let y = 0; y < 40; y++) g[y][30] = '#'; g[20][30] = 'D'; });
  b.objectives = [{ kind: 'server', at: [5, 5] }, { kind: 'keycard', at: [40, 30] }];
  b.tiles = I.fromGrid(((g) => { g[2][45] = '.'; g[2][10] = 'E'; return g; })(I.toGrid(b.tiles)));
  assert.ok(has(errs(b), 'behind'));
});

test('limits for guards, cams, objectives, waypoints', () => {
  const g = Array.from({ length: 13 }, (_, i) => ({ kind: 'punk', at: [2 + i, 10], route: [[2 + i, 10]] }));
  assert.ok(has(errs(doc({ guards: g })), 'guards'));
  const c = Array.from({ length: 9 }, (_, i) => ({ at: [2 + i * 2, 1], dir: 90 }));
  assert.ok(has(errs(doc({ cams: c })), 'cameras'));
  const o = Array.from({ length: 9 }, (_, i) => ({ kind: 'cache', at: [2 + i, 20] }));
  assert.ok(has(errs(doc({ objectives: o })), 'objectives'));
  const w = Array.from({ length: 9 }, (_, i) => [2 + i, 10]);
  assert.ok(has(errs(doc({ guards: [{ kind: 'punk', at: [2, 10], route: w }] })), 'waypoints'));
});

test('camera next to a wall, guard not on a wall, known guard kind', () => {
  assert.ok(has(errs(doc({ cams: [{ at: [10, 10], dir: 0 }] })), 'camera'));
  assert.ok(!has(errs(doc({ cams: [{ at: [10, 1], dir: 90 }] })), 'camera'));
  assert.ok(has(errs(doc({ guards: [{ kind: 'punk', at: [0, 5], route: [[0, 5]] }] })), 'wall'));
  assert.ok(has(errs(doc({ guards: [{ kind: 'ninja', at: [5, 5], route: [[5, 5]] }] })), 'kind'));
  assert.ok(has(errs(doc({ objectives: [{ kind: 'server', at: [5, 5] }, { kind: 'pizza', at: [6, 6] }] })), 'kind'));
});

test('levels must be 0..2', () => {
  assert.ok(has(errs(doc({ levels: [3] })), 'level'));
  assert.ok(has(errs(doc({ levels: [] })), 'level'));
});

test('brush, rectangle, line and flood fill', () => {
  const g = I.toGrid(I.newInfil('x').tiles);
  I.paintRect(g, 2, 2, 6, 5, '#', false);
  assert.equal(g[2][4], '#'); assert.equal(g[5][2], '#'); assert.equal(g[3][3], '.');
  I.paintRect(g, 10, 10, 8, 8, ',', true);
  assert.equal(g[9][9], ','); assert.equal(g[8][10], ',');
  const pts = I.linePoints(1, 1, 5, 3);
  assert.deepEqual(pts[0], [1, 1]); assert.deepEqual(pts[pts.length - 1], [5, 3]);
  assert.equal(pts.length, 5);
  // flood fill stays inside the box drawn above
  const n = I.floodFill(g, 4, 3, 'D');
  assert.equal(n, 3 * 2);
  assert.equal(g[3][3], 'D'); assert.equal(g[1][1], '.');
  assert.equal(I.floodFill(g, 4, 3, 'D'), 0);
  I.paintRect(g, -5, -5, 100, 100, '#', true);   // clipped, no throw
  assert.equal(g[39][47], '#');
});

test('line of sight is blocked by walls and locked doors', () => {
  const g = I.toGrid(I.newInfil('x').tiles);
  const c = (t) => t * 16 + 8;
  assert.equal(I.los(g, c(2), c(5), c(20), c(5)), true);
  g[5][10] = '#';
  assert.equal(I.los(g, c(2), c(5), c(20), c(5)), false);
  g[5][10] = 'D';
  assert.equal(I.los(g, c(2), c(5), c(20), c(5)), false);
  g[5][10] = ',';
  assert.equal(I.los(g, c(2), c(5), c(20), c(5)), true);
});

test('vision cone: range, angle and walls', () => {
  const g = I.toGrid(I.newInfil('x').tiles);
  const seen = I.coneTiles(g, [10, 10], 0, 35, 130);
  const k = (x, y) => y * 48 + x;
  assert.ok(seen.has(k(15, 10)));          // straight ahead, 80 E
  assert.ok(!seen.has(k(19, 10)));         // 144 E: beyond range
  assert.ok(!seen.has(k(5, 10)));          // behind
  assert.ok(!seen.has(k(11, 14)));         // 76 deg off
  g[10][13] = '#';
  const s2 = I.coneTiles(g, [10, 10], 0, 35, 130);
  assert.ok(!s2.has(k(15, 10)));           // behind the wall
  assert.ok(s2.has(k(14, 12)));
});

test('guard facing follows the first leg of its route', () => {
  assert.equal(I.guardFacing({ at: [5, 5], route: [[5, 5], [5, 9]] }), 90);
  assert.equal(I.guardFacing({ at: [5, 5], route: [[5, 5], [1, 5]] }), 180);
  assert.equal(I.guardFacing({ at: [5, 5], route: [[5, 5]] }), 0);
});

test('camera direction from a drag snaps to 15 degrees', () => {
  assert.equal(I.dirFromDrag([10, 10], [20, 11]), 0);
  assert.equal(I.dirFromDrag([10, 10], [10, 2]), 270);
  assert.equal(I.dirFromDrag([10, 10], [14, 14]), 45);
});

test('serialisation: canonical key order and round trip', () => {
  const d = doc({ guards: [{ route: [[5, 5], [9, 5]], at: [5, 5], kind: 'punk' }], cams: [{ dir: 90, at: [10, 1] }],
    note: 'ü', extra: true });
  const text = I.serializeInfil(d);
  const back = JSON.parse(text);
  assert.deepEqual(Object.keys(back), ['format', 'name', 'levels', 'missions', 'weight', 'tiles', 'start', 'guards',
    'cams', 'objectives', 'note', 'extra']);
  assert.deepEqual(Object.keys(back.guards[0]), ['kind', 'at', 'route']);
  assert.deepEqual(Object.keys(back.cams[0]), ['at', 'dir']);
  assert.equal(I.serializeInfil(I.normalizeInfil(back)), text);
  assert.equal(text, JSON.stringify(back, null, 2) + '\n');
});

test('an exported generator level (gen_<seed>_<level>) loads with defaults', () => {
  const g = { format: 1, name: 'gen_1234_0', tiles: I.newInfil('x').tiles, start: [2, 37], seed: 1234 };
  const n = I.normalizeInfil(g);
  assert.deepEqual(n.guards, []); assert.deepEqual(n.cams, []); assert.equal(n.weight, 1);
  assert.equal(n.seed, 1234);
  assert.equal(I.isGenExport('gen_1234_0'), true);
  assert.equal(I.isGenExport('server_farm'), false);
});
