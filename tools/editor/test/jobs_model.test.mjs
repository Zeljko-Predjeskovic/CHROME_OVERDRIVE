import { test } from 'node:test';
import assert from 'node:assert/strict';
import * as J from '../web/js/lib/jobs_model.js';

const META = {
  factions: ['jackals', 'machine', 'fixers', 'street'],
  npc_ids: ['vex', 'rook'],
  city_ents: [{ id: 'warehouse_dock', kind: 'entrance', target: 'infil' }, { id: 'alley_gate', kind: 'entrance', target: 'run' },
    { id: 'board_plaza', kind: 'jobboard' }, { id: 'vex', kind: 'npc' }],
};
const errs = (d, m = META) => J.validateJobs(d, m).filter((i) => i.level === 'error');
const warns = (d, m = META) => J.validateJobs(d, m).filter((i) => i.level === 'warn');
const has = (list, word) => list.some((i) => i.msg.includes(word));

// the C17 example plus a run job that needs it
function jobs() {
  return {
    format: 1, jobs: [
      { id: 'dock_codes', title: 'DOCK CODES', giver: 'npc:vex', kind: 'infil', level: 0, mission: 'codes', at: 'warehouse_dock',
        brief: 'Get the vault codes out of the Machine Division warehouse.',
        reward: { data: 60, credits: 0, rep: { fixers: 10, machine: -10 }, flag: 'dock_done' },
        if: ['!flag:dock_done'], repeat: false, hours: [0, 24] },
      { id: 'alley_sweep', title: 'ALLEY SWEEP', giver: 'board', kind: 'run', tier: 1, at: 'alley_gate',
        brief: 'Clear the alley.', reward: { data: 20, credits: 40, rep: {}, flag: 'alley_done' },
        if: ['flag:dock_done'], repeat: true, hours: [0, 24] },
      { id: 'tower', title: 'TOWER', giver: 'npc:rook', kind: 'run', tier: 3, at: 'alley_gate',
        brief: 'Up.', reward: { data: 90, credits: 0, rep: {}, flag: 'tower_pass' },
        if: ['job:done:alley_sweep', 'flag:dock_done'], repeat: false, hours: [0, 24] },
    ],
  };
}

test('the C17 example is valid', () => {
  assert.deepEqual(errs(jobs()), []);
});

test('round trip keeps text, key order and unknown keys', () => {
  const d = jobs();
  d.jobs[0].note = 'keep me';
  d.extra = 1;
  const text = JSON.stringify(d, null, 2) + '\n';
  assert.equal(J.serializeJobs(J.normalizeJobs(JSON.parse(text))), text);
  const n = J.newJob('x', 'run');
  assert.deepEqual(Object.keys(n), ['id', 'title', 'giver', 'kind', 'tier', 'at', 'brief', 'reward', 'if', 'repeat', 'hours']);
  const i = J.newJob('y', 'infil');
  assert.deepEqual(Object.keys(i).slice(3, 6), ['kind', 'level', 'mission']);
});

test('switching the kind swaps the kind fields in place', () => {
  const j = jobs().jobs[1];
  J.setKind(j, 'infil');
  assert.deepEqual(Object.keys(j).slice(3, 6), ['kind', 'level', 'mission']);
  assert.ok(!('tier' in j));
  J.setKind(j, 'run');
  assert.deepEqual(Object.keys(j).slice(3, 5), ['kind', 'tier']);
});

