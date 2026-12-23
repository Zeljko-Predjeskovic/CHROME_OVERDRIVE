"""Hand-drawn infiltration levels (docs/EDITOR_SPEC.md D11-D13, D41-D46): data/maps/infil/*.json ->
src/gen/infil_gen.c / .h, the StTpl table st_generate picks from (src/stealth/stealth_map.c).

Positions in the generated table are E, computed here exactly like the game does: tile centres like
st_tile_center, cameras on the wall face like make_cam in stealth_map.c (2 E in front of the face,
centred on the tile along the wall)."""
import glob, json, math, os, re

from tools.mapgen import DATA, ROOT, issue

INFIL_DIR = os.path.join(DATA, "maps", "infil")
GEN_C, GEN_H = "src/gen/infil_gen.c", "src/gen/infil_gen.h"


def _limits():
    """ST_* sizes and limits, read from src/stealth/stealth.h so the two never disagree."""
    want = ("ST_TILE", "ST_TW", "ST_TH", "ST_GUARDS_MAX", "ST_CAMS_MAX", "ST_OBJ_MAX", "ST_WAYPTS", "ST_LEVELS")
    vals = {}
    with open(os.path.join(ROOT, "src", "stealth", "stealth.h")) as f:
        for m in re.finditer(r"#define\s+(ST_\w+)\s+(\d+)", f.read()):
            vals[m.group(1)] = int(m.group(2))
    return {k: vals[k] for k in want}


LIM = _limits()
TILE, TW, TH = LIM["ST_TILE"], LIM["ST_TW"], LIM["ST_TH"]
MISSIONS = ("codes", "rescue", "data")                                  # StMission order
OBJ_KINDS = ("terminal", "vault", "hostage", "server", "keycard", "cache")   # StObjKind order
GUARD_KINDS = {"punk": "AI_STREET_PUNK", "gunslinger": "AI_GUNSLINGER"}
CHARS = "#.,DE"
PASSABLE = ".,DE"          # D13: reachable "through floor or doors"
FLOOR = ".,"

# What st_generate places for each mission (stealth_map.c, "S4 objectives"): codes = 3 terminals +
# the vault, rescue = the hostage, data = the server; on every floor one cache (S5) and a keycard
# exactly when the floor has a locked door (S6).
MISSION_OBJ = {"codes": {"terminal": 3, "vault": 1}, "rescue": {"hostage": 1}, "data": {"server": 1}}
MAIN_KINDS = {"terminal", "vault", "hostage", "server"}

# the generator's safety rules, used for warnings (D43-D45)
START_SAFE_PATROL = 150.0          # route_sees_start
CAM_HALF_SWEEP = math.radians(65)  # 25 deg cone + 40 deg sweep
CAM_RANGE = 150.0
OBJ_GAP, OBJ_START, OBJ_EXIT = 40.0, 64.0, 32.0

NAME_RE = re.compile(r"^[a-z0-9_]+$")
D4 = ((1, 0), (0, 1), (-1, 0), (0, -1))   # facing E S W N, as D4 in stealth_map.c


# ------------------------------------------------------------------ loading

def load_all():
    docs = []
    for path in sorted(glob.glob(os.path.join(INFIL_DIR, "*.json"))):
        with open(path) as f:
            docs.append(json.load(f))
    return docs


# ------------------------------------------------------------------ geometry (mirrors stealth_map.c)

def tile_center(tx, ty):
    return (tx * TILE + TILE * 0.5, ty * TILE + TILE * 0.5)


def grid(tiles):
    return [list(r) for r in tiles]


def _blocked(g, tx, ty):
    if tx < 0 or ty < 0 or ty >= len(g) or tx >= len(g[ty]):
        return True
    return g[ty][tx] in "#D"


