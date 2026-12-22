"""A tiny 3D figure rig for the big 128 x 128 sprites (miniboss, boss).

Figures are built from a few solid primitives (ellipsoids, boxes, tapered capsules) attached to a
skeleton that is posed per frame with simple inverse kinematics. Every primitive is ray-cast
orthographically through the isometric sprite camera, so all frames and directions keep the same
proportions. Shading is banded (2-4 palette tones per material, light from the top left, A5), with a
cast-shadow pass, selective inner lines at depth jumps, a neon rim on the right side, clean-up of
single stray pixels and finally the 1-pixel dark navy outline.

Model space: X = the figure's left, Y = up, Z = forward (the way the figure faces), 1 unit = 1 pixel.
"""
import math
import numpy as np
from tools.pixgen.draw import Canvas
from tools.pixgen.palette import OUTLINE

CELL = 128
CX, BASE = 64, 116          # root (ground under the pelvis) -> column 64, row 116
TILT = 24.0                 # camera looks down a little, like the isometric game camera
YAW = {"s": 0.0, "se": 45.0, "e": 90.0, "ne": 135.0, "n": 180.0}
LIGHT = np.array([-0.55, 0.62, 0.56]); LIGHT /= np.linalg.norm(LIGHT)


# ---------------------------------------------------------------- small vector helpers
def v3(*a):
    return np.array(a[0] if len(a) == 1 else a, dtype=float)

def norm(v):
    n = np.linalg.norm(v)
    return v / n if n > 1e-9 else v

def rx(a):
    c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
    return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])   # +a tips +Y towards +Z (lean forward)

def ry(a):
    c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
    return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])   # +a turns +Z towards +X (to the figure's left)

def rz(a):
    c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])   # +a tips +Y towards -X

def frame_from(axis_y, hint_z):
    """Rotation whose local Y is axis_y and whose local Z points as close to hint_z as possible."""
    y = norm(axis_y)
    z = hint_z - np.dot(hint_z, y) * y
    if np.linalg.norm(z) < 1e-6:
        z = np.array([0.0, 0.0, 1.0]) - y[2] * y
        if np.linalg.norm(z) < 1e-6:
            z = np.array([1.0, 0.0, 0.0])
    z = norm(z)
    x = np.cross(y, z)
    return np.column_stack([x, y, z])

def view_matrix(d):
    yaw = YAW[d]
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    # yaw: forward (+Z) goes to screen right for 'e'; x_view = X cos + Z sin, z1 = -X sin + Z cos
    Y = np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])
    t = math.radians(TILT)
    T = np.array([[1, 0, 0], [0, math.cos(t), -math.sin(t)], [0, math.sin(t), math.cos(t)]])
    return T @ Y

def ik(root, target, l1, l2, pole):
    """Two-bone IK: returns (joint, end) with the joint bent towards the pole direction."""
    d = target - root
    dist = np.linalg.norm(d)
    dist = min(max(dist, abs(l1 - l2) + 0.01), (l1 + l2) * 0.999)
    u = norm(d)
    end = root + u * dist
    a = (l1 * l1 - l2 * l2 + dist * dist) / (2 * dist)
    h = math.sqrt(max(l1 * l1 - a * a, 0.0))
    p = pole - np.dot(pole, u) * u
    p = norm(p) if np.linalg.norm(p) > 1e-6 else norm(np.cross(u, [1, 0, 0]))
    return root + u * a + p * h, end


# ---------------------------------------------------------------- pose interpolation
def lerp(a, b, t):
    if isinstance(a, dict):
        out = {}
        for k in set(a) | set(b):
            if k in a and k in b:
                out[k] = lerp(a[k], b[k], t)
            else:
                out[k] = a[k] if (k in a and t < 0.5) or k not in b else b[k]
        return out
    if isinstance(a, (tuple, list, np.ndarray)):
        return tuple(lerp(x, y, t) for x, y in zip(a, b))
    if isinstance(a, (int, float)) and isinstance(b, (int, float)) and not isinstance(a, bool):
        return a + (b - a) * t
    return a if t < 0.5 else b

def merged(base, *over):
    out = dict(base)
    for o in over:
        for k, v in o.items():
            out[k] = v
    return out


