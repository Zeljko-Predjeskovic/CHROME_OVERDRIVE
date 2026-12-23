"""Run room templates (docs/EDITOR_SPEC.md D8-D10, D21-D31): loading, validation (one test per
D10 error and per added rule), code generation and the committed src/gen/rooms_gen.* files."""
import copy, json, os, re, shutil, tempfile, unittest

from tools.mapgen import ROOT, rooms


def base():
    """A valid combat template to break one rule at a time."""
    return {
        "format": 1, "name": "test_room", "types": ["combat"], "tier_min": 0, "tier_max": 4, "weight": 1,
        "hw": 192, "hh": 176,
        "pillars": [{"x": -64, "y": 0}, {"x": 64, "y": 0}],
        "doors": {"yneg": [-112, 0, 112], "ypos": [-112, 0, 112]},
        "props": [{"sprite": "prop_crate_a", "x": -220, "y": 0, "h": 0}],
        "spawns": [{"x": 0, "y": -40}],
        "note": "",
    }


def errors(doc):
    return [i for i in rooms.validate(doc) if i["level"] == "error"]


def warns(doc):
    return [i for i in rooms.validate(doc) if i["level"] == "warn"]


def has(issues, word):
    return any(word in i["msg"] for i in issues)


class Constants(unittest.TestCase):
    def test_constants_come_from_the_c_headers(self):
        c = rooms.consts()
        self.assertEqual(c["RUN_PILLARS_MAX"], 8)
        self.assertEqual(c["RUN_ENTRY_IN_GEN"], 40)
        for k in ("RUN_PILLAR_HALF", "RUN_DOOR_HALF", "RUN_ROOM_HALF_MIN", "RUN_ROOM_HALF_MAX", "RUN_TPL_BODY",
                  "RUN_TPL_GRID", "RUN_TPL_LANE", "RUN_TPL_SPAWN_GAP", "RUN_TPL_DOORS_MAX", "RUN_TPL_PROPS_MAX",
                  "RUN_TPL_SPAWNS_MAX", "RUN_TIER_MAX"):
            self.assertIsInstance(c[k], int, k)

    def test_entry_spot_is_the_one_run_flow_uses(self):
        flow = open(os.path.join(ROOT, "src", "game", "run_flow.h")).read()
        self.assertEqual(int(re.search(r"#define\s+RUN_ENTRY_IN\s+(\d+)", flow).group(1)), rooms.consts()["RUN_ENTRY_IN_GEN"])
        run = open(os.path.join(ROOT, "src", "game", "run_flow.c")).read()
        self.assertIn("p->y = (float)(r->hh - RUN_ENTRY_IN)", run)      # the run start: (0, hh - RUN_ENTRY_IN)

    def test_types_follow_the_room_type_enum(self):
        h = open(os.path.join(ROOT, "src", "run", "runmap.h")).read()
        enum = re.search(r"typedef enum \{([^}]*)\} RoomType;", h).group(1)
        names = [n.strip() for n in enum.replace("\n", " ").split(",") if n.strip()]
        names = [n for n in names if n != "ROOM_TYPE_COUNT"]
        self.assertEqual(["ROOM_" + t.upper() for t in rooms.TYPES], names)


