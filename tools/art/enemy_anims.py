"""Pose keyframes for the humanoid enemies. Every animation is a list of pose dicts in body-local
space (x right, y up, z forward). Attacks start with a clear wind-up (H1)."""
import math

POSE_DEFAULT = dict(
    pelvis=(0, -0.8, 0), lean=4.0, twist=0.0, roll=0.0, hips=0.0, head=(0.0, 0.0),
    fl=(-3.9, 1.5, 1.2), fr=(3.9, 1.5, -1.0),
    hl=(-8.0, 18.0, 2.0), hr=(8.4, 17.5, 2.0), wr=(0.15, -0.35, 1.0),
    flare=0.0,
)


def pose(**kw):
    p = dict(POSE_DEFAULT)
    p.update(kw)
    return p


def add(a, b):
    return tuple(x + y for x, y in zip(a, b))


# ---- stances per weapon style -------------------------------------------------------------------
STANCE = {
    "knife": dict(hr=(8.0, 19.0, 4.0), wr=(0.15, -0.2, 1.0), hl=(-6.8, 21.5, 4.5), lean=6.0),
    "pistol": dict(hr=(7.8, 17.5, 3.5), wr=(0.1, -0.75, 0.8), hl=(-8.0, 17.5, 0.5), lean=2.0),
    "shield": dict(hl=(-3.4, 21.0, 7.0), hr=(8.0, 18.0, 2.0), wr=(0.1, -0.2, 1.0), lean=6.0,
                   shield_yaw=24.0),
    "katana": dict(hr=(7.8, 17.0, 3.0), wr=(0.45, -0.35, -0.8), hl=(-7.6, 18.5, 1.5), lean=6.0),
}


def stance(style, **kw):
    p = pose(**STANCE[style])
    p.update(kw)
    return p


def shifted(p, dy=0.0, hand_dy=None, **kw):
    """Copy of pose p with the body moved up/down by dy (hands follow)."""
    q = dict(p)
    q["pelvis"] = add(p["pelvis"], (0, dy, 0))
    hd = dy if hand_dy is None else hand_dy
    q["hl"] = add(p["hl"], (0, hd, 0)); q["hr"] = add(p["hr"], (0, hd, 0))
    q.update(kw)
    return q


# ---- shared animations --------------------------------------------------------------------------
def idle(style):
    base = stance(style)
    out = []
    for i, dy in enumerate((0.0, -0.6, -1.1, -0.6)):
        q = shifted(base, dy, hand_dy=dy * 0.8)
        q["lean"] = base["lean"] + (0.0, 1.0, 2.0, 1.0)[i]
        q["flare"] = (0.0, 0.3, 0.6, 0.3)[i]
        out.append(q)
    return out


def run(style):
    base = stance(style)
    out = []
    for i in range(6):
        t = 2 * math.pi * i / 6
        s, c = math.sin(t), math.cos(t)
        q = dict(base)
        q["lean"] = 16.0
        q["pelvis"] = (0, -1.4 + 1.0 * abs(math.cos(t)), 1.0)
        # feet: left leads when s > 0
        q["fl"] = (-3.0, 1.5 + max(0.0, c) * 3.4, 1.0 + 5.5 * s)
        q["fr"] = (3.0, 1.5 + max(0.0, -c) * 3.4, 1.0 - 5.5 * s)
        q["twist"] = 8.0 * s
        q["flare"] = 1.8 + 0.6 * c
        swing = 4.5 * s
        if style == "knife":
            q["hr"] = (6.4, 21.0 + abs(s), 3.0 + swing)
            q["hl"] = (-5.8, 22.0, 3.0 - swing)
        elif style == "pistol":
            q["hr"] = (6.2, 20.0, 2.5 + swing * 0.7); q["wr"] = (0.1, -0.6, 0.8)
            q["hl"] = (-6.2, 20.0, 1.0 - swing)
        elif style == "shield":
            q["hl"] = (-2.2, 22.5 + abs(s) * 0.6, 7.5); q["shield_yaw"] = 8.0
            q["hr"] = (6.2, 20.0, 1.5 + swing)
        elif style == "katana":
            q["hr"] = (6.2, 20.0, -0.5 + swing * 0.5); q["wr"] = (0.25, -0.35, -1.0)
            q["hl"] = (-6.0, 21.0, 2.0 - swing)
        q["head"] = (-6.0, 0.0)
        out.append(q)
    return out


