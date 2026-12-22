"""Tiny z-buffer pixel renderer for code-drawn characters (player group).

Characters are built from a few analytic primitives in 3D (capsules, spheres, triangles, boxes,
1-px lines), projected with the game's isometric camera (orthographic, pitched down PITCH degrees)
for one of the 5 drawn screen directions, rasterised at pixel centres without anti-aliasing,
shaded with 3-4 tone palette ramps (light from the top left, docs/ASSETS.md A5), then inked:
1-px dark navy outline around the silhouette and between overlapping body groups.

Coordinates of a character ("local"): x = character's right, y = up, z = forward; 1 unit ~ 1 px."""
import math
import numpy as np
from tools.pixgen.palette import P, OUTLINE

PITCH = math.radians(22.0)
_CP, _SP = math.cos(PITCH), math.sin(PITCH)
_L = np.array([-0.6, 0.62, 0.55]); LIGHT = _L / np.linalg.norm(_L)
YAW = {"s": 0.0, "se": 45.0, "e": 90.0, "ne": 135.0, "n": 180.0}


def norm(v):
    v = np.asarray(v, dtype=float); n = np.linalg.norm(v)
    return v / n if n > 1e-9 else v


def rot_y(deg):       # yaw: +deg turns forward (+z) toward the right (+x)
    a = math.radians(deg); c, s = math.cos(a), math.sin(a)
    return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])


def rot_x(deg):       # pitch: +deg leans the up axis forward (+y toward +z)
    a = math.radians(deg); c, s = math.cos(a), math.sin(a)
    return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])


def rot_z(deg):       # roll: +deg tilts the up axis toward the right (+x)
    a = math.radians(deg); c, s = math.cos(a), math.sin(a)
    return np.array([[c, s, 0], [-s, c, 0], [0, 0, 1]])


def vdir(yaw, pitch):
    """Unit vector in local space: yaw from forward toward the right, pitch up."""
    y, p = math.radians(yaw), math.radians(pitch)
    return np.array([math.sin(y) * math.cos(p), math.sin(p), math.cos(y) * math.cos(p)])


class Part:
    def __init__(self, ramp, group, ink=True, flat=None, rim=True):
        self.ramp, self.group, self.ink, self.flat, self.rim = ramp, group, ink, flat, rim


