"""Shared parts of the city kinds (dialogue, jobs, flags; docs/CITY_SPEC.md C13, C15, C17): the
condition / effect grammar of C15 compiled to CityOp rows (src/city/citydata.h), the text wrap of
src/city/talk_layout.c (same algorithm, so the validator counts the lines the game draws), the stable
flag order (data/flags.json) and C string output. Not a kind of its own."""
import glob, json, os, re
from tools.mapgen import DATA

FACTIONS = ("jackals", "machine", "fixers", "street")          # Faction order (src/city/world.h)
VENDORS = ("clinic", "weapons", "blackmarket", "shop")           # CITY_VENDOR_* order (citydata.h)
MISSIONS = ("codes", "rescue", "data")
TALK_COLS = 38                                                    # talk_layout.h TALK_COLS
CHOICE_COLS = 36                                                  # a choice line: 38 minus the cursor
NODE_LINES = 4
FLAGS_MAX = 256                                                   # WORLD_FLAGS_MAX
JOBS_MAX = 64                                                     # WORLD_JOBS_MAX
SHARDS_MAX = 32                                                   # WORLD_SHARDS_MAX
NAME_RE = re.compile(r"^[a-z0-9_]+$")
N_MAX = 30000                                                     # CityOp.n is int16

FLAGS_PATH = os.path.join(DATA, "flags.json")
CITY_DIR = os.path.join(DATA, "city")
DIALOGUE_DIR = os.path.join(DATA, "dialogue")
JOBS_PATH = os.path.join(DATA, "jobs.json")
LORE_PATH = os.path.join(DATA, "lore.json")


# ---------------------------------------------------------------- text

def wrap(text, width=TALK_COLS):
    """talk_wrap() of src/city/talk_layout.c: greedy by words, a word longer than the width is cut,
    '\\n' breaks. Returns the lines."""
    s, lines, i = text, [], 0
    while True:
        start, j, best = i, i, -1
        while j < len(s) and s[j] != "\n":
            k = j
            while k < len(s) and s[k] not in " \n":
                k += 1
            if k - start <= width:
                best = k
                if k < len(s) and s[k] == " ":
                    j = k + 1
                else:
                    break
            else:
                break
        if best < 0:
            best = start if (start >= len(s) or s[start] == "\n") else start + width
        lines.append(s[start:best])
        if best >= len(s):
            return lines
        i = best + 1 if s[best] in " \n" else best


def text_problems(text, where, max_lines, width=TALK_COLS):
    """Errors for a text the game draws: printable ASCII, no doubled / outer spaces, line count."""
    out = []
    if not isinstance(text, str) or not text:
        return [f"{where}: text missing"]
    bad = sorted({c for c in text if not (32 <= ord(c) < 127 or c == "\n")})
    if bad:
        out.append(f"{where}: only printable ASCII (the 5x7 font), found {''.join(bad)!r}")
    if "  " in text or text != text.strip(" ") or " \n" in text or "\n " in text:
        out.append(f"{where}: no doubled, leading or trailing spaces")
    n = len(wrap(text, width))
    if n > max_lines:
        out.append(f"{where}: {n} lines of {width} characters, at most {max_lines}")
    return out


def c_str(s):
    if s is None:
        return "NULL"
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'


def c_ident(name):
    return re.sub(r"[^A-Z0-9_]", "_", name.upper())


# ---------------------------------------------------------------- conditions and effects (C15)

_REP_IF = re.compile(r"^rep:([a-z]+)(>=|<=|>|<)(-?\d+)$")
_REP_DO = re.compile(r"^rep:([a-z]+)([+-])(\d+)$")
_NUM_DO = re.compile(r"^(data|credits):([+-])(\d+)$")
_NUM_IF = re.compile(r"^(credits|data)>=(\d+)$")
_REP_OPS = {">=": "CO_REP_GE", "<=": "CO_REP_LE", ">": "CO_REP_GT", "<": "CO_REP_LT"}


