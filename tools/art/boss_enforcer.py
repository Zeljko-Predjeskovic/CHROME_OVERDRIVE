"""Miniboss "Enforcer": a hulking Chrome Jackals brute with a chrome right arm (user's asset sheet A,
"Miniboss - Enforcer"). Figure about 90 px high in a 128 x 128 cell (A1: up to 96)."""
import math
import numpy as np
from tools.pixgen.palette import P
from .boss_rig import (Mat, Palette, ellipsoid, box, capsule, v3, ry, rx, lerp, merged,
                       frame_from, norm)
from .boss_body import Skeleton, transform

PAL = Palette({
    "skin":    Mat([P["warm1"], P["warm2"], P["warm3"]], th=[-0.05, 0.4]),
    "skin_d":  Mat([P["warm1"]]),
    "leather": Mat([P["night1"], P["night2"], P["night3"]], th=[-0.3, 0.4], rim=P["pink1"]),
    "pants":   Mat([P["night1"], P["night2"], P["night3"]], th=[0.1, 0.62], rim=P["pink1"]),
    "boot":    Mat([P["night1"], P["night2"], P["night3"]], th=[0.2, 0.75]),
    "metal":   Mat([P["metal1"], P["metal2"], P["metal3"], P["metal4"]], th=[0.22, 0.6, 0.9], rim=P["pink2"]),
    "metal_d": Mat([P["night3"], P["metal1"], P["metal2"]], th=[0.0, 0.5]),
    "hair":    Mat([P["metal2"], P["metal3"], P["metal4"]], th=[-0.1, 0.45]),
    "belt":    Mat([P["gang0"], P["gang1"]], th=[0.25]),
    "neon":    Mat([P["pink2"], P["pink3"]], emissive=True),
    "eye":     Mat([P["pink3"]], emissive=True),
    "dark":    Mat([P["night1"]]),
})
M = PAL.id

SK = Skeleton(hip_h=41, hip_w=9.0, thigh=21, shin=20, spine=35, sh_w=21, sh_up=27,
              upper=19, fore=18, neck=9, head_fwd=5)


# ------------------------------------------------------------------ painters (q = local coords)
def paint_chest(q, pal):
    x, y, z = q[:, 0], q[:, 1], q[:, 2]
    ids = np.full(len(q), M["leather"])
    vneck = (z > 0) & (y > 0.30 + 1.5 * np.abs(x))
    arm = (np.abs(x) > 0.78) & (y > 0.05)
    ids[vneck | arm] = M["skin"]
    # harness strap from the right shoulder to the left hip, with a pink status light
    strap = (z > 0.05) & (np.abs(y - (0.95 * x + 0.05)) < 0.12)
    ids[strap] = M["metal_d"]
    led = strap & (np.abs(x - 0.0) < 0.1) & (z > 0.6)
    ids[led] = M["neon"]
    # gang tag on the back: orange jackal head (triangle with two ears)
    bx, by = x, y + 0.1
    tag = (z < -0.7) & (by > -0.3) & (by < 0.3) & (np.abs(bx) < 0.36 - 0.55 * (0.3 - by))
    ears = (z < -0.7) & (by >= 0.3) & (by < 0.46) & (np.abs(np.abs(bx) - 0.24) < 0.09)
    ids[tag | ears] = M["belt"]
    return ids

def paint_belly(q, pal):
    x, y, z = q[:, 0], q[:, 1], q[:, 2]
    ids = np.full(len(q), M["leather"])
    strap = (z > 0.05) & (np.abs(y - (0.95 * x + 0.95)) < 0.16)
    ids[strap] = M["metal_d"]
    return ids

def paint_pelvis(q, pal):
    x, y, z = q[:, 0], q[:, 1], q[:, 2]
    ids = np.full(len(q), M["pants"])
    belt = (y > 0.25) & (y < 0.75)
    ids[belt] = M["belt"]
    buckle = belt & (np.abs(x) < 0.22) & (z > 0.6)
    ids[buckle] = M["metal"]
    return ids

def paint_head(q, pal):
    x, y, z = q[:, 0], q[:, 1], q[:, 2]
    ids = np.full(len(q), M["skin"])
    ids[(y > 0.5) | ((z < -0.45) & (y > -0.2))] = M["hair"]
    front = z > 0.55
    ids[front & (y > 0.16) & (y < 0.34) & (np.abs(x) < 0.62)] = M["skin_d"]      # heavy brow
    eyes = front & (y > -0.04) & (y <= 0.16) & (np.abs(x) > 0.16) & (np.abs(x) < 0.55)
    ids[eyes & (x < 0)] = M["eye"]                                               # cyber eye (his right)
    ids[eyes & (x >= 0)] = M["dark"]
    ids[front & (y > -0.36) & (y <= -0.04) & (np.abs(x) < 0.12)] = M["skin"]
    return ids

