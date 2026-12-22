"""Boss: the leader of the Chrome Jackals, heavy cyberware, three phases (docs/ASSETS.md 5.3).

Look per phase (pose key "look"):
  1  gang coat (black, orange trim, jackal emblem on the back), chrome left arm with a built-in
     cannon, chrome jaw, pink mohawk, cleaver in the right hand.
  2  coat torn off: chrome chest plates exposed, a damaged plate with dark internals, broken pauldron.
  3  overdrive: pink neon seams on the chrome, glowing chest core, both eyes pink, hunched stance.
No cyan anywhere (reserved signal colour, A4). One 16-colour CLUT for all three phases.
Figure about 104 px high in a 128 x 128 cell (A1: up to 110)."""
import math
import numpy as np
from tools.pixgen.palette import P
from .boss_rig import Mat, Palette, ellipsoid, box, capsule, v3, rx, ry, rz, merged, frame_from, norm
from .boss_body import Skeleton, transform

PAL = Palette({
    "skin":    Mat([P["warm1"], P["warm2"], P["warm3"]], th=[-0.05, 0.42]),
    "skin_d":  Mat([P["warm1"]]),
    "coat":    Mat([P["night1"], P["night2"], P["night3"]], th=[-0.3, 0.42], rim=P["pink1"]),
    "pants":   Mat([P["night1"], P["night2"], P["night3"]], th=[0.05, 0.6], rim=P["pink1"]),
    "boot":    Mat([P["night1"], P["night2"], P["night3"]], th=[0.2, 0.75]),
    "metal":   Mat([P["metal1"], P["metal2"], P["metal3"], P["metal4"]], th=[0.12, 0.52, 0.86], rim=P["pink2"]),
    "metal_d": Mat([P["night3"], P["metal1"], P["metal2"]], th=[0.0, 0.5]),
    "blade":   Mat([P["metal2"], P["metal3"], P["metal4"]], th=[-0.2, 0.35]),
    "gang":    Mat([P["gang0"], P["gang1"]], th=[0.2]),
    "mohawk":  Mat([P["pink1"], P["pink2"], P["pink3"]], th=[-0.1, 0.5]),
    "neon":    Mat([P["pink2"], P["pink3"]], emissive=True),
    "core":    Mat([P["pink3"]], emissive=True),
    "eye":     Mat([P["pink3"]], emissive=True),
    "dark":    Mat([P["night1"]]),
    "cable":   Mat([P["pink1"]]),
})
M = PAL.id

SK = Skeleton(hip_h=46, hip_w=8.5, thigh=23, shin=22, spine=37, sh_w=19, sh_up=30,
              upper=20, fore=19, neck=9, head_fwd=3)


def _look(p):
    return int(round(p.get("look", 1)))


# ------------------------------------------------------------------ painters
def chest_painter(look):
    def paint(q, pal):
        x, y, z = q[:, 0], q[:, 1], q[:, 2]
        ids = np.full(len(q), M["metal"])
        seams = (np.abs(x) < 0.05) | (np.abs(y - 0.1) < 0.05) | (np.abs(y + 0.45) < 0.05)
        ids[seams & (z > -0.2)] = M["metal_d"]
        if look == 1:
            coat = ~((z > 0.2) & (np.abs(x) < 0.3 + 0.15 * y))
            ids[coat] = M["coat"]
            trim = (z > 0.1) & (np.abs(np.abs(x) - (0.3 + 0.15 * y)) < 0.09)
            ids[trim] = M["gang"]
            # jackal emblem on the back
            by = y - 0.05
            head = (z < -0.6) & (by > -0.4) & (by < 0.25) & (np.abs(x) < 0.42 - 0.75 * (0.25 - by) * 0.85)
            ears = (z < -0.6) & (by >= 0.25) & (by < 0.5) & (np.abs(np.abs(x) - 0.26) < 0.1 - 0.3 * (by - 0.25))
            eyes = (z < -0.6) & (np.abs(by - 0.08) < 0.07) & (np.abs(np.abs(x) - 0.13) < 0.06)
            ids[head | ears] = M["gang"]
            ids[eyes] = M["coat"]
        else:
            ids[(x > 0.35) & (y > 0.2) & (z > -0.3)] = M["skin"]          # flesh left of the plates
            ids[(z < -0.35) & (np.abs(x) > 0.18)] = M["skin"]            # back muscles
            ids[(z < -0.35) & (np.abs(x) <= 0.18)] = M["metal_d"]        # spine implant
            hole = (z > 0.3) & ((x + 0.35) ** 2 + (y + 0.15) ** 2 < 0.05)
            ids[hole] = M["dark"]
            ids[hole & (np.abs(y + 0.15 - 0.6 * (x + 0.35)) < 0.05)] = M["cable"]
            if look == 3:
                neon = (np.abs(x) < 0.04) | (np.abs(y - 0.1) < 0.04)
                ids[neon & (z > -0.2) & ~hole & (x < 0.36)] = M["neon"]
                ids[(z > 0.3) & (x ** 2 + (y - 0.1) ** 2 < 0.03)] = M["core"]
        return ids
    return paint


