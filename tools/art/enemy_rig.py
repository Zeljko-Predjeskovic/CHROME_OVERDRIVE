"""Parametric 3D stick-and-volume rig for the enemy sprites.

A pose is given in the body's LOCAL space (x = body right, y = up, z = forward, units = pixels at
final size). The rig solves arms and legs with 2-bone IK, builds volumes (capsules, spheres, convex
hulls, textured quads), projects them for one of the 5 screen directions of the isometric camera,
and rasterises them with per-part 3-tone shading (light from top-left, A5), a neon rim on the
screen-right edge, inner outlines between overlapping parts and a 1-px dark navy outline.
Because every frame and direction is drawn from the same skeleton, proportions stay consistent."""
import math
import numpy as np
from tools.pixgen.palette import P, OUTLINE

# facing vectors on the ground plane, (screen X, depth D toward the viewer)
FACING = {
    "s": (0.0, 1.0), "se": (0.7071, 0.7071), "e": (1.0, 0.0),
    "ne": (0.7071, -0.7071), "n": (0.0, -1.0),
}
DEPTH_K = 0.42          # how much depth toward the viewer moves a point down-screen


def v(*a): return np.array(a, dtype=float)
def norm(a):
    n = np.linalg.norm(a); return a / n if n > 1e-9 else a


def rot_x(p, deg):      # pitch: +deg leans forward (y toward +z)
    a = math.radians(deg); c, s = math.cos(a), math.sin(a)
    return v(p[0], p[1] * c - p[2] * s, p[1] * s + p[2] * c)


def rot_y(p, deg):      # yaw: +deg turns the front toward body-right
    a = math.radians(deg); c, s = math.cos(a), math.sin(a)
    return v(p[0] * c + p[2] * s, p[1], -p[0] * s + p[2] * c)


def rot_z(p, deg):      # roll: +deg tilts the top toward body-right
    a = math.radians(deg); c, s = math.cos(a), math.sin(a)
    return v(p[0] * c + p[1] * s, -p[0] * s + p[1] * c, p[2])


def ik2(a, t, l1, l2, pole):
    """Middle joint of a 2-bone chain from a toward target t, bending toward pole."""
    d = t - a; dist = np.linalg.norm(d)
    dist = min(max(dist, abs(l1 - l2) + 0.01), l1 + l2 - 0.01)
    dn = norm(d)
    x = (l1 * l1 - l2 * l2 + dist * dist) / (2 * dist)
    h = math.sqrt(max(l1 * l1 - x * x, 0.0))
    pn = norm(pole - dn * np.dot(pole, dn))
    return a + dn * x + pn * h


class Mat:
    """A material: 3-tone ramp, optional neon rim on the screen-right edge, optional selout colour."""
    def __init__(self, dark, mid, light, rim=None, sel=None, flat=False):
        self.dark, self.mid, self.light, self.rim = dark, mid, light, rim
        self.sel = sel if sel is not None else P["night1"]
        self.flat = flat


class Part:
    def __init__(self, kind, mat, depth, group, data, sel=True):
        self.kind, self.mat, self.depth, self.group, self.data, self.sel = kind, mat, depth, group, data, sel


