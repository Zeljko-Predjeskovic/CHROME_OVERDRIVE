"""B23 dialogue portraits (docs/CITY_SPEC.md C16, C38): 64 x 64 bust shots, transparent background,
at most 15 colours, the same renderer and look as portrait_player (player_render: z-buffer, light
from the top left, navy ink lines and outline, a neon rim light on the right edge).

portrait_vex, _mara and _brick match the npc_fixer, npc_cyberdoc and npc_merchant figures (prop_npc.py):
fixer = black slick hair with a pink streak, shades, dark suit, pink tie; cyberdoc = slick grey hair,
blue visor, blue coat with a light collar, a pink cyber eye; merchant = beanie, orange scarf, brown jacket.
Local space: head centre at the origin, x right, y up, z toward the face; 1 unit = scale px."""
import math
import numpy as np
from tools.pixgen.palette import P
from tools.art.player_render import Scene, vdir, rot_x

N = lambda i: P["night%d" % i]
M = lambda i: P["metal%d" % i]
K = lambda i: P["pink%d" % i]
W = lambda i: P["warm%d" % i]
B = lambda i: P["blue%d" % i]
GA = lambda i: P["gang%d" % i]
AC = lambda i: P["accent%d" % i]

R = 3.2                        # head radius
SKIN = (W(1), W(2), W(3))
SKIN_PALE = (W(1), W(2), W(3), W(4))
SKIN_DARK = (W(0), W(1), W(2))


def surf(x, y, r=R + 0.02):
    """Point on the head sphere in front (local), for face features."""
    z2 = r * r - x * x - y * y
    return np.array([x, y, math.sqrt(max(z2, 0.0))])


def spot(sc, pid, x0, y0, w, h, step=0.2, r=R + 0.02, centre=(0, 0, 0)):
    """Fill a little patch of the face (x0..x0+w, y0-h..y0 in local units)."""
    for i in range(int(round(w / step)) + 1):
        for j in range(int(round(h / step)) + 1):
            p = surf(x0 + i * step, y0 - j * step, r) + np.array(centre)
            sc.decal(p, pid, ("head",), slack=2.0)


class Bust:
    def __init__(self, yaw=14.0, skin=SKIN):
        tilt = rot_x(-16.0)                       # lean the bust back so the camera sees the face
        self.sc = Scene(64, 64, 32.5, 27.0, 5.0, yaw, lambda p: tilt @ np.asarray(p, dtype=float))
        self.pid = {}
        self.skin = skin

    def part(self, key, ramp, group, ink=True, flat=None, rim=True):
        self.pid[key] = self.sc.add_part(ramp, group, ink, flat, rim)
        return self.pid[key]

    def body(self, coat, shirt=None, coat_group="body", open_v=True, collar=None):
        sc = self.sc
        c = self.part("coat", coat, coat_group)
        sc.capsule((-5.4, -6.8, -0.6), (5.4, -6.8, -0.6), 2.5, 2.5, c)          # shoulders
        sc.box((0, -12.0, -0.2), (np.array([1.0, 0, 0]), np.array([0, 1.0, 0]), np.array([0, 0, 1.0])),
               (6.4, 5.0, 2.7), c)
        sc.capsule((-6.6, -7.8, -0.4), (-7.2, -16.0, 0.0), 2.2, 2.4, c)          # upper arms
        sc.capsule((6.6, -7.8, -0.4), (7.2, -16.0, 0.0), 2.2, 2.4, c)
        if shirt is not None:                                                    # the V of the shirt
            s = self.part("shirt", shirt, "body")
            if open_v:
                sc.tri((-2.4, -6.4, 2.65), (2.4, -6.4, 2.65), (0, -13.5, 2.9), s)
            else:
                sc.quad((-2.6, -6.2, 2.7), (2.6, -6.2, 2.7), (2.6, -17, 2.9), (-2.6, -17, 2.9), s)
        if collar is not None:
            cl = self.part("collar", collar, "body")
            for sx in (-1, 1):
                sc.tri((sx * 2.4, -6.2, 2.75), (sx * 4.6, -6.4, 2.2), (sx * 1.2, -11.0, 3.0), cl)

    def head(self, neck=True):
        sc = self.sc
        sk = self.part("skin", self.skin, "head")
        if neck:
            sc.capsule((0, -2.0, -0.4), (0, -6.6, -0.4), 1.6, 1.8, sk)
        sc.sphere((0, 0, 0), R, sk)
        sc.capsule((0, -0.6, 0.5), (0, -2.9, 1.5), 2.6, 1.2, sk)                 # jaw and chin
        sc.capsule((0, 0.2, 3.0), (0, -0.9, 3.35), 0.35, 0.5, sk)                # nose
        for sx in (-1, 1):
            sc.sphere((sx * 3.05, -0.3, -0.4), 0.75, sk)                         # ears
        return sk

    def face(self, eye=N(0), brow=None, mouth=None, eyes=True):
        sc = self.sc
        dk = self.part("face_dk", (self.skin[0],), "head", flat=0)
        if eyes:
            e = self.part("eye", (eye,), "head", flat=0)
            for sx in (-1, 1):
                spot(sc, e, sx * 1.25 - 0.4, 0.5, 0.8, 0.4)
            if brow is not None:
                b = self.part("brow", (brow,), "head", flat=0)
                for sx in (-1, 1):
                    spot(sc, b, sx * 1.25 - 0.45, 1.25, 0.9, 0.1)
        spot(sc, dk, 0.45, -0.75, 0.25, 0.25)                                    # nose shadow
        m = self.part("mouth", (mouth or self.skin[0],), "head", flat=0)
        spot(sc, m, -0.7, -1.9, 1.4, 0.1, r=R + 0.5)

    def hair_cap(self, ramp, up=0.6, back=-0.6, r=3.35, group="head"):
        h = self.part("hair", ramp, group)
        self.sc.sphere((0, up, back), r, h)
        return h

    def finish(self, rim=None):
        img = self.sc.finish(ink_depth=1.2)
        if rim is not None:                       # neon rim light from the street on the right edge
            op = img[..., 3] > 0
            ink = op & np.all(img[..., :3] == np.array(N(0), dtype=np.uint8), -1)
            rr = np.zeros_like(op)
            rr[:, :-2] = op[:, :-2] & ~ink[:, :-2] & ink[:, 1:-1] & ~op[:, 2:]
            img[rr, :3] = rim
        return img


