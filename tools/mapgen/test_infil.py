"""Hand-drawn infiltration levels (docs/EDITOR_SPEC.md D11-D13, D41-D46): load, validate, generate.
One test per D13 hard error, plus the codegen contract and the committed files."""
import copy, json, math, os, tempfile, unittest
from unittest import mock

from tools.mapgen import infil, ROOT

W, H = 48, 40


def base_doc():
    """A small valid level: open hall with an inner wall, codes + data, one guard, one camera."""
    rows = []
    for y in range(H):
        r = []
        for x in range(W):
            r.append("#" if x in (0, W - 1) or y in (0, H - 1) else ".")
        rows.append(r)
    for y in range(1, 30):                 # inner wall at x = 20, gap below row 29
        rows[y][20] = "#"
    rows[37][45] = "E"
    for x in range(10, 16):                # a dark strip
        rows[20][x] = ","
    return {
        "format": 1, "name": "unit_hall", "levels": [0, 1], "missions": ["codes", "data"], "weight": 2,
        "tiles": ["".join(r) for r in rows],
        "start": [2, 2],
        "guards": [{"kind": "punk", "at": [30, 10], "route": [[30, 10], [40, 10], [40, 20]]},
                   {"kind": "gunslinger", "at": [10, 30], "route": [[10, 30], [16, 30]]}],
        "cams": [{"at": [21, 5], "dir": 0}],
        "objectives": [{"kind": "terminal", "at": [10, 12]}, {"kind": "terminal", "at": [30, 30]},
                       {"kind": "terminal", "at": [40, 4]}, {"kind": "vault", "at": [44, 30]},
                       {"kind": "server", "at": [26, 20]}, {"kind": "cache", "at": [4, 34]}],
        "note": "",
    }


def set_tile(doc, x, y, ch):
    r = list(doc["tiles"][y])
    r[x] = ch
    doc["tiles"][y] = "".join(r)


def errors(doc):
    return [i for i in infil.validate(doc) if i["level"] == "error"]


