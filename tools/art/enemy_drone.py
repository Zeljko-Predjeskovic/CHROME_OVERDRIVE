"""Machine Division guard drone (docs/ASSETS.md 5.2): steel disc body, 4 rotors, red-ish lens in
accent red (not signal red, A4). 48x48 cells, 3 drawn directions (s, e, n); the blob shadow is part
of the sprite and its centre sits on row 40, column 24 (the engine anchor)."""
import math
import numpy as np
from tools.pixgen.palette import P
from tools.pixgen.draw import Canvas
from tools.pixgen import sheet
from .enemy_rig import Scene, Mat, v, norm, rot_x, rot_y, rot_z

DIRS = ("s", "e", "n")
N = lambda i: P["night%d" % i]
M = lambda i: P["metal%d" % i]

HULL = Mat(M(0), M(1), M(3), rim=P["pink1"] if False else None)
HULL_TOP = Mat(M(1), M(2), M(4))
DARK = Mat(N(2), N(3), M(0))
ARM = Mat(N(2), M(0), M(2))
ROTOR = Mat(M(1), M(3), M(4), sel=M(1))
ROTOR_DISC = Mat(N(3), N(3), N(3), flat=True)
LENS = Mat(P["accent0"], P["accent1"], P["accent1"], sel=N(1))
LENS_OFF = Mat(N(1), P["accent0"], P["accent0"])
SHADOW = N(1)


def drone_pose(**kw):
    p = dict(h=17.0, pitch=0.0, roll=0.0, x=0.0, z=0.0, spin=0.0, lens=1, broken=(), lens_charge=0,
             debris=(), shadow=7.0, arm_droop=0.0)
    p.update(kw)
    return p


def build_drone(sc, p):
    c = v(p["x"], p["h"], p["z"])
    tk = p.get("thick", 1.0)   # B20: the mini drone thickens arms, hubs and blades to stay readable

    def T(q):           # body-local point -> local space (tilted around the body centre)
        return c + rot_z(rot_x(v(*q), p["pitch"]), p["roll"])

    # disc body: octagonal prism
    ring_lo, ring_hi = [], []
    for k in range(12):
        a = 2 * math.pi * k / 12
        ring_lo.append(T((math.cos(a) * 5.6, -1.6, math.sin(a) * 5.6)))
        ring_hi.append(T((math.cos(a) * 5.0, 1.6, math.sin(a) * 5.0)))
    sc.hull(ring_lo + ring_hi, HULL, "body")
    # underside sensor pod and two skids
    sc.sphere(T((0, -2.4, 0.5)), 2.6, DARK, "pod", bias=-0.5, ry=1.8)
    for sx in (-1, 1):
        if p.get("skids", True):
            sc.capsule(T((sx * 3.0, -1.8, 0)), T((sx * 3.8, -4.6, 0.6)), 0.8, DARK, "skid", bias=-0.6)
    # top dome
    sc.sphere(T((0, 2.0, -0.4)), 3.4, HULL_TOP, "dome", bias=0.4, ry=2.4)
    # vents on the rim (seen from the side or back)
    for k in range(-2, 3):
        a = math.radians(90 + k * 26)
        q = (math.cos(a) * 5.4, -0.2, -math.sin(a) * 5.4)
        sc.decal(T(q), T((q[0], 0, q[2])) - c, N(2), "body", min_face=0.1)
    # arms + rotors (X layout)
    for i, ang in enumerate((45, 135, 225, 315)):
        a = math.radians(ang)
        dx, dz = math.cos(a), math.sin(a)
        if i in p["broken"]:
            sc.capsule(T((dx * 4.5, 0.2, dz * 4.5)), T((dx * 7.0, -0.8 - p["arm_droop"], dz * 7.0)), 1.1 * tk, ARM,
                       "arm%d" % i)
            continue
        end = T((dx * 10.5, 1.2 - p["arm_droop"], dz * 10.5))
        sc.capsule(T((dx * 4.5, 0.2, dz * 4.5)), end, 1.15 * tk, ARM, "arm%d" % i, r2=0.95 * tk)
        sc.sphere(end + v(0, 0.6, 0), 1.6 * tk, DARK, "hub%d" % i, bias=0.2, ry=1.3 * tk)
        # two-blade rotor, spinning (angle per frame), opposite arms spin the other way
        sp = math.radians(p["spin"] * (1 if i % 2 else -1) + ang)
        bx, bz = math.cos(sp) * 4.6, math.sin(sp) * 4.6
        hub = end + v(0, 1.6, 0)
        disc = [hub + rot_z(rot_x(v(math.cos(t) * 4.4, 0, math.sin(t) * 4.4), p["pitch"]), p["roll"])
                for t in np.linspace(0, 2 * math.pi, 12, endpoint=False)]
        if p.get("discs", True):
            sc.hull(disc, ROTOR_DISC, "disc%d" % i, bias=0.45, sel=False)
        sc.capsule(hub - rot_z(rot_x(v(bx, 0, bz), p["pitch"]), p["roll"]),
                   hub + rot_z(rot_x(v(bx, 0, bz), p["pitch"]), p["roll"]), 0.65 * tk, ROTOR, "rotor%d" % i,
                   bias=0.5, sel=False)
    # lens (front) with highlight
    lens_c = T((0, -0.2, 5.4))
    sc.sphere(lens_c, 2.1 + 0.4 * p["lens_charge"], LENS if p["lens"] else LENS_OFF, "lens", bias=0.6)
    fw = T((0, 0, 1)) - c
    if p["lens"]:
        sc.decal(T((-0.7, 0.6, 7.2)), fw, P["pink3"], "lens", size=1 + p["lens_charge"])
    # rim lights on the body front
    for sx in (-3.4, 3.4):
        sc.decal(T((sx, -0.1, 4.3)), fw, P["accent1"] if p["lens"] else N(2), "body")
    # debris on the ground (death)
    for (x, z, r, m) in p["debris"]:
        sc.sphere(v(x, r, z), r, m, "debris%.0f%.0f" % (x, z), bias=-1)


