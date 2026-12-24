"""Enemy data: data/enemies.json -> src/gen/enemies_gen.{c,h} (docs/EDITOR_SPEC.md D5-D7, D17, D18)."""
import copy, json, os, re, struct, unittest
from tools.mapgen import ROOT
from tools.mapgen import enemies

SUBSET = {"type", "enum", "minimum", "maximum", "description", "title", "properties", "items", "required"}


def ai_kinds():
    """AiKind ids in enum order, read from the C header (AI_NONE left out)."""
    with open(os.path.join(ROOT, "src", "combat", "ai_kind.h")) as f:
        src = f.read()
    body = re.search(r"typedef enum \{([^}]*)\} AiKind;", src).group(1)
    names = [n.strip() for n in body.split(",") if n.strip()]
    assert names[0] == "AI_NONE"
    return names[1:]


def errors(doc):
    return [i["msg"] for i in enemies.validate(doc) if i["level"] == "error"]


class EnemyData(unittest.TestCase):
    def setUp(self):
        docs = enemies.load_all()
        self.assertEqual(len(docs), 1)
        self.doc = docs[0]

    def test_one_document_named_enemies(self):
        self.assertEqual(self.doc["name"], "enemies")
        self.assertEqual(self.doc["format"], 1)

    def test_kinds_follow_the_ai_kind_enum(self):
        self.assertEqual([enemies.C_KIND[k] for k in self.doc["kinds"]], ai_kinds())
        self.assertEqual(list(self.doc["kinds"]), list(enemies.KINDS))

    def test_shipped_file_is_valid(self):
        self.assertEqual(enemies.validate(self.doc), [])

    def test_issues_have_the_runner_shape(self):
        bad = copy.deepcopy(self.doc)
        bad["kinds"]["punk"]["body"]["hp"] = -1
        out = enemies.validate(bad)
        self.assertTrue(out)
        for i in out:
            self.assertEqual(set(i), {"level", "msg", "at"})
            self.assertIn(i["level"], ("error", "warn"))
            self.assertIsNone(i["at"])


class Schema(unittest.TestCase):
    def setUp(self):
        self.schema = enemies.load_schema()

    def walk(self, s, path, out):
        out.append((path, s))
        for k, sub in s.get("properties", {}).items():
            self.walk(sub, path + "." + k, out)
        if "items" in s:
            self.walk(s["items"], path + "[]", out)
        return out

    def test_only_the_d18_subset(self):
        for path, s in self.walk(self.schema, "$", []):
            self.assertLessEqual(set(s), SUBSET, path)

    def test_every_field_can_render_a_form(self):
        for path, s in self.walk(self.schema, "$", []):
            self.assertIn("title", s, path)
            self.assertIn("description", s, path)
            self.assertIn(s.get("type"), ("object", "array", "integer", "number", "string", "boolean"), path)
            if s["type"] in ("integer", "number"):
                self.assertIn("minimum", s, path)
                self.assertIn("maximum", s, path)
                self.assertLess(s["minimum"], s["maximum"] + (s["type"] == "integer"), path)
            if s["type"] == "object":
                self.assertEqual(sorted(s.get("required", [])), sorted(s["properties"]), path)


