import { test } from 'node:test';
import assert from 'node:assert/strict';
import { History } from '../web/js/lib/history.js';

test('undo and redo walk snapshots and a new edit clears redo', () => {
  const h = new History({ a: 1 });
  h.push({ a: 2 }); h.push({ a: 3 });
  assert.deepEqual(h.undo(), { a: 2 });
  assert.deepEqual(h.undo(), { a: 1 });
  assert.equal(h.undo(), null);
  assert.deepEqual(h.redo(), { a: 2 });
  h.push({ a: 9 });
  assert.equal(h.redo(), null);
});

test('snapshots are copies, typed arrays stay typed', () => {
  const px = new Uint8ClampedArray([1, 2, 3]);
  const h = new History(px);
  px[0] = 7; h.push(px);
  const back = h.undo();
  assert.ok(back instanceof Uint8ClampedArray);
  assert.equal(back[0], 1);
});

test('the limit drops the oldest snapshot', () => {
  const h = new History(0, 2);
  h.push(1); h.push(2); h.push(3);
  assert.equal(h.undo(), 2); assert.equal(h.undo(), 1); assert.equal(h.undo(), null);
});