def hit(style):
    base = stance(style)
    a = dict(base, lean=-12.0, pelvis=(0, -1.0, -1.2), head=(-14.0, 6.0))
    a["hr"] = add(base["hr"], (0.5, 1.0, -1.5)); a["hl"] = add(base["hl"], (-0.5, 1.5, -1.5))
    b = dict(base, lean=-4.0, pelvis=(0, -1.6, -0.6), head=(-6.0, 3.0))
    b["hr"] = add(base["hr"], (0.3, 0.2, -0.6)); b["hl"] = add(base["hl"], (-0.3, 0.6, -0.6))
    return [a, b]


def stagger(style):
    base = stance(style)
    f0 = dict(base, lean=-22.0, pelvis=(0, -1.5, -2.2), head=(-20.0, 10.0), roll=-6.0,
              fl=(-3.6, 1.5, 0.5), fr=(3.6, 1.5, -2.8),
              hl=(-8.5, 26.0, -1.0), hr=(9.0, 24.0, -1.5))
    f1 = dict(base, lean=-12.0, pelvis=(0, -3.0, -2.6), head=(-10.0, 12.0), roll=5.0,
              fl=(-3.8, 1.5, -0.5), fr=(3.2, 1.5, -3.5),
              hl=(-8.0, 20.0, 0.5), hr=(8.5, 19.0, 0.0))
    f2 = dict(base, lean=24.0, pelvis=(0, -3.8, -1.8), head=(22.0, -8.0), roll=4.0,
              fl=(-3.8, 1.5, 0.5), fr=(3.6, 1.5, -2.6),
              hl=(-5.5, 14.0, 4.5), hr=(5.5, 13.5, 4.5))
    f3 = dict(base, lean=16.0, pelvis=(0, -2.8, -1.0), head=(16.0, -4.0), roll=-3.0,
              fl=(-3.6, 1.5, 0.8), fr=(3.6, 1.5, -1.8),
              hl=(-6.0, 15.5, 3.5), hr=(6.0, 15.0, 3.5))
    if style == "shield":
        for f in (f0, f1, f2, f3):
            f["shield_yaw"] = 30.0
    return [f0, f1, f2, f3]


def death(style):
    base = stance(style)
    fr = []
    fr.append(dict(base, lean=-18.0, pelvis=(0, -1.2, -1.2), head=(-22.0, 6.0), roll=-4.0,
                   hl=(-8.5, 25.0, -0.5), hr=(9.0, 23.0, -1.0)))
    fr.append(dict(base, lean=-26.0, pelvis=(0, -6.0, -2.5), head=(-25.0, 10.0), roll=6.0,
                   fl=(-3.8, 1.5, 2.0), fr=(3.6, 1.5, 0.5),
                   hl=(-9.0, 21.0, -2.0), hr=(9.5, 20.0, -2.5)))
    fr.append(dict(base, lean=-50.0, pelvis=(0, -9.5, -3.0), head=(-20.0, 8.0), roll=6.0,
                   fl=(-3.8, 1.5, 4.0), fr=(3.6, 2.2, 3.0),
                   hl=(-10.0, 14.0, -7.0), hr=(10.0, 13.0, -7.5)))
    fr.append(dict(base, lean=-84.0, pelvis=(0, -13.8, -2.5), head=(-6.0, 6.0), roll=0.0,
                   fl=(-3.8, 3.5, 11.0), fr=(3.8, 2.5, 10.0),
                   hl=(-10.0, 4.0, -12.0), hr=(10.5, 4.0, -12.5)))
    fr.append(dict(base, lean=-90.0, pelvis=(0, -13.8, -2.0), head=(4.0, 10.0), roll=0.0,
                   fl=(-4.2, 1.8, 13.0), fr=(3.6, 1.8, 12.5),
                   hl=(-9.5, 2.5, -11.0), hr=(10.5, 2.5, -11.5)))
    fr.append(dict(base, lean=-92.0, pelvis=(0, -14.2, -2.0), head=(2.0, 22.0), roll=0.0,
                   fl=(-4.6, 1.8, 13.5), fr=(4.2, 1.8, 13.0),
                   hl=(-10.5, 2.0, -8.0), hr=(9.5, 2.0, -12.0)))
    for f in fr[2:]:
        f["wr"] = (0.6, -0.3, -0.6)
    if style == "shield":
        for i, f in enumerate(fr):
            f["shield_yaw"] = 20.0 + 25 * i
            f["shield_pitch"] = -15.0 * i
    return fr