def belly_painter(look):
    def paint(q, pal):
        x, y, z = q[:, 0], q[:, 1], q[:, 2]
        if look == 1:
            ids = np.full(len(q), M["coat"])
            ids[(z > 0.2) & (np.abs(x) < 0.32)] = M["metal_d"]
            ids[(z > 0.1) & (np.abs(np.abs(x) - 0.36) < 0.08)] = M["gang"]
        else:
            ids = np.full(len(q), M["skin"])
            abs_ = (z > 0.3) & ((np.abs(x) < 0.05) | (np.abs(y) < 0.06) | (np.abs(y - 0.5) < 0.06))
            ids[abs_] = M["skin_d"]
            ids[(z > 0.15) & (x < -0.25)] = M["metal"]                   # chrome side plating
            if look == 3:
                ids[(z > 0.15) & (np.abs(x + 0.25) < 0.05)] = M["neon"]
        return ids
    return paint


def paint_pelvis(q, pal):
    x, y, z = q[:, 0], q[:, 1], q[:, 2]
    ids = np.full(len(q), M["pants"])
    belt = (y > 0.25) & (y < 0.7)
    ids[belt] = M["dark"]
    ids[belt & (np.abs(x) < 0.25) & (z > 0.55)] = M["gang"]                # jackal buckle
    return ids


def head_painter(look):
    def paint(q, pal):
        x, y, z = q[:, 0], q[:, 1], q[:, 2]
        ids = np.full(len(q), M["skin"])
        ids[(np.abs(x) > 0.5) & (y > 0.4)] = M["skin_d"]                  # shaved sides
        front = z > 0.55
        ids[front & (y > 0.18) & (y < 0.32) & (np.abs(x) < 0.6)] = M["skin_d"]
        eyes = front & (y > 0.02) & (y <= 0.18) & (np.abs(x) > 0.14) & (np.abs(x) < 0.52)
        ids[eyes] = M["dark"]
        ids[eyes & (x < 0)] = M["eye"]                                     # cyber eye
        if look == 3:
            ids[eyes] = M["eye"]
        # tattoo stripes on the scalp side
        ids[(np.abs(x) > 0.55) & (np.abs(y - 0.45) < 0.07) & (z < 0.5)] = M["dark"]
        return ids
    return paint


def paint_jaw(q, pal):
    x, y, z = q[:, 0], q[:, 1], q[:, 2]
    ids = np.full(len(q), M["metal"])
    ids[(z > 0.5) & (np.abs(y) < 0.14) & (np.abs(x) < 0.55)] = M["metal_d"]   # grille
    ids[(z > 0.5) & (np.abs(y) < 0.14) & (np.abs(x) < 0.55) & (np.abs(x * 10 % 2 - 1) < 0.4)] = M["dark"]
    return ids


def mohawk_painter(look):
    def paint(q, pal):
        ids = np.full(len(q), M["mohawk"])
        x, y, z = q[:, 0], q[:, 1], q[:, 2]
        spikes = np.abs(np.sin(z * 7.5)) * 0.32 + 0.55
        ids[(y > spikes)] = -1
        ids[(y < -0.35)] = -1
        if look == 3:
            ids[(ids >= 0) & (y > 0.2)] = M["neon"]
        return ids
    return paint


def coat_panel_painter(q, pal):
    x, y, z = q[:, 0], q[:, 1], q[:, 2]
    ids = np.full(len(q), M["coat"])
    ids[y < -0.82] = M["gang"]
    ragged = (y < -0.75) & (np.abs(np.sin(x * 9)) > 0.8)
    ids[ragged] = -1
    return ids


def cannon_painter(look):
    def paint(q, pal):
        s, dx, dy = q[:, 0], q[:, 1], q[:, 2]
        ids = np.full(len(q), M["metal"])
        ids[(np.abs(s - 0.3) < 0.05) | (np.abs(s - 0.62) < 0.05)] = M["metal_d"]
        stripe = (np.abs(dx + 0.1) < 0.18) & (s > 0.35) & (s < 0.58)
        ids[stripe] = M["gang"] if look == 1 else M["metal_d"]
        if look == 3:
            ids[(np.abs(dx + 0.1) < 0.14) & (s > 0.1) & (s < 0.9)] = M["neon"]
        return ids
    return paint


