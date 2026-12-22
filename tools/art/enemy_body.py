"""Humanoid body for the enemy sprites: one skeleton (Body) shared by every enemy type, posed by a
pose dict (see enemy_anims.POSE_DEFAULT) and dressed by a Look (materials, hair, gear, weapon)."""
import math
import numpy as np
from tools.pixgen.palette import P
from .enemy_rig import Scene, Mat, v, norm, rot_x, rot_y, rot_z, ik2


class Body:
    """Joint layout in pixels (scale 1 = standard 64-px enemy, figure about 45 px tall)."""
    def __init__(self, scale=1.0):
        self.scale = scale
        self.pelvis_h = 16.6
        self.hip_w = 2.9
        self.thigh, self.shin = 7.9, 7.5
        self.shoulder_y, self.shoulder_w = 13.8, 6.5
        self.upper, self.fore = 6.6, 6.2
        self.neck = 1.6
        self.head_r = 4.6


def basis(fwd, up_hint=(0, 1, 0)):
    f = norm(v(*fwd))
    u = v(*up_hint)
    if abs(np.dot(u, f)) > 0.95:
        u = v(0, 0, 1) if abs(f[2]) < 0.9 else v(1, 0, 0)
    r = norm(np.cross(u, f))
    u = np.cross(f, r)
    return f, u, r


def obox(sc, c, fwd, half, mat, group, up=(0, 1, 0), bias=0.0, sel=True):
    """Box oriented along fwd: half = (along fwd, along up, along side)."""
    f, u, r = basis(fwd, up)
    pts = []
    for a in (-1, 1):
        for b in (-1, 1):
            for d in (-1, 1):
                pts.append(c + f * a * half[0] + u * b * half[1] + r * d * half[2])
    sc.hull(pts, mat, group, bias, sel)


class Look:
    """What an enemy wears. Materials are Mat ramps; flags pick the drawn gear."""
    def __init__(self, **kw):
        self.__dict__.update(kw)

    def get(self, k, d=None):
        return self.__dict__.get(k, d)


def skeleton(body, pose):
    """Solve all joints of a pose in local space; returns a dict of 3D points."""
    s = 1.0  # the rig works in body units; the Scene scales the drawing
    pel = v(0, body.pelvis_h, 0) + v(*pose["pelvis"])
    lean, twist, roll = pose["lean"], pose["twist"], pose["roll"]
    hips_yaw = pose.get("hips", 0.0)

    def U(p):           # upper-body point relative to the pelvis
        return pel + rot_y(rot_x(rot_z(v(*p), roll), lean), twist + hips_yaw)

    def H(p):           # hip-level point
        return pel + rot_y(v(*p), hips_yaw)

    J = {"pelvis": pel, "U": U, "H": H}
    J["waist"] = U((0, 3.0, 0))
    J["chest"] = U((0, 9.0, 0))
    J["neck"] = U((0, body.shoulder_y + 0.5, 0))
    hp, hy = pose["head"]
    J["head_c"] = U((0, body.shoulder_y + body.neck + body.head_r, 0.3))
    J["head_rot"] = lambda p: J["head_c"] + rot_y(rot_x(rot_z(rot_x(v(*p), hp), roll), lean), twist + hips_yaw + hy)
    for side, key in ((-1, "l"), (1, "r")):
        hip = H((side * body.hip_w, -0.5, 0))
        foot = v(*pose["f" + key])
        knee = ik2(hip, foot, body.thigh, body.shin, rot_y(v(side * 0.15, 0.1, 1.0), hips_yaw))
        sh = U((side * body.shoulder_w, body.shoulder_y - 1.0, 0))
        hand = v(*pose["h" + key])
        pole = pose.get("elbow_" + key)
        pole = v(*pole) if pole is not None else rot_y(v(side * 1.0, -0.4, -1.0), twist + hips_yaw)
        elbow = ik2(sh, hand, body.upper, body.fore, pole)
        # the hand sits at the end of the solved chain (target may be out of reach)
        d = hand - elbow
        hand = elbow + norm(d) * body.fore
        J.update({"hip_" + key: hip, "knee_" + key: knee, "foot_" + key: foot,
                  "sh_" + key: sh, "elbow_" + key: elbow, "hand_" + key: hand})
    return J


