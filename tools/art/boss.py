"""Generate the boss group (docs/ASSETS.md 5.3) into assets/fix/boss/ and docs/previews/boss.png.

    python3 -m tools.art.boss

Miniboss: the Enforcer (boss_enforcer.py). Boss: the Chrome Jackals gang leader (boss_leader.py)
in three phases. Directions s, e, n (the engine mirrors w); 128 x 128 cells, feet on row 116."""
import numpy as np
from tools.pixgen import sheet
from tools.pixgen.draw import Canvas
from tools.pixgen.palette import P
from . import boss_enforcer as enf
from . import boss_leader as lead
from .boss_rig import render, ground_ring, remove_orphans, CELL, BASE

GROUP = "boss"
DIRS = ("s", "e", "n")


def _anchor_shift(frame):
    """(dy, dx) for one direction: feet of the idle pose on row 116, body mass on column 64."""
    ys, xs = np.nonzero(frame.a[..., 3])
    return BASE - int(ys.max()), 64 - int(round(np.median(xs)))


def _frame(mod, pose, d, shift, fx=None):
    under = over = None
    if fx and fx.get("ring"):
        r = fx["ring"]
        under = lambda c: ground_ring(c, d, r, 4 if r < 50 else 3, (P["pink2"], P["pink3"]))
    img = render(mod.build(pose), mod.PAL, d, shift_y=shift[0], under=under, over=over, shift_x=shift[1])
    return remove_orphans(img)


def anim_frames(mod, fn, n, d, shift, fxfn=None):
    """fn(i) or fn(i, d): a pose may depend on the direction (e.g. the way a body falls)."""
    pose = (lambda i: fn(i, d)) if fn.__code__.co_argcount > 1 else fn
    return [_frame(mod, pose(i), d, shift, fxfn(i) if fxfn else None) for i in range(n)]


def miniboss():
    out = {}
    for d in DIRS:
        shift = _anchor_shift(render(enf.build(enf.idle(0)), enf.PAL, d))
        for name, (n, fn) in enf.ANIMS.items():
            fxfn = (lambda i: {"ring": enf.RING.get(i)}) if name == "attack_c" else None
            out["miniboss_%s_%s" % (name, d)] = anim_frames(enf, fn, n, d, shift, fxfn)
    return out


def boss():
    out = {}
    for ph in (1, 2, 3):
        for d in DIRS:
            shift = _anchor_shift(render(lead.build(lead.idle(ph)(0)), lead.PAL, d))
            for name, (n, fnf) in lead.ANIMS.items():
                fn = fnf(ph)
                fxfn = lead.fx(ph, name)
                out["boss_p%d_%s_%s" % (ph, name, d)] = anim_frames(lead, fn, n, d, shift, fxfn)
    return out


def _crop(c):
    x0, y0, x1, y1 = c.bbox()
    return c.a[y0:y1 + 1, x0:x1 + 1]


def _scaled(a, k):
    return a.repeat(k, 0).repeat(k, 1)


def reference(views, scale, cols_used, rows):
    """512 x 512 turnaround: rows of views (bottoms aligned), then the colour swatches."""
    ref = Canvas(512, 512)
    y = 8
    for row in rows:
        imgs = [_scaled(_crop(views[k]), scale) for k in row]
        h = max(i.shape[0] for i in imgs)
        w = sum(i.shape[1] for i in imgs)
        gap = (512 - w) // (len(imgs) + 1)
        x = gap
        for i in imgs:
            ref.paste(i, x, y + h - i.shape[0])
            x += i.shape[1] + gap
        y += h + 10
    sw = 512 // 16
    for k, col in enumerate(sorted(cols_used)):
        ref.rect(k * sw + 4, 512 - 28, sw - 8, 20, col)
    return ref


def _colours(frames):
    cols = set()
    for f in frames:
        a = f.a
        cols |= {tuple(int(v) for v in c) for c in a[a[..., 3] > 0][:, :3]}
    return cols


def generate():
    written = {}
    mini = miniboss()
    bos = boss()
    for name, frames in list(mini.items()) + list(bos.items()):
        written[name] = sheet.save(GROUP, name, sheet.strip(frames), cell=(CELL, CELL))
    mcols = set().union(*(_colours(f) for f in mini.values()))
    bcols = set().union(*(_colours(f) for f in bos.values()))
    mref = _mini_ref(mini, mcols)
    written["miniboss_ref"] = sheet.save(GROUP, "miniboss_ref", mref)
    views = {}
    for ph in (1, 2, 3):
        for d in DIRS:
            views["p%d%s" % (ph, d)] = bos["boss_p%d_idle_%s" % (ph, d)][0]
    bref = reference(views, 2, bcols, [["p1s", "p1e", "p1n"], ["p2s", "p3s", "p3e"]])
    written["boss_ref"] = sheet.save(GROUP, "boss_ref", bref)
    rows = []
    for name, frames in list(mini.items()) + list(bos.items()):
        rows.append(frames)
    rows.append([mref, bref])
    sheet.preview(GROUP, rows, scale=3)
    return written


def _mini_ref(mini, cols):
    """S big (x4) on the left, E and N (x2) stacked on the right, swatches at the bottom."""
    ref = Canvas(512, 512)
    s = _scaled(_crop(mini["miniboss_idle_s"][0]), 4)
    e = _scaled(_crop(mini["miniboss_idle_e"][0]), 2)
    n = _scaled(_crop(mini["miniboss_idle_n"][0]), 2)
    ref.paste(s, 10, (470 - s.shape[0]) // 2 + 4)
    rx_ = 10 + s.shape[1] + 20
    ref.paste(e, rx_ + (512 - rx_ - e.shape[1]) // 2, 8 + (230 - e.shape[0]))
    ref.paste(n, rx_ + (512 - rx_ - n.shape[1]) // 2, 240 + (230 - n.shape[0]))
    sw = 512 // 16
    for k, col in enumerate(sorted(cols)):
        ref.rect(k * sw + 4, 512 - 30, sw - 8, 22, col)
    return ref


if __name__ == "__main__":
    w = generate()
    print("boss: %d files written" % len(w))