def blade_painter(q, pal):
    x, y, z = q[:, 0], q[:, 1], q[:, 2]
    ids = np.full(len(q), M["blade"])
    ids[z < -0.6] = M["metal_d"]                       # thick spine
    ids[(z > -0.2) & (z < 0.1) & (np.abs(y) < 0.6)] = M["metal"]   # fuller
    ids[(y > 0.55) & (z < -0.1) & ((y - 0.75) ** 2 * 4 + (z + 0.35) ** 2 < 0.06)] = -1   # notch
    return ids


def fore_r_painter(look):
    def paint(q, pal):
        s = q[:, 0]
        ids = np.full(len(q), M["skin"])
        ids[(s > 0.66) & (s < 0.9)] = M["dark"]       # leather wrap
        ids[(s > 0.74) & (s < 0.8)] = M["gang"]
        if look == 3:
            ids[(np.abs(q[:, 1] + 0.2) < 0.12) & (s < 0.55)] = M["neon"]   # pink veins
        return ids
    return paint


# ------------------------------------------------------------------ the figure
def build(pose):
    J, p = SK.solve(pose)
    look = _look(p)
    Rc, Rh, Rp = J["Rc"], J["Rh"], J["Rp"]
    pr = []
    # legs
    for sd in ("r", "l"):
        hip, kn, an = J["hip_" + sd], J["kn_" + sd], J["an_" + sd]
        pr.append(capsule(hip, kn, 7.8, 6.2, "pants"))
        pr.append(capsule(kn, an, 6.0, 4.8, "pants"))
        pr.append(ellipsoid(kn + Rp @ v3(0, 0.5, 3.0), (4.4, 5.4, 3.0), "metal", R=frame_from(kn - an, Rp @ v3(0, 0, 1))))
        Rb = Rp @ rx(p.get("toe" + sd, 0.0))
        pr.append(capsule(an + v3(0, 1, 0), an + norm(kn - an) * 9, 5.6, 5.4, "boot"))
        pr.append(box(an + Rb @ v3(0, -1.6, 3.4), (4.8, 3.4, 8.2), "boot", R=Rb))
        pr.append(box(an + Rb @ v3(0, -2.6, 3.4), (5.0, 1.0, 8.6), "metal_d", R=Rb))
    # torso
    pr.append(ellipsoid(J["pelvis"] + Rp @ v3(0, -1, 0), (12.5, 9, 10.5), paint_pelvis, R=Rp))
    pr.append(ellipsoid(J["pelvis"] + Rc @ v3(0, 11, 1.5), (14, 12, 11), belly_painter(look), R=Rc))
    pr.append(ellipsoid(J["pelvis"] + Rc @ v3(0, 25, 0.5), (18.5, 14.5, 13), chest_painter(look), R=Rc))
    pr.append(ellipsoid(J["neck"] + Rc @ v3(0, -1, -1), (10.5, 6, 7.5), "skin", R=Rc))
    if look == 1:
        # popped collar
        for k in (-1, 1):
            Rcol = Rc @ ry(k * 28) @ rz(-k * 12)
            pr.append(box(J["neck"] + Rc @ v3(k * 7.5, 3.5, -2.5), (4.5, 5.5, 1.2), "coat", R=Rcol))
        # coat tails: panels hanging from the waist, open at the front
        sway = p.get("coat", 0.0)
        for ang, w in ((-150, 6.5), (180, 7.0), (150, 6.5), (-110, 6.0), (110, 6.0), (-72, 5.0), (72, 5.0)):
            a = math.radians(ang)
            base = J["pelvis"] + Rp @ v3(13.0 * math.sin(a), 4.0, 11.0 * math.cos(a))
            Rpan = Rp @ ry(ang) @ rx(-(10 + sway))
            pr.append(box(base + Rpan @ v3(0, -16, -0.6), (w, 16, 0.9), coat_panel_painter, R=Rpan))
    # head
    H = J["head"]
    pr.append(ellipsoid(H, (7.0, 8.4, 7.6), head_painter(look), R=Rh))
    pr.append(ellipsoid(H + Rh @ v3(0, -5.2, 2.6), (6.4, 4.0, 5.6), paint_jaw, R=Rh))
    pr.append(ellipsoid(H + Rh @ v3(0, 7.0, -1.0), (2.8, 8.5, 10.5), mohawk_painter(look), R=Rh))
    for k in (-1, 1):
        pr.append(ellipsoid(H + Rh @ v3(k * 7.0, -0.5, -0.5), (1.5, 2.6, 2.0), "skin", R=Rh))
    pr.append(ellipsoid(H + Rh @ v3(-7.6, -3.0, -0.2), (0.9, 1.4, 1.4), "metal"))   # ear ring
    # right arm: flesh, coat sleeve in phase 1, cleaver
    S, E, Hn = J["sh_r"], J["el_r"], J["ha_r"]
    pr.append(ellipsoid(S + Rc @ v3(-1.5, 0.5, 0), (8.5, 8.5, 9), "coat" if look == 1 else "skin", R=Rc))
    pr.append(capsule(S, E, 6.4, 5.4, "coat" if look == 1 else "skin"))
    if look == 1:
        pr.append(capsule(E - norm(Hn - E) * 0.5, E + norm(Hn - E) * 1.0, 6.2, 6.2, "gang"))
    pr.append(capsule(E, Hn, 5.6, 4.8, fore_r_painter(look)))
    fd = norm(Hn - E)
    pr.append(ellipsoid(Hn + fd * 2.5, (4.6, 4.6, 4.6), "dark"))
    bd = norm(v3(p.get("bd", (0.0, -1.0, 0.3))))
    bh = ry(40) @ v3(p.get("bh", (0.0, 0.0, 1.0)))     # blade flat turned so s and e both see it
    Rbl = frame_from(bd, bh)
    pr.append(capsule(Hn - bd * 3, Hn + bd * 5, 1.8, 1.8, "gang"))
    pr.append(box(Hn + bd * 18, (1.0, 13.0, 5.2), blade_painter, R=Rbl))
    # left arm: chrome with the arm cannon
    S, E, Hn = J["sh_l"], J["el_l"], J["ha_l"]
    if look == 1:
        pr.append(ellipsoid(S + Rc @ v3(2.5, 3.0, 0), (11.5, 8.5, 11.5), "metal", R=Rc @ rz(-14)))
        pr.append(box(S + Rc @ v3(3.5, 6.0, 0), (6.0, 1.4, 10.0), "gang", R=Rc @ rz(-24)))
    elif look == 2:
        pr.append(ellipsoid(S + Rc @ v3(2.0, 1.5, 0), (9.5, 8.0, 9.5), "metal_d", R=Rc @ rz(-14)))
    else:
        pr.append(ellipsoid(S + Rc @ v3(2.0, 1.5, 0), (9.5, 8.0, 9.5), "metal_d", R=Rc @ rz(-14)))
        pr.append(box(S + Rc @ v3(3.5, 5.0, 0), (5.0, 1.0, 8.5), "neon", R=Rc @ rz(-24)))
    pr.append(capsule(S, E, 6.0, 5.4, "metal"))
    pr.append(ellipsoid(E, (5.2, 5.2, 5.2), "metal_d"))
    fd = norm(Hn - E)
    pr.append(capsule(E, Hn + fd * 2, 7.0, 7.6, cannon_painter(look)))
    pr.append(capsule(Hn + fd * 2, Hn + fd * 9, 4.0, 4.0, "metal_d"))
    pr.append(ellipsoid(Hn + fd * 9.2, (3.0, 3.0, 3.0), "dark", R=frame_from(fd, v3(0, 1, 0)), bias=0.4))
    if p.get("charge"):
        r = p["charge"]
        pr.append(ellipsoid(Hn + fd * (10 + r * 0.6), (r, r, r), "neon", bias=2.0))
    return transform(pr, p)


