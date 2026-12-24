"""Jobs (docs/CITY_SPEC.md C17-C22): data/jobs.json becomes src/gen/jobs_gen.{c,h}, one JobTable
(src/city/citydata.h) and a JB_<ID> index per job. The index is the job's place in the file and is
saved (done bits, the active job): new jobs go at the end (C61).

  {"format": 1, "jobs": [
    {"id": "dock_codes", "title": "DOCK CODES", "giver": "npc:vex",     npc:<id> | board | place:<entity id>
     "kind": "infil", "level": 0, "mission": "codes",                   or "kind": "run", "tier": 1
     "at": "warehouse_dock", "brief": "...",
     "reward": {"data": 60, "credits": 0, "rep": {"fixers": 10}, "flag": "dock_done"},
     "if": ["!flag:dock_done"], "repeat": false, "hours": [0, 24]}]}"""
import json, os
from tools.mapgen import issue
from tools.mapgen import cityops as co

OUT_C = "src/gen/jobs_gen.c"
OUT_H = "src/gen/jobs_gen.h"
JOB_KEYS = ("id", "title", "giver", "kind", "tier", "level", "mission", "at", "brief", "reward", "if", "repeat", "hours")
REWARD_KEYS = ("data", "credits", "rep", "flag")
TITLE_MAX = 20
TIER_MIN, TIER_MAX = 1, 4          # RUN_TIER_MAX (src/run/runmap.h)
LEVELS = 3                          # ST_LEVELS
MISSION_ENTRANCE = {"run": "run", "infil": "infil"}


def load_all():
    d = co.jobs_doc()
    if d is None:
        return []
    d.setdefault("name", "jobs")
    return [d]


def _int(v):
    return isinstance(v, int) and not isinstance(v, bool)


