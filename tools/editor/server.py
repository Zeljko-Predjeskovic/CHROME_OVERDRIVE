"""WORKSHOP server (docs/EDITOR_SPEC.md D1, section 5): serves tools/editor/web/ and the JSON API on
127.0.0.1. Python 3 standard library + numpy.

    python3 -m tools.editor [--port 8765] [--no-browser] [--root DIR]

The server writes only below data/, assets/hand/ and, through `make data` / `make assets`, src/gen/ and
assets/build/. Every path from a URL is checked against traversal. Requests from another origin or
with another Host are refused, so a web page cannot drive the editor (D82)."""
import ast, json, operator, os, re, shutil, struct, subprocess, sys, tempfile, threading, time, urllib.parse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

from tools import mapgen
from tools.pixgen.palette import PALETTE
from tools.pixgen.png import read_png
from tools.pixgen.sheet import check as sheet_check
from tools.sprite_pack import spec, image as sp_image, build as sp_build

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
WEB = os.path.join(os.path.dirname(os.path.abspath(__file__)), "web")
PORT = 8765
LAYERS = ("hand", "fix", "src")                 # D16: first wins
MAP_KINDS = ("rooms", "infil", "city", "dialogue")
MAP_DIRS = {"rooms": ("data", "maps", "rooms"), "infil": ("data", "maps", "infil"),     # CITY_SPEC C6, C15
            "city": ("data", "city"), "dialogue": ("data", "dialogue")}
MAP_NAME_KEY = {"dialogue": "id"}               # the key that must equal the file name (default "name")
DATA_NAMES = ("enemies", "jobs", "lore")        # data/<name>.json (CITY_SPEC C17, C32)
BUILD_TARGETS = ("data", "assets")
NAME_RE = re.compile(r"^[a-z0-9_]+$")
SEG_RE = re.compile(r"^[A-Za-z0-9_][A-Za-z0-9_.-]*$")
MAX_BODY = 16 << 20
SEAM_LIMIT = 1.5                                # = image.make_tileable / build's seam report
TYPES = {".html": "text/html; charset=utf-8", ".js": "text/javascript; charset=utf-8", ".mjs": "text/javascript; charset=utf-8",
         ".css": "text/css; charset=utf-8", ".json": "application/json", ".png": "image/png", ".svg": "image/svg+xml",
         ".ico": "image/x-icon", ".woff2": "font/woff2"}


class HttpError(Exception):
    def __init__(self, status, msg):
        Exception.__init__(self, msg)
        self.status, self.msg = status, msg


# ------------------------------------------------------------------ C headers -> meta

_OPS = {ast.Add: operator.add, ast.Sub: operator.sub, ast.Mult: operator.mul, ast.Div: operator.truediv,
        ast.USub: operator.neg, ast.UAdd: operator.pos}


def c_value(text, names=None):
    """The number a simple #define body stands for ('130.0f', '(35 * DEG)', '(A + B)'), or None.
    DEG counts as 1, so an angle written in degrees gives its degrees."""
    names = dict(names or {}, DEG=1)
    text = re.sub(r"/\*.*?\*/|//.*", "", text).strip()
    text = re.sub(r"(\d+\.?\d*|\.\d+)[fFuUlL]+\b", r"\1", text)
    if not text:
        return None
    try:
        tree = ast.parse(text, mode="eval")
    except SyntaxError:
        return None

    def ev(n):
        if isinstance(n, ast.Expression):
            return ev(n.body)
        if isinstance(n, ast.Constant) and isinstance(n.value, (int, float)) and not isinstance(n.value, bool):
            return n.value
        if isinstance(n, ast.Num):                       # Python < 3.8 spelling
            return n.n
        if isinstance(n, ast.Name) and n.id in names and names[n.id] is not None:
            return names[n.id]
        if isinstance(n, ast.BinOp) and type(n.op) in _OPS:
            return _OPS[type(n.op)](ev(n.left), ev(n.right))
        if isinstance(n, ast.UnaryOp) and type(n.op) in _OPS:
            return _OPS[type(n.op)](ev(n.operand))
        raise ValueError(text)
    try:
        v = ev(tree)
    except (ValueError, ZeroDivisionError):
        return None
    return int(v) if float(v).is_integer() else v


def parse_defines(text):
    """{NAME: value} of every object-like #define with a numeric body, in file order."""
    out = {}
    for m in re.finditer(r"^[ \t]*#[ \t]*define[ \t]+([A-Za-z_]\w*)(?![\w(])[ \t]*(.*)$", text, re.M):
        out[m.group(1)] = c_value(m.group(2), out)
    return out


def parse_enum(text, type_name):
    """Members of `typedef enum { ... } type_name;` in order."""
    m = re.search(r"typedef\s+enum\s*\{([^}]*)\}\s*" + re.escape(type_name) + r"\s*;", text)
    if not m:
        return []
    body = re.sub(r"/\*.*?\*/|//[^\n]*", "", m.group(1))
    return [p.split("=")[0].strip() for p in body.split(",") if p.strip()]