# ---- punk: knife --------------------------------------------------------------------------------
def knife_attack():
    b = stance("knife")
    f0 = dict(b, twist=-24.0, lean=0.0, pelvis=(0, -1.6, -0.8), head=(4.0, 16.0),
              hr=(7.2, 25.5, -4.0), wr=(0.2, 0.75, -0.6), hl=(-4.0, 23.0, 5.5),
              fl=(-3.4, 1.5, 2.2), fr=(3.6, 1.5, -1.8))
    f1 = dict(b, twist=-36.0, lean=-4.0, pelvis=(0, -2.6, -1.4), head=(6.0, 26.0),
              hr=(7.4, 28.0, -6.0), wr=(0.25, 0.9, -0.4), hl=(-3.0, 24.5, 7.0),
              fl=(-3.4, 1.5, 2.6), fr=(3.8, 1.5, -2.6))
    f2 = dict(b, twist=26.0, lean=22.0, pelvis=(0, -3.4, 3.0), head=(-8.0, -14.0),
              hr=(2.8, 23.5, 16.5), wr=(-0.05, -0.08, 1.0), hl=(-6.5, 20.0, -2.0),
              fl=(-3.0, 1.5, 8.0), fr=(3.8, 1.5, -3.2))
    f3 = dict(b, twist=14.0, lean=14.0, pelvis=(0, -2.6, 2.0), head=(-4.0, -8.0),
              hr=(4.5, 21.5, 11.0), wr=(0.1, -0.45, 1.0), hl=(-6.2, 20.0, 0.0),
              fl=(-3.0, 1.5, 6.0), fr=(3.8, 1.5, -2.6))
    f4 = dict(b, twist=4.0, lean=8.0, pelvis=(0, -1.4, 0.8), head=(0.0, -2.0),
              hr=(6.0, 20.5, 5.5), wr=(0.15, -0.3, 1.0), hl=(-5.6, 21.5, 2.5),
              fl=(-3.2, 1.5, 3.0), fr=(3.6, 1.5, -1.4))
    return [f0, f1, f2, f3, f4]


