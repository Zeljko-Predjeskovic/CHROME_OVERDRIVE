"""Run room templates (docs/EDITOR_SPEC.md D8-D10, D21-D31): data/maps/rooms/<name>.json ->
src/gen/rooms_gen.c / .h, the table runmap_generate picks from.

The geometry numbers come from the C headers (src/run/runmap.h), so the editor, this validator
and the game share one definition. tests/test_room_templates.c runs the same checks in C on the
generated table."""
import json, os, re

from tools.mapgen import ROOT, DATA, issue

ROOMS_DIR = os.path.join(DATA, "maps", "rooms")
# RoomType order of src/run/runmap.h
TYPES = ("start", "combat", "shop", "elite", "exit", "clinic", "weapons", "blackmarket")
PEACEFUL = ("shop", "clinic", "weapons", "blackmarket")
NAME_RE = re.compile(r"^[a-z0-9_]{1,31}$")
WALLS = ("yneg", "ypos")
ASSET_LAYERS = ("hand", "fix", "src")

_CONSTS = None


def consts():
    """The #define numbers of src/run/runmap.h (RUN_*, ROOM_TPL_PCT)."""
    global _CONSTS
    if _CONSTS is None:
        text = open(os.path.join(ROOT, "src", "run", "runmap.h")).read()
        found = {}
        for name, expr in re.findall(r"^#define\s+((?:RUN|ROOM)_[A-Z0-9_]+)\s+([^/\n]+)", text, re.M):
            expr = expr.strip()
            try:
                found[name] = int(eval(expr, {"__builtins__": {}}, dict(found)))
            except Exception:
                pass
        _CONSTS = found
    return _CONSTS


def sprites(root=ROOT):
    """{name: group} of every packable non-directional image (assets/hand, fix, src; hand wins)."""
    from tools.sprite_pack import spec
    out = {}
    for layer in ASSET_LAYERS:
        base = os.path.join(root, "assets", layer)
        if not os.path.isdir(base):
            continue
        for dp, dn, fn in os.walk(base):
            dn[:] = sorted(d for d in dn if not d.startswith("."))
            for f in sorted(fn):
                if not f.lower().endswith(".png"):
                    continue
                name, d = spec.parse(f[:-4])
                if d is not None or spec.info(name).kind in ("ref", "xmb"):
                    continue
                rel = os.path.relpath(dp, base)
                out.setdefault(name, rel.split(os.sep)[0] if rel != "." else "")
    return out


_SPRITES = None


def _sprites():
    global _SPRITES
    if _SPRITES is None:
        _SPRITES = sprites()
    return _SPRITES


def load_all(folder=None):
    """Every template document, sorted by file name."""
    folder = folder or ROOMS_DIR
    docs = []
    if not os.path.isdir(folder):
        return docs
    for f in sorted(os.listdir(folder)):
        if f.endswith(".json"):
            with open(os.path.join(folder, f)) as fh:
                docs.append(json.load(fh))
    return docs


# ------------------------------------------------------------------ validation

def _int(v):
    return isinstance(v, int) and not isinstance(v, bool)


def _points(doc, key, out, what):
    """[(x, y)] of a list of {x, y}; bad entries become errors."""
    pts = []
    lst = doc.get(key, [])
    if not isinstance(lst, list):
        out.append(issue("error", f"{key}: must be a list"))
        return pts
    for i, p in enumerate(lst):
        if not isinstance(p, dict) or not _int(p.get("x")) or not _int(p.get("y")):
            out.append(issue("error", f"{what} {i}: x and y must be whole numbers (E)"))
            continue
        pts.append((p["x"], p["y"]))
    return pts


def entries(hw, hh, doors):
    """Entry spots: the run start (0, hh - RUN_ENTRY_IN) first, then the spot inside each allowed door
    (run_flow.c enter_room)."""
    e = consts()["RUN_ENTRY_IN_GEN"]
    out = [(0, hh - e)]
    out += [(x, -(hh - e)) for x in doors.get("yneg", [])]
    out += [(x, hh - e) for x in doors.get("ypos", [])]
    return out


def _blocked(x, y, hw, hh, pillars, c):
    b, p = c["RUN_TPL_BODY"], c["RUN_PILLAR_HALF"]
    if abs(x) > hw - b or abs(y) > hh - b:
        return True
    return any(abs(x - px) < p + b and abs(y - py) < p + b for px, py in pillars)


def _snap(v, g):
    return int(round(v / g)) * g