# ---------------------------------------------------------------- materials
class Mat:
    """ramp: palette colours dark -> light; th: lambert thresholds between the tones."""
    def __init__(self, ramp, th=None, rim=None, emissive=False, line=None):
        self.ramp = list(ramp)
        n = len(self.ramp)
        if th is None:
            th = {1: [], 2: [0.18], 3: [0.02, 0.52], 4: [-0.12, 0.3, 0.74]}[n]
        self.th = list(th)
        self.rim = rim
        self.emissive = emissive
        self.line = line


class Palette:
    def __init__(self, mats):
        self.names = list(mats)
        self.mats = [mats[k] for k in self.names]
        self.id = {k: i for i, k in enumerate(self.names)}

    def __getitem__(self, k):
        return self.id[k]


# ---------------------------------------------------------------- primitives (model space)
class Prim:
    def __init__(self, kind, mat, **kw):
        self.kind, self.mat = kind, mat           # mat: material name or painter(q, pal) -> ids
        self.__dict__.update(kw)

def ellipsoid(c, r, mat, R=None, **kw):
    return Prim("ell", mat, c=v3(c), r=v3(r), R=np.eye(3) if R is None else R, **kw)

def box(c, h, mat, R=None, **kw):
    return Prim("box", mat, c=v3(c), h=v3(h), R=np.eye(3) if R is None else R, **kw)

def capsule(a, b, ra, rb, mat, **kw):
    return Prim("cap", mat, a=v3(a), b=v3(b), ra=float(ra), rb=float(rb), **kw)


# ---------------------------------------------------------------- the renderer
_ys, _xs = np.mgrid[0:CELL, 0:CELL]
GX = (_xs - CX).astype(float)              # view x of the pixel centre
GY = (BASE - _ys).astype(float)            # view y (up)


def _rast_ell(p, V, roi):
    ys, xs = roi
    Rv = V @ p.R
    c = V @ p.c
    o = np.stack([GX[ys, xs] - c[0], GY[ys, xs] - c[1], -c[2] * np.ones_like(GX[ys, xs])], -1)
    A = (o @ Rv) / p.r
    B = (Rv.T @ np.array([0.0, 0.0, 1.0])) / p.r
    bb = B @ B
    ab = A @ B
    aa = (A * A).sum(-1)
    disc = ab * ab - bb * (aa - 1)
    hit = disc >= 0
    z = (-ab + np.sqrt(np.maximum(disc, 0))) / bb
    q = A + z[..., None] * B
    n = (q / p.r) @ Rv.T
    n /= np.linalg.norm(n, axis=-1, keepdims=True) + 1e-9
    return hit, z, n, q

def _rast_box(p, V, roi):
    ys, xs = roi
    Rv = V @ p.R
    c = V @ p.c
    o = np.stack([GX[ys, xs] - c[0], GY[ys, xs] - c[1], -c[2] * np.ones_like(GX[ys, xs])], -1)
    A = o @ Rv
    B = Rv.T @ np.array([0.0, 0.0, 1.0])
    lo = np.full(A.shape[:-1], -1e9); hi = np.full(A.shape[:-1], 1e9)
    hi_axis = np.zeros(A.shape[:-1], dtype=int)
    for i in range(3):
        if abs(B[i]) < 1e-9:
            inside = np.abs(A[..., i]) <= p.h[i]
            lo = np.where(inside, lo, 1e9); hi = np.where(inside, hi, -1e9)
            continue
        t1 = (-p.h[i] - A[..., i]) / B[i]
        t2 = (p.h[i] - A[..., i]) / B[i]
        tmin, tmax = np.minimum(t1, t2), np.maximum(t1, t2)
        lo = np.maximum(lo, tmin)
        better = tmax < hi
        hi_axis = np.where(better, i, hi_axis)
        hi = np.minimum(hi, tmax)
    hit = lo <= hi
    z = hi
    q = A + z[..., None] * B
    nl = np.zeros(A.shape)
    idx = np.arange(A.shape[0])
    sign = np.sign(q[idx, hi_axis]); sign[sign == 0] = 1
    nl[idx, hi_axis] = sign
    n = nl @ Rv.T
    qn = q / p.h
    return hit, z, n, qn