class Validate(unittest.TestCase):
    def setUp(self):
        self.doc = enemies.load_all()[0]

    def bad(self, edit, needle):
        d = copy.deepcopy(self.doc)
        edit(d)
        e = errors(d)
        self.assertTrue(any(needle in m for m in e), f"no error with {needle!r} in {e}")

    def test_missing_kind(self):
        self.bad(lambda d: d["kinds"].pop("razor"), "razor")

    def test_kinds_out_of_order(self):
        def swap(d):
            k = d["kinds"]
            d["kinds"] = {n: k[n] for n in ["gunslinger", "punk", "drone", "razor", "swarm", "boss", "enforcer"]}
        self.bad(swap, "order")

    def test_unknown_kind_and_unknown_field(self):
        self.bad(lambda d: d["kinds"].__setitem__("ninja", {}), "ninja")
        self.bad(lambda d: d["kinds"]["punk"]["body"].__setitem__("hpp", 3), "hpp")

    def test_out_of_range_and_wrong_type(self):
        self.bad(lambda d: d["kinds"]["punk"]["body"].__setitem__("hp", 0), "hp")
        self.bad(lambda d: d["kinds"]["razor"]["razor"].__setitem__("parry_pct", 101), "parry_pct")
        self.bad(lambda d: d["kinds"]["punk"]["body"].__setitem__("hp", 4.5), "hp")
        self.bad(lambda d: d["kinds"]["punk"]["body"].__setitem__("hp", True), "hp")
        self.bad(lambda d: d["kinds"]["punk"]["punk"].__setitem__("wait_far", "far"), "wait_far")
        self.bad(lambda d: d["kinds"]["punk"].__setitem__("name", 7), "name")
        self.bad(lambda d: d.__setitem__("name", "foes"), "name")

    def test_missing_field(self):
        self.bad(lambda d: d["kinds"]["drone"]["drone"].pop("fire_period"), "fire_period")

    def test_boss_phase_thresholds_descend_to_zero(self):
        self.bad(lambda d: d["kinds"]["boss"]["phases"][1].__setitem__("hp_pct", 70), "descend")
        self.bad(lambda d: d["kinds"]["boss"]["phases"][2].__setitem__("hp_pct", 10), "must be 0")
        self.bad(lambda d: d["kinds"]["boss"]["phases"].pop(), "3 phases")

    def test_enforcer_has_one_row_without_gun_or_gang(self):
        """B24 (V80): one decision row, running to death; no barrage, no adds."""
        self.bad(lambda d: d["kinds"]["enforcer"]["phases"].append(copy.deepcopy(d["kinds"]["enforcer"]["phases"][0])), "one row")
        self.bad(lambda d: d["kinds"]["enforcer"]["phases"][0].__setitem__("shoot_pct", 20), "no gun")
        self.bad(lambda d: d["kinds"]["enforcer"]["phases"][0].__setitem__("hp_pct", 50), "must be 0")

    def test_ranges_are_ordered(self):
        self.bad(lambda d: d["kinds"]["punk"]["drop"].__setitem__("credits_min", 15), "credits_min")
        self.bad(lambda d: d["kinds"]["gunslinger"]["ranged"].__setitem__("keep_near", 200.0), "keep_near")
        self.bad(lambda d: d["kinds"]["drone"]["ranged"].__setitem__("shoot_min", 300.0), "shoot_min")
        self.bad(lambda d: d["kinds"]["punk"]["punk"].__setitem__("wait_near", 90.0), "wait_near")
        self.bad(lambda d: d["kinds"]["razor"]["razor"].__setitem__("wait_far", 40.0), "wait_near")
        self.bad(lambda d: d["kinds"]["boss"]["boss"].__setitem__("back_far", 100.0), "back_near")
        self.bad(lambda d: d["kinds"]["boss"]["phases"][0].__setitem__("chain_min", 3) or
                 d["kinds"]["boss"]["phases"][0].__setitem__("chain_max", 2), "chain_min")
        self.bad(lambda d: d["kinds"]["boss"]["phases"][1].__setitem__("shoot_max", 50.0), "shoot_min")

    def test_rare_drop_shares_one_roll(self):
        self.bad(lambda d: d["kinds"]["razor"]["drop"].__setitem__("implant_pct", 80), "weapon_pct + implant_pct")

    def test_drone_fires_slower_than_its_shot(self):
        self.bad(lambda d: d["kinds"]["drone"]["drone"].__setitem__("fire_period", 25), "fire_period")

    def test_drone_and_swarm_walk_alike_is_a_warning(self):
        d = copy.deepcopy(self.doc)
        d["kinds"]["swarm"]["swarm"]["move_pct"] = -50
        out = enemies.validate(d)
        self.assertEqual(errors(d), [])
        self.assertTrue(any(i["level"] == "warn" and "move_pct" in i["msg"] for i in out))


class Generate(unittest.TestCase):
    def setUp(self):
        self.docs = enemies.load_all()
        self.files = enemies.generate(self.docs)

    def test_two_files(self):
        self.assertEqual(set(self.files), {"src/gen/enemies_gen.c", "src/gen/enemies_gen.h"})

    def test_stable(self):
        self.assertEqual(self.files, enemies.generate(copy.deepcopy(self.docs)))

    def test_committed_files_are_up_to_date(self):
        for path, text in self.files.items():
            with open(os.path.join(ROOT, path)) as f:
                self.assertEqual(f.read(), text, f"{path} is stale: run make data")

    def test_header_declares_the_table(self):
        h = self.files["src/gen/enemies_gen.h"]
        self.assertIn("extern const EnemyDef g_enemy[AI_KIND_COUNT];", h)
        self.assertIn('#include "combat/ai_kind.h"', h)
        self.assertIn("} EnemyDef;", h)
        self.assertIn("#define ENEMY_GUNSLINGER_GUN_BURST 3", h)
        self.assertIn("#define ENEMY_PUNK_BODY_REACT 20", h)

    def test_rows_by_kind(self):
        c = self.files["src/gen/enemies_gen.c"]
        for k in ai_kinds():
            self.assertIn(f"[{k}] = {{", c)
        self.assertIn("[AI_NONE] = { 0 }", c)
        self.assertIn("_Static_assert", c)
        self.assertIn(".hp = 1500", c)
        self.assertIn(".attack_dist = 26.0f", c)

    def test_a_changed_value_reaches_the_c(self):
        d = copy.deepcopy(self.docs)
        d[0]["kinds"]["razor"]["body"]["hp"] = 333
        self.assertIn(".hp = 333", enemies.generate(d)["src/gen/enemies_gen.c"])

    def test_floats_parse_to_the_same_float32(self):
        for v in (26.0, 0.1, 1.0 / 3.0, 150.0, 1e-7, 123456.789, 0.0, 8.0, 3.4e38):
            s = enemies.c_float(v)
            self.assertTrue(s.endswith("f"), s)
            self.assertRegex(s[:-1], r"^-?\d+(\.\d+)?(e[+-]?\d+)?$")
            self.assertTrue("." in s or "e" in s, s)
            f32 = struct.unpack("<f", struct.pack("<f", v))[0]
            self.assertEqual(struct.unpack("<f", struct.pack("<f", float(s[:-1])))[0], f32, s)
        self.assertEqual(enemies.c_float(26.0), "26.0f")
        self.assertEqual(enemies.c_float(0.1), "0.1f")

    def test_runner_knows_the_kind(self):
        from tools import mapgen
        self.assertIs(mapgen.kind_module("enemies"), enemies)
        out = []
        self.assertEqual(mapgen.run(check_only=True, out=out.append), 0, out)


if __name__ == "__main__":
    unittest.main()