def _tile_of(x, y):
    if not (x >= 0 and y >= 0):
        return None
    tx, ty = int(x // TILE), int(y // TILE)
    return (tx, ty) if tx < TW and ty < TH else None


def los(g, x0, y0, x1, y1):
    """st_los: grid walk over every tile the segment touches; a ray through a corner needs both sides."""
    a, b = _tile_of(x0, y0), _tile_of(x1, y1)
    if a is None or b is None:
        return False
    tx, ty = a
    ex, ey = b
    if (tx, ty) == (ex, ey):
        return not _blocked(g, tx, ty)
    if _blocked(g, tx, ty):
        return False
    dx, dy = x1 - x0, y1 - y0
    stx, sty = (1 if dx > 0 else -1), (1 if dy > 0 else -1)
    tdx = TILE / abs(dx) if dx else 1e30
    tdy = TILE / abs(dy) if dy else 1e30
    tmx = ((tx + 1) * TILE - x0) / dx if dx > 0 else (tx * TILE - x0) / dx if dx < 0 else 1e30
    tmy = ((ty + 1) * TILE - y0) / dy if dy > 0 else (ty * TILE - y0) / dy if dy < 0 else 1e30
    nx, ny = abs(ex - tx), abs(ey - ty)
    while nx > 0 or ny > 0:
        if nx > 0 and ny > 0 and abs(tmx - tmy) < 1e-5:
            if _blocked(g, tx + stx, ty) or _blocked(g, tx, ty + sty):
                return False
            tx += stx; ty += sty; tmx += tdx; tmy += tdy; nx -= 1; ny -= 1
        elif ny == 0 or (nx > 0 and tmx < tmy):
            tx += stx; tmx += tdx; nx -= 1
        else:
            ty += sty; tmy += tdy; ny -= 1
        if _blocked(g, tx, ty):
            return False
    return True


def _sees(g, cx, cy, face, half, rng, x, y):
    dx, dy = x - cx, y - cy
    d2 = dx * dx + dy * dy
    if d2 > rng * rng:
        return False
    if d2 > 1e-6 and (dx * math.cos(face) + dy * math.sin(face)) / math.sqrt(d2) < math.cos(half):
        return False
    return los(g, cx, cy, x, y)


def _mount(tiles, tx, ty, deg):
    """The wall a camera hangs on: of the wall tiles next to (tx,ty), the one most behind the view.
    Returns (d, dot) with d the facing direction index into D4, or None without a wall."""
    a = math.radians(deg)
    vx, vy = math.cos(a), math.sin(a)
    best = None
    for d, (fx, fy) in enumerate(D4):
        wx, wy = tx - fx, ty - fy                    # the wall is behind the facing direction
        if 0 <= wy < len(tiles) and 0 <= wx < len(tiles[wy]) and tiles[wy][wx] == "#":
            dot = fx * vx + fy * vy
            if best is None or dot > best[1]:
                best = (d, dot)
    return best


def camera_spawn(tiles, tx, ty, deg):
    """(x, y, base) in E / radians: 2 E in front of the face of the mount wall, centred on the tile
    along it (make_cam); base = the given direction as atan2 gives it (-pi, pi]."""
    m = _mount(tiles, tx, ty, deg)
    x, y = tile_center(tx, ty)
    if m is not None:
        d = m[0]
        face = 2.0
        if d == 0: x = tx * TILE + face
        if d == 2: x = (tx + 1) * TILE - face
        if d == 1: y = ty * TILE + face
        if d == 3: y = (ty + 1) * TILE - face
    a = math.radians(deg % 360)
    base = math.atan2(round(math.sin(a), 15), round(math.cos(a), 15))
    return (float(x), float(y), base)


# ------------------------------------------------------------------ validation (D13)

def _pt(v):
    """[x, y] with two ints, or None."""
    if isinstance(v, (list, tuple)) and len(v) == 2 and all(isinstance(c, int) and not isinstance(c, bool) for c in v):
        return (v[0], v[1])
    return None


def _in_grid(p):
    return 0 <= p[0] < TW and 0 <= p[1] < TH


def _bfs(tiles, start, through_doors):
    seen = {start}
    q = [start]
    ok = PASSABLE if through_doors else ".,E"
    for (x, y) in q:
        for dx, dy in D4:
            n = (x + dx, y + dy)
            if n in seen or not _in_grid(n) or tiles[n[1]][n[0]] not in ok:
                continue
            seen.add(n)
            q.append(n)
    return seen


def validate(doc):
    out = []
    err = lambda msg, at=None: out.append(issue("error", msg, at))
    warn = lambda msg, at=None: out.append(issue("warn", msg, at))
    if not isinstance(doc, dict):
        return [issue("error", "a level must be a JSON object")]

    # ---- the document
    if doc.get("format") != 1:
        err("format must be 1")
    name = doc.get("name")
    if not isinstance(name, str) or not NAME_RE.match(name):
        err("name must be [a-z0-9_]+")
    levels = doc.get("levels")
    if (not isinstance(levels, list) or not levels or
            not all(isinstance(l, int) and not isinstance(l, bool) and 0 <= l < LIM["ST_LEVELS"] for l in levels)):
        err(f"levels must be a non-empty list of 0..{LIM['ST_LEVELS'] - 1}")
    missions = doc.get("missions")
    if not isinstance(missions, list) or not missions or not all(m in MISSIONS for m in missions):
        err("missions must be a non-empty list of codes / rescue / data")
        missions = [m for m in missions if m in MISSIONS] if isinstance(missions, list) else []
    w = doc.get("weight", 1)
    if not isinstance(w, int) or isinstance(w, bool) or not 1 <= w <= 1000:
        err("weight must be an integer 1..1000")

    guards = doc.get("guards", [])
    cams = doc.get("cams", [])
    objs = doc.get("objectives", [])
    for key, val in (("guards", guards), ("cams", cams), ("objectives", objs)):
        if not isinstance(val, list) or not all(isinstance(v, dict) for v in val):
            err(f"{key} must be a list of objects")
    if not isinstance(guards, list) or not all(isinstance(v, dict) for v in guards): guards = []
    if not isinstance(cams, list) or not all(isinstance(v, dict) for v in cams): cams = []
    if not isinstance(objs, list) or not all(isinstance(v, dict) for v in objs): objs = []

    # ---- limits
    if len(guards) > LIM["ST_GUARDS_MAX"]:
        err(f"too many guards: {len(guards)} > {LIM['ST_GUARDS_MAX']}")
    if len(cams) > LIM["ST_CAMS_MAX"]:
        err(f"too many cameras: {len(cams)} > {LIM['ST_CAMS_MAX']}")
    if len(objs) > LIM["ST_OBJ_MAX"]:
        err(f"too many objectives: {len(objs)} > {LIM['ST_OBJ_MAX']}")

    # ---- the grid
    tiles = doc.get("tiles")
    if not isinstance(tiles, list) or not all(isinstance(r, str) for r in tiles):
        err(f"grid must be {TW} x {TH} tiles (a list of {TH} strings)")
        return out
    grid_ok = len(tiles) == TH
    if len(tiles) != TH:
        err(f"grid must be {TW} x {TH} tiles: {len(tiles)} rows")
    for y, r in enumerate(tiles):
        if len(r) != TW:
            err(f"grid must be {TW} x {TH} tiles: row {y} has {len(r)}", [min(len(r), TW), y])
            grid_ok = False
    for y, r in enumerate(tiles):
        for x, c in enumerate(r):
            if c not in CHARS:
                err(f"unknown character {c!r} (use # . , D E)", [x, y])
                grid_ok = False
    if not grid_ok:
        return out
    border = [(x, y) for y in range(TH) for x in range(TW)
              if (x in (0, TW - 1) or y in (0, TH - 1)) and tiles[y][x] != "#"]
    if border:
        err(f"the border must be all wall ({len(border)} open tile(s))", list(border[0]))
    exits = [(x, y) for y in range(TH) for x in range(TW) if tiles[y][x] == "E"]
    if not exits:
        err("no exit (E)")
    if len(exits) > 1:
        for e in exits:
            err(f"more than one exit ({len(exits)})", list(e))
    doors = [(x, y) for y in range(TH) for x in range(TW) if tiles[y][x] == "D"]
    g = grid(tiles)

    # ---- reachability from the start, through floor and doors
    start = _pt(doc.get("start"))
    reach = set()
    if start is None:
        err("start must be [x, y]")
    elif not _in_grid(start) or tiles[start[1]][start[0]] not in ".,":
        err("start is not on a floor tile", list(start))
    else:
        reach = _bfs(tiles, start, True)
        if tiles[start[1]][start[0]] == ",":
            warn("the start lies in the dark", list(start))
    if start is not None and reach:
        for e in exits:
            if e not in reach:
                err("the exit is not reachable from the start", list(e))

    # ---- objectives
    count = {k: 0 for k in OBJ_KINDS}
    opos = []
    for i, o in enumerate(objs):
        k, p = o.get("kind"), _pt(o.get("at"))
        if k not in OBJ_KINDS:
            err(f"objective {i}: unknown kind {k!r}", list(p) if p else None)
        else:
            count[k] += 1
        if p is None:
            err(f"objective {i}: at must be [x, y]")
            continue
        if not _in_grid(p) or tiles[p[1]][p[0]] not in FLOOR:
            err(f"objective {i} ({k}) is not on a floor tile", list(p))
        elif reach and p not in reach:
            err(f"objective {i} ({k}) is not reachable from the start", list(p))
        opos.append((i, k, p))
    for m in missions:
        for k, n in MISSION_OBJ[m].items():
            if count[k] != n:
                err(f"mission {m} needs {n} {k}(s), the level has {count[k]}")
    for k in MAIN_KINDS:
        if count[k] and not any(k in MISSION_OBJ[m] for m in missions):
            warn(f"{k} is not used by any of the missions {missions}")
    if count["cache"] != 1:
        err(f"one cache per floor (S5), the level has {count['cache']}")
    need_key = 1 if doors else 0
    if count["keycard"] != need_key:
        err(f"a keycard exactly when there is a locked door (S6): {len(doors)} door tile(s), "
            f"{count['keycard']} keycard(s)")

    # ---- guards
    for i, gd in enumerate(guards):
        k, p = gd.get("kind"), _pt(gd.get("at"))
        if k not in GUARD_KINDS:
            err(f"guard {i}: unknown kind {k!r} (punk / gunslinger)", list(p) if p else None)
        if p is None:
            err(f"guard {i}: at must be [x, y]")
        elif not _in_grid(p) or tiles[p[1]][p[0]] not in FLOOR:
            err(f"guard {i} on a wall", list(p))
        elif reach and p not in reach:
            err(f"guard {i} is not reachable from the start", list(p))
        route = gd.get("route", [])
        if not isinstance(route, list):
            err(f"guard {i}: route must be a list of [x, y]")
            continue
        if len(route) > LIM["ST_WAYPTS"]:
            err(f"guard {i}: too many waypoints: {len(route)} > {LIM['ST_WAYPTS']}", list(p) if p else None)
        pts = []
        for j, wp in enumerate(route):
            q = _pt(wp)
            if q is None:
                err(f"guard {i}: waypoint {j} must be [x, y]")
            elif not _in_grid(q) or tiles[q[1]][q[0]] not in FLOOR or (reach and q not in reach):
                err(f"guard {i}: waypoint {j} is not reachable from the start", list(q))
            else:
                pts.append(q)
        if p is not None and pts and pts[0] != p:
            warn(f"guard {i}: the route should start where the guard stands", list(p))
        # D44: no point of a patrol within 150 E with sight of the start
        if start is not None and reach and len(pts) >= 1:
            loop = pts if len(pts) > 1 else pts * 2
            sx, sy = tile_center(*start)
            hit = None
            for a in range(len(loop)):
                ax, ay = tile_center(*loop[a])
                bx, by = tile_center(*loop[(a + 1) % len(loop)])
                n = int(math.hypot(bx - ax, by - ay) / 4) + 1
                for s in range(n + 1):
                    px, py = ax + (bx - ax) * s / n, ay + (by - ay) * s / n
                    if math.hypot(px - sx, py - sy) <= START_SAFE_PATROL and los(g, px, py, sx, sy):
                        hit = (int(px // TILE), int(py // TILE))
                        break
                if hit:
                    break
            if hit:
                warn(f"guard {i}: the patrol sees the start (within {START_SAFE_PATROL:.0f} E)", list(hit))
        if p is not None and not route:
            warn(f"guard {i} has no route and stands still", list(p))

    # ---- cameras
    for i, c in enumerate(cams):
        p = _pt(c.get("at"))
        d = c.get("dir")
        if p is None:
            err(f"camera {i}: at must be [x, y]")
            continue
        if not isinstance(d, (int, float)) or isinstance(d, bool):
            err(f"camera {i}: dir must be a number (degrees)", list(p))
            continue
        if not _in_grid(p) or tiles[p[1]][p[0]] not in FLOOR:
            err(f"camera {i} is not on a floor tile next to a wall", list(p))
            continue
        m = _mount(tiles, p[0], p[1], d)
        if m is None:
            err(f"camera {i} is not next to a wall", list(p))
            continue
        if m[1] <= 1e-9:
            warn(f"camera {i} looks into its own wall", list(p))
        if start is not None and reach:
            x, y, base = camera_spawn(tiles, p[0], p[1], d)
            sx, sy = tile_center(*start)
            if _sees(g, x, y, base, CAM_HALF_SWEEP, CAM_RANGE, sx, sy):
                warn(f"camera {i} sees the start", list(p))

    # ---- objectives: the generator's spacing and the keycard before its door (D43, D45)
    exit_c = tile_center(*exits[0]) if exits else None
    start_c = tile_center(*start) if start is not None and _in_grid(start) else None
    for a in range(len(opos)):
        i, k, p = opos[a]
        c = tile_center(*p)
        if start_c and math.dist(c, start_c) < OBJ_START:
            warn(f"objective {i} ({k}) is too close to the start (< {OBJ_START:.0f} E)", list(p))
        if exit_c and math.dist(c, exit_c) < OBJ_EXIT:
            warn(f"objective {i} ({k}) is too close to the exit (< {OBJ_EXIT:.0f} E)", list(p))
        for b in range(a + 1, len(opos)):
            if math.dist(c, tile_center(*opos[b][2])) < OBJ_GAP:
                warn(f"objectives {i} and {opos[b][0]} are too close together (< {OBJ_GAP:.0f} E)", list(p))
    if doors and start is not None and reach:
        shut = _bfs(tiles, start, False)
        for i, k, p in opos:
            if k == "keycard" and p not in shut:
                warn(f"objective {i}: the keycard lies behind its own door", list(p))
    return out


# ------------------------------------------------------------------ code generation

def _f(v):
    s = f"{float(v):.9g}"
    if "e" not in s and "." not in s and "inf" not in s and "nan" not in s:
        s += ".0"
    return s + "f"


def _bits(vals, names):
    b = 0
    for v in vals:
        b |= 1 << (names.index(v) if names else v)
    return b


def _guard_c(tiles, gd):
    x, y = tile_center(*gd["at"])
    route = [tuple(p) for p in gd.get("route", [])] or [tuple(gd["at"])]
    wx = ", ".join(_f(tile_center(*p)[0]) for p in route)
    wy = ", ".join(_f(tile_center(*p)[1]) for p in route)
    return (f"{{.x = {_f(x)}, .y = {_f(y)}, .kind = {GUARD_KINDS[gd['kind']]}, "
            f".nwp = {len(route)}, .wx = {{{wx}}}, .wy = {{{wy}}}}}")


def _tpl_c(d):
    t = d["tiles"]
    exit_t = next((x, y) for y in range(TH) for x in range(TW) if t[y][x] == "E")
    sx, sy = tile_center(*d["start"])
    ex, ey = tile_center(*exit_t)
    L = []
    L.append("    {")
    L.append(f"        .name = {json.dumps(d['name'])},")
    L.append(f"        .levels = 0x{_bits(sorted(set(d['levels'])), None):02x}, "
             f".missions = 0x{_bits(sorted(set(d['missions']), key=MISSIONS.index), MISSIONS):02x}, "
             f".weight = {d.get('weight', 1)},")
    L.append("        .rows = {")
    for r in t:
        L.append(f"            {json.dumps(r)},")
    L.append("        },")
    L.append(f"        .start_x = {_f(sx)}, .start_y = {_f(sy)}, .exit_x = {_f(ex)}, .exit_y = {_f(ey)},")
    guards, cams, objs = d.get("guards", []), d.get("cams", []), d.get("objectives", [])
    L.append(f"        .ng = {len(guards)}, .ncam = {len(cams)}, .nobj = {len(objs)},")
    if guards:
        L.append("        .g = {")
        for gd in guards:
            L.append(f"            {_guard_c(t, gd)},")
        L.append("        },")
    if cams:
        L.append("        .cam = {")
        for c in cams:
            x, y, b = camera_spawn(t, c["at"][0], c["at"][1], c["dir"])
            L.append(f"            {{.x = {_f(x)}, .y = {_f(y)}, .base = {_f(b)}}},")
        L.append("        },")
    if objs:
        L.append("        .obj = {")
        for o in objs:
            x, y = tile_center(*o["at"])
            L.append(f"            {{OBJ_{o['kind'].upper()}, {_f(x)}, {_f(y)}}},")
        L.append("        },")
    L.append("    },")
    return L


HEADER = """/* GENERATED by `make data` (python3 -m tools.mapgen) from data/maps/infil/ - do not edit.
 * Hand-drawn infiltration floors (docs/EDITOR_SPEC.md D11-D13, D41-D46), picked by st_generate. */
#ifndef INFIL_GEN_H
#define INFIL_GEN_H
#include "stealth/stealth.h"

extern const StTpl *const st_tpl_gen;   /* the table, NULL when there is none */
extern const int st_tpl_gen_count;

#endif
"""


def generate(docs):
    good = [d for d in docs if isinstance(d, dict) and not any(i["level"] == "error" for i in validate(d))]
    good.sort(key=lambda d: d["name"])
    L = ["/* GENERATED by `make data` (python3 -m tools.mapgen) from data/maps/infil/ - do not edit.",
         " * Hand-drawn infiltration floors (docs/EDITOR_SPEC.md D11-D13, D41-D46). Positions are E:",
         " * tile centres like st_tile_center, cameras 2 E in front of their wall face like make_cam. */",
         '#include "gen/infil_gen.h"',
         '#include "combat/ai.h"',
         ""]
    if good:
        L.append(f"static const StTpl k_tpl[{len(good)}] = {{")
        for d in good:
            L += _tpl_c(d)
        L.append("};")
        L.append("")
        L.append("const StTpl *const st_tpl_gen = k_tpl;")
    else:
        L.append("const StTpl *const st_tpl_gen = 0;")
    L.append(f"const int st_tpl_gen_count = {len(good)};")
    return {GEN_C: "\n".join(L) + "\n", GEN_H: HEADER}


def dumps(doc):
    """The file text the editor server writes (D101): top-level keys one per line, every tile row,
    guard, camera and objective on its own line, everything else compact - the hand layout of the
    committed levels, so load -> save is byte-identical."""
    def compact(v):
        return json.dumps(v, ensure_ascii=False)
    lines = []
    for k, v in doc.items():
        if k == "tiles" or (isinstance(v, list) and v and all(isinstance(e, dict) for e in v)):
            body = ",\n".join("    " + compact(e) for e in v)
            lines.append(f"  {compact(k)}: [\n{body}\n  ]")
        else:
            lines.append(f"  {compact(k)}: {compact(v)}")
    return "{\n" + ",\n".join(lines) + "\n}\n"