def _job_problems(j, k, ids, ents, dialogue_jobs, errs, warns):
    w = f"jobs[{k}]"
    if not isinstance(j, dict):
        errs.append(f"{w}: a job is an object")
        return
    jid = j.get("id")
    if isinstance(jid, str):
        w = f"jobs.{jid}"
    for key in j:
        if key not in JOB_KEYS and not key.startswith("_"):
            errs.append(f"{w}.{key}: unknown field")
    if not isinstance(jid, str) or not co.NAME_RE.match(jid):
        errs.append(f"{w}.id: [a-z0-9_]+ required")
    t = j.get("title")
    if not isinstance(t, str) or not t or len(t) > TITLE_MAX or not all(32 <= ord(c) < 127 for c in t):
        errs.append(f"{w}.title: 1..{TITLE_MAX} printable ASCII characters")
    errs += co.text_problems(j.get("brief"), f"{w}.brief", co.NODE_LINES)
    g = j.get("giver")
    if g == "board":
        pass
    elif isinstance(g, str) and g.startswith("npc:") and co.NAME_RE.match(g[4:]):
        if ents is None:
            warns.append(f"{w}.giver: no data/city/*.json yet, npc {g[4:]!r} not checked")
        elif not any(e.get("kind") == "npc" and g[4:] in (e.get("id"), e.get("dialogue")) for e in ents):
            errs.append(f"{w}.giver: no npc {g[4:]!r} in data/city")
        if isinstance(jid, str) and jid not in dialogue_jobs.get(g[4:], set()):
            warns.append(f"{w}.giver: dialogue {g[4:]!r} never offers or accepts this job")
    elif isinstance(g, str) and g.startswith("place:") and co.NAME_RE.match(g[6:]):
        if ents is not None and not any(e.get("id") == g[6:] for e in ents):
            errs.append(f"{w}.giver: no entity {g[6:]!r} in data/city")
        if j.get("at") != g[6:]:
            warns.append(f"{w}.at: a place job starts at its entity {g[6:]!r}")
    else:
        errs.append(f"{w}.giver: npc:<id>, board or place:<entity id>, got {g!r}")
    kind = j.get("kind")
    if kind == "run":
        if not _int(j.get("tier")) or not TIER_MIN <= j["tier"] <= TIER_MAX:
            errs.append(f"{w}.tier: a run needs tier {TIER_MIN}..{TIER_MAX}")
        for key in ("level", "mission"):
            if key in j:
                errs.append(f"{w}.{key}: only for infil jobs")
    elif kind == "infil":
        if not _int(j.get("level")) or not 0 <= j["level"] < LEVELS:
            errs.append(f"{w}.level: an infiltration needs level 0..{LEVELS - 1}")
        if j.get("mission") not in co.MISSIONS:
            errs.append(f"{w}.mission: one of {', '.join(co.MISSIONS)}")
        if "tier" in j:
            errs.append(f"{w}.tier: only for run jobs")
    else:
        errs.append(f"{w}.kind: run or infil, got {kind!r}")
    at = j.get("at")
    if not isinstance(at, str) or not co.NAME_RE.match(at):
        errs.append(f"{w}.at: the entrance entity id")
    elif ents is not None:
        e = next((e for e in ents if e.get("id") == at), None)
        if e is None:
            errs.append(f"{w}.at: no entity {at!r} in data/city")
        elif e.get("kind") != "entrance" or e.get("target") not in ("run", "infil"):
            warns.append(f"{w}.at: {at!r} is not a run / infil entrance")
        elif kind in MISSION_ENTRANCE and e.get("target") != MISSION_ENTRANCE[kind]:
            warns.append(f"{w}.at: a {kind} job at a {e.get('target')} entrance")
    r = j.get("reward", {})
    if not isinstance(r, dict):
        errs.append(f"{w}.reward: an object")
        r = {}
    for key in r:
        if key not in REWARD_KEYS and not key.startswith("_"):
            errs.append(f"{w}.reward.{key}: unknown field")
    for key in ("data", "credits"):
        if key in r and (not _int(r[key]) or not 0 <= r[key] <= co.N_MAX):
            errs.append(f"{w}.reward.{key}: 0..{co.N_MAX}")
    rep = r.get("rep", {})
    if not isinstance(rep, dict):
        errs.append(f"{w}.reward.rep: an object faction -> change")
        rep = {}
    for f, v in rep.items():
        if f not in co.FACTIONS:
            errs.append(f"{w}.reward.rep.{f}: unknown faction ({', '.join(co.FACTIONS)})")
        if not _int(v) or not -100 <= v <= 100:
            errs.append(f"{w}.reward.rep.{f}: -100..100")
    if "flag" in r and (not isinstance(r["flag"], str) or not co.NAME_RE.match(r["flag"])):
        errs.append(f"{w}.reward.flag: a flag name [a-z0-9_]+")
    co.check_ops(j.get("if"), f"{w}.if", co.parse_cond, ids, errs)
    if "repeat" in j and not isinstance(j["repeat"], bool):
        errs.append(f"{w}.repeat: true or false")
    h = j.get("hours", [0, 24])
    if not (isinstance(h, list) and len(h) == 2 and all(_int(x) and 0 <= x <= 24 for x in h)):
        errs.append(f"{w}.hours: [from, to] with 0..24")


def _dialogue_jobs():
    """dialogue id -> job ids it offers or accepts"""
    out = {}
    for d in co.dialogue_docs():
        s = out.setdefault(d.get("id"), set())
        for node in (d.get("nodes") or {}).values():
            if not isinstance(node, dict):
                continue
            items = list(node.get("do") or [])
            for ch in node.get("choices") or []:
                if isinstance(ch, dict):
                    items += list(ch.get("do") or [])
            for e in items:
                for pre in ("job:offer:", "job:accept:"):
                    if isinstance(e, str) and e.startswith(pre):
                        s.add(e[len(pre):])
    return out


def validate(doc):
    errs, warns = [], []
    if not isinstance(doc, dict):
        return [issue("error", "data/jobs.json is a JSON object")]
    for k in doc:
        if k not in ("format", "jobs", "name") and not k.startswith("_"):
            errs.append(f"{k}: unknown field")
    if doc.get("format") != 1:
        errs.append("format: must be 1")
    jobs = doc.get("jobs")
    if not isinstance(jobs, list):
        return [issue("error", "jobs: a list")]
    if len(jobs) > co.JOBS_MAX:
        errs.append(f"jobs: {len(jobs)} jobs, at most {co.JOBS_MAX} (WORLD_JOBS_MAX)")
    ids = [j.get("id") for j in jobs if isinstance(j, dict)]
    for i in sorted({x for x in ids if ids.count(x) > 1 and x is not None}):
        errs.append(f"jobs.{i}: duplicate id")
    ents = co.city_entities() if co.city_docs() else None
    djobs = _dialogue_jobs()
    for k, j in enumerate(jobs):
        _job_problems(j, k, set(ids), ents, djobs, errs, warns)
    return [issue("error", e) for e in errs] + [issue("warn", w) for w in warns]


