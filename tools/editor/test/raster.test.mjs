import { test } from 'node:test';
import assert from 'node:assert/strict';
import {
  createImage, getPixel, setPixel, linePoints, drawLine, drawRect, floodFill, mirrorX,
  copyRegion, pasteRegion, clearRegion, extractFrame, insertFrame, sameImage,
} from '../web/js/lib/raster.js';

const R = [255, 0, 0, 255], G = [0, 255, 0, 255], B = [0, 0, 255, 255], T = [0, 0, 0, 0];
const px = (img, x, y) => getPixel(img, x, y);

test('createImage is transparent and get/set work inside, ignore outside', () => {
  const img = createImage(4, 3);
  assert.equal(img.data.length, 4 * 3 * 4);
  assert.ok(img.data instanceof Uint8ClampedArray);
  assert.deepEqual(px(img, 0, 0), T);
  assert.equal(setPixel(img, 2, 1, R), true);
  assert.deepEqual(px(img, 2, 1), R);
  assert.equal(setPixel(img, 4, 0, R), false);
  assert.equal(setPixel(img, -1, 0, R), false);
  assert.equal(px(img, 9, 9), null);
});

test('setPixel respects a clip rect', () => {
  const img = createImage(8, 4);
  const clip = { x: 4, y: 0, w: 4, h: 4 };
  assert.equal(setPixel(img, 3, 0, R, clip), false);
  assert.equal(setPixel(img, 4, 0, R, clip), true);
  assert.deepEqual(px(img, 3, 0), T);
});

test('Bresenham line: endpoints, no gaps, symmetric length', () => {
  assert.deepEqual(linePoints(0, 0, 3, 0), [[0, 0], [1, 0], [2, 0], [3, 0]]);
  assert.deepEqual(linePoints(0, 0, 2, 2), [[0, 0], [1, 1], [2, 2]]);
  const p = linePoints(0, 0, 5, 2);
  assert.deepEqual(p[0], [0, 0]);
  assert.deepEqual(p[p.length - 1], [5, 2]);
  assert.equal(p.length, 6);
  for (let i = 1; i < p.length; i++) {
    assert.ok(Math.abs(p[i][0] - p[i - 1][0]) <= 1 && Math.abs(p[i][1] - p[i - 1][1]) <= 1);
  }
  assert.equal(linePoints(5, 2, 0, 0).length, 6);
  assert.deepEqual(linePoints(1, 1, 1, 1), [[1, 1]]);
});

test('drawLine paints the points and clips', () => {
  const img = createImage(4, 4);
  drawLine(img, 0, 0, 3, 3, G, { x: 0, y: 0, w: 2, h: 4 });
  assert.deepEqual(px(img, 1, 1), G);
  assert.deepEqual(px(img, 2, 2), T);
});

test('drawRect outline and filled, corners in any order', () => {
  const a = createImage(5, 5);
  drawRect(a, 3, 3, 1, 1, R, false);
  assert.deepEqual(px(a, 1, 1), R);
  assert.deepEqual(px(a, 3, 1), R);
  assert.deepEqual(px(a, 2, 3), R);
  assert.deepEqual(px(a, 2, 2), T);
  const b = createImage(5, 5);
  drawRect(b, 1, 1, 3, 3, R, true);
  assert.deepEqual(px(b, 2, 2), R);
  assert.deepEqual(px(b, 0, 0), T);
  assert.deepEqual(px(b, 4, 4), T);
});

test('flood fill is contiguous (4-neighbour) and stops at other colours', () => {
  const img = createImage(5, 5);
  // a wall in column 2
  for (let y = 0; y < 5; y++) setPixel(img, 2, y, B);
  const n = floodFill(img, 0, 0, R);
  assert.equal(n, 10);
  assert.deepEqual(px(img, 1, 4), R);
  assert.deepEqual(px(img, 3, 0), T);
  assert.deepEqual(px(img, 2, 2), B);
});

test('flood fill does not leak through diagonal gaps', () => {
  const img = createImage(3, 3);
  setPixel(img, 1, 0, B); setPixel(img, 0, 1, B);
  floodFill(img, 0, 0, R);
  assert.deepEqual(px(img, 1, 1), T);
  assert.deepEqual(px(img, 0, 0), R);
});