# ------------------------------------------------------------------ poses
BASE = {
    1: {"look": 1, "root": (0, -2, 0), "lean": 4, "head": (-4, 0, 0),
        "hr": (4, -6, 9), "pr": (-1, -0.6, -0.2), "bd": (0.1, 0.75, -0.65), "bh": (0, 0.6, 0.8),
        "hl": (5, -29, 6), "fr": (-10, 5, 3), "fl": (10, 5, -2)},
    2: {"look": 2, "root": (0, -4, 0), "lean": 12, "head": (-10, 0, 0),
        "hr": (-8, -28, 8), "bd": (-0.3, -0.5, 0.8), "bh": (0, 1, 0),
        "hl": (8, -28, 6), "fr": (-11, 5, 4), "fl": (11, 5, -3)},
    3: {"look": 3, "root": (0, -7, 0), "lean": 20, "head": (-18, 0, 0),
        "hr": (-14, -24, 6), "bd": (-0.5, -0.4, 0.75), "bh": (0, 1, 0),
        "hl": (14, -24, 6), "fr": (-13, 5, 5), "fl": (13, 5, -4)},
}


def idle(ph):
    def f(i):
        b = [0, -0.8, -1.4, -0.8][i]
        B = BASE[ph]
        r = B["root"]
        out = merged(B, {"root": (r[0], r[1] + b, r[2]), "lean": B["lean"] - b * 1.2,
                         "coat": [0, 1, 2, 1][i]})
        if ph == 3:
            out["head"] = (-18, [0, 3, 0, -3][i], 0)
        return out
    return f