def render(p, d):
    sc = Scene(d, w=48, h=48, origin=(24.0, 40.5), scale=1.18)
    build_drone(sc, p)
    c = Canvas(48, 48)
    c.a = sc.render()
    c.outline()
    # blob shadow on the ground, centre row 40 / column 24 (drawn under the outline layer)
    rx = p["shadow"]
    for y in (39, 40, 41):
        half = rx if y == 40 else rx - 2
        for x in range(int(24 - half), int(24 + half)):
            if not c.a[y, x, 3]:
                c.a[y, x, :3] = SHADOW; c.a[y, x, 3] = 255
    return c.a


def fly():
    return [drone_pose(h=17.0 + b, spin=45 * i, pitch=4.0) for i, b in enumerate((0.0, 0.7, 1.0, 0.4))]


def shoot():
    return [drone_pose(h=17.5, pitch=-14.0, z=-1.2, spin=20, lens_charge=1),          # wind-up: rear back
            drone_pose(h=17.0, pitch=10.0, z=0.6, spin=65, lens_charge=0),           # shot
            drone_pose(h=17.0, pitch=-4.0, z=-0.4, spin=110)]


def low():
    return [drone_pose(h=9.0, pitch=12.0, spin=30, shadow=8.0), drone_pose(h=8.2, pitch=14.0, spin=75, shadow=8.0)]


def hit():
    return [drone_pose(h=18.0, roll=-20.0, pitch=-8.0, x=1.5, z=-1.0, spin=15),
            drone_pose(h=17.0, roll=10.0, pitch=-2.0, x=0.5, z=-0.5, spin=55)]