def build(sc, body, pose, look):
    J = skeleton(body, pose)
    U, H = J["U"], J["H"]
    G = look
    hy = pose.get("hips", 0.0)
    fwd_feet = rot_y(v(0, 0, 1), hy)

    # ---- legs -------------------------------------------------------------------------------
    for key in ("l", "r"):
        hip, knee, foot = J["hip_" + key], J["knee_" + key], J["foot_" + key]
        grp = "leg_" + key
        sc.capsule(hip, knee, 2.9, G.pants, grp, r2=2.4)
        sc.capsule(knee, foot, 2.4, G.pants, grp, r2=2.0, bias=0.05)
        if G.get("kneepad"):
            sc.sphere(knee + v(0, 0.3, 0.9), 1.5, G.kneepad, grp, bias=0.3)
        toe = foot + norm(fwd_feet + v(0, -0.15, 0)) * 2.2 + v(0, -0.1, 0)
        sc.capsule(foot + v(0, 0.6, -0.6), toe, 2.2, G.boots, "boot_" + key, r2=1.7, bias=0.2)
        sc.capsule(foot + v(0, 2.8, 0), foot + v(0, 1.3, 0.2), 2.4, G.boots, "boot_" + key, bias=0.25)

    # ---- coat tails (behind the legs from the front, over them from behind) -----------------
    if G.get("coat"):
        fl = pose.get("flare", 0.0)
        for side, key in ((-1, "l"), (1, "r")):
            knee = J["knee_" + key]
            hem_y = 6.0
            hem_y = 4.5 + fl * 0.5
            pts = [U((side * 4.4, 2.5, 2.8)), U((side * 4.4, 2.5, -3.0)), U((side * 0.2, 2.5, -3.0)),
                   v(knee[0] + side * 3.4, hem_y, knee[2] + 1.6),
                   v(knee[0] + side * 3.8, hem_y - 0.5, knee[2] - 3.0 - fl),
                   v(side * 0.4, hem_y + 0.5 + fl * 0.6, J["pelvis"][2] - 4.0 - fl * 1.4)]
            sc.hull(pts, G.coat, "coat", bias=-0.8)

    # ---- pelvis / belt -----------------------------------------------------------------------
    pel = J["pelvis"]
    sc.box(pel + v(0, 0.3, 0), (4.2, 2.6, 2.7), lambda p: rot_y(p, hy), G.pants, "torso", bias=-0.2)
    sc.box(U((0, 2.2, 0)), (4.1, 0.9, 2.9), lambda p: rot_y(rot_x(p, pose["lean"]), pose["twist"] + hy),
           G.belt, "belt", bias=0.1)
    # belt buckle
    sc.decal(U((0, 2.2, 2.6)), U((0, 0, 1)) - J["pelvis"], G.buckle, "belt")

    # ---- torso ------------------------------------------------------------------------------
    tor = []
    for y, hw, hd in ((3.0, 4.0, 2.6), (8.5, 5.4, 3.0), (body.shoulder_y - 0.8, 6.4, 2.9),
                      (body.shoulder_y + 0.5, 4.0, 2.3)):
        for sx in (-1, 1):
            for sz in (-1, 1):
                tor.append(U((sx * hw, y, sz * hd)))
    sc.hull(tor, G.torso, "torso")
    fwd_t = U((0, 0, 1)) - J["pelvis"]  # chest normal
    if G.get("vest_open"):            # open vest: skin stripe down the chest
        sc.line(U((0, body.shoulder_y - 1.0, 3.0)), U((0, 4.0, 2.8)), G.skin.mid, "torso", fwd_t)
        sc.line(U((0.7, body.shoulder_y - 1.0, 3.0)), U((0.7, 5.0, 2.8)), G.skin.dark, "torso", fwd_t)
    for d in G.get("torso_decals", ()):     # (local point on the chest, colour)
        sc.decal(U(d[0]), fwd_t if d[0][2] >= 0 else -fwd_t, d[1], "torso")
    if G.get("back_patch") is not None:     # gang patch on the back
        bp = G.back_patch
        for p in ((0, 8, -2.7), (-1, 8, -2.7), (1, 8, -2.7), (0, 9, -2.7), (0, 7, -2.7), (-1, 9, -2.7), (1, 9, -2.7)):
            sc.decal(U(p), -fwd_t, bp, "torso")
    # coat collar / chest plate
    if G.get("collar"):
        sc.box(U((0, body.shoulder_y + 0.2, -0.4)), (3.8, 1.5, 2.2),
               lambda p: rot_y(rot_x(p, pose["lean"]), pose["twist"] + hy), G.collar, "collar", bias=0.4)

    # ---- neck + head ------------------------------------------------------------------------
    hc = J["head_c"]; HR = J["head_rot"]
    sc.capsule(J["neck"], hc + (J["neck"] - hc) * 0.3, 2.2, G.neck, "neck", bias=-0.3)
    head_mat = G.head
    sc.sphere(hc, body.head_r * 0.95, head_mat, "head", bias=0.6, ry=body.head_r * 1.05)
    # jaw
    sc.sphere(HR((0, -2.0, 1.2)), body.head_r * 0.72, head_mat, "head", bias=0.62, ry=body.head_r * 0.6)
    hfw = HR((0, 0, 1)) - hc
    face = G.get("face", "punk")
    _face(sc, HR, hfw, hc, face, G)
    hair = G.get("hair")
    if hair == "mohawk":
        _mohawk(sc, HR, body, G.hair_mat, pose)
    if G.get("hat"):
        _hat(sc, HR, body, G)
    if G.get("helmet"):
        _helmet(sc, HR, body, G)

    # ---- arms -------------------------------------------------------------------------------
    for side, key in ((-1, "l"), (1, "r")):
        sh, el, ha = J["sh_" + key], J["elbow_" + key], J["hand_" + key]
        grp = "arm_" + key
        sc.capsule(sh, el, 2.4, G.upper_arm, grp, bias=0.35, r2=2.0)
        sc.capsule(el, ha, 2.1, G.fore_arm, grp, bias=0.4, r2=1.8)
        if G.get("bracer"):
            sc.capsule(el + (ha - el) * 0.45, el + (ha - el) * 0.85, 2.5, G.bracer, grp, bias=0.45)
        if G.get("armband") and key == "l":
            sc.capsule(sh + (el - sh) * 0.55, sh + (el - sh) * 0.75, 2.6, G.armband, grp, bias=0.42)
        sc.sphere(ha, 2.1, G.hands, "hand_" + key, bias=0.5)
        if G.get("shoulder_mat") is not None:
            sp = sh + v(0, 0.9, 0) + (sh - J["neck"]) * 0.12
            sc.sphere(sp, G.get("shoulder_r", 2.4), G.shoulder_mat, "shoulder_" + key, bias=0.55,
                      ry=G.get("shoulder_r", 2.4) * 0.8)
    # ---- weapons ----------------------------------------------------------------------------
    w = G.get("weapon")
    if w:
        _weapon(sc, J, pose, G, w)
    if G.get("shield"):
        _shield(sc, J, pose, G)
    return J


