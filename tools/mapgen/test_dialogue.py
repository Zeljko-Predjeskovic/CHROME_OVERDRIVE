"""Dialogues (docs/CITY_SPEC.md C15, C16): the condition / effect grammar, the text wrap shared with
src/city/talk_layout.c, every validation rule, the codegen contract, the committed cast (C38) and
byte-identical dumps."""
import json, os, unittest

from tools.mapgen import dialogue, ROOT, KINDS
from tools.mapgen import cityops as co


def doc():
    return {"format": 1, "id": "tst", "name": "tst", "speaker": "TESTER", "faction": "fixers", "portrait": "portrait_tst",
            "start": ["again", "greet"],
            "nodes": {
                "again": {"text": "Back again.", "if": ["flag:met_glitch"], "choices": []},
                "greet": {"text": "Hello there.", "do": ["flag:+met_glitch"],
                          "choices": [{"text": "Work?", "goto": "work", "if": ["job:none"]},
                                      {"text": "Bye.", "goto": "end"}]},
                "work": {"text": "Docks.", "do": ["job:offer:dock_codes"],
                         "choices": [{"text": "Yes.", "goto": "end", "do": ["job:accept:dock_codes", "rep:fixers+5"]}]}}}


def errors(d):
    return [i["msg"] for i in dialogue.validate(d) if i["level"] == "error"]


def warns(d):
    return [i["msg"] for i in dialogue.validate(d) if i["level"] == "warn"]


class Grammar(unittest.TestCase):
    def test_every_condition_form(self):
        self.assertEqual(co.parse_cond("flag:x"), ("CO_FLAG", ("flag", "x"), 0))
        self.assertEqual(co.parse_cond("!flag:x"), ("CO_NFLAG", ("flag", "x"), 0))
        self.assertEqual(co.parse_cond("rep:machine>=10"), ("CO_REP_GE", ("fac", 1), 10))
        self.assertEqual(co.parse_cond("rep:street<-5"), ("CO_REP_LT", ("fac", 3), -5))
        self.assertEqual(co.parse_cond("rep:jackals<=0")[0], "CO_REP_LE")
        self.assertEqual(co.parse_cond("rep:fixers>3")[0], "CO_REP_GT")
        self.assertEqual(co.parse_cond("night")[0], "CO_NIGHT")
        self.assertEqual(co.parse_cond("day")[0], "CO_DAY")
        self.assertEqual(co.parse_cond("job:none")[0], "CO_JOB_NONE")
        self.assertEqual(co.parse_cond("job:active:a"), ("CO_JOB_ACTIVE", ("job", "a"), 0))
        self.assertEqual(co.parse_cond("job:done:a"), ("CO_JOB_DONE", ("job", "a"), 0))
        self.assertEqual(co.parse_cond("credits>=50"), ("CO_CREDITS_GE", None, 50))
        self.assertEqual(co.parse_cond("data>=7"), ("CO_DATA_GE", None, 7))
        self.assertEqual(co.parse_cond("!job:none")[0], "CO_JOB_NONE | CO_NOT")   # C62
        self.assertEqual(co.parse_cond("!night")[0], "CO_NIGHT | CO_NOT")
        for bad in ("flag:", "flag:Bad", "rep:police>=1", "rep:machine=>1", "rep:machine>=101", "credits>50",
                    "sunny", "!!night", 7, "credits>=99999"):
            with self.assertRaises(ValueError, msg=bad):
                co.parse_cond(bad)

    def test_every_effect_form(self):
        self.assertEqual(co.parse_effect("flag:+x"), ("EF_FLAG_SET", ("flag", "x"), 0))
        self.assertEqual(co.parse_effect("flag:-x"), ("EF_FLAG_CLR", ("flag", "x"), 0))
        self.assertEqual(co.parse_effect("rep:fixers+5"), ("EF_REP", ("fac", 2), 5))
        self.assertEqual(co.parse_effect("rep:jackals-10"), ("EF_REP", ("fac", 0), -10))
        self.assertEqual(co.parse_effect("data:+60"), ("EF_DATA", None, 60))
        self.assertEqual(co.parse_effect("data:-6"), ("EF_DATA", None, -6))
        self.assertEqual(co.parse_effect("credits:+9"), ("EF_CREDITS", None, 9))
        self.assertEqual(co.parse_effect("credits:-9"), ("EF_CREDITS", None, -9))
        self.assertEqual(co.parse_effect("job:offer:a"), ("EF_JOB_OFFER", ("job", "a"), 0))
        self.assertEqual(co.parse_effect("job:accept:a"), ("EF_JOB_ACCEPT", ("job", "a"), 0))
        self.assertEqual(co.parse_effect("open:vendor:clinic"), ("EF_OPEN_VENDOR", ("vendor", 0), 0))
        self.assertEqual(co.parse_effect("open:vendor:shop"), ("EF_OPEN_VENDOR", ("vendor", 3), 0))
        self.assertEqual(co.parse_effect("open:jobboard"), ("EF_OPEN_JOBBOARD", None, 0))
        self.assertEqual(co.parse_effect("time:+30"), ("EF_TIME", None, 30))
        self.assertEqual(co.parse_effect("shard:4"), ("EF_SHARD", ("shard", 4), 0))
        for bad in ("flag:x", "rep:fixers*5", "data:5", "open:vendor:bank", "time:-5", "time:+0", "shard:32",
                    "shard:x", "teleport", None):
            with self.assertRaises(ValueError, msg=bad):
                co.parse_effect(bad)

    def test_wrap_matches_talk_layout(self):
        self.assertEqual(co.wrap("aaa bbb ccc ddd", 7), ["aaa bbb", "ccc ddd"])
        self.assertEqual(co.wrap("aaa bbb ccc ddd", 6), ["aaa", "bbb", "ccc", "ddd"])
        self.assertEqual(co.wrap("abcdefghij xy", 4), ["abcd", "efgh", "ij", "xy"])
        self.assertEqual(co.wrap("abcdefgh ij", 5), ["abcde", "fgh", "ij"])
        self.assertEqual(co.wrap("abcdefgh ij", 6), ["abcdef", "gh ij"])
        self.assertEqual(co.wrap("one\ntwo three", 38), ["one", "two three"])
        self.assertEqual(co.wrap("", 38), [""])
        self.assertEqual(co.wrap("exactly", 7), ["exactly"])

    def test_c_strings_are_escaped(self):
        self.assertEqual(co.c_str('a"b\\c\nd'), '"a\\"b\\\\c\\nd"')
        self.assertEqual(co.c_str(None), "NULL")