def walk(ph):
    def f(i):
        a = 2 * math.pi * i / 6
        c, s = math.cos(a), math.sin(a)
        B = BASE[ph]
        r = B["root"]
        stride = 12 if ph < 3 else 13
        out = merged(B, {
            "root": (0, r[1] - 1.5 * (1 - abs(c)), 0), "hips": 7 * c, "twist": -8 * c, "lean": B["lean"] + 3,
            "fr": (-10, 5 + 6 * max(0.0, s), stride * c), "fl": (10, 5 + 6 * max(0.0, -s), -stride * c),
            "hl": (6, -27, 6 + 10 * c), "coat": 6 + 4 * abs(s),
        })
        if ph > 1:
            out["hr"] = (-8, -26, 6 - 10 * c)
        return out
    return f


def attack_a(ph):
    """Cleaver slash. Frames 0-1: clear wind-up, cleaver high behind the head (H1)."""
    k = {1: 1.0, 2: 1.15, 3: 1.3}[ph]
    def f(i):
        K = [
            {"root": (0, -4, -1), "lean": -8 * k, "twist": -20 * k, "head": (-12, 10, 0),
             "hr": (-8, 8, -8), "pr": (-1, 0.3, -0.5), "bd": (0.45, 0.2, -0.85), "bh": (0, 1, 0),
             "hl": (10, -18, 14), "fr": (-11, 5, -4), "fl": (11, 5, 6)},
            {"root": (0, -3, -3), "lean": -12 * k, "twist": -30 * k, "head": (-14, 16, 0),
             "hr": (-9, 10, -11), "pr": (-1, 0.3, -0.5), "bd": (0.4, 0.05, -0.92), "bh": (0, 1, 0),
             "hl": (12, -16, 16), "fr": (-11, 5, -6), "fl": (11, 5, 8), "coat": 6},
            {"root": (0, -6, 3), "lean": 18 * k, "twist": 12 * k, "head": (0, -6, 0),
             "hr": (4, 6, 26), "pr": (-1, 0.2, 0), "bd": (0.15, 0.25, 1), "bh": (0, 1, 0),
             "hl": (10, -22, -4), "fr": (-11, 5, -8), "fl": (11, 5, 10), "coat": 10},
            {"root": (0, -10, 5), "lean": 30 * k, "twist": 34 * k, "head": (6, -10, 0),
             "hr": (14, -20, 18), "pr": (-1, 0, 0.3), "bd": (0.65, -0.6, 0.45), "bh": (0, 1, 0),
             "hl": (10, -24, -10), "fr": (-12, 5, -10), "fl": (12, 5, 12), "coat": 14},
            {"root": (0, -8, 3), "lean": 22 * k, "twist": 22 * k, "head": (0, -6, 0),
             "hr": (8, -26, 12), "bd": (0.4, -0.8, 0.4), "bh": (0, 0, 1),
             "hl": (10, -24, -2), "fr": (-12, 5, -8), "fl": (12, 5, 10), "coat": 8},
            {"root": (0, -5, 1), "lean": 12 * k, "twist": 8 * k, "head": (-4, 0, 0),
             "hr": (-4, -26, 10), "bd": (0.0, -0.8, 0.6), "bh": (0, 0, 1),
             "hl": (8, -27, 4), "fr": (-11, 5, -3), "fl": (11, 5, 5), "coat": 4},
        ]
        return merged(BASE[ph], K[i])
    return f