class Scene:
    """Collects volumes in local space for one direction and rasterises them."""
    def __init__(self, direction, w=64, h=64, origin=(32.5, 58.0), scale=1.0):
        self.dir = direction
        fx, fd = FACING[direction]
        self.f = (fx, fd)
        self.r = (-fd, fx)          # body right on the ground plane
        self.w, self.h = w, h
        self.ox, self.oy = origin
        self.scale = scale
        self.parts = []
        self.decals = []
        self.yy, self.xx = np.mgrid[0:h, 0:w].astype(float)

    # ---- projection -------------------------------------------------------------------------
    def ground(self, p):
        X = p[0] * self.r[0] + p[2] * self.f[0]
        D = p[0] * self.r[1] + p[2] * self.f[1]
        return X, D

    def proj(self, p):
        X, D = self.ground(p)
        s = self.scale
        return (self.ox + X * s, self.oy - p[1] * s + D * DEPTH_K * s, D)

    def facing_amount(self, n):
        """>0 when a local normal points toward the viewer (the camera looks from +D and above)."""
        X, D = self.ground(n)
        return D * 0.8 + n[1] * 0.45

    # ---- volumes ----------------------------------------------------------------------------
    def capsule(self, a, b, r, mat, group, bias=0.0, r2=None, sel=True):
        pa, pb = self.proj(a), self.proj(b)
        self.parts.append(Part("cap", mat, (pa[2] + pb[2]) / 2 + bias, group,
                               (pa[:2], pb[:2], r * self.scale, (r2 if r2 is not None else r) * self.scale), sel))

    def sphere(self, c, r, mat, group, bias=0.0, ry=None, sel=True):
        pc = self.proj(c)
        self.parts.append(Part("sph", mat, pc[2] + bias, group,
                               (pc[:2], r * self.scale, (ry if ry else r) * self.scale), sel))

    def hull(self, pts, mat, group, bias=0.0, sel=True):
        pp = [self.proj(p) for p in pts]
        d = sum(p[2] for p in pp) / len(pp)
        self.parts.append(Part("hull", mat, d + bias, group, [p[:2] for p in pp], sel))

    def poly(self, pts, mat, group, bias=0.0, sel=True):
        """Planar (possibly concave) polygon given in local space."""
        pp = [self.proj(p) for p in pts]
        d = sum(p[2] for p in pp) / len(pp)
        self.parts.append(Part("poly", mat, d + bias, group, [p[:2] for p in pp], sel))

    def box(self, c, half, rot, mat, group, bias=0.0, sel=True):
        """Oriented box: centre c, half sizes (hx, hy, hz), rot = function applied to offsets."""
        pts = []
        for sx in (-1, 1):
            for sy in (-1, 1):
                for sz in (-1, 1):
                    pts.append(c + rot(v(sx * half[0], sy * half[1], sz * half[2])))
        self.hull(pts, mat, group, bias, sel)

    def decal(self, p, normal, col, group=None, size=1, min_face=0.05, dx=0, need=None):
        """A pixel feature on a surface, drawn only when the surface faces the viewer and the pixel
        belongs to the given group (so it never shows through an occluding part)."""
        if self.facing_amount(normal) < min_face:
            return
        x, y, _ = self.proj(p)
        self.decals.append((x + dx, y, col, group if need is None else need, size))

    def line(self, a, b, col, group=None, normal=None, min_face=0.05):
        """1-px line feature (blade edges, seams) drawn on top of a part group."""
        if normal is not None and self.facing_amount(normal) < min_face:
            return
        pa, pb = self.proj(a), self.proj(b)
        self.decals.append(("line", pa[:2], pb[:2], col, group))

    # ---- raster -----------------------------------------------------------------------------
    def _mask(self, part):
        xx, yy = self.xx + 0.5, self.yy + 0.5
        k = part.kind
        if k == "cap":
            (ax, ay), (bx, by), ra, rb = part.data
            dx, dy = bx - ax, by - ay
            L2 = dx * dx + dy * dy
            if L2 < 1e-9:
                t = np.zeros_like(xx)
            else:
                t = np.clip(((xx - ax) * dx + (yy - ay) * dy) / L2, 0, 1)
            px, py = ax + t * dx, ay + t * dy
            r = ra + (rb - ra) * t
            return (xx - px) ** 2 + (yy - py) ** 2 <= r * r + 0.15
        if k == "sph":
            (cx, cy), rx, ry = part.data
            return ((xx - cx) / rx) ** 2 + ((yy - cy) / ry) ** 2 <= 1.0 + 0.08
        if k == "hull":
            pts = _convex_hull(part.data)
            return _poly_mask(pts, self.xx, self.yy)
        if k == "poly":
            return _poly_mask(part.data, self.xx, self.yy)
        raise ValueError(k)

    def render(self):
        h, w = self.h, self.w
        img = np.zeros((h, w, 4), dtype=np.uint8)
        ids = np.full((h, w), -1, dtype=np.int32)
        order = sorted(range(len(self.parts)), key=lambda i: self.parts[i].depth)
        rank = {}
        groups = {}
        for n, i in enumerate(order):
            part = self.parts[i]
            m = self._mask(part)
            if not m.any():
                continue
            shade = _shade(m, part.mat)
            img[m, :3] = shade[m]
            img[m, 3] = 255
            ids[m] = n
            rank[n] = part
        # inner outline: a pixel of a farther part next to a nearer part of another group
        gnames = sorted({p.group for p in rank.values()})
        gix = np.full((h, w), -1, dtype=np.int32)
        selok = np.zeros((h, w), dtype=bool)
        selcol = np.zeros((h, w, 3), dtype=np.uint8)
        for n, part in rank.items():
            mm = ids == n
            gix[mm] = gnames.index(part.group); selok[mm] = part.sel; selcol[mm] = part.mat.sel
        sel = np.zeros((h, w), dtype=bool)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            b = np.full((h, w), -1, dtype=np.int32); bg = np.full((h, w), -1, dtype=np.int32)
            bs = np.zeros((h, w), dtype=bool)
            ys = slice(max(dy, 0), h + min(dy, 0)); yd = slice(max(-dy, 0), h + min(-dy, 0))
            xs = slice(max(dx, 0), w + min(dx, 0)); xd = slice(max(-dx, 0), w + min(-dx, 0))
            b[yd, xd] = ids[ys, xs]; bg[yd, xd] = gix[ys, xs]; bs[yd, xd] = selok[ys, xs]
            sel |= (ids >= 0) & (b > ids) & (bg != gix) & bs & selok
        img[sel, :3] = selcol[sel]
        # decals
        gid = np.array(gnames + [""], dtype=object)[gix]
        for d in self.decals:
            if d[0] == "line":
                _, a, b, col, group = d
                for (x, y) in _line_pts(a, b):
                    if 0 <= x < w and 0 <= y < h and img[y, x, 3] and (group is None or gid[y, x] == group):
                        img[y, x, :3] = col
                continue
            x, y, col, group, size = d
            for oy in range(size):
                for ox in range(size):
                    xi, yi = int(math.floor(x + ox)), int(math.floor(y + oy))
                    if 0 <= xi < w and 0 <= yi < h and img[yi, xi, 3] and (group is None or gid[yi, xi] == group):
                        img[yi, xi, :3] = col
        self.ids, self.gid = ids, gid
        return img