# ------------------------------------------------------------------ the eight
def vex():
    b = Bust(12.0)
    b.body((N(1), N(2), N(3), N(4)), shirt=(M(1), M(2), M(3)), collar=(N(2), N(3), N(4)))
    t = b.part("tie", (K(0), K(1), K(2)), "body")
    b.sc.quad((-0.6, -7.0, 2.95), (0.6, -7.0, 2.95), (0.8, -13.0, 3.1), (-0.8, -13.0, 3.1), t)
    b.head()
    h = b.hair_cap((N(0), N(1), N(2)), up=0.9, back=-0.8)
    for yaw in (-60, -30, 0, 30, 60):                                   # slick back sweep
        b.sc.capsule(vdir(yaw, 35) * 3.0, vdir(yaw, 35) * 3.0 + np.array([0, 0.4, -2.4]), 0.9, 0.4, h)
    st = b.part("streak", (K(1), K(2)), "head")
    b.sc.capsule(vdir(25, 40) * 3.1, vdir(40, 20) * 3.1 + np.array([0, 0.2, -1.8]), 0.55, 0.35, st)
    b.face(brow=N(1))
    sh = b.part("shades", (N(0),), "head", flat=0)
    spot(b.sc, sh, -2.2, 0.75, 4.4, 0.7)
    g = b.part("glint", (K(2),), "head", flat=0)
    spot(b.sc, g, 0.9, 0.65, 0.5, 0.1)
    return b.finish(K(2))


def mara():
    b = Bust(-10.0)
    b.body((B(0), B(1), B(2)), shirt=(N(2), N(3)), collar=(M(2), M(3), M(4)))
    bd = b.part("badge", (B(2),), "body", flat=0)
    b.sc.decal((-4.0, -10.0, 2.9), bd, ("body",), slack=3)
    b.sc.decal((-4.3, -10.0, 2.9), bd, ("body",), slack=3)
    b.head()
    h = b.hair_cap((M(1), M(2), M(3)), up=0.9, back=-0.7)
    for yaw in (-50, -20, 10, 40):
        b.sc.capsule(vdir(yaw, 45) * 3.0, vdir(yaw, 45) * 3.0 + np.array([0, 0.2, -2.6]), 0.9, 0.4, h)
    b.face(brow=M(1))
    v = b.part("visor", (M(1),), "head", flat=0)
    spot(b.sc, v, -2.4, 0.8, 4.8, 0.7)
    vb = b.part("visor_b", (B(2),), "head", flat=0)
    spot(b.sc, vb, -2.2, 0.6, 2.2, 0.25)
    ce = b.part("cyber", (K(2),), "head", flat=0)
    spot(b.sc, ce, 0.95, 0.6, 0.5, 0.3)
    return b.finish(B(2))


