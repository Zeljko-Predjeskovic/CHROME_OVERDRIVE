"""Dialogues (docs/CITY_SPEC.md C15, C16): data/dialogue/<id>.json becomes src/gen/dialogue_gen.{c,h},
one DlgTable (src/city/citydata.h). Conditions and effects are compiled to CityOp rows; flags by
their stable id (FLG_*, data/flags.json), jobs by JB_* (src/gen/jobs_gen.h).

Format (one file per dialogue, file name = id):
  {"format": 1, "id": "vex", "speaker": "VEX", "faction": "fixers", "portrait": "portrait_vex",
   "start": ["node", ...],                     first node whose `if` holds starts the talk
   "nodes": {"node": {"text": "...", "if": [...], "do": [...],
                      "choices": [{"text": "...", "goto": "node" | "end", "if": [...], "do": [...]}]}}}"""
import json, re
from tools.mapgen import issue
from tools.mapgen import cityops as co

OUT_C = "src/gen/dialogue_gen.c"
OUT_H = "src/gen/dialogue_gen.h"
TOP_KEYS = ("format", "id", "speaker", "faction", "portrait", "start", "nodes", "name")
NODE_KEYS = ("text", "if", "do", "choices")
CHOICE_KEYS = ("text", "goto", "if", "do")
CHOICES_MAX = 4
NODES_MAX = 255
SPEAKER_MAX = 16


def load_all():
    return co.dialogue_docs()


def validate(doc):
    errs, warns = [], []
    if not isinstance(doc, dict):
        return [issue("error", "a dialogue is a JSON object")]
    for k in doc:
        if k not in TOP_KEYS and not k.startswith("_"):     # `_layout` etc.: editor data, ignored
            errs.append(f"{k}: unknown field")
    if doc.get("format") != 1:
        errs.append("format: must be 1")
    did = doc.get("id")
    if not isinstance(did, str) or not co.NAME_RE.match(did):
        errs.append("id: [a-z0-9_]+ required")
    elif doc.get("name") not in (None, did):
        errs.append(f"id: {did!r} must be the file name {doc.get('name')!r}")
    sp = doc.get("speaker")
    if not isinstance(sp, str) or not sp or len(sp) > SPEAKER_MAX or not all(32 <= ord(c) < 127 for c in sp):
        errs.append(f"speaker: 1..{SPEAKER_MAX} printable ASCII characters")
    if doc.get("faction") not in co.FACTIONS:
        errs.append(f"faction: one of {', '.join(co.FACTIONS)}, got {doc.get('faction')!r}")
    pt = doc.get("portrait")
    if pt is not None and (not isinstance(pt, str) or not co.NAME_RE.match(pt)):
        errs.append("portrait: a sprite name [a-z0-9_]+")
    nodes = doc.get("nodes")
    if not isinstance(nodes, dict) or not nodes:
        errs.append("nodes: at least one node")
        nodes = {}
    if len(nodes) > NODES_MAX:
        errs.append(f"nodes: at most {NODES_MAX}")
    start = doc.get("start")
    if not isinstance(start, list) or not start:
        errs.append("start: a list of at least one node id")
        start = []
    for s in start:
        if s not in nodes:
            errs.append(f"start: unknown node {s!r}")
    jobs = co.job_ids()
    jset = set(jobs) if jobs is not None else set()
    lore = co.lore_count()
    for nid, node in nodes.items():
        w = f"nodes.{nid}"
        if not co.NAME_RE.match(nid):
            errs.append(f"{w}: node ids are [a-z0-9_]+")
        if nid == "end":
            errs.append(f"{w}: 'end' is reserved (goto end closes the talk)")
        if not isinstance(node, dict):
            errs.append(f"{w}: a node is an object")
            continue
        for k in node:
            if k not in NODE_KEYS and not k.startswith("_"):
                errs.append(f"{w}.{k}: unknown field")
        errs += co.text_problems(node.get("text"), f"{w}.text", co.NODE_LINES)
        co.check_ops(node.get("if"), f"{w}.if", co.parse_cond, jset, errs)
        co.check_ops(node.get("do"), f"{w}.do", co.parse_effect, jset, errs, lore)
        chs = node.get("choices", [])
        if not isinstance(chs, list):
            errs.append(f"{w}.choices: a list")
            continue
        if len(chs) > CHOICES_MAX:
            errs.append(f"{w}.choices: {len(chs)} choices, at most {CHOICES_MAX}")
        for i, ch in enumerate(chs):
            cw = f"{w}.choices[{i}]"
            if not isinstance(ch, dict):
                errs.append(f"{cw}: a choice is an object")
                continue
            for k in ch:
                if k not in CHOICE_KEYS and not str(k).startswith("_"):
                    errs.append(f"{cw}.{k}: unknown field")
            errs += co.text_problems(ch.get("text"), f"{cw}.text", 1, co.CHOICE_COLS)
            if isinstance(ch.get("text"), str) and "\n" in ch["text"]:
                errs.append(f"{cw}.text: one line")
            g = ch.get("goto")
            if g != "end" and g not in nodes:
                errs.append(f"{cw}.goto: unknown node {g!r}")
            co.check_ops(ch.get("if"), f"{cw}.if", co.parse_cond, jset, errs)
            co.check_ops(ch.get("do"), f"{cw}.do", co.parse_effect, jset, errs, lore)
    # every node reachable from a start node
    seen, todo = set(), [s for s in start if s in nodes]
    while todo:
        n = todo.pop()
        if n in seen:
            continue
        seen.add(n)
        node = nodes.get(n)
        if isinstance(node, dict) and isinstance(node.get("choices", []), list):
            for ch in node.get("choices", []):
                if isinstance(ch, dict) and ch.get("goto") in nodes:
                    todo.append(ch["goto"])
    for n in nodes:
        if n not in seen and start:
            errs.append(f"nodes.{n}: not reachable from a start node")
    if start and all(isinstance(nodes.get(s), dict) and nodes[s].get("if") for s in start if s in nodes):
        warns.append("start: every start node has an `if`: the talk may not open (end with an unconditional node)")
    return [_with_node(issue("error", e)) for e in errs] + [_with_node(issue("warn", w)) for w in warns]