# ---- shield bearer --------------------------------------------------------------------------------
def shield_attack():
    b = stance("shield")
    f0 = dict(b, twist=-22.0, lean=-2.0, pelvis=(0, -2.0, -1.4), shield_yaw=40.0,
              hl=(-4.5, 23.0, 3.0), hr=(7.0, 23.0, -3.5), wr=(0.2, 0.7, -0.6), head=(4.0, 18.0),
              fl=(-3.4, 1.5, 2.4), fr=(3.8, 1.5, -2.4))
    f1 = dict(b, twist=-32.0, lean=-5.0, pelvis=(0, -3.0, -2.0), shield_yaw=55.0,
              hl=(-5.0, 23.5, 1.5), hr=(7.4, 25.5, -5.0), wr=(0.2, 0.9, -0.5), head=(6.0, 26.0),
              fl=(-3.4, 1.5, 2.8), fr=(3.8, 1.5, -3.0))
    f2 = dict(b, twist=10.0, lean=20.0, pelvis=(0, -3.2, 4.0), shield_yaw=-4.0, shield_pitch=-6.0,
              hl=(-1.0, 22.5, 15.0), hr=(6.4, 19.0, 1.0), wr=(0.1, -0.3, 1.0), head=(-6.0, -6.0),
              fl=(-3.0, 1.5, 9.0), fr=(3.8, 1.5, -3.0))
    f3 = dict(b, twist=6.0, lean=14.0, pelvis=(0, -2.4, 2.6), shield_yaw=2.0,
              hl=(-1.8, 22.5, 11.0), hr=(6.4, 19.0, 1.5), head=(-2.0, -2.0),
              fl=(-3.0, 1.5, 6.5), fr=(3.8, 1.5, -2.4))
    f4 = dict(b, twist=2.0, lean=9.0, pelvis=(0, -1.4, 1.0), shield_yaw=6.0,
              hl=(-2.2, 22.0, 8.0), head=(0.0, 0.0),
              fl=(-3.2, 1.5, 3.0), fr=(3.6, 1.5, -1.4))
    return [f0, f1, f2, f3, f4]


def shield_block():
    b = stance("shield")
    f0 = dict(b, pelvis=(0, -3.2, -0.6), lean=14.0, hl=(-1.0, 23.5, 7.0), shield_yaw=26.0,
              head=(10.0, 0.0), hr=(5.0, 21.0, 5.0), fl=(-3.8, 1.5, 2.6), fr=(3.8, 1.5, -2.6))
    f1 = dict(f0, pelvis=(0, -3.8, -1.0), lean=16.0, hl=(-1.0, 23.0, 6.0), head=(12.0, 0.0),
              hr=(5.0, 20.5, 4.5))
    return [f0, f1]


# ---- gunslinger: pistol -------------------------------------------------------------------------
def aim():
    b = stance("pistol")
    f0 = dict(b, twist=8.0, lean=2.0, hr=(3.2, 31.0, 13.5), wr=(-0.04, 0.0, 1.0), hl=(-6.0, 19.0, -0.5),
              head=(0.0, -6.0), fl=(-3.4, 1.5, 2.0), fr=(3.6, 1.5, -2.0))
    f1 = dict(f0, pelvis=(0, -1.3, 0), hr=(3.2, 30.4, 13.5), hl=(-6.0, 18.2, -0.5))
    return [f0, f1]


def shoot():
    b = stance("pistol")
    f0 = dict(b, twist=-10.0, lean=-2.0, pelvis=(0, -1.6, -0.6), hr=(5.0, 33.0, 6.0), wr=(0.0, 0.85, 0.5),
              hl=(-6.5, 20.0, 1.5), head=(-2.0, 4.0), fl=(-3.4, 1.5, 2.0), fr=(3.6, 1.5, -2.0))
    f1 = dict(b, twist=8.0, lean=4.0, pelvis=(0, -1.0, 0.4), hr=(3.2, 31.0, 13.5), wr=(-0.04, 0.0, 1.0),
              hl=(-6.0, 19.0, -0.5), head=(0.0, -6.0), fl=(-3.4, 1.5, 2.0), fr=(3.6, 1.5, -2.0))
    f2 = dict(f1, twist=4.0, lean=-6.0, pelvis=(0, -1.2, -0.8), hr=(3.6, 33.5, 11.0), wr=(0.0, 0.55, 1.0),
              head=(-6.0, -4.0))
    return [f0, f1, f2]