class Scene:
    """One frame. facing = screen direction name or a yaw in degrees."""

    def __init__(self, w, h, ox, oy, scale=1.0, facing="s", xform=None):
        self.w, self.h, self.ox, self.oy, self.s = w, h, ox, oy, scale
        phi = math.radians(YAW[facing] if isinstance(facing, str) else facing)
        f = np.array([math.sin(phi), math.cos(phi)]); r = np.array([-math.cos(phi), math.sin(phi)])
        # local -> world (X screen right, Y up, Z toward viewer), then the pitched camera
        M = np.array([[r[0], 0, f[0]], [0, 1, 0], [r[1], 0, f[1]]])
        C = np.array([[1, 0, 0], [0, _CP, -_SP], [0, _SP, _CP]])
        self.M = C @ M
        self.xform = xform or (lambda p: p)
        self.depth = np.full((h, w), -1e9)
        self.part = np.full((h, w), -1, dtype=int)
        self.tone = np.zeros((h, w), dtype=int)
        self.parts = []
        yy, xx = np.mgrid[0:h, 0:w]
        self.gx, self.gy = xx + 0.5, yy + 0.5

    # ---- parts and projection -------------------------------------------------------------
    def add_part(self, ramp, group, ink=True, flat=None, rim=True):
        self.parts.append(Part(ramp, group, ink, flat, rim)); return len(self.parts) - 1

    def view(self, p):
        """local point -> (px, py, depth) in pixels (depth grows toward the viewer)."""
        v = self.M @ np.asarray(self.xform(np.asarray(p, dtype=float)), dtype=float)
        return np.array([self.ox + v[0] * self.s, self.oy - v[1] * self.s, v[2] * self.s])

    def _tone(self, pid, n):
        pt = self.parts[pid]
        if pt.flat is not None:
            return pt.flat
        d = float(np.dot(n, LIGHT)); k = len(pt.ramp)
        if k >= 5 and d > 0.93: return 4
        if k >= 4 and d > 0.8: return 3
        if d > 0.38: return 2
        if d > -0.05: return 1
        return 0

    def _write(self, mask, depth, pid, tones):
        m = mask & (depth > self.depth)
        self.depth[m] = depth[m]; self.part[m] = pid; self.tone[m] = tones[m] if np.ndim(tones) else tones

    # ---- primitives -------------------------------------------------------------------------
    def capsule(self, a, b, ra, rb, pid, bias=0.0):
        A, B = self.view(a), self.view(b)
        ra, rb = ra * self.s, rb * self.s
        r = max(ra, rb)
        x0, x1 = int(max(0, min(A[0], B[0]) - r - 1)), int(min(self.w, max(A[0], B[0]) + r + 2))
        y0, y1 = int(max(0, min(A[1], B[1]) - r - 1)), int(min(self.h, max(A[1], B[1]) + r + 2))
        if x0 >= x1 or y0 >= y1: return
        gx, gy = self.gx[y0:y1, x0:x1], self.gy[y0:y1, x0:x1]
        d = B[:2] - A[:2]; L2 = float(d @ d)
        t = np.zeros_like(gx) if L2 < 1e-9 else np.clip(((gx - A[0]) * d[0] + (gy - A[1]) * d[1]) / L2, 0, 1)
        cx, cy = A[0] + t * d[0], A[1] + t * d[1]
        rr = ra + t * (rb - ra)
        dx, dy = gx - cx, gy - cy
        d2 = dx * dx + dy * dy
        inside = d2 <= rr * rr + bias
        hgt = np.sqrt(np.clip(rr * rr - d2, 0, None))
        dep = A[2] + t * (B[2] - A[2]) + hgt
        rs = np.maximum(rr, 1e-6)
        n = np.stack([dx / rs, -dy / rs, hgt / rs], -1)
        tones = self._tones(pid, n)
        sub = (slice(y0, y1), slice(x0, x1))
        m = inside & (dep > self.depth[sub])
        self.depth[sub][m] = dep[m]; self.part[sub][m] = pid; self.tone[sub][m] = tones[m]

    def sphere(self, c, r, pid, bias=0.0):
        self.capsule(c, c, r, r, pid, bias)

    def _tones(self, pid, n):
        pt = self.parts[pid]
        if pt.flat is not None:
            return np.full(n.shape[:2], pt.flat, dtype=int)
        d = n @ LIGHT; k = len(pt.ramp)
        t = np.where(d > 0.38, 2, np.where(d > -0.05, 1, 0))
        if k >= 4: t = np.where(d > 0.8, 3, t)
        if k >= 5: t = np.where(d > 0.93, 4, t)
        return t

    def tri(self, p0, p1, p2, pid, back=None, out=None):
        """Triangle; out = a local point the outside faces away from (e.g. the body axis).
        Faces seen from behind (inside) use part `back` (e.g. a coat lining)."""
        V = [self.view(p) for p in (p0, p1, p2)]
        W = [self.M @ np.asarray(self.xform(np.asarray(p, dtype=float))) for p in (p0, p1, p2)]
        n = norm(np.cross(W[1] - W[0], W[2] - W[0]))
        if out is not None:
            o = self.M @ np.asarray(self.xform(np.asarray(out, dtype=float)))
            if np.dot(n, (W[0] + W[1] + W[2]) / 3 - o) < 0: n = -n
        use = pid
        if n[2] < 0:
            n = -n
            if back is not None: use = back
        x0 = int(max(0, min(v[0] for v in V))); x1 = int(min(self.w, max(v[0] for v in V) + 1))
        y0 = int(max(0, min(v[1] for v in V))); y1 = int(min(self.h, max(v[1] for v in V) + 1))
        if x0 >= x1 or y0 >= y1: return
        gx, gy = self.gx[y0:y1, x0:x1], self.gy[y0:y1, x0:x1]
        (ax, ay, az), (bx, by, bz), (cx, cy, cz) = V
        den = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
        if abs(den) < 1e-9: return
        l0 = ((by - cy) * (gx - cx) + (cx - bx) * (gy - cy)) / den
        l1 = ((cy - ay) * (gx - cx) + (ax - cx) * (gy - cy)) / den
        l2 = 1 - l0 - l1
        e = -1e-6
        inside = (l0 >= e) & (l1 >= e) & (l2 >= e)
        dep = l0 * az + l1 * bz + l2 * cz
        tone = self._tone(use, n)
        sub = (slice(y0, y1), slice(x0, x1))
        m = inside & (dep > self.depth[sub])
        self.depth[sub][m] = dep[m]; self.part[sub][m] = use; self.tone[sub][m] = tone

    def quad(self, a, b, c, d, pid, back=None, out=None):
        self.tri(a, b, c, pid, back, out); self.tri(a, c, d, pid, back, out)

    def box(self, c, axes, half, pid):
        """Box at local centre c with orthonormal local axes (3 vectors) and half extents."""
        c = np.asarray(c, dtype=float)
        e = [np.asarray(axes[i], dtype=float) * half[i] for i in range(3)]
        def corner(i, j, k): return c + i * e[0] + j * e[1] + k * e[2]
        for ax in range(3):
            for sgn in (-1, 1):
                o1, o2 = [a for a in range(3) if a != ax]
                pts = []
                for (u, v) in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                    s3 = [0, 0, 0]; s3[ax] = sgn; s3[o1] = u; s3[o2] = v
                    pts.append(corner(*s3))
                self.quad(*pts, pid, out=c)

    def line(self, a, b, pid, tone=None, bias=1.0):
        A, B = self.view(a), self.view(b)
        x0, y0, x1, y1 = int(math.floor(A[0])), int(math.floor(A[1])), int(math.floor(B[0])), int(math.floor(B[1]))
        n = max(abs(x1 - x0), abs(y1 - y0), 1)
        pt = self.parts[pid]; tn = pt.flat if tone is None else tone
        for i in range(n + 1):
            t = i / n
            x, y = int(round(x0 + (x1 - x0) * t)), int(round(y0 + (y1 - y0) * t))
            z = A[2] + (B[2] - A[2]) * t + bias
            if 0 <= x < self.w and 0 <= y < self.h and z > self.depth[y, x]:
                self.depth[y, x] = z; self.part[y, x] = pid; self.tone[y, x] = tn if tn is not None else 1

    def decal(self, p, pid, groups, tone=None, slack=2.5):
        """Paint one pixel at local point p if it lands on a visible pixel of one of `groups`."""
        X = self.view(p); x, y = int(math.floor(X[0])), int(math.floor(X[1]))
        if 0 <= x < self.w and 0 <= y < self.h and self.part[y, x] >= 0:
            if self.parts[self.part[y, x]].group in groups and X[2] >= self.depth[y, x] - slack * self.s:
                self.part[y, x] = pid; self.tone[y, x] = tone if tone is not None else (self.parts[pid].flat or 0)
                return (x, y)
        return None

    def pixel(self, p):
        X = self.view(p); return (int(math.floor(X[0])), int(math.floor(X[1])))

    # ---- finishing ---------------------------------------------------------------------------
    def finish(self, ink_depth=1.6, smooth=True, rim=True):
        part, tone = self.part.copy(), self.tone.copy()
        H, W = part.shape
        op = part >= 0
        if smooth:     # a tone pixel that none of its same-part 4-neighbours shares -> majority tone
            nt = tone.copy()
            for y in range(H):
                for x in range(W):
                    p = part[y, x]
                    if p < 0 or self.parts[p].flat is not None: continue
                    nb = [tone[yy, xx] for yy, xx in ((y - 1, x), (y + 1, x), (y, x - 1), (y, x + 1))
                          if 0 <= yy < H and 0 <= xx < W and part[yy, xx] == p]
                    if len(nb) >= 3 and tone[y, x] not in nb:
                        nt[y, x] = max(set(nb), key=nb.count)
            tone = nt
        if rim:        # light from the top left: brighten the silhouette edge that faces it
            out = ~op
            up = np.zeros_like(op); up[1:] = out[:-1]; up[0] = True
            lf = np.zeros_like(op); lf[:, 1:] = out[:, :-1]; lf[:, 0] = True
            edge = op & (up | lf)
            for y, x in zip(*np.nonzero(edge)):
                pt = self.parts[part[y, x]]
                if pt.flat is None and pt.rim:
                    tone[y, x] = min(tone[y, x] + 1, len(pt.ramp) - 1)
        img =np.zeros((H, W, 4), dtype=np.uint8)
        for pid, pt in enumerate(self.parts):
            m = part == pid
            if not m.any(): continue
            tk = np.minimum(tone, len(pt.ramp) - 1)
            for k, col in enumerate(pt.ramp):
                mm = m & (tk == k)
                img[mm, :3] = col; img[mm, 3] = 255
        # ink between body groups where the neighbour is clearly in front
        ink = np.zeros((H, W), dtype=bool)
        thr = ink_depth * self.s
        grp = {i: p.group for i, p in enumerate(self.parts)}
        for y in range(H):
            for x in range(W):
                p = part[y, x]
                if p < 0 or not self.parts[p].ink: continue
                for yy, xx in ((y - 1, x), (y + 1, x), (y, x - 1), (y, x + 1)):
                    if 0 <= yy < H and 0 <= xx < W:
                        q = part[yy, xx]
                        if q >= 0 and self.parts[q].ink and grp[q] != grp[p] and self.depth[yy, xx] > self.depth[y, x] + thr:
                            ink[y, x] = True; break
        img[ink, :3] = OUTLINE; img[ink, 3] = 255
        # silhouette outline
        n = np.zeros_like(op)
        n[1:] |= op[:-1]; n[:-1] |= op[1:]; n[:, 1:] |= op[:, :-1]; n[:, :-1] |= op[:, 1:]
        ring = n & ~op
        img[ring, :3] = OUTLINE; img[ring, 3] = 255
        return img