class Validate(unittest.TestCase):
    def test_base_doc_is_valid(self):
        self.assertEqual(errors(doc()), [])
        self.assertEqual(warns(doc()), [])

    def test_goto_to_a_missing_node(self):
        d = doc()
        d["nodes"]["greet"]["choices"][1]["goto"] = "nowhere"
        self.assertTrue(any("unknown node 'nowhere'" in e for e in errors(d)))

    def test_unreachable_node(self):
        d = doc()
        d["nodes"]["lost"] = {"text": "Nobody gets here.", "choices": []}
        self.assertTrue(any("nodes.lost: not reachable" in e for e in errors(d)))

    def test_start_must_name_nodes(self):
        d = doc()
        d["start"] = ["nope"]
        self.assertTrue(any("start: unknown node" in e for e in errors(d)))
        d["start"] = []
        self.assertTrue(any("start: a list" in e for e in errors(d)))

    def test_choice_count_and_lengths(self):
        d = doc()
        d["nodes"]["greet"]["choices"] = [{"text": f"C{i}.", "goto": "end"} for i in range(4)] + [{"text": "W", "goto": "work"}]
        self.assertTrue(any("at most 4" in e for e in errors(d)))
        d = doc()
        d["nodes"]["greet"]["text"] = " ".join(["word"] * 40)
        self.assertTrue(any("lines of 38" in e for e in errors(d)))
        d = doc()
        d["nodes"]["greet"]["choices"][1]["text"] = "x" * 37
        self.assertTrue(any("choices[1].text" in e for e in errors(d)))
        d = doc()
        d["nodes"]["greet"]["text"] = "Two  spaces."
        self.assertTrue(any("doubled" in e for e in errors(d)))
        d = doc()
        d["nodes"]["greet"]["text"] = "Caf\u00e9."
        self.assertTrue(any("printable ASCII" in e for e in errors(d)))
        d = doc()
        d["nodes"]["greet"]["text"] = ""
        self.assertTrue(any("text missing" in e for e in errors(d)))

    def test_conditions_effects_and_jobs_parse(self):
        cases = ((("greet", "if"), ["sunny"], "unknown condition"), (("greet", "do"), ["teleport"], "unknown effect"),
                 (("work", "do"), ["job:offer:no_such_job"], "unknown job 'no_such_job'"),
                 (("greet", "do"), ["shard:20"], "data/lore.json has 12"))
        for (node, key), val, want in cases:
            d = doc()
            d["nodes"][node][key] = val
            self.assertTrue(any(want in e for e in errors(d)), (val, errors(d)))
        d = doc()
        d["nodes"]["greet"]["choices"][0]["if"] = ["job:done:no_such_job"]
        self.assertTrue(any("unknown job" in e for e in errors(d)))

    def test_header_fields(self):
        for key, val, want in (("faction", "police", "faction:"), ("id", "Bad Id", "id:"), ("id", "other", "file name"),
                               ("speaker", "", "speaker:"), ("speaker", "X" * 17, "speaker:"), ("format", 2, "format:"),
                               ("portrait", "Bad Name", "portrait:"), ("mood", "grim", "unknown field")):
            d = doc()
            d[key] = val
            self.assertTrue(any(want in e for e in errors(d)), (key, val, errors(d)))
        d = doc()
        d["nodes"]["greet"]["colour"] = 1
        d["nodes"]["greet"]["choices"][0]["sound"] = 1
        self.assertEqual(sum("unknown field" in e for e in errors(d)), 2)
        d = doc()
        d["nodes"]["end"] = {"text": "x", "choices": []}
        self.assertTrue(any("reserved" in e for e in errors(d)))

    def test_underscore_keys_are_editor_data(self):
        d = doc()
        d["_layout"] = {"greet": [10, 20], "work": [200, 20]}
        d["nodes"]["greet"]["_note"] = "x"
        self.assertEqual(errors(d), [])
        self.assertEqual(dialogue.generate([d]), dialogue.generate([doc()]))
        text = dialogue.dumps(d)
        self.assertIn('"_layout": {"greet": [10, 20], "work": [200, 20]}', text)
        self.assertEqual(json.loads(text)["_layout"], d["_layout"])

    def test_issues_about_a_node_name_it(self):
        d = doc()
        d["nodes"]["greet"]["choices"][1]["goto"] = "nowhere"
        d["faction"] = "police"
        iss = dialogue.validate(d)
        self.assertTrue(any(i.get("node") == "greet" and "nowhere" in i["msg"] for i in iss))
        self.assertTrue(all("node" not in i for i in iss if i["msg"].startswith("faction")))

    def test_only_conditional_start_nodes_warn(self):
        d = doc()
        d["start"] = ["again"]
        d["nodes"]["again"]["choices"] = [{"text": "Hi.", "goto": "greet"}]
        self.assertEqual(errors(d), [])
        self.assertTrue(any("may not open" in w for w in warns(d)))

    def test_garbage_gives_errors_not_exceptions(self):
        for g in (None, [], "x", {"nodes": 5}, {"nodes": {"a": 5}, "start": ["a"]},
                  {"nodes": {"a": {"choices": 7}}, "start": "a"}, {"nodes": {"a": {"text": "x", "choices": [5]}}, "start": ["a"]}):
            self.assertTrue(errors(g), g)