def hack():
    b = stance("pistol")
    f0 = dict(b, hl=(-4.5, 30.0, 3.0), head=(4.0, 6.0), lean=2.0, pelvis=(0, -1.2, 0))
    f1 = dict(b, hl=(-4.6, 36.5, 1.8), head=(10.0, 12.0), roll=-4.0, lean=4.0, pelvis=(0, -1.6, 0),
              elbow_l=(-1.0, 0.2, 0.2))
    f2 = dict(b, hl=(-3.0, 30.0, 13.0), head=(-2.0, 0.0), twist=-8.0, lean=6.0, pelvis=(0, -1.2, 0.4))
    return [f0, f1, f2]


# ---- razor: the player's katana move set ---------------------------------------------------------
def k(b=None, **kw):
    p = dict(b or stance("katana"))
    p.update(kw)
    return p


def dash():
    b = stance("katana")
    f0 = k(b, pelvis=(0, -4.5, -1.0), lean=22.0, fl=(-3.2, 1.5, 3.0), fr=(3.4, 1.5, -4.0),
           hr=(6.5, 16.0, -3.5), wr=(0.3, -0.2, -1.0), hl=(-5.0, 17.0, 5.0), flare=1.0, head=(-12.0, 0))
    f1 = k(b, pelvis=(0, -6.0, 4.0), lean=40.0, fl=(-3.0, 2.5, 12.0), fr=(3.2, 3.5, -8.0),
           hr=(6.5, 15.0, -6.0), wr=(0.15, 0.05, -1.0), hl=(-5.5, 12.0, -3.0), flare=3.0, head=(-30.0, 0))
    f2 = k(b, pelvis=(0, -4.0, 2.5), lean=18.0, fl=(-3.2, 1.5, 7.0), fr=(3.4, 1.5, -3.5),
           hr=(6.5, 17.0, -1.0), wr=(0.3, -0.35, -1.0), hl=(-5.5, 18.0, 4.0), flare=1.5, head=(-10.0, 0))
    return [f0, f1, f2]


def light1():   # wind-up over the right shoulder, diagonal cut down to the left
    b = stance("katana")
    f0 = k(b, twist=-26.0, lean=0.0, pelvis=(0, -1.8, -0.6), hr=(6.0, 33.0, -1.5), wr=(0.35, 0.55, -0.8),
           hl=(-4.0, 24.0, 4.0), head=(2.0, 18.0), fl=(-3.4, 1.5, 2.2), fr=(3.6, 1.5, -2.0))
    f1 = k(b, twist=22.0, lean=16.0, pelvis=(0, -2.8, 2.0), hr=(-1.5, 22.0, 12.0), wr=(-0.75, -0.45, 0.55),
           hl=(-6.0, 20.0, -1.5), head=(-6.0, -10.0), fl=(-3.0, 1.5, 6.0), fr=(3.6, 1.5, -2.6))
    f2 = k(b, twist=30.0, lean=18.0, pelvis=(0, -3.0, 2.2), hr=(-4.5, 15.0, 8.0), wr=(-0.8, -0.65, -0.1),
           hl=(-6.5, 19.0, -2.5), head=(-4.0, -14.0), fl=(-3.0, 1.5, 6.0), fr=(3.6, 1.5, -2.6))
    f3 = k(b, twist=8.0, lean=8.0, pelvis=(0, -1.6, 0.8), hr=(5.0, 18.5, 5.0), wr=(0.3, -0.6, 0.5),
           fl=(-3.2, 1.5, 3.0), fr=(3.6, 1.5, -1.4))
    return [f0, f1, f2, f3]