def paint_hair(q, pal):
    """Short grey flat-top: a cap slightly larger than the skull, cut at the hairline."""
    x, y, z = q[:, 0], q[:, 1], q[:, 2]
    ids = np.full(len(q), M["hair"])
    line = np.where(z > 0.35, 0.55, np.where(z > -0.2, 0.25, -0.35))
    ids[y < line] = -1
    ids[(y > 0.82)] = -1          # flat top
    return ids


def paint_jaw(q, pal):
    x, y, z = q[:, 0], q[:, 1], q[:, 2]
    ids = np.full(len(q), M["skin"])
    ids[(z > 0.55) & (np.abs(y + 0.05) < 0.22) & (np.abs(x) < 0.5)] = M["dark"]   # snarl
    ids[(x < -0.5) & (z > 0.1) & (y < 0.1)] = M["metal"]                                     # chrome cheek plate
    return ids

def paint_metal_fore(q, pal):
    s, dx, dy = q[:, 0], q[:, 1], q[:, 2]
    ids = np.full(len(q), M["metal"])
    ids[np.abs(s - 0.45) < 0.05] = M["metal_d"]
    ids[(np.abs(dx + 0.05) < 0.2) & (s > 0.15) & (s < 0.85)] = M["neon"]
    return ids

def paint_metal_upper(q, pal):
    s = q[:, 0]
    ids = np.full(len(q), M["metal"])
    ids[np.abs(s - 0.5) < 0.07] = M["metal_d"]
    return ids

def paint_fist_metal(q, pal):
    x, y, z = q[:, 0], q[:, 1], q[:, 2]
    ids = np.full(len(q), M["metal"])
    ids[(np.abs(y) < 0.12)] = M["metal_d"]
    return ids

def paint_skin_fore(q, pal):
    s = q[:, 0]
    ids = np.full(len(q), M["skin"])
    ids[(s > 0.72) & (s < 0.92)] = M["leather"]         # wrist wrap
    return ids


