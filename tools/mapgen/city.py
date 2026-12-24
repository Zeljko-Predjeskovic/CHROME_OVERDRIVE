"""The open city (docs/CITY_SPEC.md C5-C11): data/city/<name>.json -> src/gen/city_gen.c / .h, the
CityMap table of src/city/city.h (g_city_maps, index 0 = Neon Row).

The JSON (format 1, see CITY_SPEC C41):
  ground    160 strings of 160 characters (C6)
  buildings [{x, y, w, h (tiles), height (E), style, roof, sign?}]
  entities  [{id, kind, x, y (E), dir, ...kind fields (C8); terminal: lore?}]
  lanes     [{kind: walk | drive, loop, points: [[x, y], ...] (E)}]
Positions in issues (`at`) are E (world units), as the WORKSHOP editor expects. Sizes and limits are read from src/city/city.h. The walk check
mirrors city_blocked in src/city/city_map.c: a body box of BODY_R E against blocked ground tiles and
the tiles of buildings."""
import glob, json, os, re

from tools.mapgen import DATA, ROOT, issue

CITY_DIR = os.path.join(DATA, "city")
DIALOGUE_DIR = os.path.join(DATA, "dialogue")
GEN_C, GEN_H = "src/gen/city_gen.c", "src/gen/city_gen.h"
ASSET_LAYERS = ("hand", "fix", "src")


def _limits():
    vals = {}
    with open(os.path.join(ROOT, "src", "city", "city.h")) as f:
        text = f.read()
    for m in re.finditer(r"#define\s+(CITY_\w+)\s+([0-9.]+)f?", text):
        vals[m.group(1)] = float(m.group(2)) if "." in m.group(2) else int(m.group(2))
    return vals


LIM = _limits()
TILE, TW, TH = LIM["CITY_TILE"], LIM["CITY_TW"], LIM["CITY_TH"]
BLOCKS_MAX, ENTS_MAX, LANES_MAX, LANE_PTS = LIM["CITY_BLOCKS_MAX"], LIM["CITY_ENTS_MAX"], LIM["CITY_LANES_MAX"], LIM["CITY_LANE_PTS"]
REACH = LIM["CITY_REACH"]

GROUND = " =.#:,\"~"                       # CityGround order: void road sidewalk crosswalk plaza alley park water
BLOCKED = " ~"
ROADS = "=#"                               # where a drive lane may run
KINDS = ("npc", "entrance", "terminal", "jobboard", "vendor", "camera", "door", "shard", "prop", "spawn")
MUST_REACH = ("npc", "entrance", "terminal", "jobboard", "vendor", "door", "shard")
FACTIONS = ("jackals", "machine", "fixers", "street")   # Faction order of src/city/world.h
VENDORS = ("clinic", "weapons", "blackmarket", "shop")
TARGET_C = {"hideout": "CT_HIDEOUT", "run": "CT_RUN", "infil": "CT_INFIL", "vendor": "CT_VENDOR", "warp": "CT_WARP"}
ID_RE = re.compile(r"^[a-z0-9_]{1,31}$")
FLAG_RE = re.compile(r"^!?[a-z0-9_]{1,31}$")
GRID, BODY_R, REACH_OK = 8, 10, 28        # C11: 8 E grid, 10 E body; an entity counts as reached within 28 E

# Sprites the ART part adds in parallel (B23): missing ones are warnings until they land.
PENDING_ART = set(
    [f"tex_city_{n}" for n in ("road", "road_line", "sidewalk", "crosswalk", "plaza", "alley", "park", "water")]
    + [f"tex_facade_{i}_{t}" for i in range(8) for t in ("day", "night")] + [f"tex_roof_{i}" for i in range(4)]
    + ["prop_hydrant", "prop_bench", "prop_busstop", "prop_billboard", "prop_billboard_b", "prop_trashbags",
       "prop_streetsign", "prop_traffic_light", "prop_manhole", "prop_jobboard", "prop_city_terminal",
       "prop_door_city", "prop_entrance_marker", "prop_shard", "prop_street_cam", "prop_lamp_glow"]
    + ["npc_rook_s", "npc_glitch_s", "npc_unit7_s", "npc_han_s", "npc_moth_s"]
    + [f"civ_{c}" for c in "abcdef"] + [f"car_{c}" for c in "abc"])


# ------------------------------------------------------------------ loading

