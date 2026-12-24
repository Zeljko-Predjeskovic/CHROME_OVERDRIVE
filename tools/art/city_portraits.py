"""B23 dialogue portraits (docs/CITY_SPEC.md C16, C38): 64 x 64 bust shots, transparent background,
at most 15 colours, the same renderer and look as portrait_player (player_render: z-buffer, light
from the top left, navy ink lines and outline, a neon rim light on the right edge).

portrait_vex, _mara and _brick match the npc_fixer, npc_cyberdoc and npc_merchant figures (prop_npc.py):
fixer = black slick hair with a pink streak, shades, dark suit, pink tie; cyberdoc = slick grey hair,
blue visor, blue coat with a light collar, a pink cyber eye; merchant = beanie, orange scarf, brown jacket.
Rook's jaw is chrome (grey metal with a specular streak), Moth's face is a mask with glowing eyes
deep in the hood.

Two passes: the 3D pass (head, hair, clothes, cyberware as shaded primitives) and a pixel pass on
top (FEATURES): eyes with lids and a highlight, brows, the nose shadow, the mouth, fold lines and
seams on the clothes. A pixel stamp is anchored at a projected local point, so the features sit on
the turned head; the stamps are hand-placed pixel patterns, as a pixel artist would draw a face at 1:1.
Local space: head centre at the origin, x = the character's right (screen left), y up, z toward the
face; 1 unit = scale px."""
import math
import numpy as np
from tools.pixgen.palette import P, OUTLINE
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
SCALE = 5.0                    # px per unit
TILT = -10.0                   # degrees the bust leans back
STRETCH = 1.06                 # height stretch
ORIGIN_Y = 25.5
BODY_UP = 1.2                  # the shoulders sit this much higher than in B23 (more bust in frame)


def surf(x, y, r=R + 0.02):
    """Point on the head sphere in front (local), for face features."""
    z2 = r * r - x * x - y * y
    return np.array([x, y, math.sqrt(max(z2, 0.0))])


def mirror(rows):
    return [r[::-1] for r in rows]