def brick():
    b = Bust(14.0)
    b.body((N(2), W(0), W(1)), shirt=(N(1), N(2)))
    sc_ = b.part("scarf", (GA(0), GA(1), W(3)), "scarf")
    b.sc.capsule((-3.6, -5.6, 0.6), (3.6, -5.6, 0.6), 2.0, 2.0, sc_)
    b.sc.capsule((2.0, -6.0, 2.2), (2.6, -10.5, 2.8), 1.0, 0.9, sc_)
    b.head()
    bn = b.part("beanie", (N(1), N(2), W(0)), "hat")
    b.sc.sphere((0, 1.4, -0.3), 3.45, bn)
    rim_ = b.part("brim", (GA(0), GA(1)), "hat")
    b.sc.capsule((-3.3, 1.1, 0.9), (3.3, 1.1, 0.9), 0.75, 0.75, rim_)
    b.face(brow=W(0))
    stub = b.part("stubble", (W(1),), "head", flat=0)
    spot(b.sc, stub, -1.4, -2.4, 2.8, 0.5, step=0.45)
    return b.finish(GA(1))


def rook():
    b = Bust(16.0)
    b.body((N(1), N(2), N(3)), shirt=(N(0), N(1)), collar=(GA(0), GA(1)))
    b.head()
    h = b.hair_cap((N(0), N(1), N(2)), up=1.2, back=-0.9, r=3.3)
    for yaw in (-40, -10, 20, 50):                                       # short swept-back spikes
        d = vdir(yaw, 55)
        b.sc.capsule(d * 3.0, d * 3.0 + np.array([0, 1.2, -2.2]), 0.8, 0.3, h)
    jaw = b.part("jaw", (AC(0), AC(0), AC(1), M(3)), "jaw")
    b.sc.capsule((0, -1.2, 0.8), (0, -2.9, 1.6), 2.75, 1.4, jaw)              # red chrome jaw
    b.face(brow=N(0))
    sl = b.part("slit", (N(1),), "jaw", flat=0)
    for x in (-1.0, -0.5, 0.0, 0.5, 1.0):
        b.sc.decal((x, -2.5, 2.95), sl, ("jaw",), slack=2)
    sc_ = b.part("scar", (W(0),), "head", flat=0)
    for k in range(4):
        b.sc.decal(surf(-1.6 + k * 0.15, 1.5 - k * 0.45), sc_, ("head",), slack=2)
    return b.finish(GA(1))


def glitch():
    b = Bust(-12.0)
    b.body((B(0), B(1), B(2)), shirt=(N(1), N(2)))
    hd = b.part("hood", (B(0), B(1)), "hood")
    b.sc.capsule((-4.2, -5.0, -2.0), (4.2, -5.0, -2.0), 2.2, 2.2, hd)          # hood down on the shoulders
    b.head()
    b.hair_cap((K(0), K(1), K(2)), up=0.8, back=-0.6, r=3.4)
    h = b.pid["hair"]
    for yaw in (-50, -15, 20, 55):                                       # messy fringe
        d = vdir(yaw, 30)
        b.sc.capsule(d * 3.1, d * 3.1 + np.array([0.3, -1.4, 0.6]), 0.8, 0.3, h)
    b.face()
    gf = b.part("gog", (M(1),), "head", flat=0)
    spot(b.sc, gf, -2.5, 0.95, 5.0, 0.9)
    gl = b.part("lens", (B(2),), "head", flat=0)
    for sx in (-1, 1):
        spot(b.sc, gl, sx * 1.25 - 0.5, 0.75, 0.95, 0.5)
    cb = b.part("cable", (K(2),), "body", flat=0)
    for t in np.linspace(0, 1, 14):                                      # cable from the temple jack
        p = np.array([-3.0 - t * 2.4, -0.4 - t * 9.0, 1.0 + t * 1.6])
        b.sc.line(p, p + np.array([0, -0.4, 0]), cb, bias=3.0)
    return b.finish(K(2))