def reachable(hw, hh, pillars, start):
    """Set of grid points (E) a 12 E body reaches from start (4-neighbour flood fill on the 8 E grid)."""
    c = consts()
    g = c["RUN_TPL_GRID"]
    sx, sy = _snap(start[0], g), _snap(start[1], g)
    seen = set()
    if _blocked(sx, sy, hw, hh, pillars, c):
        return seen
    seen.add((sx, sy))
    todo = [(sx, sy)]
    while todo:
        x, y = todo.pop()
        for nx, ny in ((x + g, y), (x - g, y), (x, y + g), (x, y - g)):
            if (nx, ny) not in seen and not _blocked(nx, ny, hw, hh, pillars, c):
                seen.add((nx, ny))
                todo.append((nx, ny))
    return seen


def validate(doc):
    """[Issue] of one template (D10 plus the D21-D28 proposals)."""
    out = []
    c = consts()
    P, B, D = c["RUN_PILLAR_HALF"], c["RUN_TPL_BODY"], c["RUN_DOOR_HALF"]
    if not isinstance(doc, dict):
        return [issue("error", "not a JSON object")]
    if doc.get("format") != 1:
        out.append(issue("error", "format must be 1"))
    name = doc.get("name")
    if not isinstance(name, str) or not NAME_RE.match(name):
        out.append(issue("error", "name must be [a-z0-9_]+, at most 31 characters"))
    types = doc.get("types")
    if not isinstance(types, list) or not types:
        out.append(issue("error", "types: a non-empty list of room types"))
        types = []
    for t in types:
        if t not in TYPES:
            out.append(issue("error", f"unknown type {t!r} (known: {' '.join(TYPES)})"))
    if len(set(map(str, types))) != len(types):
        out.append(issue("error", "a type is listed twice"))
    types = [t for t in types if t in TYPES]
    tmin, tmax, tm = doc.get("tier_min"), doc.get("tier_max"), c["RUN_TIER_MAX"]
    if not (_int(tmin) and _int(tmax) and 0 <= tmin <= tm and 0 <= tmax <= tm):
        out.append(issue("error", f"tier_min and tier_max must be 0..{tm}"))
    elif tmin > tmax:
        out.append(issue("error", "tier_min is above tier_max"))
    w = doc.get("weight")
    if not (_int(w) and 1 <= w <= 100):
        out.append(issue("error", "weight must be 1..100"))

    hw, hh = doc.get("hw"), doc.get("hh")
    lo, hi = c["RUN_ROOM_HALF_MIN"], c["RUN_ROOM_HALF_MAX"]
    size_ok = True
    for k, v in (("hw", hw), ("hh", hh)):
        if not (_int(v) and lo <= v <= hi and v % 8 == 0):
            out.append(issue("error", f"size {k}={v!r}: must be {lo}..{hi} and a multiple of 8"))
            size_ok = False

    pillars = _points(doc, "pillars", out, "pillar")
    if len(pillars) > c["RUN_PILLARS_MAX"]:
        out.append(issue("error", f"{len(pillars)} pillars: at most {c['RUN_PILLARS_MAX']}"))
    spawns = _points(doc, "spawns", out, "spawn")
    if len(spawns) > c["RUN_TPL_SPAWNS_MAX"]:
        out.append(issue("error", f"{len(spawns)} spawns: at most {c['RUN_TPL_SPAWNS_MAX']}"))

    doors = doc.get("doors")
    clean_doors = {"yneg": [], "ypos": []}
    if not isinstance(doors, dict) or set(doors) - set(WALLS):
        out.append(issue("error", "doors: an object with the walls yneg and ypos"))
        doors = {}
    for wall in WALLS:
        lst = doors.get(wall, [])
        if not isinstance(lst, list) or not all(_int(x) for x in lst):
            out.append(issue("error", f"doors.{wall}: a list of whole numbers (door centres along x, E)"))
            continue
        if len(lst) > c["RUN_TPL_DOORS_MAX"]:
            out.append(issue("error", f"doors.{wall}: {len(lst)} doors, at most {c['RUN_TPL_DOORS_MAX']}"))
        s = sorted(lst)
        for a, b in zip(s, s[1:]):
            if b - a < 2 * D + 16:
                out.append(issue("error", f"doors.{wall}: doors at {a} and {b} must be {2 * D + 16} E apart"))
        clean_doors[wall] = s
    for t in types:                                              # D21: the walls a type needs
        need = ("yneg",) if t == "start" else ("ypos",) if t == "exit" else WALLS
        for wall in need:
            if not clean_doors[wall]:
                out.append(issue("error", f"type {t} needs a door spot on {wall}"))
            elif len(clean_doors[wall]) < 3:
                out.append(issue("warn", f"few door spots on {wall} ({len(clean_doors[wall])}): fits only rooms with that many doors there or fewer"))

    props = doc.get("props", [])
    if not isinstance(props, list):
        out.append(issue("error", "props: must be a list"))
        props = []
    if len(props) > c["RUN_TPL_PROPS_MAX"]:
        out.append(issue("error", f"{len(props)} props: at most {c['RUN_TPL_PROPS_MAX']}"))
    known = _sprites()
    good_props = []
    for i, p in enumerate(props):
        if not isinstance(p, dict) or not all(_int(p.get(k, 0)) for k in ("x", "y", "h")) or "x" not in p or "y" not in p:
            out.append(issue("error", f"prop {i}: needs sprite, whole x, y and h"))
            continue
        sp = p.get("sprite")
        if not isinstance(sp, str) or sp not in known:
            out.append(issue("error", f"prop {i}: unknown sprite {sp!r}", (p["x"], p["y"])))
        elif known[sp] != "prop":
            out.append(issue("warn", f"prop {i}: sprite {sp} is not in a prop/ folder", (p["x"], p["y"])))
        if p.get("h", 0) < 0:
            out.append(issue("error", f"prop {i}: h below the floor", (p["x"], p["y"])))
        good_props.append(p)

    note = doc.get("note", "")
    if not isinstance(note, str):
        out.append(issue("error", "note must be text"))

    if not size_ok:
        return out

    # ---- geometry (D10, D23-D27)
    for wall in WALLS:
        for x in clean_doors[wall]:
            if abs(x) > hw - 3 * D:
                out.append(issue("error", f"doors.{wall}: door at {x} leaves less than the door width to the corner (|x| <= {hw - 3 * D})",
                                 (x, -hh if wall == "yneg" else hh)))
    ents = entries(hw, hh, clean_doors)
    peaceful = any(t in PEACEFUL for t in types)
    if peaceful and pillars:
        out.append(issue("error", "pillars in a peaceful room (shop, vendors): the stand and the way to it stay free", pillars[0]))
    for i, (x, y) in enumerate(pillars):
        if abs(x) + P > hw or abs(y) + P > hh:
            out.append(issue("error", f"pillar {i} outside the arena", (x, y)))
        for j in range(i + 1, len(pillars)):
            qx, qy = pillars[j]
            if abs(x - qx) < 2 * P and abs(y - qy) < 2 * P:
                out.append(issue("error", f"pillars {i} and {j} overlap", (x, y)))
        for ex, ey in ents:
            if abs(x - ex) < P + B and abs(y - ey) < P + B:
                out.append(issue("error", f"pillar {i} on the entry spot ({ex}, {ey})", (x, y)))
        for wall in WALLS:
            for dx in clean_doors[wall]:
                near = y - P < -hh + c["RUN_TPL_LANE"] if wall == "yneg" else y + P > hh - c["RUN_TPL_LANE"]
                if abs(x - dx) < D + B + P and near:
                    out.append(issue("error", f"pillar {i} in the door lane of {wall} {dx}", (x, y)))
        if "exit" in types:
            sy = 35 * hh // 100
            cl = P + c["RUN_TPL_BOSS_CLEAR"]
            if abs(x) < cl and (abs(y - sy) < cl or abs(y + sy) < cl):
                out.append(issue("error", f"pillar {i} on the boss spot (0, +-{sy})", (x, y)))

    seen = reachable(hw, hh, pillars, ents[0])
    g = c["RUN_TPL_GRID"]
    if seen:
        lost = [(x, y) for y in range(-(hh // g) * g, hh + 1, g) for x in range(-(hw // g) * g, hw + 1, g)
                if not _blocked(x, y, hw, hh, pillars, c) and (x, y) not in seen]
        if lost:
            out.append(issue("error", f"{len(lost)} free points unreachable from the entry with a {B} E body", lost[0]))
        for ex, ey in ents[1:]:
            if (_snap(ex, g), _snap(ey, g)) not in seen:
                out.append(issue("error", f"entry spot ({ex}, {ey}) unreachable", (ex, ey)))

    for i, (x, y) in enumerate(spawns):
        if abs(x) > hw - B or abs(y) > hh - B:
            out.append(issue("error", f"spawn {i} outside the arena", (x, y)))
            continue
        if _blocked(x, y, hw, hh, pillars, c):
            out.append(issue("error", f"spawn {i} in a pillar", (x, y)))
            continue
        if seen and (_snap(x, g), _snap(y, g)) not in seen:
            out.append(issue("error", f"spawn {i} unreachable", (x, y)))
        gap = c["RUN_TPL_SPAWN_GAP"]
        for ex, ey in ents:
            if (x - ex) ** 2 + (y - ey) ** 2 < gap * gap:
                out.append(issue("error", f"spawn {i} closer than {gap} E to the entry spot ({ex}, {ey})", (x, y)))
                break

    out_gap, wt = c["RUN_TPL_PROP_OUT"], 8
    for i, p in enumerate(good_props):
        x, y = p["x"], p["y"]
        if abs(x) > hw + out_gap or abs(y) > hh + out_gap:
            out.append(issue("error", f"prop {i} far outside the room (more than {out_gap} E behind a wall)", (x, y)))
        elif abs(x) < hw and abs(y) < hh and not any(abs(x - px) <= P and abs(y - py) <= P for px, py in pillars):
            out.append(issue("warn", f"prop {i} stands inside the arena: props do not collide, people walk through it", (x, y)))
        elif x > hw + wt or y > hh + wt:
            out.append(issue("warn", f"prop {i} stands on the camera side (+x / +y) and may hide the arena", (x, y)))
        elif y < -hh and any(abs(x - dx) <= D + 8 for dx in clean_doors["yneg"]):
            out.append(issue("warn", f"prop {i} stands in front of a far door", (x, y)))

    # ---- warnings (D10)
    fights = [t for t in types if t not in PEACEFUL]
    if "combat" in types and not spawns:
        out.append(issue("warn", "no spawn points for a combat room: the old ring rule places the waves"))
    if fights and not pillars and _int(tmax) and tmax > 2:
        out.append(issue("warn", "very open room (no pillar) above tier 2"))
    if spawns and types == ["exit"]:
        out.append(issue("warn", "spawn points in an exit room are not used (the boss arena has no waves)"))
    return out


# ------------------------------------------------------------------ code generation

HEADER = """/* Generated by tools/mapgen/rooms.py from data/maps/rooms/<name>.json (docs/EDITOR_SPEC.md D6-D9).
 * Do not edit: change the JSON (or the editor's MAPS - RUN ROOMS tab) and run `make data`. */
"""


def _c_str(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def _note_line(note, width=90):
    """The note's first sentence (cut at a word) for the comment above a template."""
    text = (note or "").replace("*/", "* /").replace("/*", "/ *").split("\n")[0]
    text = text.split(". ")[0].rstrip(".")
    if len(text) > width:
        text = text[:width].rsplit(" ", 1)[0] + " ..."
    return text


def _template_c(d):
    c = consts()
    types = " | ".join(f"(1u << ROOM_{t.upper()})" for t in TYPES if t in d["types"])
    doors = d.get("doors", {})
    dl = []
    for wall in WALLS:
        xs = sorted(doors.get(wall, []))
        dl.append("{ " + ", ".join(str(x) for x in xs) + " }" if xs else "{ 0 }")
    pillars = d.get("pillars", [])
    props = d.get("props", [])
    spawns = d.get("spawns", [])
    lines = [
        "    {",
        f"        .name = {_c_str(d['name'])}, .types = {types},",
        f"        .tier_min = {d['tier_min']}, .tier_max = {d['tier_max']}, .weight = {d['weight']},",
        f"        .hw = {d['hw']}, .hh = {d['hh']},",
        f"        .npillars = {len(pillars)}, .nprops = {len(props)}, .nspawns = {len(spawns)},",
        f"        .ndoors = {{ {len(doors.get('yneg', []))}, {len(doors.get('ypos', []))} }},",
        f"        .door = {{ {dl[0]}, {dl[1]} }},",
    ]
    if pillars:
        lines.append("        .pillar = { " + ", ".join(f"{{ {p['x']}, {p['y']} }}" for p in pillars) + " },")
    if props:
        lines.append("        .prop = {")
        for p in props:
            lines.append(f"            {{ {_c_str(p['sprite'])}, {p['x']}, {p['y']}, {p.get('h', 0)} }},")
        lines.append("        },")
    if spawns:
        lines.append("        .spawn = { " + ", ".join(f"{{ {p['x']}, {p['y']} }}" for p in spawns) + " },")
    lines.append("    },")
    assert len(pillars) <= c["RUN_PILLARS_MAX"]
    return "\n".join(lines)


def generate(docs):
    """{path: text} of src/gen/rooms_gen.c and .h; sorted by name, no timestamps."""
    docs = sorted(docs, key=lambda d: d["name"])
    n = len(docs)
    h = HEADER + f"""#ifndef GEN_ROOMS_GEN_H
#define GEN_ROOMS_GEN_H
#include "run/runmap.h"

#define ROOMS_GEN_COUNT {n}
extern const RoomTemplate g_room_templates[];
extern const int g_room_template_count;

#endif
"""
    body = [HEADER + '#include "gen/rooms_gen.h"', ""]
    if n:
        body.append(f"const RoomTemplate g_room_templates[{n}] = {{")
        for d in docs:
            body.append(f"    /* {d['name']}: {_note_line(d.get('note', ''))} */")
            body.append(_template_c(d))
        body.append("};")
    else:
        body.append("const RoomTemplate g_room_templates[1] = { { 0 } };   /* no templates: every room is random */")
    body.append(f"const int g_room_template_count = {n};")
    return {"src/gen/rooms_gen.c": "\n".join(body) + "\n", "src/gen/rooms_gen.h": h}
