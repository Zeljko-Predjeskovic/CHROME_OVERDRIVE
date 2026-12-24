"""Enemy data (docs/EDITOR_SPEC.md D17, D18): data/enemies.json, described by
data/enemies.schema.json, becomes src/gen/enemies_gen.{c,h}: one EnemyDef per AiKind in g_enemy.

The C struct is derived from the schema: every kind's object property is a group (a sub-struct of
EnemyDef shared by all kinds that have it), `phases` is the boss's array. A kind without a group gets
zeros there; AI_NONE is an all-zero row. Body, gun and boss phase values are also written as #define
constants, for C static initializers (the GunDef tables in movesets.c, g_tune in combat.c,
g_boss_phase in boss.c)."""
import json, math, os, struct
from tools.mapgen import DATA, issue

DATA_PATH = os.path.join(DATA, "enemies.json")
SCHEMA_PATH = os.path.join(DATA, "enemies.schema.json")
OUT_C = "src/gen/enemies_gen.c"
OUT_H = "src/gen/enemies_gen.h"

KINDS = ("punk", "gunslinger", "drone", "razor", "swarm", "boss", "enforcer")   # AiKind order after AI_NONE
C_KIND = {"punk": "AI_STREET_PUNK", "gunslinger": "AI_GUNSLINGER", "drone": "AI_DRONE",
          "razor": "AI_RAZOR", "swarm": "AI_SWARM", "boss": "AI_BOSS", "enforcer": "AI_ENFORCER"}
BOSS_PHASES = 3                                                         # AI_BOSS_STAGES, BOSS_PHASES
CONST_GROUPS = ("body", "gun")                                          # also as #define constants
C_TYPE = {"integer": "int", "number": "float", "boolean": "int"}


def load_schema():
    with open(SCHEMA_PATH) as f:
        return json.load(f)


def load_all():
    if not os.path.exists(DATA_PATH):
        return []
    with open(DATA_PATH) as f:
        doc = json.load(f)
    if isinstance(doc, dict):
        doc.setdefault("name", "enemies")
    return [doc]


# ---------------------------------------------------------------- validation

def _is_int(v):
    return isinstance(v, int) and not isinstance(v, bool)


def _check(s, v, path, out):
    """The JSON-Schema subset of D18, plus: no properties the schema does not know."""
    t = s.get("type")
    ok = {"object": isinstance(v, dict), "array": isinstance(v, list), "integer": _is_int(v),
          "number": (_is_int(v) or isinstance(v, float)) and not (isinstance(v, float) and not math.isfinite(v)),
          "string": isinstance(v, str), "boolean": isinstance(v, bool)}.get(t, True)
    if not ok:
        out.append(issue("error", f"{path}: expected {t}, got {json.dumps(v)}"))
        return
    if "enum" in s and v not in s["enum"]:
        out.append(issue("error", f"{path}: {json.dumps(v)} is not one of {s['enum']}"))
    if t in ("integer", "number"):
        if "minimum" in s and v < s["minimum"]:
            out.append(issue("error", f"{path}: {v} is below the minimum {s['minimum']}"))
        if "maximum" in s and v > s["maximum"]:
            out.append(issue("error", f"{path}: {v} is above the maximum {s['maximum']}"))
    if t == "object":
        props = s.get("properties", {})
        for k in s.get("required", []):
            if k not in v:
                out.append(issue("error", f"{path}.{k}: missing"))
        for k, sub in v.items():
            if k not in props:
                out.append(issue("error", f"{path}.{k}: unknown field"))
            else:
                _check(props[k], sub, f"{path}.{k}", out)
    if t == "array" and "items" in s:
        for i, sub in enumerate(v):
            _check(s["items"], sub, f"{path}[{i}]", out)


def _pair(out, where, g, lo, hi, strict=False):
    if (g[lo] >= g[hi]) if strict else (g[lo] > g[hi]):
        out.append(issue("error", f"{where}: {lo} {g[lo]} must be {'below' if strict else 'at most'} {hi} {g[hi]}"))


