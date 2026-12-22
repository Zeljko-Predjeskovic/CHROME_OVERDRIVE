"""Shared helpers for the 'world' and 'prop' art groups (docs/ASSETS.md 5.4, 5.5).

WrapCanvas draws with wrap-around so textures tile seamlessly by construction; noise fields are
periodic for the same reason. Everything is deterministic (seeded)."""
import numpy as np
from tools.pixgen.draw import Canvas
from tools.pixgen.palette import P

TRANSPARENT = (0, 0, 0, 0)


class WrapCanvas(Canvas):
    """Canvas whose pixels wrap around both edges (for seamless tiles)."""

    def px(self, x, y, c):
        x, y = int(round(x)) % self.w, int(round(y)) % self.h
        self.a[y, x, :3] = c[:3]
        self.a[y, x, 3] = c[3] if len(c) > 3 else 255

    def get(self, x, y):
        return tuple(self.a[y % self.h, x % self.w])


def rng(seed):
    return np.random.RandomState(seed)


def noise(w, h, period, seed, octaves=3, persist=0.5):
    """Periodic value noise in [0, 1] (fbm). period = cells across the tile for the first octave;
    w and h must be multiples of period * 2**(octaves-1)."""
    r = rng(seed)
    out = np.zeros((h, w)); amp, tot = 1.0, 0.0
    for o in range(octaves):
        px, py = period * 2 ** o, max(1, int(period * 2 ** o * h / w))
        g = r.rand(py, px)
        ys = np.arange(h) * py / h; xs = np.arange(w) * px / w
        y0 = np.floor(ys).astype(int); x0 = np.floor(xs).astype(int)
        fy = ys - y0; fx = xs - x0
        fy = fy * fy * (3 - 2 * fy); fx = fx * fx * (3 - 2 * fx)
        y1 = (y0 + 1) % py; x1 = (x0 + 1) % px; y0 %= py; x0 %= px
        a = g[y0][:, x0]; b = g[y0][:, x1]; c = g[y1][:, x0]; d = g[y1][:, x1]
        top = a + (b - a) * fx[None, :]; bot = c + (d - c) * fx[None, :]
        out += amp * (top + (bot - top) * fy[:, None]); tot += amp; amp *= persist
    out /= tot
    lo, hi = out.min(), out.max()
    return (out - lo) / (hi - lo + 1e-9)


BAYER4 = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0


def ramp_map(field, ramp, dither=0.5):
    """Map a float field [0,1] to a colour ramp (list of RGB) with ordered dithering.
    dither=0: hard bands; 1: full Bayer. Returns RGBA array. Tileable if size % 4 == 0."""
    h, w = field.shape
    n = len(ramp)
    t = np.tile(BAYER4, (h // 4 + 1, w // 4 + 1))[:h, :w]
    v = field * n + (t - 0.5) * dither
    idx = np.clip(np.floor(v).astype(int), 0, n - 1)
    out = np.zeros((h, w, 4), dtype=np.uint8)
    pal = np.array(ramp, dtype=np.uint8)
    out[..., :3] = pal[idx]; out[..., 3] = 255
    return out


def despeckle(arr, wrap=True, passes=1):
    """Replace pixels whose colour matches none of their 4 neighbours by the most common neighbour
    colour (removes single stray pixels). Wrap-aware for tiles. Transparent pixels are kept."""
    a = arr.copy()
    h, w = a.shape[:2]
    for _ in range(passes):
        src = a.copy()
        key = (src[..., 0].astype(np.int64) << 24) | (src[..., 1].astype(np.int64) << 16) | \
              (src[..., 2].astype(np.int64) << 8) | src[..., 3]
        for y in range(h):
            for x in range(w):
                if src[y, x, 3] == 0:
                    continue
                nb = []
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    xx, yy = x + dx, y + dy
                    if wrap:
                        xx %= w; yy %= h
                    elif not (0 <= xx < w and 0 <= yy < h):
                        continue
                    nb.append((xx, yy))
                ks = [key[yy, xx] for xx, yy in nb]
                if key[y, x] in ks:
                    continue
                opaque = [(k, (xx, yy)) for k, (xx, yy) in zip(ks, nb) if src[yy, xx, 3]]
                if not opaque:
                    continue
                vals = [k for k, _ in opaque]
                best = max(set(vals), key=vals.count)
                if vals.count(best) >= 2:
                    xx, yy = opaque[vals.index(best)][1]
                    a[y, x] = src[yy, xx]
    return a


def stray_pixels(arr, wrap=True):
    """Count opaque pixels that differ from all 4 neighbours (for tests / checks)."""
    h, w = arr.shape[:2]
    key = (arr[..., 0].astype(np.int64) << 24) | (arr[..., 1].astype(np.int64) << 16) | \
          (arr[..., 2].astype(np.int64) << 8) | arr[..., 3]
    n = 0
    for y in range(h):
        for x in range(w):
            if arr[y, x, 3] == 0:
                continue
            same = False
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                xx, yy = x + dx, y + dy
                if wrap:
                    xx %= w; yy %= h
                elif not (0 <= xx < w and 0 <= yy < h):
                    continue
                if key[yy, xx] == key[y, x]:
                    same = True; break
            n += not same
    return n


def tile3x3(arr):
    """3x3 tiling for seam previews."""
    return np.tile(arr, (3, 3, 1))


def seam_score(arr):
    """Seamlessness measure: mean colour jump across the wrap-around edges divided by the mean jump
    between neighbouring interior rows/columns. ~1 means the seam looks like any other line."""
    f = arr[..., :3].astype(np.float64)
    inner_x = np.abs(np.diff(f, axis=1)).mean()
    inner_y = np.abs(np.diff(f, axis=0)).mean()
    edge_x = np.abs(f[:, 0] - f[:, -1]).mean()
    edge_y = np.abs(f[0] - f[-1]).mean()
    return edge_x / (inner_x + 1e-9), edge_y / (inner_y + 1e-9)


# Ramps used across textures (dark -> light)
NIGHT = [P["night0"], P["night1"], P["night2"], P["night3"], P["night4"]]
METAL = [P["metal0"], P["metal1"], P["metal2"], P["metal3"], P["metal4"]]
PINK = [P["pink0"], P["pink1"], P["pink2"], P["pink3"]]
BLUE = [P["blue0"], P["blue1"], P["blue2"]]
WARM = [P["warm0"], P["warm1"], P["warm2"], P["warm3"], P["warm4"]]


def seam_ratio(arr):
    """Seam outlier test: mean colour jump across the wrap-around edge divided by the LARGEST mean
    jump between two neighbouring interior columns (x) / rows (y). <= 1 means the edge is no harder
    than a line the texture already has inside (grid joints, mortar); a real seam is an outlier."""
    f = arr[..., :3].astype(np.float64)
    jx = np.abs(np.diff(f, axis=1)).mean(axis=(0, 2))
    jy = np.abs(np.diff(f, axis=0)).mean(axis=(1, 2))
    ex = np.abs(f[:, 0] - f[:, -1]).mean(); ey = np.abs(f[0] - f[-1]).mean()
    return ex / (jx.max() + 1e-9), ey / (jy.max() + 1e-9)