class Validate(unittest.TestCase):
    def assertError(self, doc, key, at=None):
        errs = errors(doc)
        hit = [e for e in errs if key in e["msg"]]
        self.assertTrue(hit, f"no error with {key!r}: {errs}")
        if at is not None:
            self.assertIn(list(at), [e["at"] for e in hit])

    def test_base_doc_is_valid(self):
        self.assertEqual(errors(base_doc()), [])

    def test_issue_shape(self):
        d = base_doc()
        set_tile(d, 0, 5, ".")
        for i in infil.validate(d):
            self.assertEqual(set(i), {"level", "msg", "at"})
            self.assertIn(i["level"], ("error", "warn"))
            self.assertTrue(i["at"] is None or (isinstance(i["at"], list) and len(i["at"]) == 2))

    # ---- D13: one test per hard error
    def test_wrong_grid_height(self):
        d = base_doc()
        d["tiles"] = d["tiles"][:-1]
        self.assertError(d, "grid")

    def test_wrong_grid_width(self):
        d = base_doc()
        d["tiles"][7] = d["tiles"][7] + "#"
        self.assertError(d, "grid", [48, 7])

    def test_unknown_character(self):
        d = base_doc()
        set_tile(d, 5, 6, "x")
        self.assertError(d, "unknown character", [5, 6])

    def test_border_not_wall(self):
        d = base_doc()
        set_tile(d, 0, 5, ".")
        self.assertError(d, "border", [0, 5])

    def test_no_exit(self):
        d = base_doc()
        set_tile(d, 45, 37, ".")
        self.assertError(d, "no exit")

    def test_more_than_one_exit(self):
        d = base_doc()
        set_tile(d, 40, 37, "E")
        self.assertError(d, "more than one exit", [40, 37])

    def test_start_not_reachable(self):
        d = base_doc()
        set_tile(d, 2, 2, "#")
        self.assertError(d, "start", [2, 2])

    def test_exit_not_reachable(self):
        d = base_doc()
        for y in range(34, 39):            # wall the exit in
            set_tile(d, 43, y, "#")
        for x in range(43, 47):
            set_tile(d, x, 34, "#")
        self.assertError(d, "exit", [45, 37])

    def test_exit_behind_a_door_is_reachable(self):
        d = base_doc()
        for y in range(34, 39):
            set_tile(d, 43, y, "#")
        for x in range(43, 47):
            set_tile(d, x, 34, "#")
        set_tile(d, 43, 36, "D")
        d["objectives"].append({"kind": "keycard", "at": [6, 6]})
        self.assertEqual([e for e in errors(d) if "reach" in e["msg"]], [])

    def test_objective_not_reachable(self):
        d = base_doc()
        for x, y in ((9, 11), (10, 11), (11, 11), (9, 12), (11, 12), (9, 13), (10, 13), (11, 13)):
            set_tile(d, x, y, "#")
        self.assertError(d, "objective", [10, 12])

    def test_guard_waypoint_not_reachable(self):
        d = base_doc()
        d["guards"][0]["route"].append([20, 10])     # inside the inner wall
        self.assertError(d, "waypoint", [20, 10])

    def test_codes_needs_three_terminals_and_a_vault(self):
        d = base_doc()
        d["objectives"] = [o for o in d["objectives"] if o["at"] != [40, 4]]
        self.assertError(d, "codes")
        d = base_doc()
        d["objectives"] = [o for o in d["objectives"] if o["kind"] != "vault"]
        self.assertError(d, "codes")

    def test_rescue_needs_one_hostage(self):
        d = base_doc()
        d["missions"] = ["rescue"]
        self.assertError(d, "rescue")
        d["objectives"].append({"kind": "hostage", "at": [35, 35]})
        self.assertEqual([e for e in errors(d) if "rescue" in e["msg"]], [])
        d["objectives"].append({"kind": "hostage", "at": [30, 25]})
        self.assertError(d, "rescue")

    def test_data_needs_one_server(self):
        d = base_doc()
        d["objectives"] = [o for o in d["objectives"] if o["kind"] != "server"]
        self.assertError(d, "data")

    def test_one_cache(self):
        d = base_doc()
        d["objectives"] = [o for o in d["objectives"] if o["kind"] != "cache"]
        self.assertError(d, "cache")

    def test_keycard_exactly_when_there_is_a_door(self):
        d = base_doc()
        set_tile(d, 20, 29, "D")
        self.assertError(d, "keycard")
        d["objectives"].append({"kind": "keycard", "at": [6, 6]})
        self.assertEqual([e for e in errors(d) if "keycard" in e["msg"]], [])
        d = base_doc()
        d["objectives"].append({"kind": "keycard", "at": [6, 6]})
        self.assertError(d, "keycard")

    def test_too_many_guards(self):
        d = base_doc()
        d["guards"] = [{"kind": "punk", "at": [30 + i % 10, 12 + i // 10], "route": []} for i in range(13)]
        self.assertError(d, "guards")

    def test_too_many_cameras(self):
        d = base_doc()
        d["cams"] = [{"at": [21, 1 + i], "dir": 0} for i in range(9)]
        self.assertError(d, "cameras")

    def test_too_many_objectives(self):
        d = base_doc()
        d["missions"] = ["codes", "data", "rescue"]
        d["objectives"] += [{"kind": "hostage", "at": [35, 35]}, {"kind": "hostage", "at": [36, 35]},
                            {"kind": "terminal", "at": [37, 35]}]
        self.assertError(d, "objectives")

    def test_too_many_waypoints(self):
        d = base_doc()
        d["guards"][0]["route"] = [[30 + i, 10] for i in range(9)]
        self.assertError(d, "waypoints")

    def test_camera_not_next_to_a_wall(self):
        d = base_doc()
        d["cams"][0]["at"] = [25, 15]
        self.assertError(d, "camera", [25, 15])

    def test_camera_on_a_wall(self):
        d = base_doc()
        d["cams"][0]["at"] = [20, 5]
        self.assertError(d, "camera", [20, 5])

    def test_guard_on_a_wall(self):
        d = base_doc()
        d["guards"][0]["at"] = [20, 12]
        self.assertError(d, "guard", [20, 12])

    # ---- format errors (the document itself)
    def test_format_errors(self):
        for key, bad in (("format", 2), ("name", "Bad-Name"), ("levels", [3]), ("levels", []),
                         ("missions", ["heist"]), ("weight", 0), ("start", "x")):
            d = base_doc()
            d[key] = bad
            self.assertTrue(errors(d), key)
        d = base_doc()
        d["guards"][0]["kind"] = "drone"
        self.assertError(d, "kind")
        d = base_doc()
        d["objectives"][0]["kind"] = "bomb"
        self.assertError(d, "kind")

    def test_validate_never_raises_on_junk(self):
        for junk in (None, [], "x", {}, {"tiles": 5}, {"tiles": [1, 2]}, {"guards": [5]}, {"cams": [{"at": 5}]},
                     dict(base_doc(), guards=[{"kind": "punk", "at": [1], "route": [[1, 2, 3]]}])):
            self.assertTrue(errors(junk))

    # ---- warnings (D42-D45 proposals)
    def test_warns_when_a_camera_sees_the_start(self):
        d = base_doc()
        d["cams"] = [{"at": [1, 8], "dir": 300}]
        self.assertEqual(errors(d), [])
        self.assertTrue([i for i in infil.validate(d) if i["level"] == "warn" and "start" in i["msg"]])

    def test_warns_when_a_patrol_sees_the_start(self):
        d = base_doc()
        d["guards"][0]["route"] = [[10, 2], [10, 8]]
        d["guards"][0]["at"] = [10, 2]
        self.assertTrue([i for i in infil.validate(d) if i["level"] == "warn" and "start" in i["msg"]])

    def test_warns_when_the_keycard_lies_behind_its_door(self):
        d = base_doc()
        for y in range(34, 39):
            set_tile(d, 43, y, "#")
        for x in range(43, 47):
            set_tile(d, x, 34, "#")
        set_tile(d, 43, 36, "D")
        d["objectives"].append({"kind": "keycard", "at": [45, 35]})
        self.assertTrue([i for i in infil.validate(d) if i["level"] == "warn" and "keycard" in i["msg"]])

    def test_warns_when_objectives_are_too_close(self):
        d = base_doc()
        d["objectives"][1]["at"] = [11, 12]
        self.assertTrue([i for i in infil.validate(d) if i["level"] == "warn" and "close" in i["msg"]])


class Geometry(unittest.TestCase):
    def test_tile_center_matches_st_tile_center(self):
        self.assertEqual(infil.tile_center(3, 5), (56.0, 88.0))

    def test_camera_hangs_on_the_wall_face_like_the_generator(self):
        d = base_doc()
        # wall west of (21,5): facing +x, 2 E in front of the face, centred on the tile in y
        self.assertEqual(infil.camera_spawn(d["tiles"], 21, 5, 0), (21 * 16 + 2.0, 88.0, 0.0))
        # wall east of (19,5): facing -x
        x, y, b = infil.camera_spawn(d["tiles"], 19, 5, 180)
        self.assertEqual((x, y), (20 * 16 - 2.0, 88.0))
        self.assertAlmostEqual(b, math.pi, places=6)
        # top border above (5,1): facing +y
        x, y, b = infil.camera_spawn(d["tiles"], 5, 1, 90)
        self.assertEqual((x, y), (88.0, 16 + 2.0))
        self.assertAlmostEqual(b, math.pi / 2, places=6)
        # bottom border below (5,38): facing -y = 270 deg = -90
        x, y, b = infil.camera_spawn(d["tiles"], 5, 38, 270)
        self.assertEqual((x, y), (88.0, 39 * 16 - 2.0))
        self.assertAlmostEqual(b, -math.pi / 2, places=6)
        # a corner (21,1): walls west and north; 45 deg picks the first of the equal ones (west)
        x, y, b = infil.camera_spawn(d["tiles"], 21, 1, 45)
        self.assertEqual((x, y), (21 * 16 + 2.0, 24.0))
        self.assertAlmostEqual(b, math.pi / 4, places=6)
        # in the corner, looking mostly down: the north wall
        x, y, b = infil.camera_spawn(d["tiles"], 21, 1, 80)
        self.assertEqual((x, y), (21 * 16 + 8.0, 16 + 2.0))

    def test_los_blocks_on_walls_and_doors(self):
        d = base_doc()
        g = infil.grid(d["tiles"])
        self.assertFalse(infil.los(g, 300, 100, 360, 100))
        self.assertTrue(infil.los(g, 300, 520, 360, 520))
        set_tile(d, 20, 33, "D")
        self.assertFalse(infil.los(infil.grid(d["tiles"]), 300, 536, 360, 536))


class Generate(unittest.TestCase):
    def test_empty_table(self):
        out = infil.generate([])
        self.assertEqual(set(out), {"src/gen/infil_gen.c", "src/gen/infil_gen.h"})
        self.assertIn("st_tpl_gen_count = 0", out["src/gen/infil_gen.c"])
        self.assertIn("st_tpl_gen_count", out["src/gen/infil_gen.h"])

    def test_one_template_holds_rows_and_spawns_in_e(self):
        c = infil.generate([base_doc()])["src/gen/infil_gen.c"]
        self.assertIn('"unit_hall"', c)
        self.assertIn("st_tpl_gen_count = 1", c)
        self.assertIn(json.dumps(base_doc()["tiles"][1]), c)
        self.assertIn(".levels = 0x03", c)
        self.assertIn(".missions = 0x05", c)                    # codes | data
        self.assertIn(".weight = 2", c)
        self.assertIn(".start_x = 40.0f, .start_y = 40.0f", c)
        self.assertIn(".exit_x = 728.0f, .exit_y = 600.0f", c)
        self.assertIn("AI_GUNSLINGER", c)
        self.assertIn("{.x = 338.0f, .y = 88.0f, .base = 0.0f}", c)
        self.assertIn("{OBJ_VAULT, 712.0f, 488.0f}", c)
        self.assertIn(".wx = {488.0f, 648.0f, 648.0f}", c)

    def test_route_less_guard_stands_on_its_spot(self):
        d = base_doc()
        d["guards"] = [{"kind": "punk", "at": [30, 10], "route": []}]
        c = infil.generate([d])["src/gen/infil_gen.c"]
        self.assertIn(".nwp = 1, .wx = {488.0f}, .wy = {168.0f}", c)

    def test_output_is_stable_and_sorted(self):
        a, b = base_doc(), base_doc()
        b["name"] = "a_first"
        o1 = infil.generate([a, b])
        o2 = infil.generate([copy.deepcopy(b), copy.deepcopy(a)])
        self.assertEqual(o1, o2)
        c = o1["src/gen/infil_gen.c"]
        self.assertLess(c.index('"a_first"'), c.index('"unit_hall"'))

    def test_invalid_docs_are_left_out_not_crashed_on(self):
        d = base_doc()
        d["tiles"] = d["tiles"][:3]
        self.assertIn("st_tpl_gen_count = 0", infil.generate([d, None])["src/gen/infil_gen.c"])

    def test_load_all_reads_sorted_json(self):
        with tempfile.TemporaryDirectory() as t:
            for n in ("b", "a"):
                d = base_doc()
                d["name"] = n
                with open(os.path.join(t, n + ".json"), "w") as f:
                    json.dump(d, f)
            open(os.path.join(t, "notes.txt"), "w").close()
            with mock.patch.object(infil, "INFIL_DIR", t):
                self.assertEqual([d["name"] for d in infil.load_all()], ["a", "b"])


class RepoContent(unittest.TestCase):
    def test_every_level_in_data_is_valid(self):
        docs = infil.load_all()
        self.assertGreaterEqual(len(docs), 6)
        for d in docs:
            self.assertEqual(errors(d), [], d.get("name"))

    def test_levels_and_missions_are_covered(self):
        docs = [d for d in infil.load_all() if not d["name"].startswith("gen_")]
        self.assertGreaterEqual(len(docs), 4)
        self.assertEqual(set(l for d in docs for l in d["levels"]), {0, 1, 2})
        self.assertEqual(set(m for d in docs for m in d["missions"]), {"codes", "rescue", "data"})
        self.assertTrue(any("D" in "".join(d["tiles"]) for d in docs))
        self.assertTrue(any("," in "".join(d["tiles"]) for d in docs))

    def test_committed_generated_files_are_up_to_date(self):
        for path, text in infil.generate(infil.load_all()).items():
            with open(os.path.join(ROOT, path)) as f:
                self.assertEqual(f.read(), text, f"{path} is stale: run make data")


if __name__ == "__main__":
    unittest.main()


class DumpsRoundTrip(unittest.TestCase):
    """D101 (merge): the editor saves through infil.dumps; every committed level must come back
    byte for byte, so a save in the editor only shows the real change in git."""

    def test_every_committed_level_round_trips(self):
        import glob, json, os
        from tools.mapgen import infil, DATA
        files = sorted(glob.glob(os.path.join(DATA, "maps", "infil", "*.json")))
        self.assertTrue(files)
        for p in files:
            text = open(p, encoding="utf-8").read()
            self.assertEqual(infil.dumps(json.loads(text)), text, os.path.basename(p))