def unit7():
    b = Bust(10.0)
    b.body((M(2), M(3), M(4)), shirt=(N(2), N(3)), open_v=True)
    pl = b.part("plate", (M(2), M(3), M(4)), "plate")
    for sx in (-1, 1):
        b.sc.sphere((sx * 6.8, -6.4, -0.2), 2.9, pl)                     # shoulder plates
    lg = b.part("logo", (AC(1),), "body", flat=0)
    for (x, y) in ((-4.2, -10.0), (-3.8, -10.0), (-4.0, -10.4), (-4.4, -10.4), (-3.6, -10.4), (-4.0, -10.8)):
        b.sc.decal((x, y, 2.95), lg, ("body",), slack=3)
    scr = b.part("scratch", (N(2),), "body", flat=0)
    for k in range(5):
        b.sc.decal((-4.8 + k * 0.3, -9.6 - k * 0.3, 2.95), scr, ("body",), slack=3)
    b.head()
    b.hair_cap((M(0), M(1), M(2)), up=0.8, back=-0.5, r=3.28)
    b.face(brow=M(0))
    cy = b.part("cyan", (B(2),), "head", flat=0)
    for k in range(4):
        b.sc.decal(surf(1.7, -0.5 - k * 0.25), cy, ("head",), slack=2)
    return b.finish(B(2))


def han():
    b = Bust(14.0, skin=SKIN_PALE)
    b.body((N(2), N(3), N(4)), shirt=(N(1), N(2)))
    ap = b.part("apron", (M(2), M(3), M(4)), "apron")
    for sx in (-1, 1):                                                  # apron straps and bib
        b.sc.capsule((sx * 2.8, -6.6, 2.4), (sx * 2.6, -12.0, 2.9), 0.7, 0.7, ap)
    b.sc.quad((-3.2, -11.0, 3.0), (3.2, -11.0, 3.0), (3.4, -17, 3.1), (-3.4, -17, 3.1), ap)
    b.head()
    b.hair_cap((M(1), M(2), M(3)), up=0.4, back=-0.9, r=3.3)
    hb = b.part("band", (M(3), M(4)), "band")
    b.sc.capsule((-3.3, 1.5, 0.5), (3.3, 1.5, 0.5), 0.8, 0.8, hb)
    b.sc.capsule((-1.2, 1.6, 3.0), (1.2, 1.6, 3.0), 0.75, 0.75, hb)
    b.face(brow=M(3))
    mu = b.part("stache", (M(3),), "head", flat=0)
    spot(b.sc, mu, -1.3, -1.45, 2.6, 0.35)
    wr = b.part("wrinkle", (W(1),), "head", flat=0)
    for sx in (-1, 1):
        b.sc.decal(surf(sx * 2.2, 0.3), wr, ("head",), slack=2)
    dot = b.part("dot", (AC(1),), "band", flat=0)
    b.sc.decal((0, 1.6, 3.8), dot, ("band",), slack=2)
    return b.finish(W(3))


def moth():
    b = Bust(-8.0, skin=SKIN_DARK)
    cl = b.part("cloak", (N(1), N(2), N(3)), "cloak")
    b.sc.capsule((-7.0, -7.0, -0.6), (7.0, -7.0, -0.6), 3.1, 3.1, cl)
    b.sc.box((0, -12.5, -0.2), (np.array([1.0, 0, 0]), np.array([0, 1.0, 0]), np.array([0, 0, 1.0])),
             (8.4, 5.4, 2.9), cl)
    wing = b.part("wing", (K(0), K(1)), "cloak", flat=1)
    for sx in (-1, 1):                                                  # wing eye spots on the cloak
        for (r_, pid) in ((1.4, wing),):
            for a in np.linspace(0, 2 * math.pi, 16, endpoint=False):
                b.sc.decal((sx * 5.0 + r_ * math.cos(a), -12.0 + r_ * math.sin(a), 3.0), pid, ("cloak",), slack=3)
        b.sc.decal((sx * 5.0, -12.0, 3.0), b.part("spot%d" % sx, (W(3),), "cloak", flat=0), ("cloak",), slack=3)
    b.head(neck=False)
    hood = b.part("hood", (N(1), N(2), N(3)), "hood")
    b.sc.sphere((0, 0.7, -1.4), 4.3, hood)
    b.sc.capsule((-3.9, 2.6, 1.4), (3.9, 2.6, 1.4), 1.3, 1.3, hood)       # hood brim over the brow
    for sx in (-1, 1):
        b.sc.capsule((sx * 3.8, 2.4, 1.6), (sx * 3.6, -3.4, 1.8), 1.2, 1.4, hood)
    b.face(eyes=False)
    gl = b.part("glow", (K(3),), "head", flat=0)
    for sx in (-1, 1):
        spot(b.sc, gl, sx * 1.25 - 0.4, 0.5, 0.8, 0.4)
    return b.finish(K(1))


PORTRAITS = {"vex": vex, "rook": rook, "glitch": glitch, "unit7": unit7, "han": han,
             "mara": mara, "brick": brick, "moth": moth}


def build():
    return {"portrait_" + n: fn() for n, fn in PORTRAITS.items()}