def _face(sc, HR, hfw, hc, face, G):
    E = G.get("eye_col", P["night0"])
    if face == "punk":
        for sx in (-1, 1):
            sc.decal(HR((sx * 1.7, 0.3, 4.3)), hfw, E, "head")
        sc.decal(HR((-1.7, 1.3, 4.2)), hfw, G.skin.dark, "head")     # brows
        sc.decal(HR((1.7, 1.3, 4.2)), hfw, G.skin.dark, "head")
        sc.decal(HR((0.0, -0.9, 4.5)), hfw, G.skin.dark, "head")     # nose shadow
        sc.decal(HR((-0.8, -2.5, 4.0)), hfw, G.mouth, "head")        # grimace
        sc.decal(HR((0.4, -2.6, 4.0)), hfw, G.mouth, "head")
        if G.get("warpaint") is not None:
            sc.decal(HR((-1.7, -0.9, 4.2)), hfw, G.warpaint, "head")
            sc.decal(HR((1.7, -0.9, 4.2)), hfw, G.warpaint, "head")
        for sx in (-1, 1):                                            # ears
            sc.decal(HR((sx * 4.4, 0, 0)), HR((sx, 0, 0)) - hc, G.skin.dark, "head", min_face=0.25)
    elif face == "bandana":            # gunslinger: goggles + bandana over the mouth
        for sx in (-1, 1):
            sc.decal(HR((sx * 1.7, 0.6, 4.3)), hfw, G.goggle, "head")
        sc.decal(HR((0, 0.6, 4.5)), hfw, G.goggle_dark, "head")
        for p in ((-2.2, -1.6, 4.0), (-1.1, -1.6, 4.4), (0, -1.6, 4.5), (1.1, -1.6, 4.4), (2.2, -1.6, 4.0),
                  (-1.6, -2.7, 3.9), (-0.5, -2.7, 4.1), (0.6, -2.7, 4.1), (1.6, -2.7, 3.9),
                  (-0.5, -3.6, 3.6), (0.6, -3.6, 3.6)):
            sc.decal(HR(p), hfw, G.bandana, "head")
        sc.decal(HR((1.0, -2.0, 4.4)), hfw, G.bandana_dark, "head")
    elif face == "chrome":             # razor: chrome face plate, red visor slit
        for x in (-2.2, -1.1, 0, 1.1, 2.2):
            sc.decal(HR((x, 0.4, 4.3 - abs(x) * 0.25)), hfw, G.visor, "head")
        sc.decal(HR((-1.1, 0.4, 4.4)), hfw, G.visor_hi, "head")
        sc.decal(HR((0, -2.2, 4.4)), hfw, G.plate_seam, "head")
        sc.decal(HR((-1.2, -2.4, 4.1)), hfw, G.plate_seam, "head")
        sc.decal(HR((1.2, -2.4, 4.1)), hfw, G.plate_seam, "head")