LIMIT_KEYS = {   # meta key -> (header, define); view ranges and half angles live in stealth.c
    "run_pillars_max": ("src/run/runmap.h", "RUN_PILLARS_MAX"),
    "run_room_half_min": ("src/run/runmap.h", "RUN_ROOM_HALF_MIN"),
    "run_room_half_max": ("src/run/runmap.h", "RUN_ROOM_HALF_MAX"),
    "run_door_half": ("src/run/runmap.h", "RUN_DOOR_HALF"),
    "run_pillar_half": ("src/run/runmap.h", "RUN_PILLAR_HALF"),
    "run_entry_in": ("src/run/runmap.h", "RUN_ENTRY_IN_GEN"),
    "st_tw": ("src/stealth/stealth.h", "ST_TW"),
    "st_th": ("src/stealth/stealth.h", "ST_TH"),
    "st_tile": ("src/stealth/stealth.h", "ST_TILE"),
    "st_guards_max": ("src/stealth/stealth.h", "ST_GUARDS_MAX"),
    "st_cams_max": ("src/stealth/stealth.h", "ST_CAMS_MAX"),
    "st_obj_max": ("src/stealth/stealth.h", "ST_OBJ_MAX"),
    "st_waypts": ("src/stealth/stealth.h", "ST_WAYPTS"),
    "guard_view_range": ("src/stealth/stealth.c", "VIEW_RANGE"),
    "guard_view_half_deg": ("src/stealth/stealth.c", "VIEW_HALF"),
    "cam_view_range": ("src/stealth/stealth.c", "CAM_RANGE"),
    "cam_view_half_deg": ("src/stealth/stealth.c", "CAM_HALF"),
}
AI_NAMES = {"AI_STREET_PUNK": "punk"}           # D17 record names; the rest is the enum name lowercased
GUARD_KINDS = ["punk", "gunslinger"]            # D12
# CITY_SPEC C6, C8, C12: fallbacks while the headers do not say (the headers win)
CITY_GROUND_CHARS = " =.#:,\"~"
CITY_GROUND_NAMES = ("void", "road", "sidewalk", "crosswalk", "plaza", "alley", "park", "water")
CITY_ENT_KINDS = ("npc", "entrance", "terminal", "jobboard", "vendor", "camera", "door", "shard", "prop", "spawn")
CITY_TARGETS = ("hideout", "run", "infil", "vendor", "warp")
CITY_VENDOR_TYPES = ("clinic", "weapons", "blackmarket", "shop")
CITY_FACTIONS = ("jackals", "machine", "fixers", "street")


def _enum_names(members, prefix, skip=()):
    return [AI_NAMES.get(m, m[len(prefix):].lower()) for m in members
            if m.startswith(prefix) and m not in skip and not m.endswith("_COUNT")]


# ------------------------------------------------------------------ PNG header

def png_size(path):
    with open(path, "rb") as f:
        head = f.read(24)
    if head[:8] != b"\x89PNG\r\n\x1a\n" or head[12:16] != b"IHDR":
        raise ValueError("not a PNG")
    return struct.unpack(">II", head[16:24])


class _Shape(object):
    def __init__(self, w, h):
        self.shape = (h, w, 4)


# ------------------------------------------------------------------ the editor