def parse_cond(s):
    """One C15 condition -> (op, a, n) with a symbolic: ("flag", name) / ("fac", i) / ("job", id).
    Raises ValueError."""
    if not isinstance(s, str):
        raise ValueError(f"condition {s!r} is not a string")
    if s.startswith("!") and not s.startswith("!flag:"):     # C62: `!` negates any condition
        if s.startswith("!!"):
            raise ValueError(f"double negation in {s!r}")
        op, a, n = parse_cond(s[1:])
        return (op + " | CO_NOT", a, n)
    if s in ("night", "day"):
        return ("CO_NIGHT" if s == "night" else "CO_DAY", None, 0)
    if s == "job:none":
        return ("CO_JOB_NONE", None, 0)
    for neg, pre in ((False, "flag:"), (True, "!flag:")):
        if s.startswith(pre):
            name = s[len(pre):]
            if not NAME_RE.match(name):
                raise ValueError(f"bad flag name in {s!r}")
            return ("CO_NFLAG" if neg else "CO_FLAG", ("flag", name), 0)
    for pre, op in (("job:active:", "CO_JOB_ACTIVE"), ("job:done:", "CO_JOB_DONE")):
        if s.startswith(pre):
            return (op, ("job", s[len(pre):]), 0)
    m = _REP_IF.match(s)
    if m:
        if m.group(1) not in FACTIONS:
            raise ValueError(f"unknown faction {m.group(1)!r} in {s!r}")
        n = int(m.group(3))
        if abs(n) > 100:
            raise ValueError(f"reputation {n} outside -100..100 in {s!r}")
        return (_REP_OPS[m.group(2)], ("fac", FACTIONS.index(m.group(1))), n)
    m = _NUM_IF.match(s)
    if m:
        n = int(m.group(2))
        if n > N_MAX:
            raise ValueError(f"{n} is above {N_MAX} in {s!r}")
        return ("CO_CREDITS_GE" if m.group(1) == "credits" else "CO_DATA_GE", None, n)
    raise ValueError(f"unknown condition {s!r}")


def parse_effect(s):
    """One C15 effect -> (op, a, n). Raises ValueError."""
    if not isinstance(s, str):
        raise ValueError(f"effect {s!r} is not a string")
    for pre, op in (("flag:+", "EF_FLAG_SET"), ("flag:-", "EF_FLAG_CLR")):
        if s.startswith(pre):
            name = s[len(pre):]
            if not NAME_RE.match(name):
                raise ValueError(f"bad flag name in {s!r}")
            return (op, ("flag", name), 0)
    m = _REP_DO.match(s)
    if m:
        if m.group(1) not in FACTIONS:
            raise ValueError(f"unknown faction {m.group(1)!r} in {s!r}")
        n = int(m.group(3))
        if n > 200:
            raise ValueError(f"reputation change {n} above 200 in {s!r}")
        return ("EF_REP", ("fac", FACTIONS.index(m.group(1))), n if m.group(2) == "+" else -n)
    m = _NUM_DO.match(s)
    if m:
        n = int(m.group(3))
        if n > N_MAX:
            raise ValueError(f"{n} is above {N_MAX} in {s!r}")
        return ("EF_DATA" if m.group(1) == "data" else "EF_CREDITS", None, n if m.group(2) == "+" else -n)
    for pre, op in (("job:offer:", "EF_JOB_OFFER"), ("job:accept:", "EF_JOB_ACCEPT")):
        if s.startswith(pre):
            return (op, ("job", s[len(pre):]), 0)
    if s.startswith("open:vendor:"):
        v = s[len("open:vendor:"):]
        if v not in VENDORS:
            raise ValueError(f"unknown vendor {v!r} in {s!r} (one of {', '.join(VENDORS)})")
        return ("EF_OPEN_VENDOR", ("vendor", VENDORS.index(v)), 0)
    if s == "open:jobboard":
        return ("EF_OPEN_JOBBOARD", None, 0)
    if s.startswith("time:+"):
        t = s[len("time:+"):]
        if not t.isdigit() or not 1 <= int(t) <= 1440:
            raise ValueError(f"time:+<minutes> takes 1..1440, got {s!r}")
        return ("EF_TIME", None, int(t))
    if s.startswith("shard:"):
        t = s[len("shard:"):]
        if not t.isdigit() or int(t) >= SHARDS_MAX:
            raise ValueError(f"shard:<n> takes 0..{SHARDS_MAX - 1}, got {s!r}")
        return ("EF_SHARD", ("shard", int(t)), 0)
    raise ValueError(f"unknown effect {s!r}")


def op_refs(op):
    """(kind, value) of the symbolic argument or None"""
    return op[1]


def check_ops(items, where, parse, job_ids, out, lore_count=None):
    """Parses a list of conditions / effects; appends error strings to out; returns parsed ops."""
    ops = []
    if items is None:
        return ops
    if not isinstance(items, list):
        out.append(f"{where}: must be a list")
        return ops
    for k, s in enumerate(items):
        try:
            op = parse(s)
        except ValueError as e:
            out.append(f"{where}[{k}]: {e}")
            continue
        ref = op[1]
        if ref and ref[0] == "job" and job_ids is not None and ref[1] not in job_ids:
            out.append(f"{where}[{k}]: unknown job {ref[1]!r} (not in data/jobs.json)")
        if ref and ref[0] == "shard" and lore_count is not None and ref[1] >= lore_count:
            out.append(f"{where}[{k}]: shard {ref[1]} but data/lore.json has {lore_count}")
        ops.append(op)
    return ops