_NODE_RE = re.compile(r"^nodes\.([^.:\[]+)")


def _with_node(i):
    """issues about one node carry its id in `node` (the editor selects it)"""
    m = _NODE_RE.match(i["msg"])
    if m:
        i["node"] = m.group(1)
    return i


# ---------------------------------------------------------------- codegen

def _ops(pool, items, parse):
    at = len(pool)
    for s in items or []:
        pool.append(parse(s))
    return f"{{ {at}, {len(pool) - at} }}"


def generate(docs):
    docs = sorted((d for d in docs if isinstance(d, dict) and not any(i["level"] == "error" for i in validate(d))),
                  key=lambda d: d["id"])
    ops, choices, nodes, starts, dlgs = [], [], [], [], []
    for d in docs:
        names = list(d["nodes"])
        node0, start0 = len(nodes), len(starts)
        for s in d["start"]:
            starts.append(names.index(s))
        for nid in names:
            n = d["nodes"][nid]
            ch0 = len(choices)
            for ch in n.get("choices", []):
                go = -1 if ch["goto"] == "end" else names.index(ch["goto"])
                choices.append(f'{{ {co.c_str(ch["text"])}, {go}, {_ops(ops, ch.get("if"), co.parse_cond)}, '
                               f'{_ops(ops, ch.get("do"), co.parse_effect)} }}')
            nodes.append(f'{{ {co.c_str(n["text"])}, {_ops(ops, n.get("if"), co.parse_cond)}, '
                         f'{_ops(ops, n.get("do"), co.parse_effect)}, {ch0}, {len(n.get("choices", []))} }},'
                         f'   /* {d["id"]}.{nid} */')
        dlgs.append(f'{{ {co.c_str(d["id"])}, {co.c_str(d["speaker"])}, {co.c_str(d.get("portrait"))}, '
                    f'{co.FACTIONS.index(d["faction"])}, {len(d["start"])}, {start0}, {node0}, {len(names)} }}')
    h = ("/* GENERATED by `make data` (python3 -m tools.mapgen) from data/dialogue/ - do not edit.\n"
         " * Dialogues (docs/CITY_SPEC.md C15): the table dialogue.c reads. */\n"
         "#ifndef DIALOGUE_GEN_H\n#define DIALOGUE_GEN_H\n#include \"city/citydata.h\"\n\n"
         f"#define DLG_GEN_COUNT {len(dlgs)}\n"
         "extern const DlgTable g_dlg_table;\n\n#endif\n")
    c = ["/* GENERATED by `make data` (python3 -m tools.mapgen) from data/dialogue/ - do not edit. */",
         "#include <stddef.h>", '#include "gen/dialogue_gen.h"', '#include "gen/flags_gen.h"', '#include "gen/jobs_gen.h"', ""]
    c.append("static const CityOp k_op[] = {")
    c += [f"    {co.c_op(o)}," for o in ops] or ["    { 0, 0, 0 },"]
    c.append("};")
    c.append("static const DlgChoiceDef k_choice[] = {")
    c += [f"    {x}," for x in choices] or ["    { NULL, -1, { 0, 0 }, { 0, 0 } },"]
    c.append("};")
    c.append("static const DlgNodeDef k_node[] = {")
    c += [f"    {x}" for x in nodes] or ["    { NULL, { 0, 0 }, { 0, 0 }, 0, 0 },"]
    c.append("};")
    c.append("static const uint8_t k_start[] = { " + (", ".join(str(s) for s in starts) or "0") + " };")
    c.append("static const DlgDef k_dlg[] = {")
    c += [f"    {x}," for x in dlgs] or ["    { NULL, NULL, NULL, 0, 0, 0, 0, 0 },"]
    c.append("};")
    c.append(f"const DlgTable g_dlg_table = {{ k_dlg, {len(dlgs)}, k_node, k_choice, k_start, k_op }};")
    return {OUT_H: h, OUT_C: "\n".join(c) + "\n"}


def dumps(doc):
    """The file text the editor writes: top-level keys one per line, every node on its own line,
    compact inside - the layout of the committed files, so load -> save is byte-identical."""
    def compact(v):
        return json.dumps(v, ensure_ascii=False)
    lines = []
    for k, v in doc.items():
        if k == "name":
            continue
        if k == "nodes" and isinstance(v, dict):
            body = ",\n".join(f"    {compact(nk)}: {compact(nv)}" for nk, nv in v.items())
            lines.append(f"  {compact(k)}: {{\n{body}\n  }}")
        else:
            lines.append(f"  {compact(k)}: {compact(v)}")
    return "{\n" + ",\n".join(lines) + "\n}\n"