def attack_b(ph):
    """Arm cannon. Frames 0-1: raise and aim (wind-up, glow in phase 3), 2-4 shots with recoil."""
    def f(i):
        aim = {"hl": (-6, 1, 32), "pl": (1, -0.5, 0)}
        K = [
            {"root": (0, -4, -1), "lean": 2, "twist": -14, "head": (-6, -10, 0), "hl": (4, -8, 18),
             "pl": (1, -0.4, -0.3), "fr": (-12, 5, -6), "fl": (12, 5, 7)},
            merged(aim, {"root": (0, -6, -2), "lean": -2, "twist": -26, "head": (-4, -22, 0),
                         "fr": (-13, 5, -8), "fl": (13, 5, 9), "charge": 3.0 if ph == 3 else 0}),
            merged(aim, {"root": (0, -5, -4), "lean": -10, "twist": -22, "head": (-10, -20, 0), "hl": (-5, 9, 29),
                         "fr": (-13, 5, -8), "fl": (13, 5, 9), "coat": 8}),
            merged(aim, {"root": (0, -6, -2), "lean": -3, "twist": -26, "head": (-4, -22, 0),
                         "fr": (-13, 5, -8), "fl": (13, 5, 9), "charge": 2.0 if ph == 3 else 0}),
            merged(aim, {"root": (0, -5, -4), "lean": -10, "twist": -22, "head": (-10, -20, 0), "hl": (-5, 9, 29),
                         "fr": (-13, 5, -8), "fl": (13, 5, 9), "coat": 8}),
            {"root": (0, -4, -1), "lean": 6, "twist": -8, "head": (-6, -6, 0), "hl": (6, -20, 12),
             "fr": (-12, 5, -4), "fl": (12, 5, 5)},
        ]
        return merged(BASE[ph], K[i])
    return f


def _charge(i):
    """Phase 1 attack C: shoulder charge with the chrome pauldron first."""
    K = [
        {"root": (0, -8, -3), "lean": 22, "twist": -24, "head": (-14, 18, 0), "hl": (-2, -14, 14),
         "hr": (-6, -22, -12), "bd": (0, -0.6, -0.8), "fr": (-11, 5, -12), "fl": (11, 5, 9), "coat": 4},
        {"root": (0, -11, -5), "lean": 30, "twist": -30, "head": (-18, 22, 0), "hl": (-3, -12, 15),
         "hr": (-8, -20, -15), "bd": (0, -0.5, -0.85), "fr": (-11, 5, -15), "fl": (11, 5, 10), "coat": 6},
        {"root": (0, -7, 3), "lean": 38, "twist": -24, "hips": -10, "head": (-24, 20, 0), "hl": (-2, -10, 16),
         "hr": (-8, -18, -14), "bd": (0, -0.5, -0.85), "fr": (-11, 5, -13), "fl": (11, 11, 14), "coat": 22},
        {"root": (0, -5, 4), "lean": 38, "twist": -24, "hips": 8, "head": (-24, 20, 0), "hl": (-2, -10, 16),
         "hr": (-8, -20, -10), "bd": (0, -0.5, -0.85), "fr": (-11, 11, 13), "fl": (11, 5, -12), "coat": 26},
        {"root": (0, -7, 4), "lean": 40, "twist": -26, "hips": -10, "head": (-26, 20, 0), "hl": (-1, -8, 17),
         "hr": (-9, -18, -16), "bd": (0, -0.5, -0.85), "fr": (-11, 5, -14), "fl": (11, 9, 15), "coat": 24},
        {"root": (0, -8, 1), "lean": 12, "twist": -4, "head": (-6, 0, 0), "hl": (12, -22, 10),
         "hr": (-12, -22, 10), "bd": (-0.3, -0.6, 0.7), "fr": (-14, 5, 8), "fl": (14, 5, -4), "coat": 8},
    ]
    return K[i]


def _leap(i):
    """Phase 2 attack C: crouch, leap, drop, slam both fists, shock ring."""
    K = [
        {"root": (0, -12, -1), "lean": 8, "head": (-16, 0, 0), "hr": (-12, 12, -4), "hl": (12, 12, -4),
         "pr": (-1, -0.6, -0.4), "pl": (1, -0.6, -0.4), "bd": (-0.2, 0.8, -0.5), "fr": (-14, 5, 3), "fl": (14, 5, -2)},
        {"root": (0, -1, 0), "lean": -6, "head": (-20, 0, 0), "hr": (4, 13, -2), "hl": (-4, 13, -2),
         "pr": (-1, 0.4, -0.3), "pl": (1, 0.4, -0.3), "bd": (0.7, 0.1, -0.7), "fr": (-11, 15, -2), "fl": (11, 17, 2)},
        {"root": (0, 2, 2), "lean": 22, "head": (-4, 0, 0), "hr": (6, 10, 22), "hl": (-6, 10, 22),
         "pr": (-1, -0.1, 0), "pl": (1, -0.1, 0), "bd": (0.35, -0.3, 0.9), "fr": (-12, 9, 2), "fl": (12, 9, 0)},
        {"root": (0, -16, 3), "lean": 46, "head": (12, 0, 0), "hr": (-2, -30, 20), "hl": (2, -30, 20),
         "pr": (-1, 0.2, 0), "pl": (1, 0.2, 0), "bd": (-0.4, -0.3, 0.85), "fr": (-15, 5, 6), "fl": (15, 5, -6)},
        {"root": (0, -15, 3), "lean": 44, "head": (8, 0, 0), "hr": (-3, -30, 19), "hl": (3, -30, 19),
         "pr": (-1, 0.2, 0), "pl": (1, 0.2, 0), "bd": (-0.4, -0.3, 0.85), "fr": (-15, 5, 6), "fl": (15, 5, -6)},
        {"root": (0, -9, 1), "lean": 24, "head": (-2, 0, 0), "hr": (-8, -27, 12), "hl": (8, -27, 12),
         "bd": (-0.3, -0.5, 0.8), "fr": (-14, 5, 5), "fl": (14, 5, -4)},
    ]
    return K[i]


