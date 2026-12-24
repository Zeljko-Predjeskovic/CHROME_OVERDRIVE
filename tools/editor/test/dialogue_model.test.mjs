import { test } from 'node:test';
import assert from 'node:assert/strict';
import * as D from '../web/js/lib/dialogue_model.js';

const META = { factions: ['jackals', 'machine', 'fixers', 'street'], job_ids: ['dock_codes', 'tower'] };
const errs = (d, m = META) => D.validateDialogue(d, m).filter((i) => i.level === 'error');
const warns = (d, m = META) => D.validateDialogue(d, m).filter((i) => i.level === 'warn');
const has = (list, word) => list.some((i) => i.msg.includes(word));

// the C15 example
function vex() {
  return {
    format: 1, id: 'vex', speaker: 'VEX', faction: 'fixers', portrait: 'portrait_vex',
    start: ['greet_job', 'greet'],
    nodes: {
      greet_job: { text: 'Back already?', if: ['job:active:dock_codes'], choices: [{ text: 'On it.', goto: 'end' }] },
      greet: { text: 'Neon Row never sleeps. Neither do I.', if: [],
        choices: [{ text: 'Got work?', goto: 'work' }, { text: 'Later.', goto: 'end' },
          { text: 'Heard about the tower?', goto: 'tower', if: ['flag:dock_done', 'rep:fixers>=10'] }] },
      work: { text: 'Warehouse on the docks. Machine Division keeps codes there.', do: ['job:offer:dock_codes'],
        choices: [{ text: "I'm in.", do: ['job:accept:dock_codes', 'rep:fixers+5'], goto: 'end' },
          { text: 'Not now.', goto: 'end' }] },
      tower: { text: 'Later, kid.', choices: [] },
    },
  };
}

test('the C15 example is valid', () => {
  assert.deepEqual(errs(vex()), []);
});

test('round trip: identical text, key order and unknown keys kept', () => {
  const d = vex();
  d._layout = { greet: [10, 20] };
  d.nodes.greet.mood = 'tired';
  const text = JSON.stringify(d, null, 2) + '\n';
  assert.equal(D.serializeDialogue(D.normalizeDialogue(JSON.parse(text))), text);
  const n = D.newDialogue('han');
  assert.deepEqual(Object.keys(n), ['format', 'id', 'speaker', 'faction', 'portrait', 'start', 'nodes']);
  assert.deepEqual(errs(n), []);
});

test('text wraps at 38 characters, at most 4 lines', () => {
  assert.deepEqual(D.wrapText('aaa bbb', 38), ['aaa bbb']);
  const long = 'word '.repeat(40).trim();
  const lines = D.wrapText(long, 38);
  assert.ok(lines.every((l) => l.length <= 38));
  assert.ok(lines.length > 4);
  assert.deepEqual(D.wrapText('one\ntwo', 38), ['one', 'two']);
  const d = vex();
  d.nodes.greet.text = long;
  assert.ok(has(errs(d), 'lines'));
  const w = vex();
  w.nodes.greet.text = 'x'.repeat(39);
  assert.ok(has(errs(w), '38'));
  const c = vex();
  c.nodes.greet.choices[0].text = 'This choice is far too long to fit on one line';
  assert.ok(has(errs(c), 'one line'));
});

test('structure: start nodes, gotos, choice count, ids', () => {
  const d = vex();
  d.start = ['nope'];
  assert.ok(has(errs(d), 'start'));
  const g = vex();
  g.nodes.greet.choices[0].goto = 'missing';
  assert.ok(has(errs(g), 'missing'));
  const m = vex();
  m.nodes.greet.choices.push({ text: 'a', goto: 'end' }, { text: 'b', goto: 'end' });
  assert.ok(has(errs(m), 'choices'));
  const i = vex();
  i.id = 'Vex';
  assert.ok(has(errs(i), 'id'));
  const e = vex();
  e.nodes.end = { text: 'x' };
  assert.ok(has(errs(e), '"end" is reserved'));
  const u = vex();
  u.nodes.lonely = { text: 'nobody comes here', choices: [] };
  assert.ok(has(warns(u), 'lonely'));
  assert.deepEqual([...D.reachableNodes(vex())].sort(), ['greet', 'greet_job', 'tower', 'work']);
});

test('conditions parse; bad ones are errors', () => {
  for (const s of ['flag:x', '!flag:x_1', 'rep:fixers>=10', 'rep:machine<-5', 'night', 'day', 'job:none',
    'job:active:dock_codes', 'job:done:tower', 'credits>=100', 'data>=5']) {
    assert.ok(!D.parseCond(s).error, s);
  }
  for (const s of ['flag:', 'rep:cops>=1', 'rep:fixers=1', 'noon', 'credits>5', 'job:done:', 'job:maybe:x']) {
    assert.ok(D.parseCond(s, META).error, s);
  }
  const d = vex();
  d.nodes.greet.if = ['flag:'];
  assert.ok(has(errs(d), 'condition'));
  const j = vex();
  j.nodes.greet.if = ['job:done:unknown_job'];
  assert.ok(has(errs(j), 'unknown job'));
  assert.deepEqual(errs(j, {}).filter((i) => i.msg.includes('job')), []);     // no job list = no check
});

