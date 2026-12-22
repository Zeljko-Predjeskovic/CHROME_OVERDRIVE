"""Drawing kit for the prop group: isometric boxes painted in face coordinates, cylinders,
neon tubes (core + tube + glow) and a small polyline glyph set (invented / decorative only)."""
import math
import numpy as np
from tools.pixgen.draw import Canvas
from tools.pixgen.palette import P


def C(name):
    return P[name]


class Box:
    """Isometric box seen from SE/above (2:1). (x, y) = front-bottom vertex in continuous screen
    coordinates; a = extent along the left (SW-facing) face in iso units (2 px wide per unit),
    b = extent along the right face, h = height in px.
    Face coordinates handed to painters:
      left/right: U = 0..2a (or 2b) px from the front edge outwards, V = 0..h px from the bottom up
      top:        S = 0..a along the left edge, T = 0..b along the right edge (iso units)."""

    def __init__(self, x, y, a, b, h):
        self.x, self.y, self.a, self.b, self.h = x, y, a, b, h

    def L(self, U, V):
        return (self.x - U, self.y - U / 2.0 - V)

    def R(self, U, V):
        return (self.x + U, self.y - U / 2.0 - V)

    def T(self, S, Tt):
        return (self.x - 2 * S + 2 * Tt, self.y - self.h - S - Tt)

    def bbox(self):
        a, b, h = self.a, self.b, self.h
        return (int(self.x - 2 * a) - 1, int(self.y - h - a - b) - 1, int(self.x + 2 * b) + 1, int(self.y) + 1)

    def paint(self, c, face, fn):
        """Call fn(U, V) (or fn(S, T) for the top) for every pixel centre inside the face and set the
        returned colour (None = leave)."""
        x0, y0, x1, y1 = self.bbox()
        for py in range(max(0, y0), min(c.h, y1 + 1)):
            for px in range(max(0, x0), min(c.w, x1 + 1)):
                cx, cy = px + 0.5, py + 0.5
                if face == "left":
                    U = self.x - cx
                    V = self.y - U / 2.0 - cy
                    ok = 0 <= U < 2 * self.a and 0 <= V < self.h
                    args = (U, V)
                elif face == "right":
                    U = cx - self.x
                    V = self.y - U / 2.0 - cy
                    ok = 0 <= U < 2 * self.b and 0 <= V < self.h
                    args = (U, V)
                else:
                    dx, dy = cx - self.x, cy - (self.y - self.h)
                    Tt = (dx / 2.0 - dy) / 2.0
                    S = (-dy - dx / 2.0) / 2.0
                    ok = 0 <= S < self.a and 0 <= Tt < self.b
                    args = (S, Tt)
                if ok:
                    col = fn(*args)
                    if col is not None:
                        c.px(px, py, col)

    def solid(self, c, top, left, right):
        self.paint(c, "left", lambda U, V: left)
        self.paint(c, "right", lambda U, V: right)
        self.paint(c, "top", lambda S, T: top)


