"""The player's parametric skeleton and body (one model for every direction and frame).

A pose is a dict of a few joint targets (pelvis, feet, hands, torso lean/twist, weapon direction,
coat flow); solve() turns it into joints with 2-bone IK, draw() builds the body from primitives
in a player_render.Scene. Proportions (units ~ px at scale 1): feet 0, hips ~20, shoulders ~31,
head centre ~37.5, hair tips ~45 -> figure about 45 px high (docs/ASSETS.md A1)."""
import math
import numpy as np
from tools.pixgen.palette import P
from tools.art.player_render import Scene, norm, rot_x, rot_y, rot_z, vdir

# ---- look (sheet_b / sheet_c "Spieler"): colours as palette ramps dark -> light -------------
RAMPS = {
    "coat":    (P["night1"], P["night2"], P["night3"], P["night4"]),
    "sleeve":  (P["night1"], P["night2"], P["night3"], P["night4"], P["metal0"]),
    "lining":  (P["accent0"], P["accent0"], P["accent1"]),
    "shirt":   (P["night1"], P["accent0"], P["accent0"], P["accent1"]),
    "pants":   (P["night1"], P["night2"], P["night3"]),
    "boots":   (P["night1"], P["night2"], P["metal0"]),
    "skin":    (P["warm0"], P["warm1"], P["warm2"]),
    "face":    (P["warm1"], P["warm1"], P["warm2"]),
    "hair":    (P["metal1"], P["metal2"], P["metal3"], P["metal4"]),
    "hilt":    (P["night1"], P["night2"], P["accent0"]),
    "guard":   (P["metal0"], P["metal1"], P["metal2"]),
    "blade":   (P["metal2"], P["metal3"], P["metal4"]),
    "hammer":  (P["night2"], P["night3"], P["metal0"], P["metal1"]),
    "shaft":   (P["night2"], P["metal0"], P["metal1"]),
    "neon":    (P["pink2"],),
    "visor":   (P["accent0"], P["accent1"]),
    "glow":    (P["blue1"], P["blue2"]),
}

THIGH, SHIN, UPPER, FORE = 9.8, 9.2, 6.6, 6.2
DEFAULT = dict(
    pelvis=(0.0, 20.2, 0.0), lean=4.0, roll=0.0, twist=0.0, hip_twist=None,
    head_pitch=0.0, head_yaw=0.0,
    footL=(-2.6, 2.3, 0.8), footR=(2.6, 2.3, -0.8), toeL=None, toeR=None,
    kneeL=(-0.25, 0, 1), kneeR=(0.25, 0, 1),
    handL=(-5.2, 19.6, 1.0), handR=(5.4, 19.4, 1.6),
    elbowL=(-1, -0.3, -0.6), elbowR=(1, -0.3, -0.6),
    weapon="katana", grip="R", wdir=(25.0, -58.0), wup=None,
    armblade=0.0, glow=False,
    coat_flow=(0.0, 0.0), coat_flare=0.0, breath=0.0,
    body_yaw=0.0, fall=None, offset=(0.0, 0.0, 0.0),
)


def pose(**kw):
    p = dict(DEFAULT); p.update(kw); return p


def ik(root, target, l1, l2, hint):
    root, target = np.asarray(root, float), np.asarray(target, float)
    d = target - root; dist = np.linalg.norm(d)
    dist_c = min(max(dist, abs(l1 - l2) + 0.05), l1 + l2 - 0.05)
    u = d / dist if dist > 1e-6 else np.array([0.0, -1.0, 0.0])
    a = (l1 * l1 - l2 * l2 + dist_c * dist_c) / (2 * dist_c)
    h = math.sqrt(max(l1 * l1 - a * a, 0.0))
    hint = np.asarray(hint, float)
    perp = hint - np.dot(hint, u) * u
    perp = norm(perp) if np.linalg.norm(perp) > 1e-6 else norm(np.cross(u, [1.0, 0, 0]))
    joint = root + u * a + perp * h
    end = root + u * dist_c
    return joint, end