def _mohawk(sc, HR, body, mat, pose):
    R = body.head_r
    spikes = [(-125, 1.6), (-100, 2.5), (-74, 3.3), (-48, 3.9), (-22, 4.1), (2, 3.7), (24, 2.6)]
    for i, (ang, L) in enumerate(spikes):
        a = math.radians(ang)
        d = v(0, math.cos(a), math.sin(a))
        base = d * (R - 0.6)
        tip = d * (R + L) + v(0, 0.6 * L / 6.0, -0.9 * L / 6.0)     # swept back a little
        splay = (0.5 if i % 2 else -0.5) * (L / 6.0)
        tip = tip + v(splay, 0, 0)
        sc.capsule(HR(tuple(base)), HR(tuple(tip)), 2.1, mat, "hair", bias=0.7 if ang > -30 else 0.0, r2=0.6)


def _hat(sc, HR, body, G):
    R = body.head_r
    ring = []
    for k in range(16):
        a = 2 * math.pi * k / 16
        ring.append(HR((math.cos(a) * (R + 2.2), R * 0.62, math.sin(a) * (R + 2.2) - 0.2)))
    sc.hull(ring, G.hat, "hat", bias=2.0)
    crown = []
    for k in range(10):
        a = 2 * math.pi * k / 10
        for y in (R * 0.62, R + 1.4):
            rr = R * (0.98 if y < 1 else 0.8)
            crown.append(HR((math.cos(a) * rr, y, math.sin(a) * rr * 0.9)))
    sc.hull(crown, G.hat, "hat", bias=2.2)
    hf = HR((0, 0, 1)) - HR((0, 0, 0))
    for k in range(-4, 5):            # hat band, on the visible side
        a = math.radians(90 + k * 20)
        p = (math.cos(a) * R * 0.98, R * 0.35 + 0.9, math.sin(a) * R * 0.9)
        n = HR((p[0], 0, p[2])) - HR((0, 0, 0))
        sc.decal(HR(p), n, G.hat_band, "hat", min_face=-0.2)
        sc.decal(HR((p[0], p[1], -p[2])), -n * v(1, 1, 1), G.hat_band, "hat", min_face=-0.2)


def _helmet(sc, HR, body, G):
    R = body.head_r
    sc.sphere(HR((0, 0.9, -0.2)), R * 1.08, G.helmet, "helmet", bias=1.5, ry=R * 0.98)
    hf = HR((0, 0, 1)) - HR((0, 0, 0))
    for x in (-2.6, -1.3, 0, 1.3, 2.6):            # visor band across the eyes (on the face)
        for g in ("head", "helmet"):
            sc.decal(HR((x, 0.6, R * 0.95 - abs(x) * 0.3)), hf, G.visor, g)
            sc.decal(HR((x, -0.5, R * 0.92 - abs(x) * 0.3)), hf, G.visor_dark, g)
    sc.decal(HR((-1.3, 0.6, R * 0.98)), hf, G.visor_hi, "head")
    sc.decal(HR((-1.3, 0.6, R * 0.98)), hf, G.visor_hi, "helmet")
    for x in (-3.4, 3.4):                          # ear pieces
        sc.decal(HR((x, 0.0, 0.0)), HR((x, 0, 0)) - HR((0, 0, 0)), G.helmet_trim, "helmet", min_face=0.2)
    sc.decal(HR((0, 3.6, 1.6)), hf, G.helmet_trim, "helmet", min_face=-0.5)


