"""Content data -> generated C (docs/EDITOR_SPEC.md D5-D7). One module per kind (rooms, infil,
enemies), each with load_all(), validate(doc) and generate(docs)."""
import importlib, os

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
DATA = os.path.join(ROOT, "data")
GEN = os.path.join(ROOT, "src", "gen")
KINDS = ("rooms", "infil", "enemies", "dialogue", "jobs", "flags", "city")

def issue(level, msg, at=None):
    return {"level": level, "msg": msg, "at": list(at) if at is not None else None}

def kind_module(kind):
    """The module of one kind, or None while it is not written yet."""
    try:
        return importlib.import_module(f"tools.mapgen.{kind}")
    except ModuleNotFoundError as e:
        if e.name == f"tools.mapgen.{kind}":
            return None
        raise

def run(check_only=False, out=print):
    """Validate every kind and write (or compare) the generated files. Returns 0 / 1."""
    files, bad = {}, 0
    for kind in KINDS:
        mod = kind_module(kind)
        if mod is None:
            continue
        docs = mod.load_all()
        for d in docs:
            for i in mod.validate(d):
                name = d.get("name", "?") if isinstance(d, dict) else "?"
                out(f"{kind}/{name}: {i['level']}: {i['msg']}" + (f" at {i['at']}" if i['at'] else ""))
                bad += i["level"] == "error"
        files.update(mod.generate(docs))
    if bad:
        out(f"{bad} error(s): nothing written")
        return 1
    stale = []
    for path, text in sorted(files.items()):
        full = os.path.join(ROOT, path)
        old = open(full).read() if os.path.exists(full) else None
        if old != text:
            stale.append(path)
            if not check_only:
                os.makedirs(os.path.dirname(full), exist_ok=True)
                with open(full, "w") as f:
                    f.write(text)
    out(("out of date: " if check_only else "written: ") + (", ".join(stale) or "nothing (up to date)"))
    return 1 if (check_only and stale) else 0
