"""Jobs (docs/CITY_SPEC.md C17-C22): every validation rule, the cross-checks against the district
(with a fake data/city), the codegen contract, the committed jobs of C40 and byte-identical dumps."""
import copy, json, os, unittest
from unittest import mock

from tools.mapgen import jobs, ROOT
from tools.mapgen import cityops as co


def job(**kw):
    j = {"id": "tj", "title": "TEST JOB", "giver": "board", "kind": "run", "tier": 1, "at": "alley_gate",
         "brief": "Clear the alley.", "reward": {"data": 10, "credits": 5, "rep": {"street": 2}, "flag": "alley_swept"},
         "if": [], "repeat": True, "hours": [0, 24]}
    j.update(kw)
    return j


def doc(*js):
    return {"format": 1, "name": "jobs", "jobs": list(js) or [job()]}


def errors(d):
    return [i["msg"] for i in jobs.validate(d) if i["level"] == "error"]


def warns(d):
    return [i["msg"] for i in jobs.validate(d) if i["level"] == "warn"]


FAKE_CITY = [
    {"id": "vex_npc", "kind": "npc", "dialogue": "vex"},
    {"id": "alley_gate", "kind": "entrance", "target": "run", "a": 1},
    {"id": "warehouse_dock", "kind": "entrance", "target": "infil", "a": 0},
    {"id": "noodle_stand", "kind": "prop"},
]


def with_city(ents):
    return mock.patch.multiple(co, city_docs=lambda: [{"entities": ents}], city_entities=lambda: ents)


class Validate(unittest.TestCase):
    def test_base_is_valid(self):
        self.assertEqual(errors(doc()), [])

    def test_ids_titles_briefs(self):
        self.assertTrue(any("duplicate id" in e for e in errors(doc(job(), job()))))
        self.assertTrue(any(".id:" in e for e in errors(doc(job(id="Bad")))))
        self.assertTrue(any("title" in e for e in errors(doc(job(title="X" * 21)))))
        self.assertTrue(any("brief" in e for e in errors(doc(job(brief=" ".join(["word"] * 40))))))
        self.assertTrue(any("unknown field" in e for e in errors(doc(job(colour=1)))))
        self.assertTrue(any("at most 64" in e for e in errors(doc(*[job(id=f"j{i}") for i in range(65)]))))
        self.assertTrue(any("format" in e for e in errors({"format": 2, "jobs": [job()]})))

    def test_underscore_keys_are_editor_data(self):
        d = doc(job(_pos=[1, 2]))
        d["_layout"] = {}
        self.assertEqual(errors(d), [])
        self.assertEqual(jobs.generate([d]), jobs.generate([doc()]))
        self.assertIn('"_layout": {}', jobs.dumps(d))

    def test_kinds_levels_tiers_missions(self):
        self.assertTrue(any("tier" in e for e in errors(doc(job(tier=0)))))
        self.assertTrue(any("tier" in e for e in errors(doc(job(tier=5)))))
        self.assertTrue(any("only for infil" in e for e in errors(doc(job(level=1)))))
        infil = dict(job(kind="infil", level=2, mission="rescue"))
        del infil["tier"]
        self.assertEqual(errors(doc(infil)), [])
        self.assertTrue(any("level" in e for e in errors(doc(dict(infil, level=3)))))
        self.assertTrue(any("mission" in e for e in errors(doc(dict(infil, mission="steal")))))
        self.assertTrue(any("only for run" in e for e in errors(doc(dict(infil, tier=1)))))
        self.assertTrue(any("kind" in e for e in errors(doc(job(kind="heist")))))

    def test_givers_rewards_conditions_hours(self):
        self.assertTrue(any("giver" in e for e in errors(doc(job(giver="vex")))))
        self.assertTrue(any("unknown faction" in e for e in errors(doc(job(reward={"rep": {"police": 5}})))))
        self.assertTrue(any("-100..100" in e for e in errors(doc(job(reward={"rep": {"street": 101}})))))
        self.assertTrue(any("reward.data" in e for e in errors(doc(job(reward={"data": -1})))))
        self.assertTrue(any("reward.flag" in e for e in errors(doc(job(reward={"flag": "Bad Flag"})))))
        self.assertTrue(any("unknown field" in e for e in errors(doc(job(reward={"xp": 5})))))
        self.assertTrue(any("unknown condition" in e for e in errors(doc(job(**{"if": ["sunny"]})))))
        self.assertTrue(any("unknown job 'ghost'" in e for e in errors(doc(job(**{"if": ["job:done:ghost"]})))))
        self.assertEqual(errors(doc(job(**{"if": ["job:done:tj", "!night"]}))), [])
        self.assertTrue(any("hours" in e for e in errors(doc(job(hours=[0, 25])))))
        self.assertTrue(any("hours" in e for e in errors(doc(job(hours=[20])))))
        self.assertEqual(errors(doc(job(hours=[20, 6]))), [])
        self.assertTrue(any("repeat" in e for e in errors(doc(job(repeat=1)))))

    def test_without_a_city_npc_givers_only_warn(self):
        with with_city([]):
            with mock.patch.object(co, "city_docs", lambda: []):
                w = warns(doc(job(giver="npc:vex")))
        self.assertTrue(any("not checked" in x for x in w))

    def test_city_cross_checks(self):
        with with_city(FAKE_CITY):
            self.assertEqual(errors(doc(job())), [])
            self.assertEqual(errors(doc(job(giver="npc:vex"))), [])          # by dialogue id
            self.assertEqual(errors(doc(job(giver="npc:vex_npc"))), [])      # by entity id
            self.assertTrue(any("no npc 'rook'" in e for e in errors(doc(job(giver="npc:rook")))))
            self.assertTrue(any("no entity 'tower_lobby'" in e for e in errors(doc(job(at="tower_lobby")))))
            self.assertTrue(any("no entity 'kiosk'" in e for e in errors(doc(job(giver="place:kiosk")))))
            self.assertTrue(any("a run job at a infil entrance" in w for w in warns(doc(job(at="warehouse_dock")))))
            self.assertTrue(any("not a run / infil entrance" in w for w in warns(doc(job(at="noodle_stand")))))
            self.assertTrue(any("starts at its entity" in w for w in warns(doc(job(giver="place:noodle_stand")))))

    def test_npc_job_without_a_dialogue_offering_it_warns(self):
        self.assertTrue(any("never offers" in w for w in warns(doc(job(giver="npc:han")))))