def load_all(folder=None):
    """Every district document, sorted by file name."""
    docs = []
    for path in sorted(glob.glob(os.path.join(folder or CITY_DIR, "*.json"))):
        with open(path) as f:
            docs.append(json.load(f))
    return docs


def sprites(root=ROOT):
    """Base names of every PNG in assets/hand, fix and src."""
    out = set()
    for layer in ASSET_LAYERS:
        for dp, dn, fn in os.walk(os.path.join(root, "assets", layer)):
            out.update(f[:-4] for f in fn if f.lower().endswith(".png"))
    return out


def dialogue_ids(folder=None):
    """The `id` of every data/dialogue/*.json (an empty set while there are none)."""
    ids = set()
    for path in sorted(glob.glob(os.path.join(folder or DIALOGUE_DIR, "*.json"))):
        try:
            with open(path) as f:
                d = json.load(f)
            if isinstance(d, dict) and isinstance(d.get("id"), str):
                ids.add(d["id"])
        except (OSError, ValueError):
            pass
    return ids


# ------------------------------------------------------------------ geometry (mirrors city_map.c)

def tile_blocked(doc):
    """[ty][tx] -> True where a body may not stand: blocked ground or a building."""
    tb = [[(r[x] if x < len(r) else " ") in BLOCKED for x in range(TW)] for r in doc["ground"][:TH]]
    while len(tb) < TH:
        tb.append([True] * TW)
    for b in doc.get("buildings", []):
        try:
            for ty in range(max(0, b["y"]), min(TH, b["y"] + b["h"])):
                for tx in range(max(0, b["x"]), min(TW, b["x"] + b["w"])):
                    tb[ty][tx] = True
        except (KeyError, TypeError):
            pass
    return tb