test('ids, givers, kinds, entrances', () => {
  const d = jobs();
  d.jobs[1].id = 'dock_codes';
  assert.ok(has(errs(d), 'duplicate'));
  const g = jobs();
  g.jobs[0].giver = 'npc:nobody';
  assert.ok(has(errs(g), 'unknown npc'));
  g.jobs[0].giver = 'mailbox';
  assert.ok(has(errs(g), 'giver'));
  const p = jobs();
  p.jobs[0].giver = 'place:nowhere';
  assert.ok(has(errs(p), 'unknown entity'));
  p.jobs[0].giver = 'place:warehouse_dock';
  assert.deepEqual(errs(p), []);
  const k = jobs();
  k.jobs[1].tier = 9;
  assert.ok(has(errs(k), 'tier'));
  k.jobs[0].level = 3; k.jobs[0].mission = 'party';
  assert.ok(has(errs(k), 'level'));
  assert.ok(has(errs(k), 'mission'));
  const a = jobs();
  a.jobs[0].at = 'board_plaza';
  assert.ok(has(errs(a), 'not an entrance'));
  a.jobs[0].at = 'gone';
  assert.ok(has(errs(a), 'unknown entrance'));
  const m = jobs();
  m.jobs[0].at = 'alley_gate';                                // infil job at a run entrance
  assert.ok(has(warns(m), 'run entrance'));
});

test('brief, title, reward, hours, if', () => {
  const d = jobs();
  d.jobs[0].brief = 'x '.repeat(80);
  assert.ok(has(errs(d), 'brief'));
  d.jobs[0].brief = 'ok';
  d.jobs[0].title = 'A VERY LONG TITLE FOR A JOB';
  assert.ok(has(errs(d), 'title'));
  const r = jobs();
  r.jobs[0].reward.rep.cops = 5;
  assert.ok(has(errs(r), 'faction'));
  r.jobs[0].reward.rep = { fixers: 500 };
  assert.ok(has(errs(r), 'rep'));
  r.jobs[0].reward.rep = {};
  r.jobs[0].reward.data = -1;
  assert.ok(has(errs(r), 'data'));
  const f = jobs();
  f.jobs[0].reward.flag = 'Bad';
  assert.ok(has(errs(f), 'flag'));
  const h = jobs();
  h.jobs[0].hours = [5];
  assert.ok(has(errs(h), 'hours'));
  const c = jobs();
  c.jobs[0].if = ['rep:cops>=3'];
  assert.ok(has(errs(c), 'condition'));
  c.jobs[0].if = ['job:done:nope'];
  assert.ok(has(errs(c), 'unknown job'));
  const rp = jobs();
  rp.jobs[0].repeat = 'yes';
  assert.ok(has(errs(rp), 'repeat'));
});

test('dependency order: reward flags and job:done unlock later jobs; cycles reported', () => {
  const d = jobs();
  d.jobs.reverse();
  const dep = J.jobDeps(d);
  assert.deepEqual(dep.order, ['dock_codes', 'alley_sweep', 'tower']);
  assert.deepEqual(dep.depth, { dock_codes: 0, alley_sweep: 1, tower: 2 });
  assert.ok(dep.edges.some((e) => e.from === 'dock_codes' && e.to === 'alley_sweep' && e.via === 'flag:dock_done'));
  assert.ok(dep.edges.some((e) => e.from === 'alley_sweep' && e.to === 'tower' && e.via === 'job:done:alley_sweep'));
  assert.deepEqual(dep.cycles, []);
  const c = jobs();
  c.jobs[0].if = ['flag:tower_pass'];                          // dock needs tower, tower needs dock
  const dc = J.jobDeps(c);
  assert.ok(dc.cycles.length > 0);
  assert.ok(has(warns(c), 'cycle'));
  // a job locked by its own flag (`!flag:x`) is not a dependency
  assert.ok(!J.jobDeps(jobs()).edges.some((e) => e.from === e.to));
});

test('lore: 12 shard texts, length check', () => {
  const l = J.newLore();
  assert.equal(l.lore.length, 12);
  assert.deepEqual(Object.keys(l), ['format', 'lore']);
  const text = JSON.stringify({ format: 1, lore: ['a', 'b'], x: 2 }, null, 2) + '\n';
  assert.equal(J.serializeLore(J.normalizeLore(JSON.parse(text))), text);
  const bad = J.newLore();
  bad.lore[3] = 'word '.repeat(60);
  const li = J.validateLore(bad);
  assert.ok(li.some((i) => i.level === 'error' && i.msg.includes('shard 4')));
  const few = { format: 1, lore: ['a'] };
  assert.ok(J.validateLore(few).some((i) => i.level === 'warn' && i.msg.includes('12')));
});