def light2():   # wind-up low left, rising cut to the upper right
    b = stance("katana")
    f0 = k(b, twist=24.0, lean=10.0, pelvis=(0, -2.6, 0.0), hr=(-3.5, 16.0, 6.0), wr=(-0.7, -0.5, -0.3),
           hl=(-6.0, 20.0, -1.0), head=(-2.0, -12.0), fl=(-3.4, 1.5, 2.6), fr=(3.6, 1.5, -2.0))
    f1 = k(b, twist=-16.0, lean=8.0, pelvis=(0, -2.0, 2.0), hr=(6.0, 28.0, 11.0), wr=(0.6, 0.6, 0.55),
           hl=(-6.0, 19.0, -1.5), head=(-4.0, 8.0), fl=(-3.0, 1.5, 6.0), fr=(3.6, 1.5, -2.6))
    f2 = k(b, twist=-28.0, lean=0.0, pelvis=(0, -1.6, 2.0), hr=(8.0, 32.0, 4.0), wr=(0.55, 0.75, -0.35),
           hl=(-6.0, 19.0, 0.0), head=(-2.0, 14.0), fl=(-3.0, 1.5, 6.0), fr=(3.6, 1.5, -2.6))
    f3 = k(b, twist=-8.0, lean=6.0, pelvis=(0, -1.4, 0.8), hr=(6.5, 22.0, 4.0), wr=(0.35, -0.2, 0.6),
           fl=(-3.2, 1.5, 3.0), fr=(3.6, 1.5, -1.4))
    return [f0, f1, f2, f3]


def light3():   # two-handed overhead finisher of the chain
    b = stance("katana")
    f0 = k(b, twist=-6.0, lean=-6.0, pelvis=(0, -1.6, -0.8), hr=(2.0, 35.0, 1.5), hl=(0.0, 34.5, 2.5),
           wr=(0.1, 0.55, -0.85), head=(-4.0, 0.0), fl=(-3.4, 1.5, 1.8), fr=(3.6, 1.5, -2.2))
    f1 = k(b, twist=-8.0, lean=-10.0, pelvis=(0, -2.2, -1.2), hr=(2.0, 36.0, -1.0), hl=(0.0, 35.5, 0.0),
           wr=(0.1, 0.15, -1.0), head=(-6.0, 0.0), fl=(-3.4, 1.5, 1.8), fr=(3.6, 1.5, -2.6))
    f2 = k(b, twist=2.0, lean=26.0, pelvis=(0, -4.5, 3.5), hr=(1.2, 24.0, 13.0), hl=(-0.8, 24.0, 12.0),
           wr=(0.0, 0.1, 1.0), head=(-10.0, 0.0), fl=(-3.0, 1.5, 8.5), fr=(3.8, 1.5, -3.2))
    f3 = k(b, twist=2.0, lean=30.0, pelvis=(0, -5.5, 3.5), hr=(1.0, 14.0, 11.0), hl=(-1.0, 14.5, 10.0),
           wr=(0.0, -0.8, 0.6), head=(-6.0, 0.0), fl=(-3.0, 1.5, 8.5), fr=(3.8, 1.5, -3.2))
    f4 = k(b, twist=2.0, lean=12.0, pelvis=(0, -2.4, 1.4), hr=(5.0, 19.0, 6.0), wr=(0.3, -0.5, 0.6),
           fl=(-3.2, 1.5, 4.0), fr=(3.6, 1.5, -1.6))
    return [f0, f1, f2, f3, f4]