def death():
    DEB = Mat(N(2), M(0), M(2))
    return [drone_pose(h=17.0, roll=-28.0, pitch=-10.0, spin=10, broken=(1,)),
            drone_pose(h=11.0, roll=-50.0, pitch=12.0, x=1.0, spin=40, broken=(1,), lens=0, arm_droop=1.0),
            drone_pose(h=5.5, roll=-68.0, pitch=18.0, x=2.0, broken=(1, 2), lens=0, arm_droop=1.5, shadow=8.0),
            drone_pose(h=3.0, roll=-14.0, pitch=10.0, x=1.0, broken=(1, 2), lens=0, arm_droop=2.5, shadow=8.0,
                       debris=((-9.0, 3.0, 1.2, DEB), (10.0, -2.0, 1.0, DEB))),
            drone_pose(h=2.6, roll=-8.0, pitch=6.0, x=1.0, broken=(1, 2, 3), lens=0, arm_droop=2.8, shadow=8.0,
                       debris=((-11.0, 4.0, 1.2, DEB), (12.0, -2.5, 1.0, DEB), (-4.0, 8.0, 0.9, DEB)))]


SET = [("fly", fly), ("shoot", shoot), ("low", low), ("hit", hit), ("death", death)]


def build(out):
    first = {}
    for name, fn in SET:
        poses = fn()
        for d in DIRS:
            cells = [render(p, d) for p in poses]
            out.append(("drone_%s_%s" % (name, d), sheet.strip(cells), (48, 48)))
            if name == "fly":
                first[d] = cells[0]
    # reference: S at 2x, E and N at 1x, colour swatches
    img = np.zeros((128, 128, 4), dtype=np.uint8)
    def put(a, x, y, s=1):
        if s > 1:
            a = a.repeat(s, 0).repeat(s, 1)
        h, w = a.shape[:2]
        m = a[..., 3] > 0
        img[y:y + h, x:x + w][m] = a[m]
    put(first["s"][4:46, :], 0, 0, 2)       # 96 x 84
    put(first["e"][6:46, 4:44], 88, 4)
    put(first["n"][6:46, 4:44], 88, 46)
    cols = set()
    for o in out:
        if o[0].startswith("drone_"):
            a = o[1]
            cols |= {tuple(int(x) for x in c) for c in a[a[..., 3] > 0][:, :3]}
    for i, c in enumerate(sorted(cols, key=sum)):
        img[100 + (i // 8) * 10:106 + (i // 8) * 10, 2 + (i % 8) * 15:14 + (i % 8) * 15, :3] = c
        img[100 + (i // 8) * 10:106 + (i // 8) * 10, 2 + (i % 8) * 15:14 + (i % 8) * 15, 3] = 255
    out.append(("drone_ref", img, None))


# ------------------------------------------------------------------ B20 (A30): mini drone of the swarm
def render_mini(p, d):
    """The same rig at half size in a 24x24 cell; the shadow centre sits on row 20, column 12
    (the engine anchor). Debris and the shadow shrink with it."""
    p = dict(p, h=p["h"] * 0.5, x=p["x"] * 0.5, z=p["z"] * 0.5, thick=1.35, discs=False, skids=False,
             debris=tuple((x * 0.5, z * 0.5, r * 1.5, m) for (x, z, r, m) in p["debris"]))
    sc = Scene(d, w=24, h=24, origin=(12.0, 20.5), scale=0.62)
    build_drone(sc, p)
    c = Canvas(24, 24)
    c.a = sc.render()
    c.outline()
    rx = max(2.0, p["shadow"] * 0.5)
    for y in (20, 21):
        half = rx if y == 20 else rx - 1
        for x in range(int(12 - half), int(12 + half)):
            if not c.a[y, x, 3]:
                c.a[y, x, :3] = SHADOW; c.a[y, x, 3] = 255
    return c.a


def build_mini(out):
    for name, fn in SET:
        poses = fn()
        for d in DIRS:
            out.append(("drone_mini_%s_%s" % (name, d), sheet.strip([render_mini(p, d) for p in poses]), (24, 24)))
