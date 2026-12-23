import { test } from 'node:test';
import assert from 'node:assert/strict';
import { frameRects, frameCount, baseName, animRate, frameAt, GAME_HZ } from '../web/js/lib/strip.js';

test('frame rects of a horizontal strip', () => {
  const r = frameRects({ w: 256, h: 64, cell_w: 64, cell_h: 64, frames: 4 });
  assert.equal(r.length, 4);
  assert.deepEqual(r[0], { x: 0, y: 0, w: 64, h: 64 });
  assert.deepEqual(r[3], { x: 192, y: 0, w: 64, h: 64 });
});

test('frame rects of a grid run row by row and stop at the frame count', () => {
  const r = frameRects({ w: 64, h: 64, cell_w: 32, cell_h: 32, frames: 3 });
  assert.deepEqual(r.map((q) => [q.x, q.y]), [[0, 0], [32, 0], [0, 32]]);
});

test('without frames the cells that fit count; without a cell the whole image is one frame', () => {
  assert.equal(frameCount({ w: 640, h: 64, cell_w: 128, cell_h: 64 }), 5);
  assert.equal(frameCount({ w: 640, h: 64, cell_w: 128, cell_h: 64, frames: null }), 5);
  assert.deepEqual(frameRects({ w: 480, h: 272 }), [{ x: 0, y: 0, w: 480, h: 272 }]);
  assert.deepEqual(frameRects({ w: 480, h: 272, cell_w: 0, cell_h: 0, frames: 1 }), [{ x: 0, y: 0, w: 480, h: 272 }]);
  // more frames claimed than fit: only those that fit
  assert.equal(frameRects({ w: 128, h: 64, cell_w: 64, cell_h: 64, frames: 4 }).length, 2);
});

test('baseName drops the direction only on character groups (spec.py parse)', () => {
  assert.equal(baseName('player_idle_s'), 'player_idle');
  assert.equal(baseName('drone_mini_fly_se'), 'drone_mini_fly');
  assert.equal(baseName('boss_p1_attack_a_n'), 'boss_p1_attack_a');
  assert.equal(baseName('fx_slash_light'), 'fx_slash_light');
  assert.equal(baseName('tex_floor_concrete_a'), 'tex_floor_concrete_a');
  assert.equal(baseName('player_idle_s.png'), 'player_idle');
});

test('animRate follows the anim.c table', () => {
  assert.deepEqual(animRate('player_idle_s'), { mode: 'loop', ticks: 8, source: 'anim.c' });
  assert.equal(animRate('player_run_e').ticks, 5);
  assert.equal(animRate('miniboss_walk_s').ticks, 6);
  assert.equal(animRate('boss_p2_walk_s').ticks, 6);
  assert.equal(animRate('drone_fly_s').ticks, 4);
  assert.equal(animRate('drone_mini_fly_s').ticks, 4);
  assert.equal(animRate('gunslinger_aim_e').ticks, 10);
  assert.equal(animRate('player_hack_n').ticks, 8);
  assert.equal(animRate('razor_od_s').ticks, 6);
  assert.deepEqual(animRate('player_guard_s'), { mode: 'hold', ticks: 3, source: 'anim.c' });
  assert.equal(animRate('shield_block_s').ticks, 3);
  assert.equal(animRate('player_parry_s').ticks, 5);
  assert.deepEqual(animRate('punk_death_s'), { mode: 'hold', ticks: 6, source: 'anim.c' });
  assert.deepEqual(animRate('boss_p1_phase_s'), { mode: 'hold', ticks: 8, source: 'anim.c' });
  // spread over the action length: an estimate
  const a = animRate('player_katana_light1_s');
  assert.equal(a.mode, 'once'); assert.equal(a.source, 'estimate');
  assert.ok(a.ticks >= 2 && a.ticks <= 8);
  assert.equal(animRate('fx_slash_light').source, 'estimate');
  assert.equal(animRate('npc_merchant_idle_s').ticks, 8);
});

test('frameAt: loop wraps at game speed, speed scales time', () => {
  const tick = 1000 / GAME_HZ;
  assert.equal(GAME_HZ, 60);
  const loop = { mode: 'loop', ticks: 8 };
  assert.equal(frameAt(0, 4, loop), 0);
  assert.equal(frameAt(7 * tick, 4, loop), 0);
  assert.equal(frameAt(8 * tick + 0.01, 4, loop), 1);
  assert.equal(frameAt(32 * tick + 0.01, 4, loop), 0);
  assert.equal(frameAt(8 * tick + 0.01, 4, loop, 0.5), 0);
  assert.equal(frameAt(8 * tick + 0.01, 4, loop, 2), 2);
  assert.equal(frameAt(123, 1, loop), 0);
  assert.equal(frameAt(123, 0, loop), 0);
});

test('frameAt: hold and once play through, rest on the last frame, then start over', () => {
  const tick = 1000 / GAME_HZ;
  const hold = { mode: 'hold', ticks: 6 };
  assert.equal(frameAt(5 * 6 * tick + 0.01, 6, hold), 5);
  assert.equal(frameAt(9 * 6 * tick, 6, hold), 5);         // still resting
  const cycle = (6 * 6 + 30) * tick;                       // play + 30 ticks rest
  assert.equal(frameAt(cycle + 0.01, 6, hold), 0);
});
