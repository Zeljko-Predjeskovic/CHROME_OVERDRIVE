"""The open city district (docs/CITY_SPEC.md C5-C11, C38, C39): loading, validation (one test per
C11 error, plus the format rules), code generation, dumps and the committed district."""
import copy, json, os, re, shutil, subprocess, sys, tempfile, unittest

from tools.mapgen import ROOT, city


def tiny():
    """A valid 160 x 160 district: a road across, sidewalks on both sides, one building, the cast
    a validator needs (spawn, hideout) and a warp pair into a closed pocket."""
    g = [[" "] * city.TW for _ in range(city.TH)]
    for y in range(10, 30):
        for x in range(2, 60):
            g[y][x] = "."
    for y in range(18, 22):
        for x in range(2, 60):
            g[y][x] = "="
    for x in range(30, 32):
        for y in range(18, 22):
            g[y][x] = "#"
    for y in range(100, 106):                       # the pocket (reached only by the warp)
        for x in range(100, 110):
            g[y][x] = ":"
    for y in range(40, 44):
        for x in range(2, 20):
            g[y][x] = "~"
    T = city.TILE
    c = lambda t: t * T + T // 2
    return {
        "format": 1, "name": "tiny", "title": "TINY", "note": "",
        "ground": ["".join(r) for r in g],
        "buildings": [{"x": 10, "y": 10, "w": 6, "h": 5, "height": 64, "style": 1, "roof": 2, "sign": "neon_sign_a"}],
        "entities": [
            {"id": "hideout_door", "kind": "entrance", "x": c(12), "y": c(15), "dir": 2, "target": "hideout"},
            {"id": "spawn", "kind": "spawn", "x": c(12), "y": c(16), "dir": 2},
            {"id": "vex", "kind": "npc", "x": c(40), "y": c(12), "dir": 2, "sprite": "npc_fixer_s",
             "dialogue": "vex", "faction": "fixers", "hours": [0, 24]},
            {"id": "stairs", "kind": "entrance", "x": c(50), "y": c(25), "dir": 2, "target": "warp:platform"},
            {"id": "platform", "kind": "entrance", "x": c(104), "y": c(102), "dir": 2, "target": "warp:stairs"},
            {"id": "lamp", "kind": "prop", "x": c(20), "y": c(11), "dir": 0, "sprite": "prop_streetlamp"},
        ],
        "lanes": [
            {"kind": "drive", "loop": False, "points": [[c(3), c(19)], [c(58), c(19)]]},
            {"kind": "walk", "loop": True, "points": [[c(3), c(11)], [c(58), c(11)], [c(58), c(27)], [c(3), c(27)]]},
        ],
    }


def errors(doc, **kw):
    return [i for i in city.validate(doc, **kw) if i["level"] == "error"]


def warns(doc, **kw):
    return [i for i in city.validate(doc, **kw) if i["level"] == "warn"]


def has(issues, word):
    return any(word in i["msg"] for i in issues)


def setg(doc, tx, ty, ch):
    row = list(doc["ground"][ty])
    row[tx] = ch
    doc["ground"][ty] = "".join(row)


DLG = {"vex"}           # the dialogue ids the tests pretend exist


class Constants(unittest.TestCase):
    def test_sizes_come_from_city_h(self):
        self.assertEqual((city.TILE, city.TW, city.TH), (16, 160, 160))
        self.assertEqual((city.BLOCKS_MAX, city.ENTS_MAX, city.LANES_MAX, city.LANE_PTS), (160, 192, 48, 16))

    def test_ground_chars_follow_the_enum(self):
        h = open(os.path.join(ROOT, "src", "city", "city.h")).read()
        enum = re.search(r"typedef enum \{([^}]*)\} CityGround;", h).group(1)
        names = [n.strip() for n in enum.replace("\n", " ").split(",") if n.strip() and n.strip() != "CG_COUNT"]
        self.assertEqual(len(names), len(city.GROUND))
        self.assertEqual(names[0], "CG_VOID")
        self.assertEqual(city.GROUND, " =.#:,\"~")

    def test_kinds_follow_the_enum(self):
        h = open(os.path.join(ROOT, "src", "city", "city.h")).read()
        enum = re.search(r"typedef enum \{([^}]*)\} CityEntKind;", h).group(1)
        names = [n.strip() for n in enum.replace("\n", " ").split(",") if n.strip() and n.strip() != "CE_KIND_COUNT"]
        self.assertEqual(["CE_" + k.upper() for k in city.KINDS], names)


