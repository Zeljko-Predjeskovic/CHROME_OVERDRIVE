"""City flags and lore (docs/CITY_SPEC.md C13, C32): collecting flag names, the stable id order of
data/flags.json, labels, limits, lore texts, the codegen contract and byte-identical dumps."""
import os, unittest
from unittest import mock

from tools.mapgen import flags, ROOT
from tools.mapgen import cityops as co


def errors(d):
    return [i["msg"] for i in flags.validate(d) if i["level"] == "error"]


def warns(d):
    return [i["msg"] for i in flags.validate(d) if i["level"] == "warn"]


class Flags(unittest.TestCase):
    def test_used_flags_come_from_dialogue_and_jobs(self):
        used = co.used_flags()
        for n in ("met_glitch", "tower_pass", "halcyon_down", "dock_done"):
            self.assertIn(n, used)

    def test_city_entity_flags_count_with_and_without_bang(self):
        with mock.patch.object(co, "city_entities", lambda: [{"flag": "!roof_open"}, {"flag": "lamp_fixed"}]):
            used = co.used_flags()
        self.assertIn("roof_open", used)
        self.assertIn("lamp_fixed", used)

    def test_order_keeps_listed_names_and_appends_new_ones_sorted(self):
        listed = {"format": 1, "flags": [{"name": "zeta", "label": "Z"}, {"name": "alpha", "label": ""}]}
        with mock.patch.object(co, "flags_file", lambda: listed), mock.patch.object(co, "used_flags", lambda: ["mid", "alpha", "beta"]):
            names, labels = co.flag_order()
        self.assertEqual(names, ["zeta", "alpha", "beta", "mid"])
        self.assertEqual(labels["zeta"], "Z")
        self.assertEqual(labels["mid"], "")

    def test_validation(self):
        base = co.flags_file()
        self.assertEqual(errors(dict(base, name="flags")), [])
        self.assertTrue(any("duplicate" in e for e in errors({"format": 1, "flags": [{"name": "a"}, {"name": "a"}]})))
        self.assertTrue(any("flags[0]" in e for e in errors({"format": 1, "flags": [{"name": "Bad"}]})))
        self.assertTrue(any("label" in e for e in errors({"format": 1, "flags": [{"name": "a", "label": "X" * 25}]})))
        self.assertTrue(any("unknown field" in e for e in errors({"format": 1, "flags": [{"name": "a", "x": 1}]})))
        self.assertTrue(any("at most 256" in e for e in errors({"format": 1, "flags": [{"name": f"f{i}"} for i in range(257)]})))
        self.assertTrue(any("'never_used'" in w for w in warns({"format": 1, "flags": [{"name": "never_used"}]})))

    def test_generated_ids_follow_the_file(self):
        files = flags.generate(flags.load_all())
        names, _ = co.flag_order()
        for i, n in enumerate(names):
            self.assertIn(f"FLG_{n.upper()} = {i},", files[flags.OUT_FLAGS_H])
        self.assertIn(flags.OUT_FLAGS_JSON, files)


class Lore(unittest.TestCase):
    def test_twelve_shard_texts(self):
        d = co.lore_doc()
        self.assertEqual(len(d["lore"]), 12)
        self.assertEqual(errors(dict(d, name="lore")), [])
        self.assertEqual(warns(dict(d, name="lore")), [])
        for t in d["lore"]:
            self.assertTrue(1 <= len(co.wrap(t)) <= 3)

    def test_lore_rules(self):
        self.assertTrue(any("lines of 38" in e for e in errors({"name": "lore", "format": 1, "lore": [" ".join(["word"] * 30)]})))
        self.assertTrue(any("a list" in e for e in errors({"name": "lore", "format": 1, "lore": []})))
        self.assertTrue(any("has 12 shards" in w for w in warns({"name": "lore", "format": 1, "lore": ["One."]})))
        self.assertTrue(any("at most 32" in e for e in errors({"name": "lore", "format": 1, "lore": ["x"] * 33})))
        with mock.patch.object(co, "city_entities", lambda: [{"id": "shard_99", "kind": "shard", "a": 20}]):
            self.assertTrue(any("shard_99" in e for e in errors({"name": "lore", "format": 1, "lore": ["x"] * 12})))


class Committed(unittest.TestCase):
    def test_generated_files_and_flags_json_are_up_to_date(self):
        files = flags.generate(flags.load_all())
        self.assertEqual(set(files), {flags.OUT_FLAGS_C, flags.OUT_FLAGS_H, flags.OUT_LORE_C, flags.OUT_LORE_H, flags.OUT_FLAGS_JSON})
        for path, text in files.items():
            with open(os.path.join(ROOT, path)) as f:
                self.assertEqual(f.read(), text, path)
        self.assertEqual(flags.generate(flags.load_all()), files)

    def test_dumps_is_byte_identical(self):
        for name in ("flags", "lore"):
            with open(os.path.join(ROOT, "data", name + ".json")) as f:
                text = f.read()
            d = co._load(os.path.join(ROOT, "data", name + ".json"))
            self.assertEqual(flags.dumps(d), text, name)


if __name__ == "__main__":
    unittest.main()