def _spin(i):
    """Phase 3 attack C: overdrive spin with the cleaver held out wide."""
    yaw = [0, -40, 50, 140, 230, 330][i]
    K = {"root": (0, -10, 0), "lean": 16, "head": (-10, 0, 0),
         "hr": (-28, -2, 8), "pr": (-0.2, -1, -0.4), "bd": (-0.9, -0.1, 0.4), "bh": (0, 1, 0),
         "hl": (24, -6, 4), "fr": (-14, 5, 4), "fl": (14, 5, -4), "yaw": yaw}
    if i == 0:      # wind-up: coiled the other way, cleaver pulled back across the body
        K = merged(K, {"root": (0, -12, -1), "lean": 20, "twist": 36, "hr": (16, -6, 14), "bd": (0.9, 0.1, -0.3),
                       "hl": (14, -20, -12), "head": (-14, -20, 0)})
    if i == 5:
        K = merged(K, {"root": (0, -8, 0), "yaw": 0, "hr": (-16, -20, 10), "bd": (-0.6, -0.5, 0.6)})
    return K


def attack_c(ph):
    src = {1: _charge, 2: _leap, 3: _spin}[ph]
    return lambda i: merged(BASE[ph], src(i))


def phase(ph):
    """8 frames. p1: entrance taunt; p2: hit, kneel, coat torn off, roar; p3: kneel, overdrive ignites."""
    def f(i):
        if ph == 1:
            K = [
                {},
                {"hr": (2, -2, 14), "bd": (0.1, 0.3, 0.95), "lean": 6},
                {"hr": (2, 4, 26), "bd": (0.05, 0.1, 1), "head": (-8, 0, 0), "lean": 8, "twist": 10},
                {"hr": (2, 4, 27), "bd": (0.05, 0.1, 1), "head": (-8, 0, 0), "lean": 8, "twist": 12,
                 "hl": (10, -10, 18)},
                {"hr": (-10, -16, 10), "bd": (-0.2, -0.7, 0.6), "hl": (10, -16, 12), "lean": 0},
                {"hr": (-18, 5, 0), "hl": (22, 6, 0), "bd": (-0.5, 0.75, -0.35), "head": (-26, 0, 0), "lean": -10,
                 "root": (0, -4, 0), "fr": (-13, 5, 3), "fl": (13, 5, -2)},
                {"hr": (-19, 8, -2), "hl": (24, 10, -2), "bd": (-0.5, 0.75, -0.35), "head": (-30, 0, 0), "lean": -14,
                 "root": (0, -4, 0), "fr": (-13, 5, 3), "fl": (13, 5, -2)},
                {"hr": (-18, 5, 0), "hl": (22, 6, 0), "bd": (-0.5, 0.75, -0.35), "head": (-24, 0, 0), "lean": -10,
                 "root": (0, -4, 0), "fr": (-13, 5, 3), "fl": (13, 5, -2)},
            ]
            return merged(BASE[1], K[i])
        if ph == 2:
            KN = {"fr": (-11, 3, -20), "fl": (11, 5, 6), "kr": (-0.2, -1, 0.6)}
            K = [
                merged(BASE[1], {"root": (0, -3, -4), "lean": -14, "head": (-24, 8, 4), "hr": (-12, -16, -6),
                                 "hl": (12, -16, -6), "bd": (-0.3, -0.8, -0.4)}),
                merged(BASE[1], {"root": (0, -10, -3), "lean": 16, "head": (12, 0, 0), "hr": (-8, -28, 8),
                                 "hl": (8, -28, 8), "bd": (0, -0.8, 0.6)}),
                merged(BASE[1], KN, {"root": (0, -18, -2), "lean": 26, "head": (20, 0, 0), "hr": (-6, -30, 12),
                                     "hl": (6, -30, 12), "bd": (0.2, -0.3, 0.95)}),
                merged(BASE[2], KN, {"root": (0, -18, -2), "lean": 20, "head": (8, 0, 0), "hr": (8, -6, 14),
                                     "hl": (-8, -6, 14), "bd": (0.3, 0.6, 0.7)}),
                merged(BASE[2], {"root": (0, -8, 0), "lean": 4, "head": (-10, 0, 0), "hr": (-20, -6, 8),
                                 "hl": (20, -6, 8), "bd": (-0.7, -0.3, 0.6)}),
                merged(BASE[2], {"root": (0, -4, 0), "lean": -12, "head": (-28, 0, 0), "hr": (-19, 8, -2),
                                 "hl": (24, 10, -2), "bd": (-0.5, 0.75, -0.35), "fr": (-13, 5, 3), "fl": (13, 5, -2)}),
                merged(BASE[2], {"root": (0, -4, 0), "lean": -16, "head": (-32, 0, 0), "hr": (-20, 9, -4),
                                 "hl": (25, 13, -4), "bd": (-0.45, 0.78, -0.4), "fr": (-13, 5, 3), "fl": (13, 5, -2)}),
                merged(BASE[2], {"root": (0, -5, 0), "lean": -6, "head": (-20, 0, 0), "hr": (-18, -4, 6),
                                 "hl": (18, -4, 6), "bd": (-0.6, -0.3, 0.7)}),
            ]
            return K[i]
        KN = {"fr": (-11, 3, -20), "fl": (11, 5, 6), "kr": (-0.2, -1, 0.6)}
        K = [
            merged(BASE[2], {"root": (0, -10, -3), "lean": 18, "head": (14, 0, 0), "hr": (-8, -28, 8),
                             "hl": (8, -28, 8), "bd": (0, -0.8, 0.6)}),
            merged(BASE[2], KN, {"root": (0, -18, -2), "lean": 32, "head": (24, 0, 0), "hr": (-4, -30, 16),
                                 "hl": (4, -30, 16), "bd": (0.2, -0.3, 0.95)}),
            merged(BASE[3], KN, {"root": (0, -18, -2), "lean": 30, "head": (18, 0, 0), "hr": (-4, -30, 16),
                                 "hl": (4, -30, 16), "bd": (0.2, -0.3, 0.95)}),
            merged(BASE[3], KN, {"root": (0, -16, -2), "lean": 6, "head": (-6, 0, 0), "hr": (-14, -14, 6),
                                 "hl": (14, -14, 6), "bd": (-0.5, -0.5, 0.7)}),
            merged(BASE[3], {"root": (0, -6, 0), "lean": -14, "head": (-30, 0, 0), "hr": (-19, 8, -2),
                             "hl": (24, 12, -2), "bd": (-0.5, 0.75, -0.35), "fr": (-14, 5, 3), "fl": (14, 5, -2)}),
            merged(BASE[3], {"root": (0, -6, 0), "lean": -18, "head": (-34, 0, 0), "hr": (-20, 10, -4),
                             "hl": (25, 15, -4), "bd": (-0.45, 0.78, -0.4), "fr": (-14, 5, 3), "fl": (14, 5, -2)}),
            merged(BASE[3], {"root": (0, -6, 0), "lean": -14, "head": (-30, 0, 0), "hr": (-19, 8, -2),
                             "hl": (24, 12, -2), "bd": (-0.5, 0.75, -0.35), "fr": (-14, 5, 3), "fl": (14, 5, -2)}),
            merged(BASE[3], {"root": (0, -7, 0), "lean": 10, "head": (-14, 0, 0), "hr": (-16, -18, 6),
                             "hl": (16, -18, 6), "bd": (-0.5, -0.4, 0.75)}),
        ]
        return K[i]
    return f


ANIMS = {"idle": (4, idle), "walk": (6, walk), "attack_a": (6, attack_a), "attack_b": (6, attack_b),
         "attack_c": (6, attack_c), "phase": (8, phase)}

_RINGS = {(2, "attack_c"): {3: 32, 4: 46, 5: 55}, (3, "phase"): {4: 30, 5: 44, 6: 55}}


def fx(ph, name):
    """Per-frame flat effects drawn into the sprite (the pink shock ring)."""
    rings = _RINGS.get((ph, name))
    if not rings:
        return None
    return lambda i: {"ring": rings.get(i)}