class Validate(unittest.TestCase):
    def test_base_is_valid(self):
        self.assertEqual(errors(base()), [])

    def test_issue_shape(self):
        d = base(); d["hw"] = 100
        for i in rooms.validate(d):
            self.assertEqual(set(i), {"level", "msg", "at"})
            self.assertIn(i["level"], ("error", "warn"))

    # ---- D10 hard errors, one test each
    def test_size_out_of_range(self):
        for hw, hh in ((144, 176), (232, 176), (192, 240), (196, 176), (192, "x")):
            d = base(); d["hw"], d["hh"] = hw, hh
            self.assertTrue(has(errors(d), "size"), (hw, hh))

    def test_pillar_outside_the_arena(self):
        d = base(); d["pillars"][0] = {"x": -184, "y": 0}
        e = errors(d)
        self.assertTrue(has(e, "outside"))
        self.assertEqual([i["at"] for i in e if "outside" in i["msg"]], [[-184, 0]])

    def test_pillars_overlap(self):
        d = base(); d["pillars"][0] = {"x": 40, "y": 10}
        self.assertTrue(has(errors(d), "overlap"))

    def test_pillar_on_the_entry_spot(self):
        d = base(); d["pillars"][0] = {"x": 0, "y": 136}        # (0, hh - RUN_ENTRY_IN): the run start
        self.assertTrue(has(errors(d), "entry"))

    def test_pillar_in_front_of_a_door(self):
        d = base(); d["pillars"][0] = {"x": -112, "y": -96}
        self.assertTrue(has(errors(d), "door lane"))

    def test_door_too_close_to_a_corner(self):
        d = base(); d["doors"]["yneg"] = [-112, 0, 136]
        self.assertTrue(has(errors(d), "corner"))

    def test_not_every_point_reachable(self):
        d = base()
        d["pillars"] = [{"x": 32 * i, "y": 32 * j} for j in (-1, 0, 1) for i in (-1, 0, 1) if (i, j) != (0, 0)]
        d["spawns"] = []
        e = errors(d)
        self.assertTrue(has(e, "unreachable"))
        self.assertEqual([i["at"] for i in e if "unreachable" in i["msg"]][0], [0, 0])

    def test_unknown_sprite(self):
        d = base(); d["props"][0]["sprite"] = "prop_does_not_exist"
        self.assertTrue(has(errors(d), "sprite"))

    def test_unknown_type(self):
        d = base(); d["types"] = ["combat", "casino"]
        self.assertTrue(has(errors(d), "type"))

    # ---- D21-D28 (proposals in EDITOR_SPEC 9)
    def test_format_name_tiers_weight(self):
        for k, v in (("format", 2), ("name", "Bad Name"), ("tier_min", 5), ("weight", 0), ("types", [])):
            d = base(); d[k] = v
            self.assertTrue(errors(d), k)
        d = base(); d["tier_min"], d["tier_max"] = 3, 1
        self.assertTrue(has(errors(d), "tier"))

    def test_limits(self):
        d = base(); d["pillars"] = [{"x": -160 + 40 * i, "y": 0} for i in range(9)]
        self.assertTrue(has(errors(d), "pillars"))
        d = base(); d["props"] = [{"sprite": "prop_crate_a", "x": -220, "y": i, "h": 0} for i in range(17)]
        self.assertTrue(has(errors(d), "props"))
        d = base(); d["spawns"] = [{"x": -80 + 20 * i, "y": -40} for i in range(9)]
        self.assertTrue(has(errors(d), "spawns"))
        d = base(); d["doors"]["yneg"] = [-120, -40, 40, 120, 200, 280]
        self.assertTrue(has(errors(d), "doors"))

    def test_doors_on_a_wall_too_close(self):
        d = base(); d["doors"]["yneg"] = [-112, -64, 112]
        self.assertTrue(has(errors(d), "apart"))

    def test_a_type_needs_its_walls(self):
        d = base(); d["doors"]["ypos"] = []
        self.assertTrue(has(errors(d), "needs a door"))
        d = base(); d["types"] = ["start"]; d["doors"]["ypos"] = []
        self.assertFalse(has(errors(d), "needs a door"))
        d = base(); d["types"] = ["exit"]; d["doors"]["yneg"] = []; d["spawns"] = []
        self.assertFalse(has(errors(d), "needs a door"))

    def test_peaceful_rooms_have_no_pillars(self):
        d = base(); d["types"] = ["shop"]
        self.assertTrue(has(errors(d), "peaceful"))
        d["pillars"] = []
        self.assertEqual(errors(d), [])

    def test_boss_spot_stays_free_in_exit_rooms(self):
        d = base(); d["types"] = ["exit"]; d["spawns"] = []
        d["pillars"] = [{"x": 0, "y": -61}]
        self.assertTrue(has(errors(d), "boss"))

    def test_spawn_rules(self):
        d = base(); d["spawns"] = [{"x": 64, "y": 0}]
        self.assertTrue(has(errors(d), "spawn"))                 # inside a pillar
        d = base(); d["spawns"] = [{"x": 0, "y": -100}]
        self.assertTrue(has(errors(d), "entry"))                 # next to the far door's entry spot
        d = base(); d["spawns"] = [{"x": 300, "y": 0}]
        self.assertTrue(has(errors(d), "spawn"))

    def test_prop_far_outside(self):
        d = base(); d["props"][0]["x"] = -400
        self.assertTrue(has(errors(d), "prop"))

    def test_not_a_document(self):
        self.assertTrue(errors([]))
        self.assertTrue(errors({"format": 1}))
        d = base(); d["pillars"] = [{"x": "a", "y": 0}]
        self.assertTrue(errors(d))

    # ---- warnings
    def test_warnings(self):
        d = base(); d["spawns"] = []
        self.assertTrue(has(warns(d), "spawn"))
        d = base(); d["pillars"] = []
        self.assertTrue(has(warns(d), "open"))
        d = base(); d["pillars"] = []; d["tier_max"] = 2
        self.assertFalse(has(warns(d), "open"))
        d = base(); d["doors"]["ypos"] = [0]
        self.assertTrue(has(warns(d), "few"))
        d = base(); d["props"][0].update(x=0, y=-120)
        self.assertTrue(has(warns(d), "inside"))
        self.assertEqual(errors(d), [])