def flags_in_ops(items, parse):
    names = []
    for s in items or []:
        try:
            op = parse(s)
        except ValueError:
            continue
        if op[1] and op[1][0] == "flag":
            names.append(op[1][1])
    return names


# ---------------------------------------------------------------- data files

def _load(path):
    try:
        with open(path) as f:
            return json.load(f)
    except (OSError, ValueError):
        return None


def city_docs():
    """the district files of CORE (data/city/*.json); [] while there are none"""
    docs = []
    for p in sorted(glob.glob(os.path.join(CITY_DIR, "*.json"))):
        d = _load(p)
        if isinstance(d, dict):
            docs.append(d)
    return docs


def city_entities():
    ents = []
    for d in city_docs():
        for e in d.get("entities", []) or []:
            if isinstance(e, dict):
                ents.append(e)
    return ents


def dialogue_docs():
    docs = []
    for p in sorted(glob.glob(os.path.join(DIALOGUE_DIR, "*.json"))):
        d = _load(p)
        if isinstance(d, dict):
            d.setdefault("name", os.path.splitext(os.path.basename(p))[0])
            docs.append(d)
    return docs


def jobs_doc():
    d = _load(JOBS_PATH)
    return d if isinstance(d, dict) else None


def job_ids():
    """ids of data/jobs.json in file order (the job index; append-only, C61), or None without the file"""
    d = jobs_doc()
    if d is None:
        return None
    return [j.get("id") for j in d.get("jobs", []) if isinstance(j, dict)]


def lore_doc():
    d = _load(LORE_PATH)
    return d if isinstance(d, dict) else None


def lore_count():
    d = lore_doc()
    if d is None or not isinstance(d.get("lore"), list):
        return None
    return len(d["lore"])


def used_flags():
    """every flag name the city, dialogue and jobs data use, in first-use order"""
    seen = []

    def add(n):
        if isinstance(n, str):
            n = n[1:] if n.startswith("!") else n
            if NAME_RE.match(n) and n not in seen:
                seen.append(n)
    for e in city_entities():
        add(e.get("flag"))
    for d in dialogue_docs():
        for node in (d.get("nodes") or {}).values():
            if not isinstance(node, dict):
                continue
            for n in flags_in_ops(node.get("if"), parse_cond) + flags_in_ops(node.get("do"), parse_effect):
                add(n)
            for ch in node.get("choices") or []:
                if isinstance(ch, dict):
                    for n in flags_in_ops(ch.get("if"), parse_cond) + flags_in_ops(ch.get("do"), parse_effect):
                        add(n)
    jd = jobs_doc()
    for j in (jd or {}).get("jobs", []) or []:
        if not isinstance(j, dict):
            continue
        for n in flags_in_ops(j.get("if"), parse_cond):
            add(n)
        r = j.get("reward")
        if isinstance(r, dict):
            add(r.get("flag"))
    return seen


def flags_file():
    d = _load(FLAGS_PATH)
    if not isinstance(d, dict) or not isinstance(d.get("flags"), list):
        return {"format": 1, "flags": []}
    return d


def flag_order():
    """The flag ids (C13): data/flags.json keeps the order (a saved game stores flags by id, so a
    name never moves); flags used but not listed yet follow, sorted. Returns (names, labels)."""
    listed = [f for f in flags_file()["flags"] if isinstance(f, dict) and isinstance(f.get("name"), str)]
    names = [f["name"] for f in listed]
    labels = {f["name"]: f.get("label", "") for f in listed}
    for n in sorted(set(used_flags()) - set(names)):
        names.append(n)
        labels[n] = ""
    return names, labels


def flag_ids():
    return {n: i for i, n in enumerate(flag_order()[0])}


# ---------------------------------------------------------------- C output of op lists

def flag_c(name):
    return f"FLG_{c_ident(name)}"


def job_c(job_id):
    return f"JB_{c_ident(job_id)}"


def c_op(op):
    """one CityOp initializer"""
    name, ref, n = op
    a = "0"
    if ref:
        kind, v = ref
        if kind == "flag":
            a = flag_c(v)
        elif kind == "job":
            a = job_c(v)
        else:
            a = str(v)
    return f"{{ {name}, {a}, {n} }}"