def _rast_cap(p, V, roi):
    ys, xs = roi
    a = V @ p.a; b = V @ p.b
    px = GX[ys, xs]; py = GY[ys, xs]
    ab = b[:2] - a[:2]
    L2 = ab @ ab
    if L2 < 1e-9:
        s = np.zeros_like(px)
    else:
        s = np.clip(((px - a[0]) * ab[0] + (py - a[1]) * ab[1]) / L2, 0, 1)
    cx_ = a[0] + s * ab[0]; cy_ = a[1] + s * ab[1]
    r = p.ra + (p.rb - p.ra) * s
    dx = px - cx_; dy = py - cy_
    d2 = dx * dx + dy * dy
    hit = d2 < r * r
    h = np.sqrt(np.maximum(r * r - d2, 0))
    z = a[2] + s * (b[2] - a[2]) + h
    n = np.stack([dx / r, dy / r, h / r], -1)
    q = np.stack([s, dx / r, dy / r], -1)
    return hit, z, n, q

_RAST = {"ell": _rast_ell, "box": _rast_box, "cap": _rast_cap}


def _bounds(p, V):
    """Screen-space bounding box (rows, cols) of a primitive, generous."""
    if p.kind == "cap":
        a = V @ p.a; b = V @ p.b; r = max(p.ra, p.rb) + 1
        x0, x1 = min(a[0], b[0]) - r, max(a[0], b[0]) + r
        y0, y1 = min(a[1], b[1]) - r, max(a[1], b[1]) + r
    else:
        c = V @ p.c
        ext = p.r if p.kind == "ell" else p.h
        rad = np.linalg.norm(ext) + 1
        x0, x1, y0, y1 = c[0] - rad, c[0] + rad, c[1] - rad, c[1] + rad
    c0 = int(max(0, math.floor(x0 + CX))); c1 = int(min(CELL, math.ceil(x1 + CX) + 1))
    r0 = int(max(0, math.floor(BASE - y1))); r1 = int(min(CELL, math.ceil(BASE - y0) + 1))
    return r0, r1, c0, c1


def render(prims, pal, d, shift_y=0, under=None, over=None, shift_x=0):
    with np.errstate(all="ignore"):       # numpy/Accelerate reports spurious matmul warnings
        c = _render(prims, pal, d, shift_y, under, over)
    if shift_x:
        c.a = np.roll(c.a, shift_x, axis=1)
        if shift_x > 0:
            c.a[:, :shift_x] = 0
        else:
            c.a[:, shift_x:] = 0
    return c


def _render(prims, pal, d, shift_y, under, over):
    """Ray-cast the primitives for direction d and return a Canvas (palette colours only).
    under/over: optional callables(canvas) that draw flat effects below/above the figure."""
    V = view_matrix(d)
    depth = np.full((CELL, CELL), -1e9)
    mat = np.full((CELL, CELL), -1, dtype=int)
    nrm = np.zeros((CELL, CELL, 3))
    for p in prims:
        r0, r1, c0, c1 = _bounds(p, V)
        if r0 >= r1 or c0 >= c1:
            continue
        ys, xs = np.mgrid[r0:r1, c0:c1]
        ys = ys.ravel(); xs = xs.ravel()
        hit, z, n, q = _RAST[p.kind](p, V, (ys, xs))
        z = z + getattr(p, "bias", 0.0)
        win = hit & (z > depth[ys, xs])
        if not np.any(win):
            continue
        ys, xs, z, n, q = ys[win], xs[win], z[win], n[win], q[win]
        if callable(p.mat):
            ids = np.asarray(p.mat(q, pal), dtype=int)
            if ids.ndim == 0:
                ids = np.full(len(ys), int(ids))
            keep = ids >= 0                     # painters may cut holes (-1)
            ys, xs, z, n, ids = ys[keep], xs[keep], z[keep], n[keep], ids[keep]
        else:
            ids = np.full(len(ys), pal[p.mat])
        depth[ys, xs] = z
        mat[ys, xs] = ids
        nrm[ys, xs] = n
    return shade(depth, mat, nrm, pal, shift_y, under, over)