class Committed(unittest.TestCase):
    def setUp(self):
        self.doc = jobs.load_all()[0]

    def test_ten_jobs_of_c40_valid(self):
        self.assertEqual(errors(self.doc), [])
        js = self.doc["jobs"]
        self.assertEqual(len(js), 10)
        g = [j["giver"] for j in js]
        self.assertGreaterEqual(g.count("npc:vex"), 3)
        self.assertGreaterEqual(g.count("npc:rook"), 2)
        self.assertGreaterEqual(g.count("npc:glitch"), 2)
        self.assertGreaterEqual(g.count("board"), 3)
        places = {"alley_gate", "scrapyard_gate", "warehouse_dock", "tower_lobby"}
        self.assertTrue(all(j["at"] in places for j in js))
        for j in js:
            if j["giver"] == "npc:glitch":
                self.assertIn("flag:met_glitch", j["if"])
            if j["at"] == "tower_lobby":
                self.assertIn("flag:tower_pass", j["if"])

    def test_generated_files_are_up_to_date_and_ordered(self):
        files = jobs.generate([self.doc])
        for path, text in files.items():
            with open(os.path.join(ROOT, path)) as f:
                self.assertEqual(f.read(), text, path)
        h = files[jobs.OUT_H]
        for i, j in enumerate(self.doc["jobs"]):
            self.assertIn(f"JB_{j['id'].upper()} = {i},", h)
        self.assertNotIn('"flag:', files[jobs.OUT_C])
        self.assertEqual(jobs.generate([self.doc]), files)

    def test_invalid_file_generates_an_empty_table(self):
        files = jobs.generate([doc(job(kind="heist"))])
        self.assertIn("g_job_table = { k_job, 0,", files[jobs.OUT_C])

    def test_dumps_is_byte_identical(self):
        with open(os.path.join(ROOT, "data", "jobs.json")) as f:
            self.assertEqual(jobs.dumps(self.doc), f.read())


if __name__ == "__main__":
    unittest.main()