class Bust:
    def __init__(self, yaw=14.0, skin=SKIN):
        # lean the bust back so the camera sees the face, and stretch it a little in height (a portrait
        # face is longer than the round run heads)
        xf = rot_x(TILT) @ np.diag([0.96, STRETCH, 1.0])
        self.sc = Scene(64, 64, 32.5, ORIGIN_Y, SCALE, yaw, lambda p: xf @ np.asarray(p, dtype=float))
        self.pid = {}
        self.skin = skin
        self.ops = []                             # pixel pass: ("stamp", p, rows, pal, only) / ("line", ...)

    # ---- 3D pass ---------------------------------------------------------------------------
    def part(self, key, ramp, group, ink=True, flat=None, rim=True):
        self.pid[key] = self.sc.add_part(ramp, group, ink, flat, rim)
        return self.pid[key]

    @staticmethod
    def up(p):
        return (p[0], p[1] + BODY_UP, p[2])

    def body(self, coat, shirt=None, coat_group="body", open_v=True, collar=None, folds=True):
        sc, U = self.sc, self.up
        c = self.part("coat", coat, coat_group)
        for sx in (-1, 1):                                                       # trapezius slope
            sc.capsule(U((sx * 1.2, -5.6, -0.9)), U((sx * 5.4, -7.0, -0.6)), 2.2, 2.6, c)
            sc.sphere(U((sx * 6.2, -7.6, -0.3)), 2.6, c)                          # deltoids
        sc.box(U((0, -12.0, -0.2)), (np.array([1.0, 0, 0]), np.array([0, 1.0, 0]), np.array([0, 0, 1.0])),
               (6.2, 5.0, 2.7), c)
        sc.capsule(U((-6.4, -7.8, -0.4)), U((-7.4, -16.0, 0.0)), 2.3, 2.6, c)       # upper arms
        sc.capsule(U((6.4, -7.8, -0.4)), U((7.4, -16.0, 0.0)), 2.3, 2.6, c)
        if shirt is not None:                                                    # the V of the shirt
            s = self.part("shirt", shirt, "body")
            if open_v:
                sc.tri(U((-2.4, -6.4, 2.65)), U((2.4, -6.4, 2.65)), U((0, -13.5, 2.9)), s)
            else:
                sc.quad(U((-2.6, -6.2, 2.7)), U((2.6, -6.2, 2.7)), U((2.6, -17, 2.9)), U((-2.6, -17, 2.9)), s)
        if collar is not None:                                                   # lapels / collar points
            cl = self.part("collar", collar, "collar")
            for sx in (-1, 1):
                sc.tri(U((sx * 2.2, -5.6, 2.2)), U((sx * 4.8, -6.6, 2.4)), U((sx * 1.4, -11.0, 3.05)), cl)
                sc.tri(U((sx * 2.2, -5.6, 2.2)), U((sx * 3.2, -4.6, 1.0)), U((sx * 4.8, -6.6, 2.4)), cl)
        if folds:
            self.folds(coat)

    def folds(self, coat, pid_key="coat"):
        """Fold lines and highlights on the coat: armpit creases, a shoulder seam, chest drape."""
        dk, hi = coat[0], coat[-1]
        U = self.up
        for sx in (-1, 1):
            self.line(U((sx * 4.6, -9.2, 2.6)), U((sx * 3.2, -12.5, 2.8)), dk, pid_key)      # chest crease
            self.line(U((sx * 5.4, -9.6, 2.4)), U((sx * 4.4, -13.5, 2.7)), dk, pid_key)
            self.line(U((sx * 5.6, -8.6, 2.0)), U((sx * 5.0, -11.5, 2.5)), hi, pid_key)      # drape light
            self.line(U((sx * 6.4, -6.0, 1.2)), U((sx * 7.4, -8.2, 1.3)), dk, pid_key)       # shoulder seam

    def head(self, neck=True):
        sc = self.sc
        sk = self.part("skin", self.skin, "head")
        if neck:                                   # the neck sits in the chin's shadow
            nk = self.part("neck", (self.skin[0], self.skin[0], self.skin[1]), "neck")
            sc.capsule((0, -2.0, -0.6), self.up((0, -6.6, -0.4)), 1.55, 1.8, nk)
        sc.sphere((0, 0.15, 0), R, sk)
        sc.capsule((0, -0.7, 0.4), (0, -3.0, 1.3), 2.6, 1.45, sk)               # jaw and chin
        sc.capsule((0, 0.2, 3.0), (0, -0.9, 3.35), 0.35, 0.5, sk)                # nose
        for sx in (-1, 1):
            sc.sphere((sx * 3.0, -0.3, -0.4), 0.7, sk)                           # ears
        return sk

    def shade_skin(self, img):
        """Repaint the head's skin with clean pixel-art shading: a lit band on the left (light from the
        top left), a shadow band on the right, the underside of the chin dark; the 3D tones stay in
        the middle only where they are lighter (cheek, forehead)."""
        sc = self.sc
        pid = self.pid.get("skin")
        if pid is None:
            return
        sk = self.skin
        full = sc.part == pid
        ink = np.all(img[..., :3] == np.array(OUTLINE, dtype=np.uint8), -1)
        tone = np.minimum(sc.tone, 2).copy()                       # the 3D tones, cleaned at the edges
        tone[tone > 2] = 2
        for y in range(64):
            xs = np.nonzero(full[y])[0]
            if not len(xs):
                continue
            runs = np.split(xs, np.nonzero(np.diff(xs) > 1)[0] + 1)
            for r_ in runs:
                a, b_ = r_[0], r_[-1]
                if b_ - a <= 6:
                    continue
                for x in r_:
                    if b_ - x <= 1:
                        tone[y, x] = 0
                    elif b_ - x <= 3:
                        tone[y, x] = min(tone[y, x], 1)
                    elif x - a <= 1:
                        tone[y, x] = 2
        for x in range(64):                                        # chin underside
            ys = np.nonzero(full[:, x])[0]
            if len(ys):
                tone[ys[-1], x] = 0
        cols = [sk[0], sk[1], sk[2]]
        for t in range(3):
            m = full & (tone == t) & ~ink & (img[..., 3] > 0)
            img[m, :3] = cols[t]

    def hair_cap(self, ramp, up=0.6, back=-0.6, r=3.35, group="head"):
        h = self.part("hair", ramp, group)
        self.sc.sphere((0, up, back), r, h)
        return h

    def strands(self, col, yaws, top=72, low=28, r=3.45, key="hair", dyaw=10):
        """Hair strands: pixel lines from the crown down toward the hairline."""
        for yw in yaws:
            self.line(vdir(yw, top) * r, vdir(yw + dyaw, low) * r, col, key)

    # ---- pixel pass ------------------------------------------------------------------------
    def stamp(self, p, rows, pal, only=None, anchor=None):
        """Pixel pattern at the projected point p. rows: strings, '.' = leave; pal: char -> colour.
        anchor = (col, row) of p inside the pattern (default: its centre). only = part keys to paint on."""
        self.ops.append(("stamp", p, rows, pal, only, anchor))

    def line(self, a, b, col, only=None):
        self.ops.append(("line", a, b, col, only))

    def near_side(self):
        """+1 if the screen-right eye is the near (wider) one."""
        xl = self.sc.pixel(surf(1.25, 0.45))[0]; xr = self.sc.pixel(surf(-1.25, 0.45))[0]
        xc = self.sc.pixel((0, 0.45, 0))[0]
        return 1 if abs(xr - xc) >= abs(xl - xc) else -1

    def eyes(self, iris=N(1), brow=None, mood="calm", sclera=M(3), hi=M(4), lid=N(0), y=0.45, dx=1.25):
        """Two eyes (lid line, sclera, iris, a highlight top-left), brows above them."""
        near = self.near_side()
        pal = {"k": lid, "w": sclera, "i": iris, "h": hi, "s": self.skin[0]}
        shapes = {"big": [".kkkk.", "kwhiwk", ".wiiw.", "..ss.."],     # the near eye
                  "small_l": ["kkkk.", "whiwk", "wii..", ".ss.."],        # screen-left eye, far
                  "small_r": [".kkkk", "kwhiw", "..iiw", "..ss."]}        # screen-right eye, far
        for sx in (1, -1):                                    # local +x = screen left
            screen_right = sx < 0
            if screen_right == (near > 0):
                rows = shapes["big"]
            else:
                rows = shapes["small_r" if screen_right else "small_l"]
            self.stamp(surf(sx * dx, y), rows, pal, anchor=(len(rows[0]) // 2, 1))
        if brow is not None:
            bp = {"b": brow}
            shapes = {"calm": ["bbbb.", "....b"], "stern": ["bb...", "..bbb"], "up": ["..bbb", "bb..."],
                      "flat": ["bbbbb"]}
            for sx in (1, -1):                                # shapes are the screen-left brow
                rows = shapes[mood] if sx > 0 else mirror(shapes[mood])
                self.stamp(surf(sx * (dx + 0.05), y + 0.85), rows, bp, anchor=(2, 0))

    def nose(self, y=-0.55, nostril=W(0)):
        sk = self.skin
        pal = {"s": sk[0], "l": sk[-1], "k": nostril}
        rows = ["l.", "ls", ".s", "ks"] if self.near_side() > 0 else [".l", "sl", "s.", "sk"]
        self.stamp(surf(0.1 if self.near_side() > 0 else -0.1, y), rows, pal, anchor=(1, 2))

    def mouth(self, kind="flat", col=W(0), lip=None, y=-1.95):
        lip = lip or self.skin[-1]
        shapes = {"flat": ["kkkk", ".ll."], "smirk": ["...k", "kkk.", ".ll."],
                  "frown": [".kk.", "k..k"], "smile": ["k..k", ".kk.", ".ll."], "grim": ["kkkkk", ".lll."]}
        rows = shapes[kind]
        self.stamp(surf(0.15 * self.near_side(), y), rows, {"k": col, "l": lip}, anchor=(len(rows[0]) // 2, 0))

    def finish(self, rim=None):
        sc = self.sc
        img = sc.finish(ink_depth=1.2)
        self.shade_skin(img)
        part = sc.part
        key_of = {v_: k for k, v_ in self.pid.items()}
        out = np.array(OUTLINE, dtype=np.uint8)

        def ok(x, y, only):
            if not (0 <= x < 64 and 0 <= y < 64) or img[y, x, 3] == 0:
                return False
            if only is None:
                return True
            return key_of.get(part[y, x]) in only and not np.array_equal(img[y, x, :3], out)

        for op in self.ops:
            if op[0] == "stamp":
                _, p, rows, pal, only, anchor = op
                only = (only,) if isinstance(only, str) else only
                X, Y = sc.pixel(p)
                ax, ay = anchor if anchor is not None else (len(rows[0]) // 2, len(rows) // 2)
                for j, r in enumerate(rows):
                    for i, ch in enumerate(r):
                        if ch in pal and ok(X - ax + i, Y - ay + j, only):
                            img[Y - ay + j, X - ax + i, :3] = pal[ch]
            else:
                _, a, b, col, only = op
                only = (only,) if isinstance(only, str) else only
                (x0, y0), (x1, y1) = sc.pixel(a), sc.pixel(b)
                n = max(abs(x1 - x0), abs(y1 - y0), 1)
                for i in range(n + 1):
                    x = int(round(x0 + (x1 - x0) * i / n)); y = int(round(y0 + (y1 - y0) * i / n))
                    if ok(x, y, only):
                        img[y, x, :3] = col
        if rim is not None:                       # neon rim light from the street on the right edge
            op_ = img[..., 3] > 0
            ink = op_ & np.all(img[..., :3] == out, -1)
            body = op_ & ~ink
            rr = np.zeros_like(op_)
            rr[:, :-2] = body[:, :-2] & ink[:, 1:-1] & ~op_[:, 2:]            # right edge
            up = np.zeros_like(op_)
            up[2:, 34:] = body[2:, 34:] & ink[1:-1, 34:] & ~op_[:-2, 34:]     # top edge, right half
            img[rr | up, :3] = rim
        return img


# ------------------------------------------------------------------ the eight
def vex():
    """Fixer: slick black hair with a pink streak, wraparound shades, dark suit with lapels, pink tie
    and pocket square, a smirk."""
    b = Bust(12.0)
    b.body((N(1), N(2), N(3), N(4)), shirt=(M(2), M(3)), collar=(N(1), N(3), N(4)))
    t = b.part("tie", (K(0), K(1), K(2)), "tie")
    U = b.up
    b.sc.quad(U((-0.6, -6.6, 2.95)), U((0.6, -6.6, 2.95)), U((0.9, -13.0, 3.1)), U((-0.9, -13.0, 3.1)), t)
    b.sc.sphere(U((0, -6.6, 2.95)), 0.75, t)                                        # the knot
    b.stamp(U((4.0, -9.6, 2.9)), ["kpk", "kKk"], {"k": N(0), "p": K(2), "K": K(1)}, only=("coat", "collar"))
    b.head()
    h = b.hair_cap((N(0), N(1), N(2)), up=0.95, back=-0.8)
    for yaw in (-60, -30, 0, 30, 60):                                   # slick back sweep
        b.sc.capsule(vdir(yaw, 35) * 3.0, vdir(yaw, 35) * 3.0 + np.array([0, 0.4, -2.4]), 0.9, 0.4, h)
    st = b.part("streak", (K(1), K(2)), "head")
    b.sc.capsule(vdir(25, 40) * 3.1, vdir(40, 20) * 3.1 + np.array([0, 0.2, -1.8]), 0.55, 0.35, st)
    b.strands(N(2), (-50, -25, 0, 50), top=75, low=40, r=3.6, dyaw=-12)
    pal = {"k": N(0), "d": N(1), "p": K(1), "g": K(3)}
    b.stamp(surf(0.0, 0.5), ["kkkkkkkkkkkkkkkkk",
                             "kdppddddkddppdddk",
                             "kddddddkkkddddddk",
                             ".kkkkkk...kkkkkk."], pal, anchor=(8, 1))
    b.stamp(surf(-1.5, 0.6), ["g"], pal)
    b.stamp(surf(0.9, 0.6), ["g"], pal)
    for sx in (1, -1):
        b.stamp(surf(sx * 1.35, 1.35), ["bbb.."] if sx > 0 else ["..bbb"], {"b": N(1)}, anchor=(2, 0))
    b.nose(y=-0.6)
    b.mouth("smirk", y=-1.85)
    return b.finish(K(2))


def mara():
    """Cyberdoc: grey slicked hair, a thin blue visor, a pink cyber eye glowing through it, a steel
    temple plate, blue coat with a light collar and an ID badge."""
    b = Bust(-10.0)
    b.body((B(0), B(1), B(2)), shirt=(N(2), N(3)), collar=(M(2), M(3), M(4)))
    U = b.up
    b.head()
    h = b.hair_cap((M(1), M(2), M(3)), up=0.95, back=-0.7)
    for yaw in (-50, -20, 10, 40):
        b.sc.capsule(vdir(yaw, 45) * 3.0, vdir(yaw, 45) * 3.0 + np.array([0, 0.2, -2.6]), 0.9, 0.4, h)
    b.strands(M(1), (-45, -15, 15, 45), top=62, low=38, r=3.65, dyaw=-6)
    b.eyes(iris=B(1), brow=M(1), mood="flat")
    pal = {"k": N(0), "v": B(1), "l": B(2), "m": M(1), "p": K(2), "q": K(3)}
    b.stamp(surf(0.0, 0.5), ["mkkkkkkkkkkkkkkkm",
                             "kvlvvvvvkvlvvvvvk",
                             ".kkkkkkk.kkkkkkk."], pal, anchor=(8, 1))
    b.stamp(surf(-1.25, 0.45), ["pp", "pp"], pal, anchor=(0, 0))       # the pink cyber eye
    b.stamp(surf(2.4, 0.6), ["m", "k", "m"], pal)                       # temple plate
    b.nose()
    b.mouth("flat", lip=W(3))
    bd = {"b": B(2), "k": N(0), "m": M(3)}
    b.stamp(U((-4.0, -10.0, 2.9)), ["kkkk", "kbmk", "kmmk", "kkkk"], bd, only=("coat",))   # ID badge
    return b.finish(B(2))


def brick():
    """Merchant: brown knit beanie with ribs, an orange cuff and a stitched "B" patch, orange scarf,
    brown jacket with a zip, stubble and a grin."""
    b = Bust(14.0)
    b.body((N(2), W(0), W(1)), shirt=(N(1), N(2)), open_v=False)
    U = b.up
    b.line(U((0.0, -7.0, 3.0)), U((0.0, -16.0, 3.0)), N(1), only="shirt")
    sc_ = b.part("scarf", (GA(0), GA(1), W(3)), "scarf")
    b.sc.capsule(U((-2.8, -5.4, 0.4)), U((2.8, -5.4, 0.4)), 1.7, 1.7, sc_)
    b.sc.capsule(U((2.0, -5.8, 2.2)), U((2.4, -10.5, 2.8)), 0.9, 0.8, sc_)
    b.line(U((-2.6, -5.0, 2.0)), U((2.6, -5.0, 2.0)), GA(0), only="scarf")
    b.head()
    bn = b.part("beanie", (N(1), W(0), W(1)), "hat")
    b.sc.sphere((0, 1.45, -0.3), 3.45, bn)
    b.sc.sphere((0, 4.5, -0.6), 0.9, bn)                                # pompom stub
    rim_ = b.part("brim", (GA(0), GA(1)), "brim")
    arc = [np.array([3.5 * math.sin(a), 1.05, 3.5 * math.cos(a) - 0.3]) for a in np.linspace(-1.75, 1.75, 9)]
    for p0, p1 in zip(arc[:-1], arc[1:]):                               # the folded cuff around the head
        b.sc.capsule(p0, p1, 0.8, 0.8, rim_)
    for yw in range(-80, 81, 20):                                       # knit ribs
        b.line(vdir(yw, 30) * 3.6 + np.array([0, 1.45, -0.3]), vdir(yw * 0.6, 75) * 3.6 + np.array([0, 1.45, -0.3]),
               N(1), "beanie")
    for k in range(-7, 8):
        b.stamp(surf(k * 0.45, 1.05, r=4.2), ["d"] if k % 2 else ["."], {"d": GA(0)}, only="brim")
    pal = {"k": N(0), "p": W(3), "b": N(1)}
    b.stamp(surf(-0.4, 2.75, r=3.6), ["kkkkk", "kpppk", "kpbpk", "kppbk", "kpbpk", "kpppk", "kkkkk"],
            pal, only=("beanie", "brim"))
    b.eyes(iris=N(1), brow=W(0), mood="calm", y=0.35)
    b.nose()
    b.mouth("smile", y=-1.9)
    stub = {"s": W(1)}
    for (x, y) in ((-1.4, -2.3), (-0.8, -2.6), (0.0, -2.75), (0.8, -2.6), (1.4, -2.3), (-0.4, -2.5), (0.6, -2.45),
                   (-1.8, -1.6), (1.8, -1.6), (-2.0, -1.0), (1.2, -2.9), (-1.0, -2.95)):
        b.stamp(surf(x, y), ["s"], stub)
    return b.finish(GA(1))


def rook():
    """Chrome Jackal lieutenant: a chrome lower jaw (grey metal, a specular streak, vent slits and
    bolts), a turned-up orange collar on a black leather jacket, spiked hair, a scar, red optics."""
    b = Bust(16.0)
    b.body((N(1), N(2), N(3)), shirt=(N(0), N(1)))
    U = b.up
    col = b.part("collar", (GA(0), GA(1)), "collar")
    for sx in (-1, 1):                                                  # turned-up collar wings
        b.sc.capsule(U((sx * 1.2, -3.4, -1.6)), U((sx * 3.4, -5.4, 1.0)), 0.9, 1.1, col)
        b.sc.capsule(U((sx * 3.4, -5.4, 1.0)), U((sx * 2.2, -7.4, 2.4)), 1.0, 0.7, col)
    b.line(U((-2.5, -7.2, 2.7)), U((-1.6, -14.0, 3.0)), GA(1), only="coat")      # orange piping
    b.line(U((2.5, -7.2, 2.7)), U((1.6, -14.0, 3.0)), GA(0), only="coat")
    b.line(U((0.9, -8.0, 2.9)), U((0.9, -14.0, 3.0)), M(1), only=("coat", "shirt"))  # zip
    b.head()
    h = b.hair_cap((N(0), N(1), N(2)), up=1.2, back=-0.9, r=3.3)
    for yaw in (-40, -10, 20, 50):                                       # short swept-back spikes
        d = vdir(yaw, 55)
        b.sc.capsule(d * 3.0, d * 3.0 + np.array([0, 1.2, -2.2]), 0.8, 0.3, h)
    jaw = b.part("jaw", (M(1), M(2), M(3), M(4)), "jaw")
    b.sc.capsule((0, -1.35, 0.8), (0, -2.95, 1.6), 2.8, 1.45, jaw)            # chrome jaw
    b.eyes(iris=AC(1), brow=N(0), mood="stern", sclera=W(3))
    b.nose(y=-0.45, nostril=SKIN[0])
    pal = {"k": N(0), "s": M(4), "d": M(1), "m": M(3)}
    b.line(surf(2.2, -1.3, r=3.6), surf(-1.6, -1.45, r=3.6), N(0), only="jaw")     # top seam of the plate
    b.line(surf(1.9, -1.75, r=3.7), surf(0.2, -1.8, r=3.7), M(4), only="jaw")      # specular streak
    b.stamp(surf(2.0, -2.2, r=3.7), ["s", "m"], pal, only="jaw")
    b.stamp(surf(0.1, -2.35, r=3.75), ["k.k.k.k", "m.m.m.m"], pal, only="jaw")    # vent slits
    for sx in (1, -1):
        b.stamp(surf(sx * 2.2, -1.9, r=3.6), ["k"], pal, only="jaw")              # bolts
    b.line(surf(-1.2, 1.95), surf(-1.8, -0.4), AC(0))                    # scar over the eye
    b.stamp(surf(-1.3, 1.65), ["l"], {"l": W(3)})
    return b.finish(GA(1))


def glitch():
    """Netrunner: pink fringe, goggles with blue lenses over the eyes, a temple jack with a cable,
    hoodie with the hood down and drawstrings, a lip stud and a grin."""
    b = Bust(-12.0)
    b.body((B(0), B(1), B(2)))
    hd = b.part("hood", (B(0), B(1), B(2)), "hood")
    U = b.up
    b.sc.capsule(U((-3.6, -4.6, -2.2)), U((3.6, -4.6, -2.2)), 2.2, 2.2, hd)          # hood down behind the neck
    for sx in (-1, 1):                                                  # drawstrings
        b.line(U((sx * 1.4, -6.6, 2.7)), U((sx * 1.6, -12.0, 2.9)), M(3), only="coat")
        b.stamp(U((sx * 1.6, -12.4, 2.95)), ["m"], {"m": M(2)}, only="coat")
    b.line(U((-3.6, -14.0, 2.9)), U((3.6, -14.0, 2.9)), B(0), only="coat")          # pocket seam
    b.head()
    b.hair_cap((K(0), K(1), K(2)), up=0.8, back=-0.6, r=3.4)
    h = b.pid["hair"]
    for yaw in (-50, -15, 20, 55):                                       # messy fringe
        d = vdir(yaw, 30)
        b.sc.capsule(d * 3.1, d * 3.1 + np.array([0.3, -1.4, 0.6]), 0.8, 0.3, h)
    b.strands(K(0), (-45, -10, 25, 60), top=78, low=35, r=3.55, dyaw=8)
    pal = {"k": N(0), "f": M(1), "l": B(1), "c": B(2), "h": M(3)}
    b.stamp(surf(0.0, 0.5), ["kfffffkkkfffffk",
                             "fkllcllkkkllcllkf",
                             "fkhllllkfkhllllkf",
                             ".kkkkkkk.kkkkkkk."], pal, anchor=(8, 1))
    b.nose(y=-0.7)
    b.mouth("smile", y=-1.95)
    b.stamp(surf(0.9, -2.15), ["c"], {"c": M(3)})                        # lip stud
    jk = {"k": N(0), "m": M(2), "p": K(3)}
    b.stamp(surf(2.95, -0.2, r=3.3), ["kmk", "mpm", "kmk"], jk)         # temple jack
    cb = b.part("cable", (K(2),), "cable", flat=0)
    for t in np.linspace(0, 1, 16):                                      # cable from the temple jack
        p = np.array([3.0 + t * 2.0, -0.4 - t * 8.0, 0.6 + t * 1.6])
        b.sc.line(p, p + np.array([0, -0.5, 0]), cb, bias=3.0)
    return b.finish(K(2))


def unit7():
    """Machine Division defector: white armour with segmented shoulder plates, a neck seal and a
    scratched red logo, buzz cut with a steel skull plate, a cyan optic eye and a cheek circuit."""
    b = Bust(10.0)
    b.body((M(2), M(3), M(4)), folds=False)
    U = b.up
    seal = b.part("seal", (N(1), N(2), N(3)), "seal")
    b.sc.capsule(U((-2.2, -5.2, 0.6)), U((2.2, -5.2, 0.6)), 1.4, 1.4, seal)          # neck seal
    pl = b.part("plate", (M(1), M(2), M(3), M(4)), "plate")
    for sx in (-1, 1):
        b.sc.sphere(U((sx * 6.6, -6.6, -0.2)), 2.9, pl)                     # shoulder plates
        b.line(U((sx * 4.6, -5.6, 2.0)), U((sx * 8.6, -7.2, 1.6)), N(2), only="plate")
        b.line(U((sx * 4.4, -6.8, 2.4)), U((sx * 8.4, -8.4, 2.0)), N(2), only="plate")
        b.line(U((sx * 2.6, -9.0, 2.8)), U((sx * 1.4, -14.0, 3.0)), M(1), only="coat")  # chest plate seams
    b.line(U((-3.0, -12.0, 2.9)), U((3.0, -12.0, 2.9)), M(1), only="coat")
    lg = {"r": AC(1), "d": AC(0), "k": N(2)}
    b.stamp(U((4.0, -9.6, 2.95)), [".r.", "rrr", "rkr", ".d."], lg, only=("coat",))
    b.line(U((4.8, -8.8, 2.95)), U((3.3, -10.9, 2.95)), N(2), only="coat")         # scratch through it
    b.head()
    b.hair_cap((M(0), M(1), M(2)), up=0.8, back=-0.5, r=3.28)
    b.eyes(iris=N(1), brow=M(0), mood="flat", hi=M(4))
    b.stamp(surf(-1.25, 0.45), ["cc", "cc"], {"c": B(2)}, anchor=(0, 0))   # the cyan optic
    b.nose()
    b.mouth("flat")
    cy = {"c": B(2)}
    b.stamp(surf(-1.9, -0.6), ["c.", "c.", "cc", ".c"], cy)              # cheek circuit
    b.stamp(surf(1.4, 2.4, r=3.35), ["kkkk", "kmmk", "kmck"], {"k": N(1), "m": M(3), "c": B(2)}, only="hair")
    return b.finish(B(2))


def han():
    """Old Han, the ramen cook: grey hair, a towel headband with a red dot, a bushy moustache and
    brows, crow's feet, a white apron over a dark shirt."""
    b = Bust(14.0, skin=SKIN_PALE)
    b.body((N(2), N(3), N(4)), shirt=(N(1), N(2)))
    U = b.up
    ap = b.part("apron", (M(2), M(3), M(4)), "apron")
    for sx in (-1, 1):                                                  # apron straps and bib
        b.sc.capsule(U((sx * 2.8, -6.6, 2.4)), U((sx * 2.6, -12.0, 2.9)), 0.7, 0.7, ap)
    b.sc.quad(U((-3.2, -11.0, 3.0)), U((3.2, -11.0, 3.0)), U((3.4, -17, 3.1)), U((-3.4, -17, 3.1)), ap)
    b.line(U((-2.6, -13.0, 3.15)), U((2.6, -13.0, 3.15)), M(2), only="apron")   # bib pocket
    b.head()
    b.hair_cap((M(1), M(2), M(3)), up=0.4, back=-0.9, r=3.3)
    b.strands(M(1), (-60, -30, 30, 60), top=60, low=20, r=3.45, dyaw=0)
    hb = b.part("band", (M(2), M(3), M(4)), "band")
    b.sc.capsule((-3.3, 1.55, 0.5), (3.3, 1.55, 0.5), 0.8, 0.8, hb)
    b.sc.capsule((-1.2, 1.65, 3.0), (1.2, 1.65, 3.0), 0.75, 0.75, hb)
    b.line(surf(-2.6, 1.3, r=3.9), surf(2.6, 1.3, r=3.9), M(2), only="band")     # towel fold
    b.eyes(iris=N(1), brow=M(3), mood="up", sclera=M(3), hi=M(4), y=0.3)
    b.nose()
    b.stamp(surf(0.1, -1.5), [".mmmmmm.", "mmMMMMmm", "mm....mm", "m......m"], {"m": M(2), "M": M(3)},
            anchor=(4, 0))                                               # moustache
    b.stamp(surf(0.1, -2.2), [".kk."], {"k": W(1)})
    for sx in (1, -1):                                                  # crow's feet
        b.stamp(surf(sx * 2.4, 0.35), ["k", ".", "k"], {"k": W(1)})
    b.stamp(surf(0.0, 1.65, r=3.95), ["rr"], {"r": AC(1)}, only="band")
    return b.finish(W(3))


def moth():
    """Black-market dealer: a deep hood, the face in its shadow behind a cracked half-mask with
    breathing slits, two glowing pink eyes; a moth-wing cloak with veins and eye spots."""
    shadow_skin = (N(1), N(2), W(0))
    b = Bust(-8.0, skin=shadow_skin)
    cl = b.part("cloak", (N(1), N(2), N(3)), "cloak")
    U = b.up
    b.sc.capsule(U((-7.0, -7.0, -0.6)), U((7.0, -7.0, -0.6)), 3.1, 3.1, cl)
    b.sc.box(U((0, -12.5, -0.2)), (np.array([1.0, 0, 0]), np.array([0, 1.0, 0]), np.array([0, 0, 1.0])),
             (8.4, 5.4, 2.9), cl)
    for sx in (-1, 1):                                                  # wing veins and eye spots
        b.line(U((sx * 1.0, -6.6, 2.8)), U((sx * 8.0, -8.6, 2.4)), K(0), only="cloak")
        b.line(U((sx * 1.0, -7.6, 3.0)), U((sx * 7.4, -13.6, 2.8)), K(0), only="cloak")
        b.line(U((sx * 1.0, -8.6, 3.0)), U((sx * 3.4, -15.0, 2.8)), K(0), only="cloak")
        b.stamp(U((sx * 5.2, -11.2, 3.0)), [".ppp.", "pwwwp", "pwkwp", "pwwwp", ".ppp."],
                {"p": K(1), "w": W(3), "k": N(0)}, only="cloak")
    b.line(U((0, -6.0, 3.0)), U((0, -17.0, 3.0)), N(0), only="cloak")             # cloak opening
    b.head(neck=False)
    hood = b.part("hood", (N(1), N(2), N(3)), "hood")
    b.sc.sphere((0, 0.7, -1.4), 4.3, hood)
    b.sc.capsule((-3.9, 2.6, 1.4), (3.9, 2.6, 1.4), 1.3, 1.3, hood)       # hood brim over the brow
    for sx in (-1, 1):
        b.sc.capsule((sx * 3.8, 2.4, 1.6), (sx * 3.6, -3.4, 1.8), 1.2, 1.4, hood)
    b.line(surf(-3.4, 2.0, r=5.0), surf(3.4, 2.0, r=5.0), K(0), only="hood")       # hood hem stitching
    mask = {"m": M(2), "M": M(3), "d": M(0), "k": N(0), "g": K(3), "p": K(2), "q": K(1)}
    # glowing eyes in slanted slits, a faint pink glow on the skin around them
    b.stamp(surf(0.0, 0.5), ["qq.......qq",
                             "kgpk...kpgk",
                             ".qq.....qq."], mask, anchor=(5, 1), only=("skin",))
    b.stamp(surf(0.0, 0.5), [".gp.....pg."], mask, anchor=(5, 0))
    # the half-mask: a grey plate over the nose and mouth with breathing slits and a crack
    b.stamp(surf(0.0, -0.4), ["...dMMMMd...",
                              "..dMmmmmmd..",
                              ".dMmmmmmmmd.",
                              "dmmkmmmmkmmd",
                              "dmmmmkkmmmmd",
                              ".dmkmmmmkmd.",
                              "..dmkmmkmd..",
                              "...dddddd..."], mask, anchor=(6, 0), only=("skin",))
    b.line(surf(-0.6, -0.5), surf(-1.1, -1.6), N(0), only="skin")             # crack
    b.stamp(surf(-0.9, -1.2), ["g"], mask, only="skin")
    return b.finish(K(1))


PORTRAITS = {"vex": vex, "rook": rook, "glitch": glitch, "unit7": unit7, "han": han,
             "mara": mara, "brick": brick, "moth": moth}


def build():
    return {"portrait_" + n: fn() for n, fn in PORTRAITS.items()}