def shade(depth, mat, nrm, pal, shift_y=0, under=None, over=None):
    op = mat >= 0
    lam = nrm @ LIGHT
    # cast shadow: something clearly nearer the camera up-left of this pixel
    sh = np.zeros_like(op)
    dz = np.full_like(depth, -1e9)
    dz[3:, 2:] = depth[:-3, :-2]
    sh = op & (dz > depth + 7)
    tone = np.zeros(mat.shape, dtype=int)
    out = np.zeros((CELL, CELL, 3), dtype=np.uint8)
    for i, m in enumerate(pal.mats):
        sel = op & (mat == i)
        if not np.any(sel):
            continue
        if m.emissive:
            t = np.where(nrm[..., 2] > 0.55, len(m.ramp) - 1, 0)
        else:
            t = np.zeros(mat.shape, dtype=int)
            for th in m.th:
                t += (lam > th).astype(int)
            t = np.where(sh, np.maximum(t - 1, 0), t)
        tone[sel] = t[sel]
        cols = np.array(m.ramp, dtype=np.uint8)
        out[sel] = cols[np.clip(t[sel], 0, len(m.ramp) - 1)]
    # neon rim light on the right edge of dark materials
    right_empty = np.zeros_like(op); right_empty[:, :-1] = ~op[:, 1:]; right_empty[:, -1] = True
    for i, m in enumerate(pal.mats):
        if m.rim is None:
            continue
        sel = op & (mat == i) & right_empty & (nrm[..., 0] > 0.25)
        out[sel] = m.rim
    # selective inner lines where a part is clearly in front of its neighbour
    nb = np.full((4, CELL, CELL), -1e9)
    nb[0, 1:] = depth[:-1]; nb[1, :-1] = depth[1:]; nb[2, :, 1:] = depth[:, :-1]; nb[3, :, :-1] = depth[:, 1:]
    jump = (nb.max(0) - depth)
    line = op & (jump > 4)
    for i, m in enumerate(pal.mats):
        sel = line & (mat == i)
        if np.any(sel) and not m.emissive:
            out[sel] = m.line if m.line is not None else OUTLINE[:3]
    out = despeckle(out, op)
    c = Canvas(CELL, CELL)
    if under:
        under(c)
    m = op
    c.a[m, :3] = out[m]; c.a[m, 3] = 255
    if over:
        over(c)
    c.outline()
    if shift_y:
        c.a = np.roll(c.a, shift_y, axis=0)
        if shift_y > 0:
            c.a[:shift_y] = 0
        else:
            c.a[shift_y:] = 0
    return c


def despeckle(rgb, op, passes=2):
    """Replace single pixels whose 4 neighbours all share one other colour (no stray pixels)."""
    key = (rgb[..., 0].astype(np.int64) << 16) | (rgb[..., 1].astype(np.int64) << 8) | rgb[..., 2]
    key = np.where(op, key, -1)
    for _ in range(passes):
        up = np.full_like(key, -2); up[1:] = key[:-1]
        dn = np.full_like(key, -2); dn[:-1] = key[1:]
        lf = np.full_like(key, -2); lf[:, 1:] = key[:, :-1]
        rt = np.full_like(key, -2); rt[:, :-1] = key[:, 1:]
        same = (up == dn) & (dn == lf) & (lf == rt) & (up >= 0) & (key >= 0) & (up != key)
        key = np.where(same, up, key)
    out = np.zeros_like(rgb)
    out[..., 0] = (key >> 16) & 255; out[..., 1] = (key >> 8) & 255; out[..., 2] = key & 255
    out[key < 0] = 0
    return out


def remove_orphans(c):
    """Drop opaque pixels without any opaque 4-neighbour (after outline nothing should be alone)."""
    op = c.a[..., 3] > 0
    n = np.zeros(op.shape, dtype=int)
    n[1:] += op[:-1]; n[:-1] += op[1:]; n[:, 1:] += op[:, :-1]; n[:, :-1] += op[:, 1:]
    lone = op & (n == 0)
    c.a[lone] = 0
    return c


def ground_ring(c, d, radius, thick, cols, cx_off=0.0, flat=0.18):
    """Flat ring on the ground around the root. It is drawn flatter than the camera tilt would make
    it (flat = height / width) so that a wide ring still fits below the feet inside the cell.
    thick = band width at the sides; at the front and back the band is at least 2 rows high."""
    ys, xs = np.mgrid[0:CELL, 0:CELL]
    dx = xs - CX - cx_off
    dy = ys - BASE

    def inside(rx_, ry_):
        if rx_ <= 0 or ry_ <= 0:
            return np.zeros(dx.shape, dtype=bool)
        return (dx / rx_) ** 2 + (dy / ry_) ** 2 <= 1.0
    rx_, ry_ = radius, radius * flat
    tv = max(2.0, thick * flat * 2)
    band = inside(rx_, ry_) & ~inside(rx_ - thick, ry_ - tv)
    core = inside(rx_ - thick * 0.5, ry_ - tv * 0.5) & band
    c.a[band, :3] = cols[0]; c.a[band, 3] = 255
    c.a[core, :3] = cols[1]