def _cross(doc, out):
    kinds = doc["kinds"]
    if list(kinds) != list(KINDS):
        out.append(issue("error", f"kinds: must be in AiKind order {list(KINDS)}, got {list(kinds)}"))
    for k, rec in kinds.items():
        if not all(32 <= ord(c) < 127 and c not in '"\\' for c in rec["name"]):
            out.append(issue("error", f"{k}.name: printable ASCII without quotes or backslashes only"))
        if "drop" in rec:
            d = rec["drop"]
            _pair(out, f"{k}.drop", d, "credits_min", "credits_max")
            if d["weapon_pct"] + d["implant_pct"] > 100:
                out.append(issue("error", f"{k}.drop: weapon_pct + implant_pct share one roll and must be at most 100"))
        if "punk" in rec:
            _pair(out, f"{k}.punk", rec["punk"], "stop_dist", "attack_dist")
            _pair(out, f"{k}.punk", rec["punk"], "wait_near", "wait_far", strict=True)
        if "ranged" in rec:
            r = rec["ranged"]
            _pair(out, f"{k}.ranged", r, "flee_dist", "keep_near")
            _pair(out, f"{k}.ranged", r, "keep_near", "keep_far", strict=True)
            _pair(out, f"{k}.ranged", r, "shoot_min", "shoot_max")
        if "razor" in rec:
            _pair(out, f"{k}.razor", rec["razor"], "wait_near", "wait_far", strict=True)
        if "boss" in rec:
            _pair(out, f"{k}.boss", rec["boss"], "wait_near", "wait_far", strict=True)
            _pair(out, f"{k}.boss", rec["boss"], "back_near", "back_far", strict=True)
    # a drone (and the swarm, with the drone's gun) must fire slower than one shot of its gun lasts
    gun = kinds["drone"].get("gun")
    for k in ("drone", "swarm"):
        if gun and k in kinds[k]:
            shot = gun["aim_frames"] + (gun["burst"] - 1) * gun["burst_gap"]
            if kinds[k][k]["fire_period"] <= shot:
                out.append(issue("error", f"{k}.{k}: fire_period {kinds[k][k]['fire_period']} must be longer than "
                                          f"the drone gun's laser and burst ({shot} frames)"))
    if kinds["swarm"]["swarm"]["move_pct"] != kinds["drone"]["drone"]["move_pct"]:
        out.append(issue("warn", "swarm.swarm.move_pct differs from drone.drone.move_pct "
                                 "(V68: it walks like a drone; tests/test_feedback.c checks it)"))
    ph = kinds["boss"]["phases"]
    if len(ph) != BOSS_PHASES:
        out.append(issue("error", f"boss.phases: the boss has {BOSS_PHASES} phases (AI_BOSS_STAGES), got {len(ph)}"))
    # B24 (V80): the Enforcer has one decision row, and no gun to shoot with
    if "enforcer" in kinds:
        eph = kinds["enforcer"]["phases"]
        if len(eph) != 1:
            out.append(issue("error", f"enforcer.phases: the Enforcer has one row (V80), got {len(eph)}"))
        if any(p["shoot_pct"] > 0 or p["adds"] > 0 or p["add_guns"] > 0 or p["gang"] > 0 for p in eph):
            out.append(issue("error", "enforcer.phases: no gun and no gang (V80): shoot_pct, adds, add_guns, gang must be 0"))
    for k in ("boss", "enforcer"):
        ph = kinds.get(k, {}).get("phases", [])
        for i in range(1, len(ph)):
            if ph[i]["hp_pct"] >= ph[i - 1]["hp_pct"]:
                out.append(issue("error", f"{k}.phases[{i}].hp_pct: thresholds must descend "
                                          f"({ph[i - 1]['hp_pct']} then {ph[i]['hp_pct']})"))
        if ph and ph[-1]["hp_pct"] != 0:
            out.append(issue("error", f"{k}.phases[{len(ph) - 1}].hp_pct: the last phase runs to death, must be 0"))
        for i, p in enumerate(ph):
            w = f"{k}.phases[{i}]"
            _pair(out, w, p, "chain_min", "chain_max")
            if p["charge_pct"] > 0:
                _pair(out, w, p, "charge_min", "charge_max")
            if p["shoot_pct"] > 0:
                _pair(out, w, p, "shoot_min", "shoot_max")


def validate(doc):
    out = []
    _check(load_schema(), doc, "enemies", out)
    if not out:                       # the cross checks need a well-formed document
        _cross(doc, out)
    return out


# ---------------------------------------------------------------- C output

def c_float(v):
    """The shortest decimal that parses to the same float32, with an f: 26.0f, 0.1f, 1e-07f."""
    v = float(v)
    if not math.isfinite(v):
        raise ValueError(f"not a finite float: {v}")
    f32 = struct.unpack("<f", struct.pack("<f", v))[0]
    for p in range(1, 18):
        s = "%.*g" % (p, f32)
        if struct.unpack("<f", struct.pack("<f", float(s)))[0] == f32:
            break
    s = repr(float(s))                # the same digits, positional unless very large or small
    if "e" in s:
        m, e = s.split("e")
        s = m + "e" + str(int(e))
    elif "." not in s:
        s += ".0"
    return s + "f"


def _c_value(t, v):
    if t == "number":
        return c_float(v)
    if t == "boolean":
        return "1" if v else "0"
    return str(int(v))