class Generate(unittest.TestCase):
    def test_output_is_stable_and_sorted(self):
        a, b = base(), base()
        b["name"] = "another_room"
        out1 = rooms.generate([a, b])
        out2 = rooms.generate([b, copy.deepcopy(a)])
        self.assertEqual(out1, out2)
        self.assertEqual(set(out1), {"src/gen/rooms_gen.c", "src/gen/rooms_gen.h"})
        c = out1["src/gen/rooms_gen.c"]
        self.assertLess(c.index('"another_room"'), c.index('"test_room"'))
        self.assertNotRegex(c, r"20\d\d-\d\d-\d\d")
        self.assertIn("#define ROOMS_GEN_COUNT 2", out1["src/gen/rooms_gen.h"])
        self.assertIn("(1u << ROOM_COMBAT)", c)
        self.assertIn("{ -64, 0 }", c)

    def test_empty_table_still_compiles(self):
        out = rooms.generate([])
        self.assertIn("#define ROOMS_GEN_COUNT 0", out["src/gen/rooms_gen.h"])
        self.assertIn("g_room_templates[1]", out["src/gen/rooms_gen.c"])

    def test_load_all_reads_sorted_json(self):
        tmp = tempfile.mkdtemp()
        try:
            for n in ("b_room", "a_room"):
                d = base(); d["name"] = n
                with open(os.path.join(tmp, n + ".json"), "w") as f:
                    json.dump(d, f)
            with open(os.path.join(tmp, "notes.txt"), "w") as f:
                f.write("x")
            self.assertEqual([d["name"] for d in rooms.load_all(tmp)], ["a_room", "b_room"])
        finally:
            shutil.rmtree(tmp)


class Content(unittest.TestCase):
    def test_sample_templates_are_valid_and_cover_every_type(self):
        docs = rooms.load_all()
        self.assertGreaterEqual(len(docs), 10)
        seen = set()
        for d in docs:
            self.assertEqual(errors(d), [], d.get("name"))
            seen.update(d["types"])
            self.assertTrue(d.get("note"), d["name"])
        self.assertEqual(seen, set(rooms.TYPES))

    def test_file_names_match_template_names(self):
        folder = os.path.join(ROOT, "data", "maps", "rooms")
        for f in sorted(os.listdir(folder)):
            if f.endswith(".json"):
                with open(os.path.join(folder, f)) as fh:
                    self.assertEqual(json.load(fh)["name"] + ".json", f)

    def test_generated_files_are_up_to_date(self):
        for path, text in rooms.generate(rooms.load_all()).items():
            with open(os.path.join(ROOT, path)) as f:
                self.assertEqual(f.read(), text, path + " is stale: run make data")


if __name__ == "__main__":
    unittest.main()