test('flood fill with the same colour changes nothing; tolerance widens the match', () => {
  const img = createImage(3, 1);
  setPixel(img, 0, 0, [100, 100, 100, 255]);
  setPixel(img, 1, 0, [104, 100, 100, 255]);
  setPixel(img, 2, 0, [140, 100, 100, 255]);
  assert.equal(floodFill(img, 0, 0, [100, 100, 100, 255]), 0);
  assert.equal(floodFill(img, 0, 0, R, { tolerance: 0 }), 1);
  setPixel(img, 0, 0, [100, 100, 100, 255]);
  assert.equal(floodFill(img, 0, 0, R, { tolerance: 8 }), 2);
  assert.deepEqual(px(img, 2, 0), [140, 100, 100, 255]);
});

test('flood fill stays inside the clip rect (one frame)', () => {
  const img = createImage(8, 2);
  const n = floodFill(img, 0, 0, R, { clip: { x: 0, y: 0, w: 4, h: 2 } });
  assert.equal(n, 8);
  assert.deepEqual(px(img, 4, 0), T);
  assert.equal(floodFill(img, 6, 0, R, { clip: { x: 0, y: 0, w: 4, h: 2 } }), 0);
});

test('mirrorX flips a region in place, leaves the rest', () => {
  const img = createImage(4, 1);
  setPixel(img, 0, 0, R); setPixel(img, 1, 0, G); setPixel(img, 3, 0, B);
  mirrorX(img, { x: 0, y: 0, w: 2, h: 1 });
  assert.deepEqual(px(img, 0, 0), G);
  assert.deepEqual(px(img, 1, 0), R);
  assert.deepEqual(px(img, 3, 0), B);
  mirrorX(img);
  assert.deepEqual(px(img, 0, 0), B);
  assert.deepEqual(px(img, 3, 0), G);
});

test('copy, paste (opaque and over), clear', () => {
  const img = createImage(4, 4);
  setPixel(img, 0, 0, R); setPixel(img, 1, 0, T); setPixel(img, 0, 1, G);
  const c = copyRegion(img, { x: 0, y: 0, w: 2, h: 2 });
  assert.equal(c.w, 2); assert.equal(c.h, 2);
  assert.deepEqual(px(c, 0, 1), G);
  const dst = createImage(4, 4);
  setPixel(dst, 3, 2, B);
  pasteRegion(dst, c, 2, 2);
  assert.deepEqual(px(dst, 2, 2), R);
  assert.deepEqual(px(dst, 3, 2), T, 'replace mode copies transparency');
  const dst2 = createImage(4, 4);
  setPixel(dst2, 3, 2, B);
  pasteRegion(dst2, c, 2, 2, { over: true });
  assert.deepEqual(px(dst2, 3, 2), B, 'over mode keeps pixels under transparent ones');
  // partly outside: clipped, no throw
  pasteRegion(dst, c, 3, 3);
  assert.deepEqual(px(dst, 3, 3), R);
  clearRegion(dst, { x: 2, y: 2, w: 2, h: 2 });
  assert.deepEqual(px(dst, 2, 2), T);
});

test('paste respects a clip rect', () => {
  const src = createImage(2, 1);
  setPixel(src, 0, 0, R); setPixel(src, 1, 0, R);
  const dst = createImage(4, 1);
  pasteRegion(dst, src, 1, 0, { clip: { x: 0, y: 0, w: 2, h: 1 } });
  assert.deepEqual(px(dst, 1, 0), R);
  assert.deepEqual(px(dst, 2, 0), T);
});

test('extract and insert a frame round-trip, size never changes', () => {
  const img = createImage(6, 2);
  setPixel(img, 3, 1, R);
  const rect = { x: 3, y: 0, w: 3, h: 2 };
  const f = extractFrame(img, rect);
  assert.deepEqual(px(f, 0, 1), R);
  setPixel(f, 2, 0, G);
  insertFrame(img, f, rect);
  assert.equal(img.w, 6); assert.equal(img.h, 2);
  assert.deepEqual(px(img, 5, 0), G);
  const copy = { w: img.w, h: img.h, data: img.data.slice() };
  assert.ok(sameImage(img, copy));
  setPixel(copy, 0, 0, B);
  assert.ok(!sameImage(img, copy));
  assert.throws(() => insertFrame(img, createImage(2, 2), rect));
});