# ------------------------------------------------------------------ the figure
def build(pose):
    J, p = SK.solve(pose)
    Rc, Rh, Rp = J["Rc"], J["Rh"], J["Rp"]
    pr = []
    up = Rc @ v3(0, 1, 0)
    # legs (drawn first; the z-buffer sorts everything anyway)
    for sd, sx in (("r", -1), ("l", 1)):
        hip, kn, an = J["hip_" + sd], J["kn_" + sd], J["an_" + sd]
        pr.append(capsule(hip, kn, 9.8, 7.8, "pants"))
        pr.append(capsule(kn, an, 7.6, 5.8, "pants"))
        fwd = norm(Rp @ v3(0, 0, 1) - (an - kn) * 0.0)
        pr.append(ellipsoid(kn + (Rp @ v3(0, 0, 3.5)), (4.6, 5.0, 3.2), "metal_d", R=frame_from(kn - an, Rp @ v3(0, 0, 1))))
        Rb = Rp @ rx(p.get("toe" + sd, 0.0))
        pr.append(box(an + Rb @ v3(0, -1.6, 3.2), (5.2, 3.6, 8.6), "boot", R=Rb))
        pr.append(box(an + Rb @ v3(0, -1.2, 10.4), (5.0, 2.8, 1.8), "metal_d", R=Rb))
    # torso
    pr.append(ellipsoid(J["pelvis"] + Rp @ v3(0, -1, 0), (14, 9.5, 11.5), paint_pelvis, R=Rp))
    pr.append(ellipsoid(J["pelvis"] + Rc @ v3(0, 10, 2.5), (16, 12, 13.5), paint_belly, R=Rc))
    pr.append(ellipsoid(J["pelvis"] + Rc @ v3(0, 23, 1.0), (21, 15.5, 15.5), paint_chest, R=Rc))
    pr.append(ellipsoid(J["neck"] + Rc @ v3(0, -1, -1), (13, 7.5, 8.0), "skin", R=Rc))
    # head
    H = J["head"]
    pr.append(ellipsoid(H, (8.0, 9.2, 8.4), paint_head, R=Rh))
    pr.append(ellipsoid(H + Rh @ v3(0, -6.0, 2.8), (7.4, 4.6, 6.2), paint_jaw, R=Rh))
    pr.append(ellipsoid(H + Rh @ v3(0, 2.2, -0.8), (8.8, 8.6, 9.0), paint_hair, R=Rh))
    for k in (-1, 1):
        pr.append(ellipsoid(H + Rh @ v3(k * 7.8, 0.0, -0.5), (1.6, 2.8, 2.2), "skin", R=Rh))   # ears
    # left arm: flesh, glove
    S, E, Hn = J["sh_l"], J["el_l"], J["ha_l"]
    pr.append(ellipsoid(S + Rc @ v3(1.5, 0.5, 0), (10, 10, 10.5), "skin", R=Rc))
    pr.append(capsule(S, E, 7.6, 6.2, "skin"))
    pr.append(capsule(E, Hn, 6.8, 5.8, paint_skin_fore))
    pr.append(ellipsoid(Hn + norm(Hn - E) * 3.0, (5.8, 5.8, 5.8), "leather"))
    # right arm: chrome, oversized fist, pauldron
    S, E, Hn = J["sh_r"], J["el_r"], J["ha_r"]
    Rpd = Rc @ ry(0) @ rx(0)
    pr.append(ellipsoid(S + Rc @ v3(-2.0, 2.5, 0), (12, 9.5, 12), "metal", R=Rpd))
    pr.append(box(S + Rc @ v3(-3.0, 5.5, 0), (6.0, 1.6, 9.0), "metal_d", R=Rc @ np.array(
        [[math.cos(-0.5), -math.sin(-0.5), 0], [math.sin(-0.5), math.cos(-0.5), 0], [0, 0, 1]])))
    pr.append(capsule(S, E, 7.0, 6.4, paint_metal_upper))
    pr.append(capsule(E, Hn, 7.6, 8.6, paint_metal_fore))
    fd = norm(Hn - E)
    pr.append(ellipsoid(E, (6.0, 6.0, 6.0), "metal_d"))                         # elbow joint
    out = norm(Rc @ v3(-1, 0, 0) - fd * float(np.dot(Rc @ v3(-1, 0, 0), fd)))
    Rarm = frame_from(fd, out)
    pr.append(box(E + fd * 9.5 + out * 5.5, (5.0, 6.5, 3.2), "metal", R=Rarm))   # forearm armour plate
    for k in (-1, 1):                                                              # hydraulic pistons
        side = np.cross(fd, out)
        pr.append(capsule(S + side * k * 3.5, E + side * k * 3.5 + out * 2, 1.6, 1.6, "metal_d"))
    pr.append(ellipsoid(Hn + fd * 5.0, (8.0, 8.0, 8.0), paint_fist_metal, R=frame_from(fd, Rc @ v3(0, 0, 1))))
    return transform(pr, p)


# ------------------------------------------------------------------ poses
IDLE = {
    "root": (0, -2.5, 0), "lean": 10, "head": (-8, 0, 0),
    "hr": (-6, -27, 7), "hl": (6, -27, 7),
    "fr": (-11.5, 5, 2), "fl": (11.5, 5, -1),
}

def idle(i):
    b = [0, -0.8, -1.4, -0.8][i]
    return merged(IDLE, {"root": (0, -2.5 + b, 0), "hr": (-6, -27 - b * 0.6, 7), "hl": (6, -27 - b * 0.6, 7),
                         "lean": 10 - b * 1.2})

def walk(i):
    ph = 2 * math.pi * i / 6
    c, s = math.cos(ph), math.sin(ph)
    bob = -1.6 * abs(math.sin(ph * 2 / 2 + 0.0)) * 0 - 1.5 * (1 - abs(c))
    return merged(IDLE, {
        "root": (0, -2.0 + bob, 0), "hips": 7 * c, "twist": -9 * c, "lean": 13,
        "fr": (-11, 5 + 5 * max(0.0, s), 11 * c), "fl": (11, 5 + 5 * max(0.0, -s), -11 * c),
        "hr": (-6, -26, 6 - 11 * c), "hl": (6, -26, 6 + 11 * c),
        "head": (-10, 4 * c, 0),
    })