def free(tb, x, y, r=BODY_R):
    """A body of radius r fits at (x, y) E (city_blocked == 0)."""
    if x - r < 0 or y - r < 0:
        return False
    x0, x1, y0, y1 = int((x - r) // TILE), int((x + r) // TILE), int((y - r) // TILE), int((y + r) // TILE)
    if x1 >= TW or y1 >= TH:
        return False
    return not any(tb[ty][tx] for ty in range(y0, y1 + 1) for tx in range(x0, x1 + 1))


def _flood(tb, starts, seen):
    """4-neighbour flood fill on the 8 E grid from each start point into `seen` (a set of (gx, gy))."""
    todo = [p for p in starts if p not in seen]
    seen.update(todo)
    n = TW * TILE // GRID
    while todo:
        gx, gy = todo.pop()
        for nx, ny in ((gx + 1, gy), (gx - 1, gy), (gx, gy + 1), (gx, gy - 1)):
            if 0 <= nx < n and 0 <= ny < n and (nx, ny) not in seen and free(tb, nx * GRID, ny * GRID):
                seen.add((nx, ny))
                todo.append((nx, ny))


def _near_points(tb, x, y, dist):
    """Free grid points within dist E of (x, y)."""
    out = []
    r = int(dist // GRID) + 1
    cx, cy = int(round(x / GRID)), int(round(y / GRID))
    for gy in range(cy - r, cy + r + 1):
        for gx in range(cx - r, cx + r + 1):
            px, py = gx * GRID, gy * GRID
            if (px - x) ** 2 + (py - y) ** 2 <= dist * dist and free(tb, px, py):
                out.append((gx, gy))
    return out


def reached(doc, tb=None):
    """{entity id: bool} of the entities a player reaches from the spawn, through warps and doors."""
    tb = tb or tile_blocked(doc)
    ents = [e for e in doc["entities"] if isinstance(e, dict)]
    by_id = {e.get("id"): e for e in ents}
    spawn = next((e for e in ents if e.get("kind") == "spawn"), None)
    out = {e.get("id"): False for e in ents}
    if spawn is None:
        return out
    seen = set()
    _flood(tb, _near_points(tb, spawn["x"], spawn["y"], REACH_OK), seen)
    done_warps = set()
    while True:
        for e in ents:
            if not out[e.get("id")]:
                out[e.get("id")] = any(p in seen for p in _near_points(tb, e["x"], e["y"], REACH_OK))
        grew = False
        for e in ents:
            t = e.get("target")
            if out[e.get("id")] and isinstance(t, str) and t.startswith("warp:") and e.get("id") not in done_warps:
                done_warps.add(e.get("id"))
                dst = by_id.get(t[5:])
                if dst is not None:
                    before = len(seen)
                    _flood(tb, _near_points(tb, dst["x"], dst["y"], REACH_OK), seen)
                    grew |= len(seen) != before
        if not grew:
            return out


# ------------------------------------------------------------------ validation

def _int(v):
    return isinstance(v, int) and not isinstance(v, bool)


def _tile(x, y):
    return (int(x // TILE), int(y // TILE))


def _at(x, y):
    """An issue position: E."""
    return (int(x), int(y))


def validate(doc, dialogues=None, sprites=None):
    """[Issue] of one district (C10, C11 and the format). dialogues / sprites: the known names
    (default: data/dialogue/*.json and assets/)."""
    out = []
    if not isinstance(doc, dict):
        return [issue("error", "not a JSON object")]
    if doc.get("format") != 1:
        out.append(issue("error", "format must be 1"))
    if not isinstance(doc.get("name"), str) or not ID_RE.match(doc.get("name", "")):
        out.append(issue("error", "name must be [a-z0-9_]+, at most 31 characters"))
    known = sprites if sprites is not None else globals()["sprites"]()
    dlg = dialogues if dialogues is not None else dialogue_ids()
    if not dlg:
        out.append(issue("warn", "no dialogue files in data/dialogue: dialogue ids are not checked"))

    def sprite_ok(name, what, at):
        if not isinstance(name, str) or not name:
            out.append(issue("error", f"{what}: sprite missing", at))
        elif name not in known:
            if name in PENDING_ART:
                out.append(issue("warn", f"{what}: sprite {name} is not in assets/ yet (ART is adding it)", at))
            else:
                out.append(issue("error", f"{what}: unknown sprite {name!r}", at))

    # ---- ground (C6)
    ground = doc.get("ground")
    ground_ok = isinstance(ground, list) and all(isinstance(r, str) for r in ground)
    if not ground_ok:
        out.append(issue("error", "ground: a list of strings"))
    else:
        if len(ground) != TH:
            out.append(issue("error", f"ground has {len(ground)} rows, must be {TH}"))
            ground_ok = False
        for y, r in enumerate(ground):
            if len(r) != TW:
                out.append(issue("error", f"ground row {y} has {len(r)} characters, must be {TW}", (0, y * TILE)))
                ground_ok = False
            bad = [x for x, ch in enumerate(r) if ch not in GROUND]
            if bad:
                out.append(issue("error", f"unknown ground character {r[bad[0]]!r} in row {y}", (bad[0] * TILE, y * TILE)))
                ground_ok = False

    # ---- buildings (C7)
    blocks = doc.get("buildings", [])
    if not isinstance(blocks, list):
        out.append(issue("error", "buildings: must be a list"))
        blocks = []
    if len(blocks) > BLOCKS_MAX:
        out.append(issue("error", f"{len(blocks)} buildings: at most {BLOCKS_MAX}"))
    good_blocks = []
    for i, b in enumerate(blocks):
        if not isinstance(b, dict) or not all(_int(b.get(k)) for k in ("x", "y", "w", "h", "height", "style", "roof")):
            out.append(issue("error", f"building {i}: needs whole x, y, w, h, height, style, roof"))
            continue
        at = (b["x"] * TILE, b["y"] * TILE)
        if b["w"] < 1 or b["h"] < 1:
            out.append(issue("error", f"building {i}: w and h must be at least 1", at))
            continue
        if b["x"] < 0 or b["y"] < 0 or b["x"] + b["w"] > TW or b["y"] + b["h"] > TH:
            out.append(issue("error", f"building {i} outside the map", at))
            continue
        if not 16 <= b["height"] <= 240:
            out.append(issue("error", f"building {i}: height {b['height']} must be 16..240 E", at))
        if not 0 <= b["style"] <= 7:
            out.append(issue("error", f"building {i}: style must be 0..7", at))
        if not 0 <= b["roof"] <= 3:
            out.append(issue("error", f"building {i}: roof must be 0..3", at))
        if "sign" in b and b["sign"] is not None:
            sprite_ok(b["sign"], f"building {i} sign", at)
        for j, o in good_blocks:
            if b["x"] < o["x"] + o["w"] and o["x"] < b["x"] + b["w"] and b["y"] < o["y"] + o["h"] and o["y"] < b["y"] + b["h"]:
                out.append(issue("error", f"buildings {j} and {i} overlap", at))
        good_blocks.append((i, b))

    # ---- entities (C8)
    ents = doc.get("entities", [])
    if not isinstance(ents, list):
        out.append(issue("error", "entities: must be a list"))
        ents = []
    if len(ents) > ENTS_MAX:
        out.append(issue("error", f"{len(ents)} entities: at most {ENTS_MAX}"))
    good, ids = [], {}
    for i, e in enumerate(ents):
        if not isinstance(e, dict) or not _int(e.get("x")) or not _int(e.get("y")):
            out.append(issue("error", f"entity {i}: needs id, kind and whole x, y (E)"))
            continue
        at = _at(e["x"], e["y"])
        eid = e.get("id")
        what = f"entity {eid}" if isinstance(eid, str) else f"entity {i}"
        if not isinstance(eid, str) or not ID_RE.match(eid):
            out.append(issue("error", f"{what}: id must be [a-z0-9_]+, at most 31 characters", at))
        elif eid in ids:
            out.append(issue("error", f"duplicate id {eid!r}", at))
        else:
            ids[eid] = e
        k = e.get("kind")
        if k not in KINDS:
            out.append(issue("error", f"{what}: unknown kind {k!r} (known: {' '.join(KINDS)})", at))
            continue
        if not (_int(e.get("dir", 0)) and 0 <= e.get("dir", 0) <= 7):
            out.append(issue("error", f"{what}: dir must be 0..7", at))
        if not (0 <= e["x"] < TW * TILE and 0 <= e["y"] < TH * TILE):
            out.append(issue("error", f"{what}: outside the map", at))
            continue
        if "hours" in e:
            h = e["hours"]
            if not (isinstance(h, list) and len(h) == 2 and all(_int(v) and 0 <= v <= 24 for v in h)):
                out.append(issue("error", f"{what}: hours must be [from, to] with 0..24", at))
        if "flag" in e and not (isinstance(e["flag"], str) and FLAG_RE.match(e["flag"])):
            out.append(issue("error", f"{what}: flag must be [!]name with [a-z0-9_]", at))
        for key in ("a", "b"):
            if key in e and not (_int(e[key]) and -32768 <= e[key] <= 32767):
                out.append(issue("error", f"{what}: {key} must be a whole number", at))
        if "faction" in e and e["faction"] not in FACTIONS:
            out.append(issue("error", f"{what}: unknown faction {e['faction']!r} (known: {' '.join(FACTIONS)})", at))
        if "hack" in e and not isinstance(e["hack"], bool):
            out.append(issue("error", f"{what}: hack must be true or false", at))
        if k in ("npc", "vendor", "prop") or "sprite" in e:
            sprite_ok(e.get("sprite"), what, at)
        if k == "npc" or "dialogue" in e:
            d = e.get("dialogue")
            if not isinstance(d, str) or not d:
                out.append(issue("error", f"{what}: dialogue id missing", at))
            elif dlg and d not in dlg:
                out.append(issue("error", f"{what}: unknown dialogue {d!r}", at))
        t = e.get("target")
        if k in ("entrance", "door", "vendor") or t is not None:
            okt = isinstance(t, str) and (t in ("hideout", "run", "infil") or
                                          (t.startswith("vendor:") and t[7:] in VENDORS) or
                                          (t.startswith("warp:") and ID_RE.match(t[5:]) is not None))
            if not okt:
                out.append(issue("error", f"{what}: bad target {t!r} (hideout, run, infil, vendor:<{'|'.join(VENDORS)}>, warp:<id>)", at))
            elif k == "door" and not t.startswith("warp:"):
                out.append(issue("error", f"{what}: a door's target must be warp:<id>", at))
            elif k == "vendor" and not t.startswith("vendor:"):
                out.append(issue("error", f"{what}: a vendor's target must be vendor:<type>", at))
            elif t == "run" and not (0 <= e.get("a", 0) <= 4):
                out.append(issue("error", f"{what}: run tier a must be 0..4", at))
            elif t == "infil" and not (0 <= e.get("a", 0) <= 2 and 0 <= e.get("b", 0) <= 2):
                out.append(issue("error", f"{what}: infil level a and mission b must be 0..2", at))
        if "lore" in e and not (_int(e["lore"]) and 0 <= e["lore"] < 32):
            out.append(issue("error", f"{what}: lore must be a lore index 0..31", at))
        if k == "shard" and not (0 <= e.get("a", 0) < 32):
            out.append(issue("error", f"{what}: lore index a must be 0..31", at))
        good.append(e)

    tb = tile_blocked(doc) if ground_ok else None
    if tb is not None:
        for e in good:
            tx, ty = _tile(e["x"], e["y"])
            if tb[ty][tx]:
                out.append(issue("error", f"entity {e.get('id')} stands on a blocked tile (void, water or a building)", _at(e["x"], e["y"])))
    for e in good:
        t = e.get("target")
        if isinstance(t, str) and t.startswith("warp:") and t[5:] not in ids:
            out.append(issue("error", f"entity {e.get('id')}: warp to a missing entity {t[5:]!r}", _at(e["x"], e["y"])))
    nspawn = sum(1 for e in good if e.get("kind") == "spawn")
    if nspawn != 1:
        out.append(issue("error", f"{nspawn} spawn entities: exactly one"))
    nhide = sum(1 for e in good if e.get("kind") == "entrance" and e.get("target") == "hideout")
    if nhide != 1:
        out.append(issue("error", f"{nhide} hideout entrances: exactly one"))
    if tb is not None and nspawn == 1 and not any(i["level"] == "error" and "blocked tile" in i["msg"] for i in out):
        r = reached({"entities": good}, tb)
        for e in good:
            if e.get("kind") in MUST_REACH and not r.get(e.get("id")):
                out.append(issue("error", f"entity {e.get('id')} ({e.get('kind')}) is unreachable from the spawn", _at(e["x"], e["y"])))

    # ---- lanes (C9)
    lanes = doc.get("lanes", [])
    if not isinstance(lanes, list):
        out.append(issue("error", "lanes: must be a list"))
        lanes = []
    if len(lanes) > LANES_MAX:
        out.append(issue("error", f"{len(lanes)} lanes: at most {LANES_MAX}"))
    for i, ln in enumerate(lanes):
        if not isinstance(ln, dict):
            out.append(issue("error", f"lane {i}: not an object"))
            continue
        if ln.get("kind") not in ("walk", "drive"):
            out.append(issue("error", f"lane {i}: kind must be walk or drive"))
        if not isinstance(ln.get("loop", False), bool):
            out.append(issue("error", f"lane {i}: loop must be true or false"))
        pts = ln.get("points")
        if not isinstance(pts, list) or not all(isinstance(p, list) and len(p) == 2 and all(_int(v) for v in p) for p in pts):
            out.append(issue("error", f"lane {i}: points must be a list of [x, y] (E)"))
            continue
        if not 2 <= len(pts) <= LANE_PTS:
            out.append(issue("error", f"lane {i}: {len(pts)} points, must be 2..{LANE_PTS}"))
        for x, y in pts:
            if not (0 <= x < TW * TILE and 0 <= y < TH * TILE):
                out.append(issue("error", f"lane {i}: point ({x}, {y}) outside the map"))
                break
            if ground_ok and ln.get("kind") == "drive" and ground[int(y // TILE)][int(x // TILE)] not in ROADS:
                out.append(issue("error", f"drive lane {i}: point ({x}, {y}) off road", _at(x, y)))
                break
            if tb is not None and ln.get("kind") == "walk" and tb[int(y // TILE)][int(x // TILE)]:
                out.append(issue("warn", f"walk lane {i}: point ({x}, {y}) on a blocked tile", _at(x, y)))
                break
    return out


# ------------------------------------------------------------------ code generation

HEADER = """/* Generated by tools/mapgen/city.py from data/city/<name>.json (docs/CITY_SPEC.md C5-C11).
 * Do not edit: change the JSON (or the editor's CITY tab) and run `make data`. */
"""


def _c_str(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"' if isinstance(s, str) else "NULL"


def _order(docs):
    """Neon Row first (index 0), then the others by name."""
    return sorted(docs, key=lambda d: (d["name"] != "neon_row", d["name"]))


def _ent_c(e):
    t = e.get("target")
    tgt, tid = "CT_NONE", None
    if isinstance(t, str):
        head, _, rest = t.partition(":")
        tgt = TARGET_C[head]
        tid = rest or None
    h = e.get("hours", [0, 24])
    f = [f".kind = CE_{e['kind'].upper()}", f".dir = {e.get('dir', 0)}", f".x = {e['x']}", f".y = {e['y']}",
         f".id = {_c_str(e['id'])}"]
    if e.get("sprite"):
        f.append(f".sprite = {_c_str(e['sprite'])}")
    if e.get("dialogue"):
        f.append(f".dialogue = {_c_str(e['dialogue'])}")
    if tgt != "CT_NONE":
        f.append(f".target = {tgt}")
    if tid:
        f.append(f".target_id = {_c_str(tid)}")
    if e.get("a", 0):
        f.append(f".a = {e['a']}")
    if e.get("b", 0):
        f.append(f".b = {e['b']}")
    f.append(f".hour_from = {h[0]}, .hour_to = {h[1]}")
    f.append(f".faction = FAC_{e.get('faction', 'street').upper()}")
    if e.get("hack"):
        f.append(".hack = 1")
    if e.get("flag"):
        f.append(f".flag = {_c_str(e['flag'])}")
    if e["kind"] == "terminal":
        f.append(f".lore = {e.get('lore', -1)}")
    return "        { " + ", ".join(f) + " },"


def _map_c(d):
    var = f"k_city_{d['name']}"
    lines = [f"static const CityMap {var} = {{", f"    .name = {_c_str(d['name'])},", "    .g = {"]
    for row in d["ground"]:
        lines.append('        "' + "".join(f"\\{GROUND.index(ch)}" for ch in row) + '",')
    lines.append("    },")
    lines.append(f"    .nblocks = {len(d['buildings'])}, .nents = {len(d['entities'])}, .nlanes = {len(d['lanes'])},")
    lines.append("    .block = {")
    for b in d["buildings"]:
        sign = f", .sign = {_c_str(b['sign'])}" if b.get("sign") else ""
        lines.append(f"        {{ .x = {b['x']}, .y = {b['y']}, .w = {b['w']}, .h = {b['h']}, .height = {b['height']}, "
                     f".style = {b['style']}, .roof = {b['roof']}{sign} }},")
    lines.append("    },")
    lines.append("    .ent = {")
    lines += [_ent_c(e) for e in d["entities"]]
    lines.append("    },")
    lines.append("    .lane = {")
    for ln in d["lanes"]:
        xs = ", ".join(str(p[0]) for p in ln["points"])
        ys = ", ".join(str(p[1]) for p in ln["points"])
        lines.append(f"        {{ .kind = CL_{ln['kind'].upper()}, .n = {len(ln['points'])}, .loop = {1 if ln.get('loop') else 0}, "
                     f".x = {{ {xs} }}, .y = {{ {ys} }} }},")
    lines.append("    },")
    lines.append("};")
    return var, "\n".join(lines)


def generate(docs):
    """{path: text} of src/gen/city_gen.c and .h; invalid documents are left out."""
    ok = []
    for d in docs:
        try:
            if not any(i["level"] == "error" for i in validate(d)):
                ok.append(d)
        except Exception:
            pass
    ok = _order(ok)
    n = len(ok)
    h = HEADER + f"""#ifndef GEN_CITY_GEN_H
#define GEN_CITY_GEN_H
#include "city/city.h"

#define CITY_GEN_COUNT {n}

#endif
"""
    body = [HEADER + '#include "gen/city_gen.h"', '#include "city/world.h"', "", "/* ground: one escape per tile, the CityGround value */", ""]
    names = []
    for d in ok:
        var, text = _map_c(d)
        names.append(var)
        body.append(text)
        body.append("")
    if n:
        body.append(f"const CityMap *const g_city_maps[{n}] = {{ " + ", ".join("&" + v for v in names) + " };")
    else:
        body.append("const CityMap *const g_city_maps[1] = { 0 };   /* no district */")
    body.append(f"const int g_city_map_count = {n};")
    return {GEN_C: "\n".join(body) + "\n", GEN_H: h}


# ------------------------------------------------------------------ the file layout the editor writes

def dumps(doc):
    """The file text (editor server and tools/city_author.py): top-level keys one per line, every
    ground row, building, entity and lane on its own line, everything else compact - so load -> save
    is byte-identical."""
    def compact(v):
        return json.dumps(v, ensure_ascii=False)
    lines = []
    for k, v in doc.items():
        if isinstance(v, list) and v and (k == "ground" or all(isinstance(e, dict) for e in v)):
            body = ",\n".join("    " + compact(e) for e in v)
            lines.append(f"  {compact(k)}: [\n{body}\n  ]")
        else:
            lines.append(f"  {compact(k)}: {compact(v)}")
    return "{\n" + ",\n".join(lines) + "\n}\n"
