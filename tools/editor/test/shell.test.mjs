import { test } from 'node:test';
import assert from 'node:assert/strict';
import { tabForKey, isTyping, tabFromHash } from '../web/js/lib/shell.js';
import { TABS } from '../web/js/tabs/index.js';

const key = (k, extra = {}) => ({ key: k, target: { tagName: 'BODY' }, ...extra });

test('tab order is the spec order', () => {
  assert.deepEqual(TABS, ['rooms', 'infil', 'assets', 'pixel', 'enemies', 'build', 'city', 'dialogue', 'jobs']);
});

test('digits 1-9 pick the tabs, other keys nothing', () => {
  assert.equal(tabForKey(key('1'), TABS), 'rooms');
  assert.equal(tabForKey(key('5'), TABS), 'enemies');
  assert.equal(tabForKey(key('6'), TABS), 'build');
  assert.equal(tabForKey(key('7'), TABS), 'city');
  assert.equal(tabForKey(key('8'), TABS), 'dialogue');
  assert.equal(tabForKey(key('9'), TABS), 'jobs');
  assert.equal(tabForKey(key('9', { altKey: true, code: 'Digit9' }), TABS, 'pixel'), 'jobs');
  assert.equal(tabForKey(key('0'), TABS), null);
  assert.equal(tabForKey(key('a'), TABS), null);
});

test('no switch while typing, with modifiers, on repeat or when a tab took the key', () => {
  assert.equal(tabForKey(key('2', { target: { tagName: 'INPUT', type: 'number' } }), TABS), null);
  assert.equal(tabForKey(key('2', { target: { tagName: 'TEXTAREA' } }), TABS), null);
  assert.equal(tabForKey(key('2', { target: { tagName: 'DIV', isContentEditable: true } }), TABS), null);
  assert.equal(tabForKey(key('2', { ctrlKey: true }), TABS), null);
  assert.equal(tabForKey(key('2', { metaKey: true }), TABS), null);
  assert.equal(tabForKey(key('2', { repeat: true }), TABS), null);
  assert.equal(tabForKey(key('2', { defaultPrevented: true }), TABS), null);
  assert.equal(tabForKey(key('2', { target: { tagName: 'INPUT', type: 'checkbox' } }), TABS), 'infil');
  assert.equal(tabForKey(key('2', { shiftKey: true, key: '"', code: 'Digit2' }), TABS), null);
  assert.equal(isTyping({ tagName: 'INPUT' }), true);
});

test('assets and pixel keep their digits; Alt+digit switches from anywhere', () => {
  assert.equal(tabForKey(key('2'), TABS, 'assets'), null);
  assert.equal(tabForKey(key('2'), TABS, 'pixel'), null);
  assert.equal(tabForKey(key('2'), TABS, 'enemies'), 'infil');
  assert.equal(tabForKey(key('™', { altKey: true, code: 'Digit2' }), TABS, 'pixel'), 'infil');
  assert.equal(tabForKey(key('6', { altKey: true, code: 'Digit6' }), TABS, 'assets'), 'build');
  assert.equal(tabForKey(key('x', { altKey: true, code: 'KeyX' }), TABS, 'assets'), null);
});

test('hash names a tab, anything else falls back to the first', () => {
  assert.equal(tabFromHash('#build', TABS), 'build');
  assert.equal(tabFromHash('#nope', TABS), 'rooms');
  assert.equal(tabFromHash('', TABS), 'rooms');
});