def attack_a(i):
    """Heavy overhead smash: wind-up with both fists high (frames 0-1), smash, impact, recover."""
    K = [
        {"root": (0, -3, -1), "lean": -12, "head": (-18, 0, 0), "hr": (8, 24, -1), "hl": (-8, 24, -1),
         "pr": (-1, 0.4, -0.3), "pl": (1, 0.4, -0.3)},
        {"root": (0, 0, -3), "lean": -20, "head": (-22, 0, 0), "hr": (9, 26, -7), "hl": (-9, 26, -7),
         "pr": (-1, 0.4, -0.3), "pl": (1, 0.4, -0.3), "fr": (-12, 5, 4), "fl": (12, 5, -4)},
        {"root": (0, -6, 2), "lean": 26, "head": (5, 0, 0), "hr": (9, 2, 26), "hl": (-9, 2, 26),
         "pr": (-1, -0.2, 0), "pl": (1, -0.2, 0), "fr": (-12, 5, 6), "fl": (12, 5, -6)},
        {"root": (0, -12, 4), "lean": 46, "head": (10, 0, 0), "hr": (8, -24, 22), "hl": (-8, -24, 22),
         "pr": (-1, 0.3, 0), "pl": (1, 0.3, 0), "fr": (-13, 5, 8), "fl": (13, 5, -8)},
        {"root": (0, -10, 3), "lean": 36, "head": (4, 0, 0), "hr": (-4, -28, 16), "hl": (4, -28, 16),
         "fr": (-13, 5, 8), "fl": (13, 5, -8)},
        {"root": (0, -5, 1), "lean": 20, "head": (-4, 0, 0), "hr": (-6, -27, 9), "hl": (6, -27, 9),
         "fr": (-12, 5, 4), "fl": (12, 5, -3)},
    ]
    return merged(IDLE, K[i])

def attack_b(i):
    """Charge: crouched wind-up leading with the chrome shoulder (0-1), three charging frames, brake."""
    K = [
        {"root": (0, -7, -2), "lean": 22, "twist": 14, "head": (-12, -18, 0),
         "hr": (2, -16, 12), "hl": (8, -20, -12), "fr": (-10, 5, 9), "fl": (11, 5, -12)},
        {"root": (0, -10, -5), "lean": 30, "twist": 18, "head": (-16, -24, 0),
         "hr": (3, -14, 13), "hl": (9, -18, -15), "fr": (-10, 5, 10), "fl": (11, 5, -15)},
        {"root": (0, -6, 3), "lean": 40, "twist": 16, "hips": 10, "head": (-22, -20, 0),
         "hr": (2, -12, 14), "hl": (8, -18, -14), "fr": (-10, 10, 14), "fl": (11, 5, -13)},
        {"root": (0, -4, 4), "lean": 40, "twist": 16, "hips": -8, "head": (-22, -20, 0),
         "hr": (2, -12, 14), "hl": (8, -20, -10), "fr": (-10, 5, -12), "fl": (11, 11, 13)},
        {"root": (0, -6, 4), "lean": 42, "twist": 17, "hips": 10, "head": (-24, -20, 0),
         "hr": (1, -10, 16), "hl": (9, -18, -16), "fr": (-10, 9, 15), "fl": (11, 5, -14)},
        {"root": (0, -7, 1), "lean": 14, "twist": 6, "head": (-6, 0, 0),
         "hr": (-12, -22, 10), "hl": (12, -22, 10), "fr": (-14, 5, 8), "fl": (14, 5, -4)},
    ]
    return merged(IDLE, K[i])

RING = {3: 34, 4: 50, 5: 56}

def attack_c(i):
    """Ground slam: crouch with fists raised (0), jump (1), drop (2), slam with shock ring (3-5)."""
    K = [
        {"root": (0, -9, -1), "lean": 6, "head": (-16, 0, 0), "hr": (-12, 14, -4), "hl": (12, 14, -4),
         "pr": (-1, -0.6, -0.4), "pl": (1, -0.6, -0.4), "fr": (-14, 5, 3), "fl": (14, 5, -2)},
        {"root": (0, 9, 0), "lean": -6, "head": (-20, 0, 0), "hr": (6, 26, -2), "hl": (-6, 26, -2),
         "pr": (-1, 0.4, -0.3), "pl": (1, 0.4, -0.3), "fr": (-11, 14, -2), "fl": (11, 16, 2)},
        {"root": (0, 3, 2), "lean": 22, "head": (-4, 0, 0), "hr": (8, 10, 20), "hl": (-8, 10, 20),
         "pr": (-1, -0.1, 0), "pl": (1, -0.1, 0), "fr": (-12, 9, 2), "fl": (12, 9, 0)},
        {"root": (0, -14, 3), "lean": 48, "head": (12, 0, 0), "hr": (-2, -27, 20), "hl": (2, -27, 20),
         "pr": (-1, 0.2, 0), "pl": (1, 0.2, 0), "fr": (-15, 5, 6), "fl": (15, 5, -6)},
        {"root": (0, -13, 3), "lean": 46, "head": (8, 0, 0), "hr": (-3, -27, 19), "hl": (3, -27, 19),
         "pr": (-1, 0.2, 0), "pl": (1, 0.2, 0), "fr": (-15, 5, 6), "fl": (15, 5, -6)},
        {"root": (0, -7, 1), "lean": 24, "head": (-2, 0, 0), "hr": (-6, -27, 12), "hl": (6, -27, 12),
         "fr": (-14, 5, 5), "fl": (14, 5, -4)},
    ]
    return merged(IDLE, K[i])