def solve(p):
    J = {}
    pel = np.array(p["pelvis"], float)
    Rt = rot_y(p["twist"]) @ rot_x(p["lean"]) @ rot_z(p["roll"])
    ht = p["hip_twist"] if p["hip_twist"] is not None else p["twist"] * 0.35
    Rh = rot_y(ht)
    J["Rt"], J["Rh"] = Rt, Rh
    J["pelvis"] = pel
    J["chest"] = pel + Rt @ np.array([0, 10.6 + p["breath"] * 0.5, 0])
    J["neck"] = J["chest"] + Rt @ np.array([0, 1.6, 0.2])
    Rhd = Rt @ rot_y(p["head_yaw"]) @ rot_x(p["head_pitch"])
    J["Rhead"] = Rhd
    J["head"] = J["chest"] + Rt @ np.array([0, 2.4, 0.3]) + Rhd @ np.array([0, 3.6, 0.3])
    for side, sx in (("L", -1), ("R", 1)):
        J["sh" + side] = J["chest"] + Rt @ np.array([sx * 4.5, -0.9 + p["breath"] * 0.3, -0.2])
        J["hip" + side] = pel + Rh @ np.array([sx * 2.3, -0.6, 0])
    # weapon grip: second hand follows the weapon when held with both hands
    wd = norm(vdir(*p["wdir"]))
    J["wdir"] = wd
    hands = {"L": np.array(p["handL"], float), "R": np.array(p["handR"], float)}
    if p["grip"] == "both":
        hands["L"] = hands["R"] + wd * (3.6 if p["weapon"] == "hammer" else 2.4)
    for side in ("L", "R"):
        el, wr = ik(J["sh" + side], hands[side], UPPER, FORE, p["elbow" + side])
        J["elbow" + side], J["wrist" + side] = el, wr
        fd = norm(wr - el)
        J["hand" + side] = wr + fd * 0.9
        kn, an = ik(J["hip" + side], p["foot" + side], THIGH, SHIN, p["knee" + side])
        J["knee" + side], J["ankle" + side] = kn, an
        toe = p["toe" + side]
        if toe is None:
            yaw = (8 if side == "R" else -8) + ht
            toe = an + vdir(yaw, -28) * 3.4
        J["toe" + side] = np.asarray(toe, float)
    J["grip"] = J["hand" + ("L" if p["grip"] == "L" else "R")]
    return J


def make_xform(p):
    R = rot_y(p["body_yaw"]); off = np.array(p["offset"], float)
    fall = p["fall"]
    if fall:
        pitch, roll, pivot = fall
        F = rot_x(pitch) @ rot_z(roll); pv = np.array(pivot, float)
        return lambda q: R @ (F @ (q - pv) + pv) + off
    return lambda q: R @ q + off


def on_axis(q, a, b):
    d = norm(b - a); return a + d * np.dot(q - a, d)


def coat_ring(center, R, rx, rz, n=16):
    pts = []
    for k in range(n + 1):
        a = math.radians(-180 + k * 360.0 / n)
        pts.append((math.degrees(a), center + R @ np.array([math.sin(a) * rx, 0, math.cos(a) * rz])))
    return pts