def cylinder(c, cx, bottom, rx, h, ramp, top_ramp=None, ry=None):
    """Upright cylinder, ramp = [dark, mid, light, highlight]; light from top-left.
    bottom = y of the lowest body pixel row's ellipse centre."""
    ry = ry or max(2, rx // 2)
    top_ramp = top_ramp or ramp
    for x in range(int(cx - rx), int(cx + rx) + 1):
        t = (x - cx) / float(rx)          # -1 left .. 1 right
        if abs(t) > 1:
            continue
        dy = ry * math.sqrt(max(0.0, 1 - t * t))
        col = ramp[3] if -0.6 < t < -0.35 else ramp[2] if t < -0.1 else ramp[1] if t < 0.55 else ramp[0]
        for y in range(int(round(bottom - h)), int(round(bottom + dy)) + 1):
            c.px(x, y, col)
    c.ellipse(cx, bottom - h, rx, ry, top_ramp[1])
    c.ellipse(cx - 1, bottom - h, rx - 2, max(1, ry - 1), top_ramp[2])


# ---------------------------------------------------------------- neon
RAMPS = {
    "pink": dict(core=P["pink3"], tube=P["pink2"], glow=P["pink0"], off_core=P["pink1"], off_tube=P["pink0"]),
    "blue": dict(core=P["blue2"], tube=P["blue1"], glow=P["blue0"], off_core=P["blue1"], off_tube=P["blue0"]),
}


def _dil4(m):
    n = m.copy()
    n[1:] |= m[:-1]; n[:-1] |= m[1:]; n[:, 1:] |= m[:, :-1]; n[:, :-1] |= m[:, 1:]
    return n


def _dil8(m):
    n = _dil4(m)
    n[1:, 1:] |= m[:-1, :-1]; n[1:, :-1] |= m[:-1, 1:]; n[:-1, 1:] |= m[1:, :-1]; n[:-1, :-1] |= m[1:, 1:]
    return n


class Tubes:
    """Collects neon strokes per colour ramp as 1-px core masks."""

    def __init__(self, w, h):
        self.w, self.h = w, h
        self.masks = {}

    def _canvas(self, ramp):
        if ramp not in self.masks:
            self.masks[ramp] = Canvas(self.w, self.h)
        return self.masks[ramp]

    def poly(self, pts, ramp="pink", closed=False, ox=0, oy=0):
        cv = self._canvas(ramp)
        pts = [(p[0] + ox, p[1] + oy) for p in pts]
        n = len(pts) if closed else len(pts) - 1
        for i in range(n):
            (x0, y0), (x1, y1) = pts[i], pts[(i + 1) % len(pts)]
            cv.line(x0, y0, x1, y1, (255, 255, 255))

    def arc(self, cx, cy, r, a0, a1, ramp="pink", ry=None, steps=None):
        ry = ry or r
        steps = steps or max(8, int(abs(a1 - a0) / 360.0 * 6 * r))
        pts = [(cx + r * math.cos(math.radians(a0 + (a1 - a0) * i / steps)),
                cy + ry * math.sin(math.radians(a0 + (a1 - a0) * i / steps))) for i in range(steps + 1)]
        self.poly(pts, ramp)

    def render(self, c, on, housing):
        """Draw onto canvas c. housing = bool mask where glow may spill (sign panel)."""
        for ramp, cv in self.masks.items():
            r = RAMPS[ramp]
            core = cv.a[..., 3] > 0
            tube = _dil4(core) & ~core
            if on:
                glow = _dil8(core | tube) & ~(core | tube) & housing
                for m, col in ((glow, r["glow"]), (tube, r["tube"]), (core, r["core"])):
                    c.a[m, :3] = col; c.a[m, 3] = 255
            else:
                for m, col in ((tube, r["off_tube"]), (core, r["off_core"])):
                    c.a[m, :3] = col; c.a[m, 3] = 255


# ---------------------------------------------------------------- glyphs (polylines, invented)
def glyph_ra(t, x, y, ramp):          # katakana-like "ra" (decorative)
    t.poly([(1, 0), (6, 0)], ramp, ox=x, oy=y)
    t.poly([(0, 4), (7, 4), (7, 8), (5, 11), (2, 13)], ramp, ox=x, oy=y)


def glyph_bar(t, x, y, ramp):         # long vowel dash
    t.poly([(0, 7), (7, 7)], ramp, ox=x, oy=y)


def glyph_me(t, x, y, ramp):
    t.poly([(7, 0), (5, 6), (0, 13)], ramp, ox=x, oy=y)
    t.poly([(1, 4), (4, 7), (7, 12)], ramp, ox=x, oy=y)


def glyph_n(t, x, y, ramp):
    t.poly([(0, 1), (2, 4)], ramp, ox=x, oy=y)
    t.poly([(0, 13), (4, 11), (7, 7), (8, 3)], ramp, ox=x, oy=y)


def glyph_k1(t, x, y, ramp):          # invented kanji-like glyph, 18x18
    t.poly([(0, 1), (6, 1), (6, 8), (0, 8), (0, 16), (7, 16)], ramp, ox=x, oy=y)
    t.poly([(12, 0), (10, 5)], ramp, ox=x, oy=y)
    t.poly([(11, 5), (17, 5), (15, 11), (10, 17)], ramp, ox=x, oy=y)
    t.poly([(12, 10), (17, 17)], ramp, ox=x, oy=y)


def glyph_k2(t, x, y, ramp):
    t.poly([(6, 1), (17, 1)], ramp, ox=x, oy=y)
    t.poly([(6, 6), (17, 6)], ramp, ox=x, oy=y)
    t.poly([(11, 0), (11, 10)], ramp, ox=x, oy=y)
    t.poly([(7, 10), (16, 10), (16, 13), (7, 13), (7, 10)], ramp, ox=x, oy=y)
    t.poly([(0, 1), (2, 3)], ramp, ox=x, oy=y)
    t.poly([(0, 7), (3, 7), (3, 14), (1, 17), (17, 17)], ramp, ox=x, oy=y)


def glyph_k3(t, x, y, ramp):          # invented, 24x24 ("medicine"-looking block, decorative)
    t.poly([(0, 3), (23, 3)], ramp, ox=x, oy=y)
    t.poly([(7, 0), (7, 6)], ramp, ox=x, oy=y)
    t.poly([(16, 0), (16, 6)], ramp, ox=x, oy=y)
    t.poly([(4, 9), (19, 9), (19, 13), (4, 13), (4, 9)], ramp, ox=x, oy=y)
    t.poly([(0, 17), (23, 17)], ramp, ox=x, oy=y)
    t.poly([(12, 13), (12, 23)], ramp, ox=x, oy=y)
    t.poly([(10, 19), (4, 23)], ramp, ox=x, oy=y)
    t.poly([(14, 19), (20, 23)], ramp, ox=x, oy=y)


def letter(t, ch, x, y, ramp):         # 9x14 latin capitals for invented words
    L = {
        "B": [[(0, 0), (0, 14)], [(0, 0), (5, 0), (7, 2), (7, 5), (5, 7), (0, 7)],
              [(0, 7), (6, 7), (8, 9), (8, 12), (6, 14), (0, 14)]],
        "A": [[(0, 14), (4, 0), (8, 14)], [(2, 9), (6, 9)]],
        "R": [[(0, 14), (0, 0), (6, 0), (8, 2), (8, 5), (6, 7), (0, 7)], [(4, 7), (8, 14)]],
    }
    for s in L[ch]:
        t.poly(s, ramp, ox=x, oy=y)


# ---------------------------------------------------------------- misc
def rivet(c, x, y, light, dark):
    c.px(x, y, light); c.px(x, y + 1, dark)


def bottom_row(c):
    ys = np.nonzero(c.a[..., 3])[0]
    return ys.max() if len(ys) else -1