class Editor(object):
    """Everything the routes do, independent of HTTP (the tests call some of it directly)."""

    def __init__(self, root=REPO, kind_module=None, build_cmd=("make",), build_timeout=600):
        self.root = os.path.realpath(root)
        self.kind_module = kind_module or mapgen.kind_module
        self.build_cmd = list(build_cmd)
        self.build_timeout = build_timeout
        self._check_cache = {}
        self._lock = threading.Lock()

    # -- paths
    def path(self, *parts):
        return os.path.join(self.root, *parts)

    @staticmethod
    def safe_join(base, rel):
        """base/rel when rel is a plain relative path that stays inside base, else HttpError 403/400."""
        if not rel or "\x00" in rel or "\\" in rel:
            raise HttpError(400, "bad path")
        segs = rel.split("/")
        for s in segs:
            if s in ("", ".", ".."):
                raise HttpError(403, "path not allowed: %s" % rel)
        full = os.path.realpath(os.path.join(base, *segs))
        base = os.path.realpath(base)
        if os.path.commonpath([full, base]) != base or full == base:
            raise HttpError(403, "path not allowed: %s" % rel)
        return full

    # -- meta
    def read(self, rel):
        p = self.path(rel)
        if not os.path.exists(p):
            return ""
        with open(p, encoding="utf-8", errors="replace") as f:
            return f.read()

    def limits(self):
        cache, out = {}, {}
        for key, (hdr, name) in LIMIT_KEYS.items():
            if hdr not in cache:
                cache[hdr] = parse_defines(self.read(hdr))
            v = cache[hdr].get(name)
            out[key] = int(round(v)) if isinstance(v, float) else v
        return out

    def meta(self):
        runmap, stealth, ai = self.read("src/run/runmap.h"), self.read("src/stealth/stealth.h"), self.read("src/combat/ai.h") + "\n" + self.read("src/combat/ai_kind.h")   # merge: AiKind moved to ai_kind.h (ENEMIES)
        return {
            "room_types": _enum_names(parse_enum(runmap, "RoomType"), "ROOM_"),
            "infil_missions": _enum_names(parse_enum(stealth, "StMission"), "MIS_"),
            "objective_kinds": _enum_names(parse_enum(stealth, "StObjKind"), "OBJ_"),
            "guard_kinds": list(GUARD_KINDS),
            "ai_kinds": _enum_names(parse_enum(ai, "AiKind"), "AI_", skip=("AI_NONE",)),
            "props": self.props(),
            "palette": ["#%02x%02x%02x" % c for c in PALETTE],
            "limits": self.limits(),
            **self.city_meta(),
        }

    # -- city meta (CITY_SPEC C5-C17; docs/CITY_SPEC.md 8.6 C90)
    def _json_files(self, *parts):
        d = self.path(*parts)
        if not os.path.isdir(d):
            return []
        out = []
        for f in sorted(os.listdir(d)):
            if not f.endswith(".json") or not NAME_RE.match(f[:-5]):
                continue
            try:
                with open(os.path.join(d, f), encoding="utf-8") as fh:
                    out.append((f[:-5], json.load(fh)))
            except (OSError, ValueError):
                out.append((f[:-5], None))
        return out

    def _json_file(self, rel):
        try:
            with open(self.path(rel), encoding="utf-8") as fh:
                return json.load(fh)
        except (OSError, ValueError):
            return None

    def city_meta(self):
        city_h, world_h = self.read("src/city/city.h"), self.read("src/city/world.h")
        defs = parse_defines(city_h)
        g = lambda k, dflt: defs.get(k) if defs.get(k) is not None else dflt
        ground = _enum_names(parse_enum(city_h, "CityGround"), "CG_") or list(CITY_GROUND_NAMES)
        city = {
            "tile": g("CITY_TILE", 16), "tw": g("CITY_TW", 160), "th": g("CITY_TH", 160),
            "limits": {"blocks": g("CITY_BLOCKS_MAX", 160), "ents": g("CITY_ENTS_MAX", 192),
                       "lanes": g("CITY_LANES_MAX", 48), "lane_pts": g("CITY_LANE_PTS", 16)},
            "reach": g("CITY_REACH", 36), "hack_reach": g("CITY_HACK_REACH", 48),
            "ground": [{"ch": CITY_GROUND_CHARS[i] if i < len(CITY_GROUND_CHARS) else "?", "name": n,
                        "blocked": n in ("void", "water")} for i, n in enumerate(ground)],
            "ent_kinds": _enum_names(parse_enum(city_h, "CityEntKind"), "CE_") or list(CITY_ENT_KINDS),
            "targets": [t for t in _enum_names(parse_enum(city_h, "CityTarget"), "CT_", skip=("CT_NONE",))] or list(CITY_TARGETS),
            "vendor_types": list(CITY_VENDOR_TYPES),
            "infil_missions": ["codes", "rescue", "data"],
            "lane_kinds": [n for n in _enum_names(parse_enum(city_h, "CityLaneKind"), "CL_")] or ["walk", "drive"],
        }
        factions = _enum_names(parse_enum(world_h, "Faction"), "FAC_") or list(CITY_FACTIONS)
        maps = self._json_files("data", "city")
        dialogues = self._json_files("data", "dialogue")
        jobs = self._json_file("data/jobs.json")
        lore = self._json_file("data/lore.json")
        ents, npcs, flags = [], [], set()

        def scan(items):
            for s in items or []:
                m = re.match(r"^!?flag:[+-]?([a-z0-9_]+)$", str(s))
                if m:
                    flags.add(m.group(1))
        for name, doc in maps:
            for e in (doc or {}).get("entities", []) if isinstance(doc, dict) else []:
                if not isinstance(e, dict) or not isinstance(e.get("id"), str):
                    continue
                ents.append({"id": e["id"], "kind": e.get("kind"), "target": str(e.get("target", "")).split(":")[0] or None,
                             "dialogue": e.get("dialogue") if isinstance(e.get("dialogue"), str) else None, "city": name})
                if e.get("kind") == "npc":
                    npcs.append(e["id"])
                if isinstance(e.get("flag"), str):
                    flags.add(e["flag"].lstrip("!"))
        dlg_ids = []
        for name, doc in dialogues:
            dlg_ids.append(doc.get("id", name) if isinstance(doc, dict) and isinstance(doc.get("id"), str) else name)
            nodes = doc.get("nodes") if isinstance(doc, dict) else None
            for n in (nodes or {}).values() if isinstance(nodes, dict) else []:
                if not isinstance(n, dict):
                    continue
                scan(n.get("if")); scan(n.get("do"))
                for c in n.get("choices") or []:
                    if isinstance(c, dict):
                        scan(c.get("if")); scan(c.get("do"))
        job_ids = []
        for j in (jobs or {}).get("jobs", []) if isinstance(jobs, dict) else []:
            if isinstance(j, dict) and isinstance(j.get("id"), str):
                job_ids.append(j["id"])
                scan(j.get("if"))
                r = j.get("reward")
                if isinstance(r, dict) and isinstance(r.get("flag"), str) and r["flag"]:
                    flags.add(r["flag"])
        return {
            "city": city, "factions": factions,
            "city_maps": [n for n, _ in maps],
            "dialogue_ids": sorted(set(dlg_ids)),
            "dialogue_files": [n for n, _ in dialogues],
            "job_ids": job_ids,
            "npc_ids": sorted(set(npcs)),
            "city_ents": ents,
            "flags": sorted(flags),
            "lore_count": len(lore.get("lore", [])) if isinstance(lore, dict) and isinstance(lore.get("lore"), list) else 0,
        }

    def props(self):
        names = set()
        for layer in LAYERS:
            d = self.path("assets", layer, "prop")
            if os.path.isdir(d):
                names.update(f[:-4] for f in os.listdir(d) if f.lower().endswith(".png") and not f.startswith("."))
        return sorted(names)

    # -- assets
    def _scan_layer(self, layer):
        """{rel path: full path} of every PNG of one layer (dot folders like .trash skipped)."""
        base = self.path("assets", layer)
        out = {}
        if not os.path.isdir(base):
            return out
        for dp, dn, fn in os.walk(base):
            dn[:] = sorted(d for d in dn if not d.startswith("."))
            for f in sorted(fn):
                if f.lower().endswith(".png") and not f.startswith("."):
                    full = os.path.join(dp, f)
                    out[os.path.relpath(full, base).replace(os.sep, "/")] = full
        return out

    def _anchors(self):
        """{name: {dir: [frame anchors]}} from *_anchors.json, hand before fix (like the build)."""
        out = {}
        for layer in ("hand", "fix"):
            base = self.path("assets", layer)
            if not os.path.isdir(base):
                continue
            for dp, dn, fn in os.walk(base):
                dn[:] = sorted(d for d in dn if not d.startswith("."))
                for f in sorted(fn):
                    if not f.endswith("_anchors.json"):
                        continue
                    try:
                        with open(os.path.join(dp, f)) as fh:
                            data = json.load(fh)
                    except (OSError, ValueError):
                        continue
                    for name, dirs in data.items():
                        if isinstance(dirs, dict):
                            for d, frames in dirs.items():
                                if isinstance(frames, list):
                                    out.setdefault(name, {}).setdefault(d, frames)
        return out

    def assets(self):
        """One entry per image stem: the layer that wins (D16), its cells, and whether it hides others."""
        found = {}      # stem -> [(layer, rel, full)] in layer order
        for layer in LAYERS:
            for rel, full in self._scan_layer(layer).items():
                stem = os.path.basename(rel)[:-4]
                found.setdefault(stem, []).append((layer, rel, full))
        anchors = self._anchors()
        out = []
        for stem in sorted(found):
            layer, rel, full = found[stem][0]
            name, d = spec.parse(stem)
            sp = spec.info(name)
            try:
                w, h = png_size(full)
            except (OSError, ValueError):
                w = h = 0
            if layer == "src" or not w:
                cw, ch = sp.cell or (w, h)
                frames = sp.frames or 1
            else:
                cw, ch = sp_build.cell_of(sp, _Shape(w, h), name)
                frames = max(1, w // cw) if cw else 1
            e = {"path": layer + "/" + rel, "rel": rel, "name": stem, "sprite": name, "dir": d,
                 "group": rel.split("/")[0] if "/" in rel else "", "layer": layer,
                 "layers": [l for l, _, _ in found[stem]], "w": w, "h": h, "cell_w": cw, "cell_h": ch,
                 "frames": frames, "overridden": len(found[stem]) > 1, "kind": sp.kind,
                 "anchor": list(spec.anchor_for(name, (cw, ch))) if sp.kind == "sprite" else None}
            a = anchors.get(name, {}).get(d)
            if a is not None:
                e["anchors"] = a
            out.append(e)
        return out

    def asset_file(self, layer, rel):
        if layer not in LAYERS:
            raise HttpError(404, "no layer %s" % layer)
        base = self.path("assets", layer)
        full = self.safe_join(base, rel)
        if not os.path.isfile(full) and rel.startswith(layer + "/"):
            full = self.safe_join(base, rel[len(layer) + 1:])      # the spec's path form, layer first
        if not full.lower().endswith(".png") or not os.path.isfile(full):
            raise HttpError(404, "no image %s/%s" % (layer, rel))
        return full

    def _check_one(self, e, full):
        """[(level, msg)] for one winning image (src images are converted by the build, so skipped)."""
        if e["layer"] == "src" or e["kind"] in ("ref", "xmb"):
            return []
        name, sp = e["sprite"], spec.info(e["sprite"])
        out = []
        try:
            img = read_png(full)
        except Exception as ex:                       # noqa: anything unreadable is one error
            return [("error", "cannot read: %s" % ex)]
        cw, ch = e["cell_w"], e["cell_h"]
        if sp.cell and (img.shape[0] != sp.cell[1] or img.shape[1] % sp.cell[0]) and not name.startswith(("neon_sign_", "tex_")):
            out.append(("error", "size %dx%d is not a strip of %dx%d cells" % (img.shape[1], img.shape[0], sp.cell[0], sp.cell[1])))
        for m in sp_build.size_problems(name, (cw, ch), e["frames"]):
            out.append(("error", m))
        limit = sp_build.T4_COLOURS if (sp.kind == "sprite" and sp.fmt == 4) else 0
        for m in sheet_check(img, max_colors=limit, fx=sp.fx):
            lvl = "error" if m.startswith("reserved") else "warn"
            if m.endswith("> %d" % limit) and limit:
                m += " (T4: the build merges the rarest)"
            elif "outside the palette" in m:
                m += " (the build moves them to the nearest)"
            out.append((lvl, m))
        if sp.kind == "texture" and e["frames"] == 1:
            r = sp_image.seam_ratio(img)
            if r > SEAM_LIMIT:
                out.append(("warn", "seam ratio %.2f > %.1f: the texture does not tile" % (r, SEAM_LIMIT)))
        a = e.get("anchors")
        if a is not None:
            if len(a) != e["frames"]:
                out.append(("warn", "%d anchor frames for %d frames: the build ignores them" % (len(a), e["frames"])))
            for k, fr in enumerate(a):
                g = fr.get("gun") if isinstance(fr, dict) else None
                if g is not None and not (0 <= g[0] < cw and 0 <= g[1] < ch):
                    out.append(("warn", "gun anchor %s of frame %d outside the %dx%d cell" % (list(g), k, cw, ch)))
        return out

    def asset_checks(self):
        out = []
        for e in self.assets():
            full = self.asset_file(e["layer"], e["rel"])
            try:
                st = os.stat(full)
                key = (full, st.st_mtime_ns, st.st_size, json.dumps(e.get("anchors")))
            except OSError:
                continue
            with self._lock:
                res = self._check_cache.get(key)
            if res is None:
                res = self._check_one(e, full)
                with self._lock:
                    self._check_cache[key] = res
            out.extend({"path": e["path"], "level": l, "msg": m} for l, m in res)
        return out

    # -- hand layer (D16)
    def _hand_rel(self, rel):
        segs = rel.split("/")
        if len(segs) < 2 or not rel.lower().endswith(".png") or any(not SEG_RE.match(s) for s in segs):
            raise HttpError(400, "hand path must be <group>/<name>.png: %s" % rel)
        return self.safe_join(self.path("assets", "hand"), rel)

    def save_hand(self, rel, data):
        full = self._hand_rel(rel)
        if data[:8] != b"\x89PNG\r\n\x1a\n":
            raise HttpError(400, "body is not a PNG")
        fd, tmp = tempfile.mkstemp(suffix=".png", dir=self.root)
        try:
            with os.fdopen(fd, "wb") as f:
                f.write(data)
            try:
                img = read_png(tmp)
            except Exception as ex:                   # noqa
                raise HttpError(400, "unreadable PNG: %s" % ex)
            fix = self.path("assets", "fix", *rel.split("/"))
            if os.path.isfile(fix):
                w, h = png_size(fix)
                if (img.shape[1], img.shape[0]) != (w, h):
                    raise HttpError(400, "size %dx%d differs from assets/fix (%dx%d): the editor never resizes"
                                    % (img.shape[1], img.shape[0], w, h))
            os.makedirs(os.path.dirname(full), exist_ok=True)
            os.replace(tmp, full)
            tmp = None
        finally:
            if tmp and os.path.exists(tmp):
                os.remove(tmp)
        return {"ok": True, "path": "hand/" + rel}

    def revert_hand(self, rel):
        full = self._hand_rel(rel)
        if not os.path.isfile(full):
            raise HttpError(404, "no hand file %s" % rel)
        trash = self.path("assets", "hand", ".trash", *rel.split("/")[:-1])
        os.makedirs(trash, exist_ok=True)
        stem = os.path.basename(rel)[:-4]
        dst = os.path.join(trash, "%s.%s.png" % (stem, time.strftime("%Y%m%d-%H%M%S")))
        n = 1
        while os.path.exists(dst):
            dst = os.path.join(trash, "%s.%s-%d.png" % (stem, time.strftime("%Y%m%d-%H%M%S"), n)); n += 1
        shutil.move(full, dst)
        return {"ok": True, "trash": os.path.relpath(dst, self.root).replace(os.sep, "/")}

    # -- maps
    def map_mod(self, kind):
        if kind not in MAP_KINDS:
            raise HttpError(404, "unknown map kind %s" % kind)
        mod = self.kind_module(kind)
        if mod is None:
            raise HttpError(501, "tools/mapgen/%s.py is not written yet: %s maps cannot be read or checked" % (kind, kind))
        return mod

    def _map_path(self, kind, name):
        if not NAME_RE.match(name or ""):
            raise HttpError(400, "map names are [a-z0-9_]+: %r" % name)
        return self.safe_join(self.path(*MAP_DIRS[kind]), name + ".json")

    def map_list(self, kind):
        self.map_mod(kind)
        d = self.path(*MAP_DIRS[kind])
        if not os.path.isdir(d):
            return []
        return sorted(f[:-5] for f in os.listdir(d) if f.endswith(".json") and NAME_RE.match(f[:-5]))

    def map_get(self, kind, name):
        self.map_mod(kind)
        p = self._map_path(kind, name)
        if not os.path.isfile(p):
            raise HttpError(404, "no %s map %s" % (kind, name))
        with open(p) as f:
            return json.load(f)

    @staticmethod
    def _issues(mod, doc):
        try:
            return list(mod.validate(doc))
        except Exception as ex:                       # noqa: a validator crash is one error, not a 500
            return [mapgen.issue("error", "validator failed: %s: %s" % (type(ex).__name__, ex))]

    def map_check(self, kind, doc):
        return self._issues(self.map_mod(kind), doc)

    def map_put(self, kind, name, doc):
        mod = self.map_mod(kind)
        p = self._map_path(kind, name)
        if not isinstance(doc, dict):
            raise HttpError(400, "a map document is a JSON object")
        extra = []
        key = MAP_NAME_KEY.get(kind, "name")
        if doc.get(key) not in (None, name):
            extra.append(mapgen.issue("warn", "%s %r in the document changed to the file name %r" % (key, doc.get(key), name)))
        doc = dict(doc, **{key: name})
        issues = extra + self._issues(mod, doc)
        dumps = getattr(mod, "dumps", None)
        text = dumps(doc) if callable(dumps) else json.dumps(doc, indent=2, ensure_ascii=False) + "\n"
        self._write_text(p, text)
        return {"ok": True, "issues": issues}

    def map_delete(self, kind, name):
        self.map_mod(kind)
        p = self._map_path(kind, name)
        if not os.path.isfile(p):
            raise HttpError(404, "no %s map %s" % (kind, name))
        trash = self.path("data", ".trash", *MAP_DIRS[kind][1:])
        os.makedirs(trash, exist_ok=True)
        shutil.move(p, os.path.join(trash, "%s.%s.json" % (name, time.strftime("%Y%m%d-%H%M%S"))))
        return {"ok": True}

    # -- data (D17, D18)
    def _data_path(self, name, schema=False):
        if name not in DATA_NAMES:
            raise HttpError(404, "unknown data %s" % name)
        return self.path("data", name + (".schema.json" if schema else ".json"))

    def data_get(self, name, schema=False):
        p = self._data_path(name, schema)
        if not os.path.isfile(p):
            raise HttpError(404, "data/%s is not there yet" % os.path.basename(p))
        with open(p) as f:
            return json.load(f)

    def validate_data(self, name, doc):
        mod = self.kind_module(name)
        if mod is not None and hasattr(mod, "validate"):
            return self._issues(mod, doc)
        try:
            schema = self.data_get(name, schema=True)
        except HttpError:
            return []
        return schema_issues(schema, doc)

    def data_put(self, name, doc):
        p = self._data_path(name)
        if not isinstance(doc, dict):
            raise HttpError(400, "data/%s.json is a JSON object" % name)
        issues = self.validate_data(name, doc)
        mod = self.kind_module(name)
        dumps = getattr(mod, "dumps", None) if mod is not None else None
        self._write_text(p, dumps(doc) if callable(dumps) else json.dumps(doc, indent=2, ensure_ascii=False) + "\n")
        return {"ok": True, "issues": issues}

    # -- build (D19)
    def build(self, target):
        if target not in BUILD_TARGETS:
            raise HttpError(404, "unknown build target %s" % target)
        cmd = self.build_cmd + ([target] if self.build_cmd[:1] == ["make"] else [])
        t0 = time.time()
        try:
            r = subprocess.run(cmd, cwd=self.root, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                               timeout=self.build_timeout)
            log = r.stdout.decode("utf-8", "replace")
            ok = r.returncode == 0
            log += "\n[%s: exit %d after %.1f s]\n" % (" ".join(cmd), r.returncode, time.time() - t0)
        except subprocess.TimeoutExpired as ex:
            log = (ex.output or b"").decode("utf-8", "replace")
            log += "\n[%s: timed out after %s s]\n" % (" ".join(cmd), self.build_timeout)
            ok = False
        except OSError as ex:
            log, ok = "cannot run %s: %s\n" % (" ".join(cmd), ex), False
        return {"ok": ok, "log": log, "target": target}

    # -- helpers
    def _write_text(self, path, text):
        os.makedirs(os.path.dirname(path), exist_ok=True)
        fd, tmp = tempfile.mkstemp(suffix=".tmp", dir=os.path.dirname(path))
        with os.fdopen(fd, "w", encoding="utf-8") as f:
            f.write(text)
        os.replace(tmp, path)


def schema_issues(schema, value, path=()):
    """The D18 JSON-Schema subset (type, enum, minimum, maximum, properties, items, required) ->
    [Issue]; used when tools/mapgen has no module for the data (the JS form checks the same)."""
    out = []
    where = ".".join(str(p) for p in path) or "(root)"
    t = schema.get("type")
    ok = {"object": lambda v: isinstance(v, dict), "array": lambda v: isinstance(v, list),
          "integer": lambda v: isinstance(v, int) and not isinstance(v, bool),
          "number": lambda v: isinstance(v, (int, float)) and not isinstance(v, bool),
          "string": lambda v: isinstance(v, str), "boolean": lambda v: isinstance(v, bool)}
    if t in ok and not ok[t](value):
        return [mapgen.issue("error", "%s: must be %s" % (where, "an " + t if t[0] in "aeiou" else "a " + t))]
    if "enum" in schema and value not in schema["enum"]:
        out.append(mapgen.issue("error", "%s: must be one of %s" % (where, schema["enum"])))
    if isinstance(value, (int, float)) and not isinstance(value, bool):
        if "minimum" in schema and value < schema["minimum"]:
            out.append(mapgen.issue("error", "%s: %s < minimum %s" % (where, value, schema["minimum"])))
        if "maximum" in schema and value > schema["maximum"]:
            out.append(mapgen.issue("error", "%s: %s > maximum %s" % (where, value, schema["maximum"])))
    if isinstance(value, dict):
        for k in schema.get("required", []):
            if k not in value:
                out.append(mapgen.issue("error", "%s: missing %s" % (where, k)))
        for k, sub in schema.get("properties", {}).items():
            if k in value:
                out.extend(schema_issues(sub, value[k], path + (k,)))
    if isinstance(value, list) and isinstance(schema.get("items"), dict):
        for i, v in enumerate(value):
            out.extend(schema_issues(schema["items"], v, path + (i,)))
    return out


# ------------------------------------------------------------------ HTTP

class Handler(BaseHTTPRequestHandler):
    server_version = "WORKSHOP/1"
    editor = None              # set by make_server
    quiet = False

    def log_message(self, fmt, *args):
        if not self.quiet:
            sys.stderr.write("[workshop] %s %s\n" % (self.address_string(), fmt % args))

    # -- responses
    def send(self, status, body, ctype):
        if isinstance(body, str):
            body = body.encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(body)

    def send_json(self, obj, status=200):
        self.send(status, json.dumps(obj, ensure_ascii=False), "application/json")

    def body(self):
        n = int(self.headers.get("Content-Length") or 0)
        if n > MAX_BODY:
            raise HttpError(413, "body over %d bytes" % MAX_BODY)
        return self.rfile.read(n) if n else b""

    def body_json(self):
        try:
            return json.loads(self.body().decode("utf-8"))
        except (UnicodeDecodeError, ValueError) as ex:
            raise HttpError(400, "body is not JSON: %s" % ex)

    # -- guard (D82): only this origin may talk to us
    def guard(self):
        port = self.server.server_address[1]
        own = {"127.0.0.1:%d" % port, "localhost:%d" % port, "[::1]:%d" % port}
        host = self.headers.get("Host", "")
        if host not in own:
            raise HttpError(403, "Host %r refused" % host)
        origin = self.headers.get("Origin")
        if origin is not None and urllib.parse.urlsplit(origin).netloc not in own:
            raise HttpError(403, "Origin %r refused" % origin)

    def dispatch(self, method):
        try:
            self.guard()
            raw = urllib.parse.urlsplit(self.path).path
            if raw.startswith("/api/"):
                return self.api(method, raw)
            if raw.startswith("/assets/"):
                if method not in ("GET", "HEAD"):
                    raise HttpError(405, "read only")
                return self.asset(raw)
            if method not in ("GET", "HEAD"):
                raise HttpError(405, "read only")
            return self.static(raw)
        except HttpError as e:
            self.send(e.status, e.msg, "text/plain; charset=utf-8")
        except Exception as e:                        # noqa
            import traceback
            traceback.print_exc()
            self.send(500, "%s: %s" % (type(e).__name__, e), "text/plain; charset=utf-8")

    do_GET = lambda self: self.dispatch("GET")
    do_HEAD = lambda self: self.dispatch("HEAD")
    do_PUT = lambda self: self.dispatch("PUT")
    do_POST = lambda self: self.dispatch("POST")
    do_DELETE = lambda self: self.dispatch("DELETE")

    # -- routes
    @staticmethod
    def segments(raw, skip):
        """URL path -> decoded segments after the first `skip`; an encoded '/' or '..' is refused."""
        parts = raw.split("/")[1 + skip:]
        out = []
        for p in parts:
            s = urllib.parse.unquote(p)
            if "/" in s or "\\" in s or s in ("..", ".") or "\x00" in s:
                raise HttpError(403, "path not allowed")
            out.append(s)
        return out

    def static(self, raw):
        rel = "/".join(self.segments(raw, 0)) or "index.html"
        if rel.endswith("/"):
            rel += "index.html"
        full = Editor.safe_join(WEB, rel)
        if not os.path.isfile(full):
            raise HttpError(404, "not found: /%s" % rel)
        with open(full, "rb") as f:
            data = f.read()
        self.send(200, data, TYPES.get(os.path.splitext(full)[1].lower(), "application/octet-stream"))

    def asset(self, raw):
        segs = self.segments(raw, 1)
        if len(segs) < 2:
            raise HttpError(404, "no image")
        full = self.editor.asset_file(segs[0], "/".join(segs[1:]))
        with open(full, "rb") as f:
            self.send(200, f.read(), "image/png")

    def api(self, method, raw):
        ed = self.editor
        s = self.segments(raw, 1)        # after /api/
        route = s[0] if s else ""
        n = len(s)

        def only(*allowed):
            if method not in allowed:
                raise HttpError(405, "%s not allowed on %s" % (method, raw))

        if route == "meta" and n == 1:
            only("GET"); return self.send_json(ed.meta())
        if route == "assets" and n == 1:
            only("GET"); return self.send_json(ed.assets())
        if route == "assets" and n == 2 and s[1] == "check":
            only("GET"); return self.send_json(ed.asset_checks())
        if route == "hand" and n >= 2:
            rel = "/".join(s[1:])
            only("PUT", "DELETE")
            if method == "PUT":
                return self.send_json(ed.save_hand(rel, self.body()))
            return self.send_json(ed.revert_hand(rel))
        if route == "maps" and n == 2:
            only("GET"); return self.send_json(ed.map_list(s[1]))
        if route == "maps" and n == 3 and s[2] == "check" and method == "POST":
            return self.send_json(ed.map_check(s[1], self.body_json()))
        if route == "maps" and n == 3:
            only("GET", "PUT", "DELETE")
            if method == "GET":
                return self.send_json(ed.map_get(s[1], s[2]))
            if method == "PUT":
                return self.send_json(ed.map_put(s[1], s[2], self.body_json()))
            return self.send_json(ed.map_delete(s[1], s[2]))
        if route == "data" and n == 2:
            only("GET", "PUT")
            if method == "GET":
                return self.send_json(ed.data_get(s[1]))
            return self.send_json(ed.data_put(s[1], self.body_json()))
        if route == "data" and n == 3 and s[2] == "schema":
            only("GET"); return self.send_json(ed.data_get(s[1], schema=True))
        if route == "build" and n == 2:
            only("POST"); return self.send_json(ed.build(s[1]))
        raise HttpError(404, "no API route %s %s" % (method, raw))


def make_server(root=REPO, port=PORT, quiet=True, **kw):
    """A ThreadingHTTPServer on 127.0.0.1 for the repo at root (port 0 = any free port)."""
    ed = Editor(root, **kw)
    handler = type("BoundHandler", (Handler,), {"editor": ed, "quiet": quiet})
    httpd = ThreadingHTTPServer(("127.0.0.1", port), handler)
    httpd.daemon_threads = True
    httpd.editor = ed
    return httpd


def main(argv=None):
    import argparse, webbrowser
    ap = argparse.ArgumentParser(prog="python3 -m tools.editor", description="CHROME//OVERDRIVE WORKSHOP editor")
    ap.add_argument("--port", type=int, default=PORT)
    ap.add_argument("--no-browser", action="store_true", help="do not open the browser")
    ap.add_argument("--root", default=REPO, help="repo to edit (default: this checkout)")
    a = ap.parse_args(argv)
    try:
        httpd = make_server(os.path.abspath(a.root), a.port, quiet=False)
    except OSError as ex:
        print("cannot listen on 127.0.0.1:%d: %s (another WORKSHOP running? try --port)" % (a.port, ex))
        return 1
    url = "http://127.0.0.1:%d/" % httpd.server_address[1]
    print("WORKSHOP on %s  (repo %s)  Ctrl+C stops it" % (url, httpd.editor.root))
    if not a.no_browser:
        threading.Timer(0.3, lambda: webbrowser.open(url)).start()
    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        print("\nstopped")
    finally:
        httpd.server_close()
    return 0