def generate(docs):
    doc = docs[0] if docs else {"format": 1, "jobs": []}
    if any(i["level"] == "error" for i in validate(doc)):
        doc = {"format": 1, "jobs": []}
    jobs = doc["jobs"]
    ops, rows = [], []
    for j in jobs:
        at = len(ops)
        for s in j.get("if", []):
            ops.append(co.parse_cond(s))
        g = j["giver"]
        giver, gid = ("JG_BOARD", None) if g == "board" else ("JG_NPC", g[4:]) if g.startswith("npc:") else ("JG_PLACE", g[6:])
        r = j.get("reward", {})
        rep = ", ".join(str(r.get("rep", {}).get(f, 0)) for f in co.FACTIONS)
        flag = co.flag_c(r["flag"]) if r.get("flag") else "-1"
        h = j.get("hours", [0, 24])
        kind = "JOB_RUN" if j["kind"] == "run" else "JOB_INFIL"
        mission = co.MISSIONS.index(j["mission"]) if j["kind"] == "infil" else 0
        rows.append(f'    {{ {co.c_str(j["id"])}, {co.c_str(j["title"])}, {co.c_str(j["brief"])},\n'
                    f'      {giver}, {co.c_str(gid)}, {kind}, {j.get("tier", 0)}, {j.get("level", 0)}, {mission}, '
                    f'{co.c_str(j["at"])}, {r.get("data", 0)}, {r.get("credits", 0)}, {{ {rep} }}, {flag}, '
                    f'{{ {at}, {len(ops) - at} }}, {1 if j.get("repeat") else 0}, {h[0]}, {h[1]} }},')
    h = ["/* GENERATED by `make data` (python3 -m tools.mapgen) from data/jobs.json - do not edit.",
         " * Jobs (docs/CITY_SPEC.md C17): the table jobs.c reads; JB_* = index in the file (saved). */",
         "#ifndef JOBS_GEN_H", "#define JOBS_GEN_H", '#include "city/citydata.h"', "",
         f"#define JOB_GEN_COUNT {len(jobs)}"]
    if jobs:
        h.append("enum {")
        h += [f"    {co.job_c(j['id'])} = {i}," for i, j in enumerate(jobs)]
        h.append("};")
    h += ["extern const JobTable g_job_table;", "", "#endif", ""]
    c = ["/* GENERATED by `make data` (python3 -m tools.mapgen) from data/jobs.json - do not edit. */",
         "#include <stddef.h>", '#include "city/jobs.h"', '#include "gen/jobs_gen.h"', '#include "gen/flags_gen.h"', ""]
    c.append("static const CityOp k_op[] = {")
    c += [f"    {co.c_op(o)}," for o in ops] or ["    { 0, 0, 0 },"]
    c.append("};")
    c.append("static const JobDef k_job[] = {")
    c += rows or ['    { NULL, NULL, NULL, JG_BOARD, NULL, 0, 0, 0, 0, NULL, 0, 0, { 0, 0, 0, 0 }, -1, { 0, 0 }, 0, 0, 24 },']
    c.append("};")
    c.append(f"const JobTable g_job_table = {{ k_job, {len(jobs)}, k_op }};")
    return {OUT_H: "\n".join(h), OUT_C: "\n".join(c) + "\n"}


def dumps(doc):
    """The file text the editor writes: one job per line inside the list, so load -> save is
    byte-identical with the committed file."""
    lines = []
    for k, v in doc.items():
        if k == "name":
            continue
        if k == "jobs" and isinstance(v, list):
            body = ",\n".join("    " + json.dumps(j, ensure_ascii=False) for j in v)
            lines.append(f'  "jobs": [\n{body}\n  ]')
        else:
            lines.append(f"  {json.dumps(k)}: {json.dumps(v, ensure_ascii=False)}")
    return "{\n" + ",\n".join(lines) + "\n}\n"
