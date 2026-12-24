"""WORKSHOP server (docs/EDITOR_SPEC.md section 5): every route against a temp repo, traversal
refusal and the write limits. The server runs on a free port in a thread."""
import http.client, json, os, shutil, tempfile, threading, types, unittest
import numpy as np
from tools.pixgen.png import write_png, read_png
from tools.pixgen.palette import P, PALETTE
from tools.editor import server

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
HEADERS = ("src/run/runmap.h", "src/stealth/stealth.h", "src/stealth/stealth.c", "src/combat/ai.h", "src/combat/ai_kind.h",
           "src/city/city.h", "src/city/world.h")

SCHEMA = {
    "type": "object", "required": ["punk"],
    "properties": {
        "punk": {"type": "object", "title": "Punk", "properties": {
            "hp": {"type": "integer", "minimum": 1, "maximum": 999, "description": "hit points"},
            "speed": {"type": "number", "minimum": 0}}},
    },
}


CITY = {"format": 1, "name": "neon_row", "ground": [" " * 160] * 160, "buildings": [],
        "entities": [{"id": "spawn", "kind": "spawn", "x": 40, "y": 40, "dir": 2},
                     {"id": "vex", "kind": "npc", "x": 80, "y": 40, "dir": 2, "sprite": "npc_fixer_s", "dialogue": "vex",
                      "faction": "fixers", "flag": "!vex_gone"},
                     {"id": "warehouse_dock", "kind": "entrance", "x": 120, "y": 40, "dir": 2, "target": "infil", "a": 0, "b": 0}],
        "lanes": []}
VEX = {"format": 1, "id": "vex", "speaker": "VEX", "start": ["greet"],
       "nodes": {"greet": {"text": "Hi", "if": ["flag:met_vex"], "do": ["flag:+talked"],
                           "choices": [{"text": "Bye", "goto": "end", "if": ["!flag:shy"], "do": ["job:accept:dock_codes"]}]}}}
JOBS = {"format": 1, "jobs": [{"id": "dock_codes", "title": "DOCK CODES", "giver": "npc:vex", "kind": "infil", "level": 0,
                               "mission": "codes", "at": "warehouse_dock", "brief": "x",
                               "reward": {"data": 1, "credits": 0, "rep": {}, "flag": "dock_done"}, "if": ["!flag:hot"]},
                              {"id": "tower", "title": "TOWER", "giver": "board", "kind": "run", "tier": 1, "at": "x", "brief": "y",
                               "reward": {}}]}