def draw(sc, p, J=None, detail=False):
    """Draw the whole player for pose p into Scene sc. Returns the joints."""
    J = J or solve(p)
    pid = {k: sc.add_part(v, g) for k, v, g in (
        ("coat", RAMPS["coat"], "body"), ("lining", RAMPS["lining"], "body"),
        ("shirt", RAMPS["shirt"], "body"), ("pants", RAMPS["pants"], "legs"),
        ("bootL", RAMPS["boots"], "legL"), ("bootR", RAMPS["boots"], "legR"),
        ("legL", RAMPS["pants"], "legL"), ("legR", RAMPS["pants"], "legR"),
        ("armL", RAMPS["sleeve"], "armL"), ("armR", RAMPS["sleeve"], "armR"),
        ("cuffL", RAMPS["lining"], "armL"), ("cuffR", RAMPS["lining"], "armR"),
        ("handL", RAMPS["skin"], "armL"), ("handR", RAMPS["skin"], "armR"),
        ("skin", RAMPS["face"] if detail else RAMPS["skin"], "head"), ("hair", RAMPS["hair"], "head"),
        ("collar", RAMPS["coat"], "body"),
        ("hilt", RAMPS["hilt"], "weapon"), ("guard", RAMPS["guard"], "weapon"),
        ("hammer", RAMPS["hammer"], "weapon"), ("shaft", RAMPS["shaft"], "weapon"),
        ("abl", RAMPS["blade"], "blade"))}
    pid["blade"] = sc.add_part(RAMPS["blade"], "weapon", flat=1)
    pid["edge"] = sc.add_part(RAMPS["blade"], "weapon", flat=2)
    pid["neon"] = sc.add_part(RAMPS["neon"], "weapon", flat=0)
    pid["visor"] = sc.add_part(RAMPS["visor"], "head", flat=1)
    pid["visor_d"] = sc.add_part(RAMPS["visor"], "head", flat=0)
    pid["glow"] = sc.add_part(RAMPS["glow"], "fx", flat=1, ink=False)
    pid["glow_d"] = sc.add_part(RAMPS["glow"], "fx", flat=0, ink=False)

    # legs and boots
    for s in ("L", "R"):
        sc.capsule(J["hip" + s], J["knee" + s], 2.1, 1.75, pid["leg" + s])
        sc.capsule(J["knee" + s], J["ankle" + s], 1.75, 1.5, pid["leg" + s])
        up = J["ankle" + s] + norm(J["knee" + s] - J["ankle" + s]) * 2.6
        sc.capsule(up, J["ankle" + s], 1.75, 1.65, pid["boot" + s])
        sc.capsule(J["ankle" + s], J["toe" + s], 1.6, 1.25, pid["boot" + s])

    # torso under the coat (shirt shows in the coat opening)
    Rt, Rh = J["Rt"], J["Rh"]
    pel, ch = J["pelvis"], J["chest"]
    sc.capsule(pel + Rt @ np.array([0, 1.0, 0.1]), ch + Rt @ np.array([0, -1.5, 0.1]), 3.1, 3.4, pid["shirt"])
    sc.capsule(J["shL"] + Rt @ np.array([1.2, -0.6, 0]), J["shR"] + Rt @ np.array([-1.2, -0.6, 0]), 2.4, 2.4, pid["coat"])

    # belt and a diagonal strap over the red shirt
    strap = sc.add_part(RAMPS["coat"], "body", flat=0)
    for k in range(-6, 7):
        a = k * 9.0
        sc.decal(pel + Rt @ (np.array([0, 2.2, 0]) + vdir(a, 0) * 3.6), strap, ("body",), slack=1.5)
    for t in np.linspace(0, 1, 14):
        q = (J["shL"] + Rt @ np.array([1.2, -0.5, 1.8])) * (1 - t) + (pel + Rt @ np.array([3.0, 2.6, 3.4])) * t
        sc.decal(q, strap, ("body",), slack=1.5)

    # coat: shoulder ring -> waist ring -> hem ring, open at the front; inside = red lining
    flow = np.array([p["coat_flow"][0], 0.0, p["coat_flow"][1]])
    fl = p["coat_flare"]
    ringS = coat_ring(ch + Rt @ np.array([0, -0.2, -0.2]), Rt, 5.0, 3.5)
    ringW = coat_ring(pel + Rt @ np.array([0, 2.4, -0.1]), Rt, 4.4, 3.9)
    Rhem = Rh
    hem_c = pel + np.array([0, -13.6, 0]) + flow * 0.5
    ringH = []
    for (a, q) in coat_ring(hem_c, Rhem, 6.0 + fl, 5.0 + fl):
        back = 0.5 + 0.5 * -math.cos(math.radians(a))         # 0 at the front, 1 at the back
        lift = fl * 0.6 + back * 0.35 * abs(flow[2])
        ringH.append((a, q + flow * (0.5 + 0.5 * back) + np.array([0, lift, 0])))
    axis = pel + Rt @ np.array([0, 5, 0])
    for (ringA, ringB, gap) in ((ringS, ringW, 20), (ringW, ringH, 40)):
        for k in range(len(ringA) - 1):
            amid = (ringA[k][0] + ringA[k + 1][0]) / 2
            if abs(amid) < gap: continue
            a0, a1 = ringA[k][1], ringA[k + 1][1]
            b0, b1 = ringB[k][1], ringB[k + 1][1]
            sc.quad(a0, a1, b1, b0, pid["coat"], back=pid["lining"], out=on_axis((a0 + a1 + b0 + b1) / 4, pel, ch))
    # lapels: red facing turned out along the upper opening
    for sgn in (-1, 1):
        i = 8 + sgn * 1                     # vertex at +-22.5 deg
        a, b = ringS[i][1], ringW[i][1]
        side = Rt @ np.array([sgn * 1.0, 0, 0.35])
        sc.quad(a, a + side * 1.7, b + side * 0.6, b, pid["lining"], out=on_axis((a + b) / 2, pel, ch))
    # high collar, red inside
    col0 = coat_ring(J["neck"] + Rt @ np.array([0, -1.0, -0.3]), Rt, 3.4, 2.7, 12)
    col1 = coat_ring(J["neck"] + Rt @ np.array([0, 2.2, -0.7]), Rt, 3.8, 3.1, 12)
    for k in range(12):
        amid = (col0[k][0] + col0[k + 1][0]) / 2
        if abs(amid) < 45: continue
        sc.quad(col0[k][1], col0[k + 1][1], col1[k + 1][1], col1[k][1], pid["collar"], back=pid["lining"],
                out=np.array([J["neck"][0], col0[k][1][1], J["neck"][2]]))

    # head: face, hair cap, spikes, visor
    H, Rhd = J["head"], J["Rhead"]
    hc = np.array([0, 1.4, -1.2]) if detail else np.array([0, 0.9, -0.7])     # hair cap centre
    sc.capsule(J["neck"], H + Rhd @ np.array([0, -1.5, 0.2]), 1.5, 1.7, pid["skin"])
    sc.sphere(H, 3.2, pid["skin"])
    if detail:      # portrait: jaw, chin, nose and ears modelled
        sc.capsule(H + Rhd @ np.array([0, -0.6, 0.5]), H + Rhd @ np.array([0, -2.9, 1.5]), 2.6, 1.2, pid["skin"])
        sc.capsule(H + Rhd @ np.array([0, 0.2, 3.0]), H + Rhd @ np.array([0, -0.9, 3.35]), 0.35, 0.5, pid["skin"])
        for sx in (-1, 1):
            sc.sphere(H + Rhd @ np.array([sx * 3.05, -0.3, -0.4]), 0.75, pid["skin"])
    else:
        sc.capsule(H + Rhd @ np.array([0, -1.0, 0.6]), H + Rhd @ np.array([0, -2.4, 1.3]), 2.2, 1.5, pid["skin"])
    sc.sphere(H + Rhd @ hc, 3.1 if detail else 3.3, pid["hair"])
    for yaw, pit, ln, r0 in SPIKES:
        d = Rhd @ vdir(yaw, pit)
        base = H + Rhd @ hc + d * 2.0
        sc.capsule(base, base + d * ln * 1.25, r0, 0.25, pid["hair"])
    for yaw, pit, ln in (BANGS_P if detail else BANGS):      # fringe over the forehead
        base = H + Rhd @ vdir(yaw, 40) * 3.0
        sc.capsule(base, base + Rhd @ vdir(yaw, pit) * ln, 1.05, 0.3, pid["hair"])
    # visor: a red band across the eyes (accent red, not signal red)
    if detail:      # portrait scale: a band with a darker rim, a glint, mouth and nose shadow
        for ang in np.arange(-66, 67, 1.5):
            for pit in np.arange(-5, 11, 1.0):
                band = abs(ang) > 58 or pit < -3.5 or pit > 8.5
                sc.decal(H + Rhd @ (vdir(ang, pit) * 3.25), pid["visor_d" if band else "visor"], ("head",), slack=0.6)
        glint = sc.add_part((P["metal4"],), "head", flat=0)
        for q in ((-1.7, 0.9), (-1.3, 0.9), (-0.9, 0.9)):
            sc.decal(H + Rhd @ np.array([q[0], q[1], 3.0]), glint, ("head",), slack=1.5)
        dark = sc.add_part(RAMPS["skin"], "head", flat=0)
        for x in np.arange(-1.0, 1.05, 0.25):
            sc.decal(H + Rhd @ np.array([x, -2.2, 3.0]), dark, ("head",), slack=1.5)
        sc.decal(H + Rhd @ np.array([0.6, -1.0, 3.3]), dark, ("head",), slack=1.5)
    else:
        for ang in range(-50, 55, 6):
            sc.decal(H + Rhd @ (vdir(ang, 2) * 3.35), pid["visor"], ("head",), slack=1.2)
        for ang in (-56, 56):
            sc.decal(H + Rhd @ (vdir(ang, 2) * 3.3), pid["visor_d"], ("head",), slack=1.2)

    # arms (coat sleeves, red cuffs, hands)
    for s in ("L", "R"):
        sh, el, wr, hd = J["sh" + s], J["elbow" + s], J["wrist" + s], J["hand" + s]
        sc.capsule(sh, el, 2.0, 1.7, pid["arm" + s])
        cuff = el + (wr - el) * 0.8
        sc.capsule(el, cuff, 1.7, 1.6, pid["arm" + s])
        sc.capsule(cuff, wr, 1.6, 1.6, pid["cuff" + s])
        sc.sphere(hd, 1.45, pid["hand" + s])
    if p["armblade"] > 0:            # mono blade out of the right forearm
        el, wr = J["elbowR"], J["wristR"]
        d = norm(wr - el)
        sc.capsule(el + d * 2.0, wr + d * (0.5 + p["armblade"]), 0.9, 0.3, pid["abl"])
        sc.line(wr + d * 1.0 + np.array([0, 0.5, 0]), wr + d * (0.3 + p["armblade"]), pid["edge"], bias=2.0)

    # weapon
    G, u = J["grip"], J["wdir"]
    if p["weapon"] == "katana":
        sc.capsule(G - u * 2.6, G + u * 1.4, 0.85, 0.85, pid["hilt"])
        sc.sphere(G + u * 1.9, 1.0, pid["guard"])
        sc.line(G + u * 2.6, G + u * 17.0, pid["blade"])
        sc.line(G + u * 13.0, G + u * 17.0, pid["edge"], bias=1.2)
    elif p["weapon"] == "hammer":
        w = p["wup"]
        h = norm(vdir(p["wdir"][0], p["wdir"][1] - 90)) if w is None else norm(vdir(*w))
        h = norm(h - np.dot(h, u) * u) if np.linalg.norm(h - np.dot(h, u) * u) > 1e-3 else norm(np.cross(u, [1.0, 0, 0]))
        w3 = norm(np.cross(u, h))
        sc.capsule(G - u * 3.0, G + u * 11.0, 0.8, 0.8, pid["shaft"])
        hc = G + u * 12.6
        sc.box(hc, (h, u, w3), (4.2, 2.5, 2.4), pid["hammer"])
        sc.box(hc, (h, u, w3), (0.8, 2.65, 2.55), pid["neon"])
        sc.box(hc + h * 4.0, (h, u, w3), (0.6, 1.9, 1.8), pid["hammer"])
        sc.box(hc - h * 4.0, (h, u, w3), (0.6, 1.9, 1.8), pid["hammer"])
    if p["glow"]:
        hd = J["handL"]
        sc.sphere(hd + np.array([0, 0.4, 0]), 0.9, pid["glow"])
        sc.decal(J["head"] + J["Rhead"] @ (vdir(-80, 10) * 3.4), pid["glow"], ("head", "armL"), slack=3)
    return J


SPIKES = [  # (yaw, pitch, length, base radius) around the hair cap: spiky, swept up and back
    (0, 78, 3.6, 1.5), (40, 55, 3.8, 1.5), (-40, 55, 3.8, 1.5), (90, 30, 3.4, 1.4), (-90, 30, 3.4, 1.4),
    (140, 35, 4.2, 1.5), (-140, 35, 4.2, 1.5), (180, 20, 4.0, 1.5), (180, 55, 3.6, 1.5),
    (115, 0, 3.0, 1.2), (-115, 0, 3.0, 1.2), (160, -15, 3.0, 1.3), (-160, -15, 3.0, 1.3),
]
BANGS = [(-22, -55, 3.0), (18, -60, 3.2), (48, -40, 2.4)]
BANGS_P = [(-42, -50, 2.6), (52, -55, 2.8), (-62, -70, 2.4), (68, -70, 2.2)]