class Validate(unittest.TestCase):
    def test_tiny_is_valid(self):
        self.assertEqual(errors(tiny(), dialogues=DLG), [])

    # ---- C11, one test per error
    def test_grid_wrong_height(self):
        d = tiny(); d["ground"].pop()
        self.assertTrue(has(errors(d, dialogues=DLG), "rows"))

    def test_grid_wrong_width(self):
        d = tiny(); d["ground"][5] = d["ground"][5][:-1]
        self.assertTrue(has(errors(d, dialogues=DLG), "row 5"))

    def test_grid_unknown_char(self):
        d = tiny(); setg(d, 3, 3, "X")
        self.assertTrue(has(errors(d, dialogues=DLG), "unknown ground"))

    def test_building_outside_the_map(self):
        d = tiny(); d["buildings"].append({"x": 158, "y": 50, "w": 4, "h": 2, "height": 32, "style": 0, "roof": 0})
        self.assertTrue(has(errors(d, dialogues=DLG), "outside the map"))

    def test_buildings_overlap(self):
        d = tiny(); d["buildings"].append({"x": 15, "y": 12, "w": 3, "h": 3, "height": 32, "style": 0, "roof": 0})
        self.assertTrue(has(errors(d, dialogues=DLG), "overlap"))

    def test_buildings_touching_is_fine(self):
        d = tiny(); d["buildings"].append({"x": 16, "y": 10, "w": 3, "h": 3, "height": 32, "style": 0, "roof": 0})
        self.assertEqual(errors(d, dialogues=DLG), [])

    def test_duplicate_entity_id(self):
        d = tiny(); d["entities"][5]["id"] = "vex"
        self.assertTrue(has(errors(d, dialogues=DLG), "duplicate id"))

    def test_bad_entity_id(self):
        d = tiny(); d["entities"][5]["id"] = "Lamp 1"
        self.assertTrue(has(errors(d, dialogues=DLG), "id"))

    def test_unknown_kind(self):
        d = tiny(); d["entities"][5]["kind"] = "tree"
        self.assertTrue(has(errors(d, dialogues=DLG), "unknown kind"))

    def test_unknown_sprite(self):
        d = tiny(); d["entities"][5]["sprite"] = "prop_does_not_exist"
        self.assertTrue(has(errors(d, dialogues=DLG), "unknown sprite"))

    def test_pending_art_sprite_is_only_a_warning(self):
        d = tiny(); d["entities"][5]["sprite"] = "prop_hydrant"
        known = {s for s in city.sprites() if s != "prop_hydrant"}
        self.assertEqual(errors(d, dialogues=DLG, sprites=known), [])
        self.assertTrue(has(warns(d, dialogues=DLG, sprites=known), "prop_hydrant"))

    def test_unknown_sign(self):
        d = tiny(); d["buildings"][0]["sign"] = "neon_sign_zz"
        self.assertTrue(has(errors(d, dialogues=DLG), "unknown sprite"))

    def test_unknown_dialogue(self):
        d = tiny(); d["entities"][2]["dialogue"] = "nobody"
        self.assertTrue(has(errors(d, dialogues=DLG), "unknown dialogue"))

    def test_no_dialogue_files_skips_the_check_with_a_warning(self):
        d = tiny(); d["entities"][2]["dialogue"] = "nobody"
        self.assertEqual(errors(d, dialogues=set()), [])
        self.assertTrue(has(warns(d, dialogues=set()), "dialogue"))

    def test_entity_on_a_blocked_tile(self):
        d = tiny(); d["entities"][5]["x"] = 12 * 16 + 8; d["entities"][5]["y"] = 12 * 16 + 8   # in the building
        self.assertTrue(has(errors(d, dialogues=DLG), "blocked"))

    def test_entity_on_void(self):
        d = tiny(); d["entities"][5]["x"] = 80 * 16; d["entities"][5]["y"] = 80 * 16
        self.assertTrue(has(errors(d, dialogues=DLG), "blocked"))

    def test_entity_on_water(self):
        d = tiny(); d["entities"][5]["x"] = 5 * 16 + 8; d["entities"][5]["y"] = 41 * 16 + 8
        self.assertTrue(has(errors(d, dialogues=DLG), "blocked"))

    def test_warp_to_missing_entity(self):
        d = tiny(); d["entities"][3]["target"] = "warp:nowhere"
        self.assertTrue(has(errors(d, dialogues=DLG), "missing entity"))

    def test_door_warp_to_missing_entity(self):
        d = tiny(); d["entities"].append({"id": "door1", "kind": "door", "x": 45 * 16 + 8, "y": 12 * 16 + 8, "dir": 2,
                                          "target": "warp:gone", "a": 3})
        self.assertTrue(has(errors(d, dialogues=DLG), "missing entity"))

    def test_no_spawn(self):
        d = tiny(); del d["entities"][1]
        self.assertTrue(has(errors(d, dialogues=DLG), "spawn"))

    def test_two_spawns(self):
        d = tiny(); d["entities"].append(dict(d["entities"][1], id="spawn2"))
        self.assertTrue(has(errors(d, dialogues=DLG), "spawn"))

    def test_no_hideout(self):
        d = tiny(); d["entities"][0]["target"] = "run"
        self.assertTrue(has(errors(d, dialogues=DLG), "hideout"))

    def test_two_hideouts(self):
        d = tiny(); d["entities"].append(dict(d["entities"][0], id="hideout2", x=45 * 16 + 8, y=12 * 16 + 8))
        self.assertTrue(has(errors(d, dialogues=DLG), "hideout"))

    def test_unreachable_npc(self):
        d = tiny()
        for y in range(60, 64):
            for x in range(60, 64):
                setg(d, x, y, ".")
        d["entities"][2]["x"] = 61 * 16 + 8; d["entities"][2]["y"] = 61 * 16 + 8
        self.assertTrue(has(errors(d, dialogues=DLG), "unreachable"))

    def test_unreachable_shard_is_an_error_too(self):
        d = tiny()
        for y in range(60, 64):
            for x in range(60, 64):
                setg(d, x, y, ".")
        d["entities"].append({"id": "shard_01", "kind": "shard", "x": 61 * 16 + 8, "y": 61 * 16 + 8, "dir": 0, "a": 0})
        self.assertTrue(has(errors(d, dialogues=DLG), "unreachable"))

    def test_pocket_behind_a_warp_counts_as_reached(self):
        d = tiny()
        d["entities"].append({"id": "glitchy", "kind": "npc", "x": 107 * 16 + 8, "y": 104 * 16 + 8, "dir": 2,
                              "sprite": "npc_fixer_s", "dialogue": "vex"})
        self.assertEqual(errors(d, dialogues=DLG), [])

    def test_pocket_behind_a_door_counts_as_reached(self):
        d = tiny()
        d["entities"][3] = {"id": "stairs", "kind": "door", "x": 50 * 16 + 8, "y": 25 * 16 + 8, "dir": 2,
                            "target": "warp:platform", "a": 4}
        d["entities"].append({"id": "glitchy", "kind": "npc", "x": 107 * 16 + 8, "y": 104 * 16 + 8, "dir": 2,
                              "sprite": "npc_fixer_s", "dialogue": "vex"})
        self.assertEqual(errors(d, dialogues=DLG), [])

    def test_props_need_not_be_reachable(self):
        d = tiny()
        for y in range(60, 64):
            for x in range(60, 64):
                setg(d, x, y, ".")
        d["entities"][5]["x"] = 61 * 16 + 8; d["entities"][5]["y"] = 61 * 16 + 8
        self.assertEqual(errors(d, dialogues=DLG), [])

    def test_drive_lane_off_road(self):
        d = tiny(); d["lanes"][0]["points"][1] = [58 * 16 + 8, 12 * 16 + 8]
        self.assertTrue(has(errors(d, dialogues=DLG), "off road"))

    def test_drive_lane_over_a_crosswalk_point_is_fine(self):
        d = tiny(); d["lanes"][0]["points"][1] = [30 * 16 + 8, 19 * 16 + 8]
        self.assertEqual(errors(d, dialogues=DLG), [])

    # ---- C10 limits and format
    def test_too_many_buildings(self):
        d = tiny()
        d["buildings"] = [{"x": (i % 40) * 4, "y": 120 + (i // 40) * 4, "w": 2, "h": 2, "height": 32, "style": 0, "roof": 0}
                       for i in range(city.BLOCKS_MAX + 1)]
        self.assertTrue(has(errors(d, dialogues=DLG), "buildings"))

    def test_too_many_entities(self):
        d = tiny()
        for i in range(city.ENTS_MAX):
            d["entities"].append({"id": f"p{i}", "kind": "prop", "x": 3 * 16 + 8, "y": 12 * 16 + 8, "dir": 0,
                                  "sprite": "prop_streetlamp"})
        self.assertTrue(has(errors(d, dialogues=DLG), "entities"))

    def test_too_many_lanes(self):
        d = tiny(); d["lanes"] = [copy.deepcopy(d["lanes"][1]) for _ in range(city.LANES_MAX + 1)]
        self.assertTrue(has(errors(d, dialogues=DLG), "lanes"))

    def test_too_many_lane_points(self):
        d = tiny(); d["lanes"][1]["points"] = [[3 * 16 + 8, 11 * 16 + 8]] * (city.LANE_PTS + 1)
        self.assertTrue(has(errors(d, dialogues=DLG), "points"))

    def test_bad_values(self):
        for path, v, word in ((("buildings", 0, "height"), 300, "height"), (("buildings", 0, "style"), 8, "style"),
                              (("buildings", 0, "roof"), 4, "roof"), (("entities", 2, "dir"), 8, "dir"),
                              (("entities", 2, "hours"), [0, 25], "hours"), (("entities", 2, "faction"), "cops", "faction"),
                              (("entities", 0, "target"), "moon", "target"), (("entities", 2, "flag"), "Bad Flag", "flag"),
                              (("lanes", 0, "kind"), "fly", "kind"), (("format",), 2, "format")):
            d = tiny()
            o = d
            for k in path[:-1]:
                o = o[k]
            o[path[-1]] = v
            self.assertTrue(has(errors(d, dialogues=DLG), word), (path, v))

    def test_vendor_needs_a_vendor_target(self):
        d = tiny()
        d["entities"].append({"id": "mara", "kind": "vendor", "x": 44 * 16 + 8, "y": 12 * 16 + 8, "dir": 2,
                              "sprite": "npc_cyberdoc_s", "target": "vendor:spa"})
        self.assertTrue(has(errors(d, dialogues=DLG), "target"))
        d["entities"][-1]["target"] = "vendor:clinic"
        self.assertEqual(errors(d, dialogues=DLG), [])

    def test_never_raises_on_garbage(self):
        for junk in (None, 3, "x", [], {"format": 1}, {"format": 1, "ground": 5, "buildings": "x", "entities": [1, None],
                                                       "lanes": [{"points": "x"}]}):
            out = city.validate(junk, dialogues=DLG)
            self.assertTrue(any(i["level"] == "error" for i in out))

    def test_issues_have_level_msg_at(self):
        d = tiny(); d["entities"][5]["sprite"] = "nope"
        for i in city.validate(d, dialogues=DLG):
            self.assertEqual(set(i), {"level", "msg", "at"})

    def test_at_is_in_e(self):
        d = tiny(); d["entities"][5]["sprite"] = "nope"
        i = next(i for i in errors(d, dialogues=DLG) if "sprite" in i["msg"])
        self.assertEqual(i["at"], [d["entities"][5]["x"], d["entities"][5]["y"]])
        d = tiny(); setg(d, 3, 7, "X")
        self.assertEqual(errors(d, dialogues=DLG)[0]["at"], [3 * 16, 7 * 16])

    def test_terminal_lore(self):
        d = tiny()
        d["entities"].append({"id": "term_a", "kind": "terminal", "x": 44 * 16 + 8, "y": 12 * 16 + 8, "dir": 2,
                              "a": 2, "b": 40, "lore": 3})
        self.assertEqual(errors(d, dialogues=DLG), [])
        self.assertIn(".lore = 3", city.generate([d])["src/gen/city_gen.c"])
        d["entities"][-1]["lore"] = 40
        self.assertTrue(has(errors(d, dialogues=DLG), "lore"))


class Reach(unittest.TestCase):
    def test_free_matches_the_body_rule(self):
        d = tiny()
        tb = city.tile_blocked(d)
        self.assertTrue(city.free(tb, 3 * 16 + 8, 11 * 16 + 8))
        self.assertFalse(city.free(tb, 4, 11 * 16 + 8))                  # body sticks out of the map
        self.assertFalse(city.free(tb, 16 * 10 - 4, 12 * 16 + 8))        # 4 E in front of the building: body inside
        self.assertTrue(city.free(tb, 16 * 10 - 16, 12 * 16 + 8))


class Generate(unittest.TestCase):
    def test_two_files_and_stable(self):
        a = city.generate([tiny()])
        b = city.generate([tiny()])
        self.assertEqual(set(a), {"src/gen/city_gen.c", "src/gen/city_gen.h"})
        self.assertEqual(a, b)

    def test_content(self):
        c = city.generate([tiny()])["src/gen/city_gen.c"]
        self.assertIn("g_city_maps[1]", c)
        self.assertIn("g_city_map_count = 1", c)
        self.assertIn('.id = "hideout_door"', c)
        self.assertIn("CT_HIDEOUT", c)
        self.assertIn('.target_id = "platform"', c)
        self.assertIn("FAC_FIXERS", c)
        self.assertIn('.sign = "neon_sign_a"', c)
        self.assertEqual(c.count("\\1\\1\\1"), c.count("\\1\\1\\1"))
        rows = re.findall(r'^\s*"((?:\\[0-7])+)",?$', c, re.M)
        self.assertEqual(len(rows), city.TH)
        self.assertTrue(all(len(r) == 2 * city.TW for r in rows))
        self.assertIn("\\2" * 4, rows[10])                                # sidewalk row
        self.assertIn("\\1" * 4, rows[18])                                # road row

    def test_neon_row_comes_first(self):
        a = tiny(); a["name"] = "aaa"
        b = tiny(); b["name"] = "neon_row"
        c = city.generate([a, b])["src/gen/city_gen.c"]
        self.assertLess(c.index("k_city_neon_row"), c.index("k_city_aaa"))
        self.assertIn("&k_city_neon_row, &k_city_aaa", c)

    def test_empty_table(self):
        c = city.generate([])["src/gen/city_gen.c"]
        self.assertIn("g_city_map_count = 0", c)

    def test_invalid_docs_are_left_out(self):
        d = tiny(); d["ground"].pop()
        c = city.generate([d])["src/gen/city_gen.c"]
        self.assertIn("g_city_map_count = 0", c)


class Dumps(unittest.TestCase):
    def test_round_trip_and_layout(self):
        d = tiny()
        s = city.dumps(d)
        self.assertEqual(json.loads(s), d)
        lines = s.split("\n")
        self.assertEqual(sum(1 for l in lines if l.startswith('    "') and len(l) > city.TW), city.TH)
        self.assertEqual(sum(1 for l in lines if '"kind": "' in l and '"id"' in l), len(d["entities"]))
        self.assertEqual(city.dumps(json.loads(s)), s)

    def test_committed_district_is_in_dumps_layout(self):
        path = os.path.join(city.CITY_DIR, "neon_row.json")
        text = open(path).read()
        self.assertEqual(city.dumps(json.loads(text)), text)


class Repo(unittest.TestCase):
    def test_load_all_sorted(self):
        with tempfile.TemporaryDirectory() as t:
            for n in ("b", "a"):
                with open(os.path.join(t, n + ".json"), "w") as f:
                    json.dump(dict(tiny(), name=n), f)
            self.assertEqual([d["name"] for d in city.load_all(t)], ["a", "b"])

    def test_neon_row_is_valid_and_has_the_c39_ids(self):
        docs = city.load_all()
        self.assertEqual([d["name"] for d in docs], ["neon_row"])
        d = docs[0]
        self.assertEqual(errors(d), [])
        ids = {e["id"]: e for e in d["entities"]}
        for k in ("hideout_door", "spawn", "board_plaza", "alley_gate", "scrapyard_gate", "warehouse_dock", "tower_lobby",
                  "metro_stairs", "metro_platform", "roof_door", "roof_glitch",
                  "vex", "rook", "glitch", "unit7", "han", "mara", "brick", "moth"):
            self.assertIn(k, ids, k)
        self.assertEqual(sum(1 for e in d["entities"] if e["kind"] == "terminal"), 4)
        self.assertEqual(sum(1 for e in d["entities"] if e["kind"] == "camera"), 5)
        self.assertEqual(sorted(e["id"] for e in d["entities"] if e["kind"] == "shard"), [f"shard_{i:02d}" for i in range(1, 13)])
        self.assertTrue(all(e["id"].startswith("term_") for e in d["entities"] if e["kind"] == "terminal"))
        self.assertTrue(all(e["id"].startswith("cam_") for e in d["entities"] if e["kind"] == "camera"))
        self.assertTrue(60 <= len(d["buildings"]) <= 120, len(d["buildings"]))
        self.assertEqual((ids["alley_gate"]["target"], ids["alley_gate"]["a"]), ("run", 1))
        self.assertEqual((ids["scrapyard_gate"]["target"], ids["scrapyard_gate"]["a"]), ("run", 3))
        self.assertEqual((ids["warehouse_dock"]["target"], ids["warehouse_dock"]["a"]), ("infil", 0))
        self.assertEqual((ids["tower_lobby"]["target"], ids["tower_lobby"]["a"], ids["tower_lobby"]["flag"]), ("infil", 2, "tower_pass"))
        self.assertEqual(ids["metro_stairs"]["target"], "warp:metro_platform")
        self.assertEqual((ids["roof_door"]["kind"], ids["roof_door"]["target"]), ("door", "warp:roof_glitch"))
        for v, t in (("mara", "clinic"), ("brick", "weapons"), ("moth", "blackmarket")):
            self.assertEqual((ids[v]["kind"], ids[v]["target"], ids[v]["dialogue"]), ("vendor", "vendor:" + t, v))
        for n in ("vex", "rook", "glitch", "unit7", "han"):
            self.assertEqual((ids[n]["kind"], ids[n]["dialogue"]), ("npc", n))
        self.assertEqual(ids["unit7"]["hours"], [20, 6])
        self.assertEqual(ids["moth"]["hours"], [20, 6])
        sx, sy = ids["spawn"]["x"], ids["spawn"]["y"]
        hx, hy = ids["hideout_door"]["x"], ids["hideout_door"]["y"]
        self.assertLess(abs(sx - hx) + abs(sy - hy), 48)                  # C1: right outside the hideout

    def test_author_script_reproduces_the_json(self):
        with tempfile.TemporaryDirectory() as t:
            out = os.path.join(t, "n.json")
            subprocess.run([sys.executable, os.path.join(ROOT, "tools", "city_author.py"), out], check=True, cwd=ROOT)
            self.assertEqual(open(out).read(), open(os.path.join(city.CITY_DIR, "neon_row.json")).read())

    def test_generated_files_are_current(self):
        files = city.generate(city.load_all())
        for path, text in files.items():
            self.assertEqual(open(os.path.join(ROOT, path)).read(), text, path)

    def test_runner_knows_the_kind(self):
        from tools import mapgen
        self.assertIn("city", mapgen.KINDS)


if __name__ == "__main__":
    unittest.main()
