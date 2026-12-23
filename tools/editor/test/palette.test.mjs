import { test } from 'node:test';
import assert from 'node:assert/strict';
import { toHex, parseHex, uniqueColors, nearest, pushRecent, sameColor } from '../web/js/lib/palette.js';

test('hex conversion both ways', () => {
  assert.equal(toHex([8, 9, 26, 255]), '#08091a');
  assert.equal(toHex([255, 0, 0]), '#ff0000');
  assert.equal(toHex([255, 0, 0, 128]), '#ff000080');
  assert.deepEqual(parseHex('#08091A'), [8, 9, 26, 255]);
  assert.deepEqual(parseHex('fff'), [255, 255, 255, 255]);
  assert.deepEqual(parseHex('#ff000080'), [255, 0, 0, 128]);
  assert.equal(parseHex('#xyz'), null);
  assert.equal(parseHex(''), null);
});

test('unique colours with counts, most used first, transparent counted apart', () => {
  const d = new Uint8ClampedArray([
    255, 0, 0, 255, 255, 0, 0, 255, 0, 0, 255, 255, 0, 0, 0, 0, 9, 9, 9, 0,
  ]);
  const u = uniqueColors(d);
  assert.deepEqual(u.colors.map((c) => [c.hex, c.count]), [['#ff0000', 2], ['#0000ff', 1]]);
  assert.deepEqual(u.colors[0].rgba, [255, 0, 0, 255]);
  assert.equal(u.transparent, 2, 'every alpha-0 pixel is transparent, whatever its rgb');
});

test('ties keep a stable order by hex', () => {
  const d = new Uint8ClampedArray([0, 0, 255, 255, 255, 0, 0, 255]);
  assert.deepEqual(uniqueColors(d).colors.map((c) => c.hex), ['#0000ff', '#ff0000']);
});

test('nearest colour in a palette', () => {
  const pal = ['#08091a', '#ffffff', '#ff3240'];
  assert.deepEqual(nearest([250, 250, 250], pal), { hex: '#ffffff', index: 1, dist: 75 });
  assert.equal(nearest([240, 40, 60], pal).hex, '#ff3240');
  assert.equal(nearest([0, 0, 0], []), null);
});

test('recent colours: newest first, no duplicates, capped', () => {
  let r = [];
  r = pushRecent(r, '#FF0000');
  r = pushRecent(r, '#00ff00');
  r = pushRecent(r, '#ff0000');
  assert.deepEqual(r, ['#ff0000', '#00ff00']);
  for (let i = 0; i < 20; i++) r = pushRecent(r, toHex([i, 0, 0]), 4);
  assert.equal(r.length, 4);
  assert.equal(r[0], '#130000');
});

test('sameColor treats all transparent pixels as one', () => {
  assert.ok(sameColor([1, 2, 3, 0], [9, 9, 9, 0]));
  assert.ok(sameColor([1, 2, 3, 255], [1, 2, 3, 255]));
  assert.ok(!sameColor([1, 2, 3, 255], [1, 2, 4, 255]));
});