def hit(i):
    K = [
        {"root": (0, -2, -4), "lean": -14, "head": (-24, 8, 6), "hr": (-12, -20, -6), "hl": (12, -20, -6),
         "fr": (-12, 5, 3), "fl": (12, 5, -4)},
        {"root": (0, -3, -2), "lean": -2, "head": (-12, 4, 2), "hr": (-9, -24, 0), "hl": (9, -24, 0)},
    ]
    return merged(IDLE, K[i])

def stagger(i):
    r = [-9, 7, -6, 4][i]
    return merged(IDLE, {"root": (r * 0.25, -6, -1), "lean": 26, "roll": r, "head": (24, -r, r),
                         "hr": (-3, -30, 8), "hl": (3, -30, 8), "fr": (-12, 5, 4 + r * 0.3),
                         "fl": (12, 5, -4 - r * 0.3)})

def death(i, d="s"):
    """Recoil, stumble, knees buckle, kneel, then fall. The fall always runs across the screen so the
    body stays inside the cell: onto his left side in s/n, face-down forward in e."""
    KN = {"fr": (-11, 3, -18), "fl": (11, 3, -17), "kr": (-0.2, -1, 0.6), "kl": (0.2, -1, 0.6)}
    K = [
        {"root": (0, -2, -4), "lean": -18, "head": (-28, 8, 6), "hr": (-14, -16, -8), "hl": (14, -16, -8)},
        {"root": (0, -6, -6), "lean": -8, "head": (-12, 0, 0), "hr": (-10, -26, -2), "hl": (10, -26, -2),
         "fr": (-12, 5, 4), "fl": (12, 5, -8)},
        {"root": (0, -14, -3), "lean": 12, "head": (10, 0, 0), "hr": (-8, -28, 6), "hl": (8, -28, 6),
         "fr": (-12, 3, -4), "fl": (12, 5, 2)},
        merged(KN, {"root": (0, -20, -2), "lean": 22, "head": (22, 0, 0), "hr": (-6, -30, 8), "hl": (6, -30, 8)}),
        merged(KN, {"root": (-2, -21, -2), "lean": 30, "head": (28, 0, -8), "hr": (-8, -26, 14), "hl": (8, -26, 14),
                    "fall": (10, 0, 0, 4, -12)}),
        {"root": (-16, -12, -2), "lean": 18, "head": (14, 0, -14), "hr": (-8, -24, 12), "hl": (12, -16, 16),
         "fr": (-10, 4, -8), "fl": (10, 4, -6), "fall": (9, 0, 0, 4, -42)},
        {"root": (-34, -5, 0), "lean": 8, "head": (6, 0, -10), "hr": (-6, -28, 8), "hl": (14, -12, 18),
         "fr": (-9, 5, 0), "fl": (9, 5, 3), "fall": (8, 0, 0, 2, -74)},
        {"root": (-44, -3, 0), "lean": 4, "head": (4, 0, -6), "hr": (-6, -29, 7), "hl": (12, -16, 16),
         "fr": (-9, 5, -1), "fl": (9, 5, 4), "fall": (8, 0, 0, 0, -88)},
    ]
    if d == "e" and i >= 4:
        E = {4: ((0, -21, -4), 30, (0, 0, 10, 10, 0)), 5: ((0, -12, -18), 26, (0, 0, 9, 40, 0)),
             6: ((0, -5, -34), 12, (0, 0, 8, 70, 0)), 7: ((0, -3, -44), 6, (0, 0, 8, 86, 0))}
        root, lean, fall = E[i]
        k = merged(K[i], {"root": root, "lean": lean, "fall": fall, "hr": (-8, -18, 18), "hl": (8, -18, 18)})
        return merged(IDLE, k)
    return merged(IDLE, K[i])

ANIMS = {"idle": (4, idle), "walk": (6, walk), "attack_a": (6, attack_a), "attack_b": (6, attack_b),
         "attack_c": (6, attack_c), "hit": (2, hit), "stagger": (4, stagger), "death": (8, death)}