def _weapon(sc, J, pose, G, kind):
    hand = J["hand_r"]
    d = norm(v(*pose["wr"]))
    if kind == "knife":
        sc.capsule(hand - d * 1.0, hand + d * 1.6, 0.9, G.grip, "weapon", bias=0.7)
        sc.capsule(hand + d * 1.6 + v(0, 0, 0), hand + d * 2.0, 1.4, G.guard, "weapon", bias=0.71)
        sc.capsule(hand + d * 2.2, hand + d * 8.0, 1.05, G.blade, "blade", bias=0.72, r2=0.35, sel=False)
    elif kind == "pistol":
        f, u, r = basis(d)
        obox(sc, hand + u * 1.6 + f * 2.6, d, (4.0, 1.4, 0.9), G.gun, "weapon", bias=0.75)
        obox(sc, hand + u * 0.2 + f * 0.4, d + u * -1.6, (1.5, 1.0, 0.8), G.grip, "weapon", bias=0.72)
        sc.decal(hand + u * 2.2 + f * 4.5, u + v(0, 0.5, 0), G.gun_hi, "weapon", min_face=-1)
    elif kind == "katana":
        sc.capsule(hand - d * 2.6, hand + d * 1.0, 0.95, G.grip, "weapon", bias=0.7)
        sc.capsule(hand + d * 1.2, hand + d * 1.6, 1.6, G.guard, "weapon", bias=0.71)
        tip = hand + d * 19.0
        sc.capsule(hand + d * 1.8, tip, 1.0, G.blade, "blade", bias=0.72, r2=0.45, sel=False)
        sc.line(hand + d * 2.4, hand + d * 16.0, G.blade_hi, "blade")
    elif kind == "baton":
        sc.capsule(hand - d * 1.2, hand + d * 1.2, 0.9, G.grip, "weapon", bias=0.7)
        sc.capsule(hand + d * 1.2, hand + d * 8.0, 1.0, G.baton, "weapon", bias=0.72)
        sc.decal(hand + d * 8.0, v(0, 1, 0.3), G.baton_tip, "weapon", min_face=-1)


def _shield(sc, J, pose, G):
    """Riot shield on the left forearm: dark metal slab, accent warning triangle on the front."""
    hand = J["hand_l"]
    yaw = pose.get("shield_yaw", 0.0) + pose["twist"] + pose.get("hips", 0.0)
    pitch = pose.get("shield_pitch", 0.0)
    n = rot_y(rot_x(v(0, 0, 1), -pitch), yaw)
    up = rot_y(rot_x(v(0, 1, 0), -pitch), yaw)
    side = np.cross(up, n)
    c = hand + n * 1.6 + up * 1.0 + side * 1.0
    HW, HH, T = 6.6, 10.5, 0.9
    pts = []
    for a in (-1, 1):
        for b in (-1, 1):
            for t in (-1, 1):
                pts.append(c + side * a * HW + up * b * HH + n * t * T)
    sc.hull(pts, G.shield_body, "shield", bias=1.2)
    front = sc.facing_amount(n)
    if front > 0.05:
        f = c + n * (T + 0.05)
        # inset face panel
        face = [f + side * a * (HW - 1.6) + up * b * (HH - 1.6) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        sc.poly(face, G.shield_face, "shield_face", bias=1.3, sel=False)
        # window slit
        win = [f + side * a * (HW - 2.4) + up * b for a, b in ((-1, 6.2), (1, 6.2), (1, 7.6), (-1, 7.6))]
        sc.poly(win, G.shield_window, "shield_win", bias=1.35, sel=False)
        # warning triangle (outer accent, inner dark, mark)
        tri = [f + up * 4.6, f + side * 4.8 + up * -4.0, f + side * -4.8 + up * -4.0]
        sc.poly(tri, G.tri_outer, "shield_tri", bias=1.4, sel=False)
        tri2 = [f + up * 2.4, f + side * 2.9 + up * -2.6, f + side * -2.9 + up * -2.6]
        sc.poly(tri2, G.tri_inner, "shield_tri2", bias=1.45, sel=False)
        sc.decal(f + up * 0.6, n, G.tri_mark, "shield_tri2", min_face=-1)
        sc.decal(f + up * -0.6, n, G.tri_mark, "shield_tri2", min_face=-1)
        sc.decal(f + up * -1.8, n, G.tri_mark, "shield_tri2", min_face=-1)
        # neon rim along the top edge
        sc.line(f + side * -HW + up * HH, f + side * HW + up * HH, G.shield_rim, "shield")
    else:
        # back of the shield: handle strap
        b = c - n * (T + 0.05)
        sc.line(b + up * 3 + side * -1, b + up * -3 + side * -1, G.shield_strap, "shield")
