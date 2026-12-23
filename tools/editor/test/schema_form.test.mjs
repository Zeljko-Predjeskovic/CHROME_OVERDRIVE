import { test } from 'node:test';
import assert from 'node:assert/strict';
import { fields, groups, validateValue, validateAll, diff, getPath, setPath, parseInput, label }
  from '../web/js/lib/schema_form.js';

const schema = {
  type: 'object', required: ['punk', 'drone'],
  properties: {
    punk: {
      type: 'object', title: 'Street punk', required: ['hp'],
      properties: {
        hp: { type: 'integer', minimum: 1, maximum: 999, description: 'hit points' },
        speed: { type: 'number', minimum: 0, maximum: 10 },
        drops: { type: 'object', title: 'Drops', properties: { credits: { type: 'number', minimum: 0, maximum: 1 } } },
      },
    },
    drone: {
      type: 'object',
      properties: {
        mode: { type: 'string', enum: ['hover', 'dive'] },
        armed: { type: 'boolean' },
        burst: { type: 'array', items: { type: 'integer', minimum: 0 } },
      },
    },
  },
};
const value = {
  punk: { hp: 60, speed: 1.5, drops: { credits: 0.25 } },
  drone: { mode: 'hover', armed: true, burst: [3, 4] },
};

test('fields: one leaf per primitive, with path, type, limits and description', () => {
  const f = fields(schema, value);
  assert.deepEqual(f.map((x) => x.path.join('.')),
    ['punk.hp', 'punk.speed', 'punk.drops.credits', 'drone.mode', 'drone.armed', 'drone.burst.0', 'drone.burst.1']);
  const hp = f[0];
  assert.equal(hp.type, 'integer');
  assert.equal(hp.minimum, 1);
  assert.equal(hp.maximum, 999);
  assert.equal(hp.description, 'hit points');
  assert.equal(hp.required, true);
  assert.equal(f[1].required, false);
  assert.deepEqual(f[3].enum, ['hover', 'dive']);
  assert.equal(f[5].type, 'integer');
  assert.equal(f[5].minimum, 0);
});

test('groups: by parent object, titled from the schema, in schema order', () => {
  const g = groups(fields(schema, value), schema);
  assert.deepEqual(g.map((x) => x.id), ['punk', 'punk.drops', 'drone', 'drone.burst']);
  assert.equal(g[0].title, 'Street punk');
  assert.equal(g[1].title, 'Street punk › Drops');
  assert.equal(g[2].title, 'Drone');
  assert.equal(g[0].fields.length, 2);
});

test('label: title, else the key made readable', () => {
  assert.equal(label('move_speed', {}), 'Move speed');
  assert.equal(label('x', { title: 'Custom' }), 'Custom');
});

test('validateValue: type, enum, minimum, maximum', () => {
  const f = Object.fromEntries(fields(schema, value).map((x) => [x.path.join('.'), x]));
  assert.equal(validateValue(f['punk.hp'], 60), null);
  assert.match(validateValue(f['punk.hp'], 0), /≥ 1/);
  assert.match(validateValue(f['punk.hp'], 1000), /≤ 999/);
  assert.match(validateValue(f['punk.hp'], 2.5), /whole number/);
  assert.match(validateValue(f['punk.speed'], NaN), /number/);
  assert.match(validateValue(f['punk.speed'], '3'), /number/);
  assert.equal(validateValue(f['punk.speed'], 2.25), null);
  assert.match(validateValue(f['drone.mode'], 'fly'), /one of/);
  assert.match(validateValue(f['drone.armed'], 1), /true or false/);
  assert.match(validateValue(f['punk.hp'], undefined), /required/);
  assert.equal(validateValue(f['punk.speed'], undefined), null);
});

test('validateAll: every bad leaf with its path, missing required objects too', () => {
  assert.deepEqual(validateAll(schema, value), []);
  const bad = setPath(setPath(value, ['punk', 'hp'], -1), ['drone', 'burst', 1], 1.5);
  const errs = validateAll(schema, bad);
  assert.deepEqual(errs.map((e) => e.path.join('.')), ['punk.hp', 'drone.burst.1']);
  const missing = validateAll(schema, { punk: { hp: 5 } });
  assert.deepEqual(missing.map((e) => e.path.join('.')), ['drone']);
  assert.match(validateAll(schema, null)[0].msg, /object/);
});

test('getPath and setPath: immutable, arrays by index, creates objects on the way', () => {
  assert.equal(getPath(value, ['punk', 'drops', 'credits']), 0.25);
  assert.equal(getPath(value, ['drone', 'burst', 1]), 4);
  assert.equal(getPath(value, ['nope', 'x']), undefined);
  const v2 = setPath(value, ['punk', 'hp'], 80);
  assert.equal(v2.punk.hp, 80);
  assert.equal(value.punk.hp, 60);
  assert.equal(v2.drone, value.drone);                // untouched branches are shared
  const v3 = setPath(value, ['drone', 'burst', 0], 9);
  assert.ok(Array.isArray(v3.drone.burst));
  assert.deepEqual(v3.drone.burst, [9, 4]);
  assert.deepEqual(setPath({}, ['a', 'b'], 1), { a: { b: 1 } });
});

test('diff: changed leaves with old and new values', () => {
  assert.deepEqual(diff(value, value), []);
  const cur = setPath(setPath(value, ['punk', 'hp'], 75), ['drone', 'armed'], false);
  assert.deepEqual(diff(value, cur), [
    { path: ['punk', 'hp'], from: 60, to: 75 },
    { path: ['drone', 'armed'], from: true, to: false },
  ]);
  assert.deepEqual(diff({ a: 1 }, { a: 1, b: 2 }), [{ path: ['b'], from: undefined, to: 2 }]);
  assert.deepEqual(diff({ a: [1, 2] }, { a: [1] }), [{ path: ['a', '1'], from: 2, to: undefined }]);
});

test('parseInput: text from an input to a typed value', () => {
  assert.equal(parseInput({ type: 'integer' }, '42'), 42);
  assert.ok(Number.isNaN(parseInput({ type: 'integer' }, '')));
  assert.equal(parseInput({ type: 'number' }, '1,5'), 1.5);
  assert.equal(parseInput({ type: 'boolean' }, true), true);
  assert.equal(parseInput({ type: 'string' }, 'x'), 'x');
});