def heavy():    # 2 charge frames (held), then a wide horizontal sweep
    b = stance("katana")
    f0 = k(b, twist=-34.0, lean=8.0, pelvis=(0, -3.6, -1.0), hr=(8.0, 23.0, -6.0), wr=(0.5, 0.05, -0.85),
           hl=(-2.0, 22.0, 4.0), head=(0.0, 26.0), fl=(-3.8, 1.5, 3.0), fr=(3.8, 1.5, -3.0))
    f1 = k(f0, twist=-42.0, pelvis=(0, -4.4, -1.4), hr=(8.2, 23.5, -7.5), wr=(0.35, 0.1, -0.95),
           head=(0.0, 30.0))
    f2 = k(b, twist=-6.0, lean=16.0, pelvis=(0, -4.0, 2.0), hr=(9.0, 22.0, 9.0), wr=(0.8, 0.0, 0.6),
           hl=(-5.5, 20.0, -2.0), head=(-4.0, 8.0), fl=(-3.0, 1.5, 7.0), fr=(3.8, 1.5, -3.0))
    f3 = k(b, twist=20.0, lean=18.0, pelvis=(0, -4.0, 2.4), hr=(1.0, 22.0, 14.0), wr=(0.0, 0.0, 1.0),
           hl=(-6.5, 20.0, -2.5), head=(-4.0, -8.0), fl=(-3.0, 1.5, 7.0), fr=(3.8, 1.5, -3.0))
    f4 = k(b, twist=38.0, lean=16.0, pelvis=(0, -3.6, 2.2), hr=(-8.0, 21.0, 8.0), wr=(-0.85, -0.05, 0.4),
           hl=(-6.5, 20.0, -3.0), head=(-4.0, -22.0), fl=(-3.0, 1.5, 7.0), fr=(3.8, 1.5, -3.0))
    f5 = k(b, twist=10.0, lean=8.0, pelvis=(0, -1.8, 0.8), hr=(4.5, 18.5, 5.0), wr=(0.3, -0.55, 0.5),
           fl=(-3.2, 1.5, 3.0), fr=(3.6, 1.5, -1.4))
    return [f0, f1, f2, f3, f4, f5]


def guard():    # blade across the body, both hands
    b = stance("katana")
    f0 = k(b, pelvis=(0, -2.4, 0.0), lean=8.0, hr=(4.0, 26.0, 6.5), hl=(-3.0, 26.5, 6.5),
           wr=(-1.0, 0.18, 0.05), head=(4.0, 0.0), fl=(-3.6, 1.5, 2.4), fr=(3.8, 1.5, -2.2))
    f1 = k(f0, pelvis=(0, -3.0, -0.3), hr=(4.0, 25.4, 6.3), hl=(-3.0, 25.9, 6.3), head=(6.0, 0.0))
    return [f0, f1]


def parry():
    b = stance("katana")
    f0 = k(b, pelvis=(0, -2.4, -0.4), lean=4.0, twist=-10.0, hr=(5.0, 28.0, 7.0), wr=(-0.6, 0.75, 0.2),
           hl=(-4.0, 23.0, 5.0), head=(2.0, 4.0), fl=(-3.6, 1.5, 2.2), fr=(3.8, 1.5, -2.2))
    f1 = k(b, pelvis=(0, -2.0, -0.8), lean=-4.0, twist=-26.0, hr=(8.5, 30.0, 3.0), wr=(0.7, 0.65, -0.2),
           hl=(-5.5, 21.0, 3.0), head=(-2.0, 10.0), fl=(-3.6, 1.5, 2.2), fr=(3.8, 1.5, -2.6))
    f2 = k(b, pelvis=(0, -3.0, 2.0), lean=18.0, twist=16.0, hr=(2.5, 23.0, 14.0), wr=(-0.05, -0.05, 1.0),
           hl=(-6.0, 20.0, -1.0), head=(-6.0, -6.0), fl=(-3.0, 1.5, 6.0), fr=(3.8, 1.5, -2.6))
    return [f0, f1, f2]


def overdrive():  # power-up stance; the cyan glitch on top comes from code (A4)
    b = stance("katana")
    f0 = k(b, pelvis=(0, -3.6, -0.4), lean=14.0, hr=(2.5, 30.0, 6.0), wr=(-0.05, 1.0, 0.12),
           hl=(-2.5, 26.0, 6.5), head=(18.0, 0.0), fl=(-4.0, 1.5, 2.4), fr=(4.0, 1.5, -2.4), roll=0.0)
    f1 = k(b, pelvis=(0, -2.2, 0.0), lean=-4.0, hr=(8.5, 20.0, 6.0), wr=(0.75, -0.6, 0.35),
           hl=(-7.5, 22.0, 2.5), head=(-8.0, 0.0), fl=(-4.2, 1.5, 2.4), fr=(4.2, 1.5, -2.4))
    return [f0, f1]