def _line_pts(a, b):
    x0, y0 = int(math.floor(a[0])), int(math.floor(a[1]))
    x1, y1 = int(math.floor(b[0])), int(math.floor(b[1]))
    dx, dy = abs(x1 - x0), -abs(y1 - y0)
    sx, sy = (1 if x0 < x1 else -1), (1 if y0 < y1 else -1)
    err = dx + dy; out = []
    while True:
        out.append((x0, y0))
        if x0 == x1 and y0 == y1:
            return out
        e2 = 2 * err
        if e2 >= dy: err += dy; x0 += sx
        if e2 <= dx: err += dx; y0 += sy


def _shade(m, mat):
    """3-tone shading of one part mask: light on the top/left edge, dark on the bottom/right
    (2 px for wide parts), neon rim on the right edge if the material has one."""
    h, w = m.shape
    out = np.zeros((h, w, 3), dtype=np.uint8)
    out[:] = mat.mid
    if mat.flat:
        return out
    def sh(dy, dx):
        s = np.zeros_like(m)
        ys = slice(max(dy, 0), h + min(dy, 0)); yd = slice(max(-dy, 0), h + min(-dy, 0))
        xs = slice(max(dx, 0), w + min(dx, 0)); xd = slice(max(-dx, 0), w + min(-dx, 0))
        s[yd, xd] = m[ys, xs]
        return s
    up, left, down, right = sh(-1, 0), sh(0, -1), sh(1, 0), sh(0, 1)
    right2, down2 = sh(0, 2), sh(2, 0)
    width = m.sum(1, keepdims=True)
    lit = m & (~up | ~left)
    dark = m & (~down | ~right)
    wide = (width >= 7)
    dark |= m & wide & (~right2 | ~down2)
    lit &= ~(m & ~left & ~right)                  # 1-px wide columns stay mid
    out[dark] = mat.dark
    out[lit & ~dark] = mat.light
    if mat.rim is not None:
        out[m & ~right & up & down] = mat.rim
    return out


def _convex_hull(pts):
    pts = sorted(set((round(p[0], 3), round(p[1], 3)) for p in pts))
    if len(pts) < 3:
        return pts
    def cross(o, a, b): return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    lo, hi = [], []
    for p in pts:
        while len(lo) >= 2 and cross(lo[-2], lo[-1], p) <= 0: lo.pop()
        lo.append(p)
    for p in reversed(pts):
        while len(hi) >= 2 and cross(hi[-2], hi[-1], p) <= 0: hi.pop()
        hi.append(p)
    return lo[:-1] + hi[:-1]


def _poly_mask(pts, xx, yy):
    """Even-odd fill sampled at pixel centres (pixel (x, y) covers [x, x+1) so centre = +0.5)."""
    cx, cy = xx + 0.5, yy + 0.5
    inside = np.zeros(xx.shape, dtype=bool)
    n = len(pts)
    if n < 3:
        return inside
    for i in range(n):
        (x0, y0), (x1, y1) = pts[i], pts[(i + 1) % n]
        if y0 == y1:
            continue
        cond = ((y0 <= cy) & (cy < y1)) | ((y1 <= cy) & (cy < y0))
        xi = x0 + (cy - y0) * (x1 - x0) / (y1 - y0)
        inside ^= cond & (cx < xi)
    return inside