def strip(colour, frames, cw, ch):
    img = np.zeros((ch, cw * frames, 4), dtype=np.uint8)
    for k in range(frames):
        img[ch // 4:ch - 2, k * cw + cw // 4:k * cw + cw * 3 // 4, :3] = colour
        img[ch // 4:ch - 2, k * cw + cw // 4:k * cw + cw * 3 // 4, 3] = 255
    return img


def png_bytes(img):
    fd, p = tempfile.mkstemp(suffix=".png")
    os.close(fd)
    write_png(p, img)
    with open(p, "rb") as f:
        data = f.read()
    os.remove(p)
    return data


def make_repo(root):
    for h in HEADERS:
        os.makedirs(os.path.dirname(os.path.join(root, h)), exist_ok=True)
        shutil.copy(os.path.join(REPO, h), os.path.join(root, h))

    def put(rel, img):
        p = os.path.join(root, "assets", rel)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        write_png(p, img)

    put("fix/player/player_idle_s.png", strip(P["blue1"], 4, 64, 64))
    put("hand/player/player_idle_s.png", strip(P["pink2"], 4, 64, 64))
    put("fix/player/player_run_s.png", strip(P["blue1"], 3, 64, 64))       # spec says 6 frames
    put("fix/prop/prop_crate_a.png", strip(P["warm2"], 1, 32, 32))
    put("src/prop/prop_big_thing.png", strip(P["warm2"], 1, 300, 200))
    put("hand/prop/prop_hand_only.png", strip(P["warm2"], 1, 32, 32))
    tex = np.zeros((64, 64, 4), dtype=np.uint8)
    tex[..., 3] = 255
    tex[:, :32, :3] = P["night0"]
    tex[:, 32:, :3] = P["metal4"]                                           # hard wrap-around edge
    put("fix/world/tex_floor_test.png", tex)
    gaudy = strip(P["blue1"], 1, 32, 32)
    gaudy[0, 0] = (255, 50, 64, 255)                                       # a reserved signal colour
    put("fix/prop/prop_gaudy.png", gaudy)
    anchors = {"cell": 64, "player_idle": {"s": [{"gun": [30, 30]} for _ in range(4)]},
               "player_run": {"s": [{"gun": [99, 30]} for _ in range(2)]}}
    with open(os.path.join(root, "assets/fix/player/player_anchors.json"), "w") as f:
        json.dump(anchors, f)

    os.makedirs(os.path.join(root, "data/maps/rooms"))
    os.makedirs(os.path.join(root, "data/maps/infil"))
    with open(os.path.join(root, "data/maps/rooms/yard.json"), "w") as f:
        json.dump({"format": 1, "name": "yard", "hw": 192, "hh": 176}, f)
    with open(os.path.join(root, "data/enemies.json"), "w") as f:
        json.dump({"punk": {"hp": 60, "speed": 1.5}}, f)
    with open(os.path.join(root, "data/enemies.schema.json"), "w") as f:
        json.dump(SCHEMA, f)
    with open(os.path.join(root, "Makefile"), "w") as f:
        f.write(".PHONY: data assets\ndata:\n\t@echo DATA-RAN\nassets:\n\t@echo ASSETS-BROKE; exit 3\n")
    with open(os.path.join(root, "secret.txt"), "w") as f:
        f.write("outside")
    # the open city (CITY_SPEC C6-C17, C32)
    for rel, doc in (("data/city/neon_row.json", CITY), ("data/dialogue/vex.json", VEX), ("data/dialogue/han.json", {"id": "han", "nodes": {}}),
                     ("data/jobs.json", JOBS), ("data/lore.json", {"format": 1, "lore": ["one", "two"]})):
        os.makedirs(os.path.dirname(os.path.join(root, rel)), exist_ok=True)
        with open(os.path.join(root, rel), "w") as f:
            json.dump(doc, f, indent=2)


def fake_rooms():
    def validate(doc):
        out = []
        if not isinstance(doc.get("hw"), int):
            out.append({"level": "error", "msg": "hw missing", "at": None})
        return out
    return types.SimpleNamespace(validate=validate)


def kind_module(kind):
    return fake_rooms() if kind == "rooms" else None       # infil "not written yet"


class ServerTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.root = tempfile.mkdtemp()
        make_repo(cls.root)
        cls.httpd = server.make_server(cls.root, port=0, kind_module=kind_module)
        cls.port = cls.httpd.server_address[1]
        cls.thread = threading.Thread(target=cls.httpd.serve_forever, daemon=True)
        cls.thread.start()

    @classmethod
    def tearDownClass(cls):
        cls.httpd.shutdown()
        cls.httpd.server_close()
        shutil.rmtree(cls.root)

    def req(self, method, path, body=None, ctype=None, headers=None):
        c = http.client.HTTPConnection("127.0.0.1", self.port, timeout=30)
        h = dict(headers or {})
        if body is not None and not isinstance(body, bytes):
            body = json.dumps(body).encode()
            ctype = ctype or "application/json"
        if ctype:
            h["Content-Type"] = ctype
        c.request(method, path, body=body, headers=h)
        r = c.getresponse()
        data = r.read()
        c.close()
        return r.status, data, r

    def json(self, method, path, body=None, status=200, **kw):
        st, data, _ = self.req(method, path, body, **kw)
        self.assertEqual(st, status, data)
        return json.loads(data) if data else None

    # ------------------------------------------------------------ static + meta
    def test_index_and_static_files(self):
        st, data, r = self.req("GET", "/")
        self.assertEqual(st, 200)
        self.assertIn(b"WORKSHOP", data)
        self.assertIn("text/html", r.getheader("Content-Type"))
        st, _, r = self.req("GET", "/js/api.js")
        self.assertEqual(st, 200)
        self.assertIn("javascript", r.getheader("Content-Type"))

    def test_meta(self):
        m = self.json("GET", "/api/meta")
        self.assertEqual(m["room_types"], ["start", "combat", "shop", "elite", "exit", "clinic", "weapons", "blackmarket"])
        self.assertEqual(m["infil_missions"], ["codes", "rescue", "data"])
        self.assertEqual(m["objective_kinds"], ["terminal", "vault", "hostage", "server", "keycard", "cache"])
        self.assertEqual(m["guard_kinds"], ["punk", "gunslinger"])
        self.assertEqual(m["ai_kinds"], ["punk", "gunslinger", "drone", "razor", "swarm", "boss", "enforcer"])
        self.assertEqual(m["props"], ["prop_big_thing", "prop_crate_a", "prop_gaudy", "prop_hand_only"])
        self.assertEqual(len(m["palette"]), len(PALETTE))
        self.assertEqual(m["palette"][0], "#%02x%02x%02x" % PALETTE[0])
        L = m["limits"]
        for k in ("run_pillars_max", "run_room_half_min", "run_room_half_max", "run_door_half", "run_pillar_half",
                  "run_entry_in", "st_tw", "st_th", "st_tile", "st_guards_max", "st_cams_max", "st_obj_max",
                  "st_waypts", "guard_view_range", "guard_view_half_deg", "cam_view_range", "cam_view_half_deg"):
            self.assertIn(k, L)
            self.assertIsInstance(L[k], int, k)
        self.assertEqual((L["st_tw"], L["st_th"], L["st_tile"]), (48, 40, 16))
        self.assertEqual((L["run_room_half_min"], L["run_room_half_max"], L["run_entry_in"]), (150, 230, 40))
        self.assertEqual((L["guard_view_range"], L["guard_view_half_deg"]), (130, 35))
        self.assertEqual((L["cam_view_range"], L["cam_view_half_deg"]), (150, 25))

    def test_limits_follow_the_headers(self):
        p = os.path.join(self.root, "src/run/runmap.h")
        old = open(p).read()
        try:
            with open(p, "w") as f:
                f.write(old.replace("#define RUN_PILLARS_MAX  2", "#define RUN_PILLARS_MAX  8"))
            self.assertEqual(self.json("GET", "/api/meta")["limits"]["run_pillars_max"], 8)
        finally:
            with open(p, "w") as f:
                f.write(old)

    # ------------------------------------------------------------ assets
    def assets(self):
        return {a["path"]: a for a in self.json("GET", "/api/assets")}

    def test_asset_list_layers_cells_and_override(self):
        a = self.assets()
        idle = a["hand/player/player_idle_s.png"]
        self.assertEqual(idle["layer"], "hand")
        self.assertTrue(idle["overridden"])
        self.assertEqual((idle["w"], idle["h"], idle["cell_w"], idle["cell_h"], idle["frames"]), (256, 64, 64, 64, 4))
        self.assertEqual(idle["group"], "player")
        self.assertEqual(idle["name"], "player_idle_s")
        self.assertEqual(idle["rel"], "player/player_idle_s.png")
        self.assertNotIn("fix/player/player_idle_s.png", a)             # one entry per image: the winner
        self.assertEqual(idle["anchors"][0]["gun"], [30, 30])
        crate = a["fix/prop/prop_crate_a.png"]
        self.assertFalse(crate["overridden"])
        self.assertEqual((crate["cell_w"], crate["cell_h"], crate["frames"]), (32, 32, 1))
        self.assertEqual(a["src/prop/prop_big_thing.png"]["layer"], "src")
        self.assertEqual(a["hand/prop/prop_hand_only.png"]["overridden"], False)

    def test_asset_bytes_by_layer(self):
        st, data, r = self.req("GET", "/assets/fix/player/player_idle_s.png")
        self.assertEqual(st, 200)
        self.assertEqual(r.getheader("Content-Type"), "image/png")
        self.assertEqual(data[:8], b"\x89PNG\r\n\x1a\n")
        # the spec's path form (layer first) works too
        st, data2, _ = self.req("GET", "/assets/fix/fix/player/player_idle_s.png")
        self.assertEqual((st, data2), (200, data))
        self.assertEqual(self.req("GET", "/assets/fix/player/nope.png")[0], 404)
        self.assertEqual(self.req("GET", "/assets/build/chrome.pak")[0], 404)

    def test_asset_checks(self):
        checks = self.json("GET", "/api/assets/check")
        by = {}
        for c in checks:
            self.assertIn(c["level"], ("error", "warn"))
            by.setdefault(c["path"], []).append(c["msg"])
        self.assertTrue(any("frames" in m for m in by["fix/player/player_run_s.png"]), by)
        self.assertTrue(any("seam" in m for m in by["fix/world/tex_floor_test.png"]), by)
        self.assertTrue(any("reserved" in m for m in by["fix/prop/prop_gaudy.png"]), by)
        self.assertTrue(any("anchor" in m for m in by["fix/player/player_run_s.png"]), by)
        self.assertNotIn("hand/player/player_idle_s.png", by)
        self.assertNotIn("src/prop/prop_big_thing.png", by)          # src is converted by the build

    # ------------------------------------------------------------ hand layer
    def test_hand_put_and_revert(self):
        data = png_bytes(strip(P["green1"], 1, 32, 32))
        st, body, _ = self.req("PUT", "/api/hand/prop/prop_crate_a.png", data, "image/png")
        self.assertEqual(st, 200, body)
        p = os.path.join(self.root, "assets/hand/prop/prop_crate_a.png")
        self.assertEqual(read_png(p).shape, (32, 32, 4))
        self.assertTrue(self.assets()["hand/prop/prop_crate_a.png"]["overridden"])
        st, body, _ = self.req("DELETE", "/api/hand/prop/prop_crate_a.png")
        self.assertEqual(st, 200, body)
        self.assertFalse(os.path.exists(p))
        trash = os.path.join(self.root, "assets/hand/.trash")
        self.assertTrue(any(f.startswith("prop_crate_a") for _, _, fs in os.walk(trash) for f in fs))
        self.assertIn("fix/prop/prop_crate_a.png", self.assets())
        self.assertEqual(self.req("DELETE", "/api/hand/prop/prop_crate_a.png")[0], 404)

    def test_hand_put_refuses_non_png_and_resizes(self):
        self.assertEqual(self.req("PUT", "/api/hand/prop/x.png", b"hello", "image/png")[0], 400)
        self.assertEqual(self.req("PUT", "/api/hand/prop/x.txt", png_bytes(strip(P["green1"], 1, 32, 32)), "image/png")[0], 400)
        big = png_bytes(strip(P["green1"], 1, 64, 64))        # the fix file is 32 x 32: never resized
        self.assertEqual(self.req("PUT", "/api/hand/prop/prop_crate_a.png", big, "image/png")[0], 400)

    # ------------------------------------------------------------ maps
    def test_map_list_get_put_check_delete(self):
        self.assertEqual(self.json("GET", "/api/maps/rooms"), ["yard"])
        self.assertEqual(self.json("GET", "/api/maps/rooms/yard")["hw"], 192)
        res = self.json("PUT", "/api/maps/rooms/new_one", {"format": 1, "name": "new_one"})
        self.assertEqual([i["msg"] for i in res["issues"]], ["hw missing"])          # stored even with errors
        self.assertTrue(os.path.exists(os.path.join(self.root, "data/maps/rooms/new_one.json")))
        self.assertEqual(self.json("GET", "/api/maps/rooms"), ["new_one", "yard"])
        self.assertEqual(self.json("POST", "/api/maps/rooms/check", {"hw": 3}), [])
        self.assertEqual(len(self.json("POST", "/api/maps/rooms/check", {})), 1)
        self.json("DELETE", "/api/maps/rooms/new_one")
        self.assertEqual(self.json("GET", "/api/maps/rooms"), ["yard"])
        self.assertEqual(self.req("GET", "/api/maps/rooms/new_one")[0], 404)

    def test_map_name_in_doc_follows_the_url(self):
        res = self.json("PUT", "/api/maps/rooms/named", {"format": 1, "name": "other", "hw": 1})
        self.assertTrue(any("name" in i["msg"] for i in res["issues"]))
        self.assertEqual(self.json("GET", "/api/maps/rooms/named")["name"], "named")
        self.json("DELETE", "/api/maps/rooms/named")

    def test_missing_kind_module_is_501_and_unknown_kind_404(self):
        st, data, _ = self.req("GET", "/api/maps/infil")
        self.assertEqual(st, 501)
        self.assertIn(b"infil", data)
        self.assertEqual(self.req("GET", "/api/maps/enemies")[0], 404)
        self.assertEqual(self.req("GET", "/api/maps/weird")[0], 404)

    def test_bad_map_json_is_400(self):
        self.assertEqual(self.req("PUT", "/api/maps/rooms/x", b"{nope", "application/json")[0], 400)
        self.assertEqual(self.req("PUT", "/api/maps/rooms/x", b"[1]", "application/json")[0], 400)

    # ------------------------------------------------------------ data
    def test_enemy_data_and_schema(self):
        self.assertEqual(self.json("GET", "/api/data/enemies")["punk"]["hp"], 60)
        self.assertEqual(self.json("GET", "/api/data/enemies/schema"), SCHEMA)
        res = self.json("PUT", "/api/data/enemies", {"punk": {"hp": 70, "speed": 1.5}})
        self.assertEqual(res["issues"], [])
        self.assertEqual(self.json("GET", "/api/data/enemies")["punk"]["hp"], 70)
        res = self.json("PUT", "/api/data/enemies", {"punk": {"hp": 0, "speed": "fast"}})
        msgs = " ".join(i["msg"] for i in res["issues"])
        self.assertIn("punk.hp", msgs)
        self.assertIn("punk.speed", msgs)
        self.json("PUT", "/api/data/enemies", {"punk": {"hp": 60, "speed": 1.5}})

    def test_enemy_data_uses_the_mapgen_validator_when_there(self):
        calls = []
        def km(kind):
            if kind == "enemies":
                return types.SimpleNamespace(validate=lambda d: calls.append(d) or [{"level": "warn", "msg": "from mapgen", "at": None}])
            return kind_module(kind)
        ed = server.Editor(self.root, kind_module=km)
        issues = ed.validate_data("enemies", {"punk": {"hp": 60, "speed": 1.5}})
        self.assertEqual([i["msg"] for i in issues], ["from mapgen"])
        self.assertEqual(len(calls), 1)

    # ------------------------------------------------------------ build
    def test_build_targets(self):
        r = self.json("POST", "/api/build/data")
        self.assertTrue(r["ok"])
        self.assertIn("DATA-RAN", r["log"])
        r = self.json("POST", "/api/build/assets")
        self.assertFalse(r["ok"])
        self.assertIn("ASSETS-BROKE", r["log"])
        self.assertEqual(self.req("POST", "/api/build/clean")[0], 404)

    def test_build_timeout(self):
        ed = server.Editor(self.root, kind_module=kind_module, build_timeout=0.5,
                           build_cmd=["python3", "-c", "import time; time.sleep(5)"])
        r = ed.build("data")
        self.assertFalse(r["ok"])
        self.assertIn("timed out", r["log"])

    # ------------------------------------------------------------ safety
    def test_traversal_is_refused(self):
        for path in ("/assets/fix/../../secret.txt", "/assets/fix/%2e%2e/%2e%2e/secret.txt",
                     "/assets/fix/..%2f..%2fsecret.txt", "/../secret.txt", "/js/../../../secret.txt",
                     "/api/maps/rooms/..%2f..%2f..%2fsecret", "/assets/fix//etc/passwd"):
            st, data, _ = self.req("GET", path)
            self.assertIn(st, (400, 403, 404), path)
            self.assertNotIn(b"outside", data, path)

    def test_writes_only_where_allowed(self):
        png = png_bytes(strip(P["green1"], 1, 32, 32))
        for path in ("/api/hand/../../secret.png", "/api/hand/%2e%2e/%2e%2e/secret.png",
                     "/api/hand/..%2f..%2fsecret.png", "/api/hand/.trash/prop/x.png", "/api/hand/x.png"):
            st, _, _ = self.req("PUT", path, png, "image/png")
            self.assertIn(st, (400, 403), path)
        self.assertFalse(os.path.exists(os.path.join(self.root, "secret.png")))
        self.assertFalse(os.path.exists(os.path.join(self.root, "assets/secret.png")))
        for path in ("/api/maps/rooms/..%2f..%2fevil", "/api/maps/rooms/Evil", "/api/maps/rooms/a.b"):
            self.assertIn(self.req("PUT", path, {"hw": 1})[0], (400, 403, 404), path)
        self.assertEqual(self.req("PUT", "/api/data/other", {"a": 1})[0], 404)
        self.assertEqual(self.req("PUT", "/api/data/enemies/schema", {"a": 1})[0], 405)
        self.assertEqual(self.req("PUT", "/js/app.js", b"x", "text/plain")[0], 405)
        self.assertEqual(self.req("DELETE", "/api/data/enemies")[0], 405)
        before = sorted(os.listdir(self.root))
        self.assertEqual(sorted(os.listdir(self.root)), before)

    def test_foreign_origin_and_host_are_refused(self):
        st, _, _ = self.req("POST", "/api/build/data", headers={"Origin": "http://evil.example"})
        self.assertEqual(st, 403)
        st, _, _ = self.req("GET", "/api/meta", headers={"Host": "evil.example:8765"})
        self.assertEqual(st, 403)
        st, _, _ = self.req("POST", "/api/build/data", headers={"Origin": "http://127.0.0.1:%d" % self.port})
        self.assertEqual(st, 200)

    def test_unknown_api_route_is_404(self):
        self.assertEqual(self.req("GET", "/api/nothing")[0], 404)


class CityServerTest(unittest.TestCase):
    """CITY_SPEC 8.6 C90-C92: city / dialogue maps, jobs / lore data and the city part of /api/meta."""

    @classmethod
    def setUpClass(cls):
        cls.root = tempfile.mkdtemp()
        make_repo(cls.root)
        cls.calls = []

        def validate_city(doc):
            cls.calls.append(("city", doc.get("name")))
            return [] if len(doc.get("ground", [])) == 160 else [{"level": "error", "msg": "ground rows", "at": None}]

        def validate_dialogue(doc):
            cls.calls.append(("dialogue", doc.get("id")))
            return [] if doc.get("start") else [{"level": "error", "msg": "no start", "at": None}]

        mods = {
            "city": types.SimpleNamespace(validate=validate_city, dumps=lambda d: "CITY-DUMPS " + json.dumps(d, sort_keys=True) + "\n"),
            "dialogue": types.SimpleNamespace(validate=validate_dialogue),
            "jobs": types.SimpleNamespace(validate=lambda d: [{"level": "warn", "msg": "jobs checked", "at": None}],
                                          dumps=lambda d: json.dumps(d, indent=1) + "\n"),
        }
        cls.httpd = server.make_server(cls.root, port=0, kind_module=lambda k: mods.get(k) or kind_module(k))
        cls.port = cls.httpd.server_address[1]
        threading.Thread(target=cls.httpd.serve_forever, daemon=True).start()

    @classmethod
    def tearDownClass(cls):
        cls.httpd.shutdown()
        cls.httpd.server_close()
        shutil.rmtree(cls.root)

    req = ServerTest.req
    json = ServerTest.json

    def test_city_maps_list_get_put_check_delete(self):
        self.assertEqual(self.json("GET", "/api/maps/city"), ["neon_row"])
        self.assertEqual(self.json("GET", "/api/maps/city/neon_row")["entities"][1]["id"], "vex")
        doc = dict(CITY, name="other")
        res = self.json("PUT", "/api/maps/city/side_street", doc)
        self.assertTrue(any("name" in i["msg"] for i in res["issues"]))       # the name follows the file name
        with open(os.path.join(self.root, "data/city/side_street.json")) as f:
            text = f.read()
        self.assertTrue(text.startswith("CITY-DUMPS "))                     # the module's dumps writes the file
        self.assertEqual(json.loads(text[len("CITY-DUMPS "):])["name"], "side_street")
        self.assertEqual(self.json("POST", "/api/maps/city/check", CITY), [])
        self.assertEqual(self.json("POST", "/api/maps/city/check", {"ground": []})[0]["msg"], "ground rows")
        self.json("DELETE", "/api/maps/city/side_street")
        self.assertEqual(self.json("GET", "/api/maps/city"), ["neon_row"])
        self.assertTrue(os.listdir(os.path.join(self.root, "data/.trash/city")))

    def test_dialogue_maps_use_id_as_the_name(self):
        self.assertEqual(self.json("GET", "/api/maps/dialogue"), ["han", "vex"])
        self.assertEqual(self.json("GET", "/api/maps/dialogue/vex")["speaker"], "VEX")
        res = self.json("PUT", "/api/maps/dialogue/rook", {"format": 1, "id": "wrong", "start": ["a"], "nodes": {}})
        self.assertTrue(any("id" in i["msg"] for i in res["issues"]))
        p = os.path.join(self.root, "data/dialogue/rook.json")
        with open(p) as f:
            text = f.read()
        self.assertEqual(json.loads(text)["id"], "rook")
        self.assertNotIn('"name"', text)
        # default writer: 2-space JSON + newline, key order kept (D101)
        self.assertEqual(text, json.dumps({"format": 1, "id": "rook", "start": ["a"], "nodes": {}}, indent=2) + "\n")
        self.assertEqual(self.json("POST", "/api/maps/dialogue/check", {"start": []})[0]["msg"], "no start")
        self.json("DELETE", "/api/maps/dialogue/rook")
        self.assertFalse(os.path.exists(p))

    def test_city_and_dialogue_are_501_without_their_modules(self):
        ed = server.Editor(self.root, kind_module=kind_module)
        for kind in ("city", "dialogue"):
            with self.assertRaises(server.HttpError) as cm:
                ed.map_list(kind)
            self.assertEqual(cm.exception.status, 501)
            self.assertIn(kind, cm.exception.msg)

    def test_jobs_and_lore_data(self):
        self.assertEqual(self.json("GET", "/api/data/jobs")["jobs"][0]["id"], "dock_codes")
        self.assertEqual(self.json("GET", "/api/data/lore")["lore"], ["one", "two"])
        res = self.json("PUT", "/api/data/jobs", JOBS)
        self.assertEqual([i["msg"] for i in res["issues"]], ["jobs checked"])
        with open(os.path.join(self.root, "data/jobs.json")) as f:
            self.assertEqual(f.read(), json.dumps(JOBS, indent=1) + "\n")   # the jobs module's dumps
        lore = {"format": 1, "lore": ["a", "b", "c"], "keep": True}
        self.assertEqual(self.json("PUT", "/api/data/lore", lore)["issues"], [])   # no module, no schema: no issues
        with open(os.path.join(self.root, "data/lore.json")) as f:
            self.assertEqual(f.read(), json.dumps(lore, indent=2, ensure_ascii=False) + "\n")
        self.assertEqual(self.req("GET", "/api/data/jobs/schema")[0], 404)          # no schema (the tab has its own form)
        self.assertEqual(self.req("PUT", "/api/data/quests", {"a": 1})[0], 404)
        self.json("PUT", "/api/data/lore", {"format": 1, "lore": ["one", "two"]})

    def test_missing_jobs_file_is_404(self):
        ed = server.Editor(self.root, kind_module=kind_module)
        p = os.path.join(self.root, "data/jobs.json")
        os.rename(p, p + ".bak")
        try:
            with self.assertRaises(server.HttpError) as cm:
                ed.data_get("jobs")
            self.assertEqual(cm.exception.status, 404)
            self.assertEqual(ed.meta()["job_ids"], [])
        finally:
            os.rename(p + ".bak", p)

    def test_meta_city_part(self):
        m = self.json("GET", "/api/meta")
        c = m["city"]
        self.assertEqual((c["tile"], c["tw"], c["th"]), (16, 160, 160))
        self.assertEqual(c["limits"], {"blocks": 160, "ents": 192, "lanes": 48, "lane_pts": 16})
        self.assertEqual("".join(g["ch"] for g in c["ground"]), ' =.#:,"~')
        self.assertEqual([g["name"] for g in c["ground"] if g["blocked"]], ["void", "water"])
        self.assertEqual(c["ent_kinds"], ["npc", "entrance", "terminal", "jobboard", "vendor", "camera", "door", "shard", "prop", "spawn"])
        self.assertEqual(c["targets"], ["hideout", "run", "infil", "vendor", "warp"])
        self.assertEqual(c["vendor_types"], ["clinic", "weapons", "blackmarket", "shop"])
        self.assertEqual(c["lane_kinds"], ["walk", "drive"])
        self.assertEqual(m["factions"], ["jackals", "machine", "fixers", "street"])
        self.assertEqual(m["dialogue_ids"], ["han", "vex"])
        self.assertEqual(m["job_ids"], ["dock_codes", "tower"])
        self.assertEqual(m["npc_ids"], ["vex"])
        self.assertEqual(m["city_maps"], ["neon_row"])
        self.assertEqual({e["id"]: (e["kind"], e["target"]) for e in m["city_ents"]},
                         {"spawn": ("spawn", None), "vex": ("npc", None), "warehouse_dock": ("entrance", "infil")})
        self.assertEqual([e["dialogue"] for e in m["city_ents"] if e["id"] == "vex"], ["vex"])
        self.assertEqual(m["flags"], ["dock_done", "hot", "met_vex", "shy", "talked", "vex_gone"])
        self.assertEqual(m["lore_count"], 2)

    def test_meta_city_follows_the_header(self):
        p = os.path.join(self.root, "src/city/city.h")
        with open(p) as f:
            old = f.read()
        try:
            with open(p, "w") as f:
                f.write(old.replace("#define CITY_ENTS_MAX    192", "#define CITY_ENTS_MAX    200"))
            self.assertEqual(self.json("GET", "/api/meta")["city"]["limits"]["ents"], 200)
        finally:
            with open(p, "w") as f:
                f.write(old)

    def test_city_traversal_and_names(self):
        for path in ("/api/maps/city/..%2f..%2fevil", "/api/maps/dialogue/Evil", "/api/maps/dialogue/a.b"):
            self.assertIn(self.req("PUT", path, {"id": "x"})[0], (400, 403, 404), path)
        self.assertFalse(os.path.exists(os.path.join(self.root, "evil.json")))


class LimitsParseTest(unittest.TestCase):
    def test_c_define_values(self):
        self.assertEqual(server.c_value("130.0f"), 130)
        self.assertEqual(server.c_value("(35 * DEG)"), 35)
        self.assertEqual(server.c_value("24         /* door */"), 24)
        self.assertEqual(server.c_value("(A + B)", {"A": 6, "B": 2}), 8)
        self.assertIsNone(server.c_value("\"text\""))


if __name__ == "__main__":
    unittest.main()