class Committed(unittest.TestCase):
    def test_the_cast_is_there_and_valid(self):
        docs = {d["id"]: d for d in dialogue.load_all()}
        for cid in ("vex", "rook", "glitch", "unit7", "han", "mara", "brick", "moth"):
            self.assertIn(cid, docs)
            self.assertEqual(errors(docs[cid]), [], cid)
            self.assertTrue(3 <= len(docs[cid]["nodes"]) <= 8, cid)
        self.assertEqual(docs["vex"]["faction"], "fixers")
        self.assertEqual(docs["rook"]["faction"], "jackals")
        self.assertEqual(docs["unit7"]["faction"], "machine")
        first = docs["glitch"]["nodes"][docs["glitch"]["start"][0]]
        self.assertIn("flag:+met_glitch", first["do"])

    def test_conversations_use_reputation_and_flags(self):
        conds = []
        for d in dialogue.load_all():
            for n in d["nodes"].values():
                conds += n.get("if", [])
                for c in n.get("choices", []):
                    conds += c.get("if", [])
        self.assertTrue(any(c.startswith("rep:") for c in conds))
        self.assertTrue(any("flag:" in c for c in conds))
        self.assertTrue(any(c.startswith("job:done:") for c in conds))

    def test_dumps_is_byte_identical_with_the_files(self):
        for d in dialogue.load_all():
            with open(os.path.join(ROOT, "data", "dialogue", d["id"] + ".json")) as f:
                self.assertEqual(dialogue.dumps(d), f.read(), d["id"])

    def test_generated_files_are_up_to_date_and_compiled(self):
        files = dialogue.generate(dialogue.load_all())
        self.assertEqual(set(files), {dialogue.OUT_C, dialogue.OUT_H})
        for path, text in files.items():
            with open(os.path.join(ROOT, path)) as f:
                self.assertEqual(f.read(), text, path)
        c = files[dialogue.OUT_C]
        self.assertIn("FLG_MET_GLITCH", c)
        self.assertIn("JB_DOCK_CODES", c)
        self.assertNotIn('"flag:', c)
        self.assertNotIn('"job:', c)
        self.assertEqual(dialogue.generate(dialogue.load_all()), files)

    def test_invalid_dialogues_are_left_out_and_empty_tables_compile(self):
        bad = doc()
        bad["faction"] = "police"
        files = dialogue.generate([bad])
        self.assertIn("g_dlg_table = { k_dlg, 0,", files[dialogue.OUT_C])
        self.assertIn("{ 0, 0, 0 }", files[dialogue.OUT_C])

    def test_runner_knows_the_city_kinds(self):
        for k in ("dialogue", "jobs", "flags"):
            self.assertIn(k, KINDS)


if __name__ == "__main__":
    unittest.main()