def _struct_name(group):
    return "Enemy" + "".join(w.capitalize() for w in group.split("_"))


def _layout(schema):
    """[(group, [(field, schema)])] in first-seen order over the kinds, and the phase fields."""
    groups, phase = {}, None
    for k in KINDS:
        for g, gs in schema["properties"]["kinds"]["properties"][k]["properties"].items():
            if g == "name":
                continue
            if g == "phases":
                phase = list(gs["items"]["properties"].items())
                continue
            fields = groups.setdefault(g, {})
            for f, fs in gs["properties"].items():
                if f in fields and fields[f]["type"] != fs["type"]:
                    raise ValueError(f"{g}.{f}: different types in different kinds")
                fields.setdefault(f, fs)
    return [(g, list(fs.items())) for g, fs in groups.items()], phase


def _comment(text):
    return text.replace("*/", "* /")


HEAD = ("/* GENERATED by tools/mapgen/enemies.py from data/enemies.json (docs/EDITOR_SPEC.md D17).\n"
        " * Do not edit: change the JSON (or the ENEMIES tab of the editor) and run `make data`. */\n")


def _header(layout, phase, doc):
    groups = layout
    L = [HEAD, "#ifndef GEN_ENEMIES_GEN_H", "#define GEN_ENEMIES_GEN_H", '#include "combat/ai_kind.h"', "",
         f"#define ENEMY_BOSS_PHASES {BOSS_PHASES}", ""]
    for g, fields in groups + [("phase", phase)]:
        L.append("typedef struct {")
        for f, fs in fields:
            L.append(f"    {C_TYPE[fs['type']]} {f};".ljust(32) + f" /* {_comment(fs['title'])} */")
        L.append(f"}} {_struct_name(g)};")
        L.append("")
    L.append("typedef struct {")
    L.append("    const char *id;                  /* key in data/enemies.json, NULL for AI_NONE */")
    L.append("    const char *name;                /* display name */")
    for g, _ in groups:
        L.append(f"    {_struct_name(g)} {g};")
    L.append(f"    {_struct_name('phase')} phases[ENEMY_BOSS_PHASES];   /* the boss's phases by HP; the Enforcer's one row */")
    L.append("} EnemyDef;")
    L.append("extern const EnemyDef g_enemy[AI_KIND_COUNT];   /* indexed by AiKind */")
    L.append("")
    L.append("/* " + ", ".join(CONST_GROUPS) + " and phase values as constants, for C static initializers */")
    for k in KINDS:
        rec = doc["kinds"][k]
        for g in CONST_GROUPS:
            if g not in rec:
                continue
            for f, fs in dict(layout)[g]:
                if f in rec[g]:
                    L.append(f"#define ENEMY_{k.upper()}_{g.upper()}_{f.upper()} {_c_value(fs['type'], rec[g][f])}")
    for i, p in enumerate(doc["kinds"]["boss"].get("phases", [])):
        for f, fs in phase:
            L.append(f"#define ENEMY_BOSS_PHASE{i}_{f.upper()} {_c_value(fs['type'], p[f])}")
    L += ["", "#endif", ""]
    return "\n".join(L)


def _source(layout, phase, doc):
    L = [HEAD, '#include "gen/enemies_gen.h"', '#include "combat/ai.h"', "",
         "_Static_assert(ENEMY_BOSS_PHASES == AI_BOSS_STAGES, \"data/enemies.json: one phase per AI_BOSS_STAGES\");", "",
         "const EnemyDef g_enemy[AI_KIND_COUNT] = {", "    [AI_NONE] = { 0 },"]
    for k in KINDS:
        rec = doc["kinds"][k]
        L.append(f"    [{C_KIND[k]}] = {{")
        L.append(f'        .id = "{k}", .name = "{rec["name"]}",')
        for g, fields in layout:                       # schema order: the JSON's key order does not matter
            if g not in rec:
                continue
            vals = ", ".join(f".{f} = {_c_value(fs['type'], rec[g][f])}" for f, fs in fields if f in rec[g])
            L.append(f"        .{g} = {{ {vals} }},")
        if "phases" in rec:
            L.append("        .phases = {")
            for p in rec["phases"]:
                vals = ", ".join(f".{f} = {_c_value(fs['type'], p[f])}" for f, fs in phase)
                L.append(f"            {{ {vals} }},")
            L.append("        },")
        L.append("    },")
    L += ["};", ""]
    return "\n".join(L)


def generate(docs):
    if not docs:
        return {}
    layout, phase = _layout(load_schema())
    doc = docs[0]
    return {OUT_H: _header(layout, phase, doc), OUT_C: _source(layout, phase, doc)}