test('effects parse; bad ones are errors', () => {
  for (const s of ['flag:+met', 'flag:-met', 'rep:street+1', 'rep:jackals-10', 'data:+5', 'credits:-20',
    'job:offer:dock_codes', 'job:accept:tower', 'open:vendor:clinic', 'open:jobboard', 'time:+60', 'shard:3']) {
    assert.ok(!D.parseEffect(s).error, s);
  }
  for (const s of ['flag:met', 'rep:street', 'data:5', 'open:vendor:candy', 'open:door', 'time:-5', 'shard:x', 'dance']) {
    assert.ok(D.parseEffect(s, META).error, s);
  }
  const d = vex();
  d.nodes.work.do = ['dance'];
  assert.ok(has(errs(d), 'effect'));
});

test('simulator: start node by condition, hidden choices, effects', () => {
  const d = vex();
  let s = D.newSim();
  assert.equal(D.startNode(d, s), 'greet');
  assert.deepEqual(D.visibleChoices(d.nodes.greet, s), [0, 1]);
  const r = D.enter(d, s, 'work');
  assert.deepEqual(r.events, [{ type: 'offer', job: 'dock_codes' }]);
  const c = D.choose(d, s, 'work', 0);
  assert.equal(c.next, 'end');
  assert.equal(s.job, 'dock_codes');
  assert.equal(s.rep.fixers, 5);
  assert.equal(D.startNode(d, s), 'greet_job');
  // the tower choice needs a flag and rep 10
  s = D.newSim({ flags: ['dock_done'], rep: { fixers: 10 } });
  assert.deepEqual(D.visibleChoices(d.nodes.greet, s), [0, 1, 2]);
  s.rep.fixers = 9;
  assert.deepEqual(D.visibleChoices(d.nodes.greet, s), [0, 1]);
});

test('simulator: every condition and effect', () => {
  const s = D.newSim({ minute: 21 * 60, credits: 50, data: 3 });
  assert.ok(D.condHolds('night', s) && !D.condHolds('day', s));
  assert.ok(D.condHolds('job:none', s));
  assert.ok(D.condHolds('credits>=50', s) && !D.condHolds('credits>=51', s));
  assert.ok(D.condHolds('data>=3', s));
  assert.ok(D.condHolds('!flag:x', s));
  D.applyEffect('flag:+x', s);
  assert.ok(D.condHolds('flag:x', s));
  D.applyEffect('flag:-x', s);
  assert.ok(!D.condHolds('flag:x', s));
  D.applyEffect('rep:jackals-150', s);
  assert.equal(s.rep.jackals, -100);                           // clamped
  assert.ok(D.condHolds('rep:jackals<0', s) && D.condHolds('rep:jackals<=-100', s) && !D.condHolds('rep:jackals>-100', s));
  D.applyEffect('credits:-60', s);
  assert.equal(s.credits, 0);                                  // never below 0
  D.applyEffect('data:+7', s);
  assert.equal(s.data, 10);
  D.applyEffect('time:+300', s);
  assert.equal(s.minute, (21 * 60 + 300) % 1440);
  assert.equal(s.day, 1);
  assert.ok(D.condHolds('night', s));                          // 02:00
  D.applyEffect('shard:4', s);
  assert.ok(s.shards.has(4));
  assert.deepEqual(D.applyEffect('open:vendor:clinic', s), { type: 'vendor', vendor: 'clinic' });
  assert.deepEqual(D.applyEffect('open:jobboard', s), { type: 'jobboard' });
  D.applyEffect('job:accept:tower', s);
  assert.ok(D.condHolds('job:active:tower', s) && !D.condHolds('job:none', s));
  s.done.add('tower');
  assert.ok(D.condHolds('job:done:tower', s));
});

test('graph layout: BFS depth columns, saved positions win, unknown keys kept', () => {
  const d = vex();
  const pos = D.layout(d);
  assert.equal(pos.greet[0], pos.greet_job[0]);                // both start nodes in column 0
  assert.ok(pos.work[0] > pos.greet[0]);
  assert.ok(pos.tower[0] > pos.greet[0]);
  d._layout = { work: [500, 7] };
  assert.deepEqual(D.layout(d).work, [500, 7]);
  assert.deepEqual(D.edges(d).find((e) => e.from === 'greet' && e.to === 'work'), { from: 'greet', to: 'work', choice: 0 });
});

test('autocomplete for conditions and effects', () => {
  const ctx = { flags: ['dock_done', 'met_vex'], factions: META.factions, job_ids: META.job_ids };
  assert.ok(D.suggest('flag:d', 'if', ctx).includes('flag:dock_done'));
  assert.ok(D.suggest('job:offer:', 'do', ctx).includes('job:offer:dock_codes'));
  assert.ok(D.suggest('rep:f', 'do', ctx).some((s) => s.startsWith('rep:fixers')));
  assert.ok(D.suggest('', 'do', ctx).includes('open:jobboard'));
  assert.ok(!D.suggest('', 'if', ctx).includes('open:jobboard'));
});

test('flags used: read and written', () => {
  const d = vex();
  d.nodes.work.do.push('flag:+met_vex');
  const f = D.flagsOf(d);
  assert.deepEqual([...f.set], ['met_vex']);
  assert.deepEqual([...f.read], ['dock_done']);
});
