"""Image steps for ChatGPT-size sources (docs/ASSETS.md section 2): background key, content crop,
splitting a strip into frames, area downscale, seam check for tiling textures."""
import numpy as np

MAGENTA = np.array((255, 0, 255), dtype=np.int32)


def key_background(img, tol=72):
    """Pixels close to #FF00FF become transparent (A6). Images that already have alpha keep it."""
    out = img.copy()
    if (img[..., 3] < 255).any():
        return out
    d = np.abs(img[..., :3].astype(np.int32) - MAGENTA).sum(-1)
    out[d <= tol] = 0
    return out


def content_box(img):
    """(x0, y0, x1, y1) of the opaque pixels (exclusive end), or None."""
    m = img[..., 3] >= 128
    if not m.any():
        return None
    ys, xs = np.where(m.any(1))[0], np.where(m.any(0))[0]
    return int(xs[0]), int(ys[0]), int(xs[-1]) + 1, int(ys[-1]) + 1


def split_columns(img, n):
    """Cut a strip into n frames at the empty column gaps; returns n (x0, x1) column ranges.
    More pieces than frames (a weapon floating off a figure): the closest pieces are merged;
    fewer: the content is cut into n equal parts."""
    used = (img[..., 3] >= 128).any(0)
    segs, x = [], 0
    W = len(used)
    while x < W:
        if used[x]:
            x0 = x
            while x < W and used[x]:
                x += 1
            segs.append([x0, x])
        else:
            x += 1
    if not segs:
        return [(0, 0)] * n
    while len(segs) > n:
        gaps = [segs[i + 1][0] - segs[i][1] for i in range(len(segs) - 1)]
        i = int(np.argmin(gaps))
        segs[i][1] = segs[i + 1][1]
        del segs[i + 1]
    if len(segs) < n:
        x0, x1 = segs[0][0], segs[-1][1]
        step = (x1 - x0) / float(n)
        segs = [[int(round(x0 + k * step)), int(round(x0 + (k + 1) * step))] for k in range(n)]
    return [tuple(s) for s in segs]


def area_resize(img, w, h):
    """Box-filter img (RGBA uint8) to w x h. Colour = alpha-weighted mean, opaque when at least
    half of the box is opaque (binary alpha, A5: no soft edges)."""
    H, W = img.shape[:2]
    a = (img[..., 3:4] >= 128).astype(np.float64)
    rgb = img[..., :3].astype(np.float64) * a
    def integ(x):
        s = np.zeros((H + 1, W + 1, x.shape[2]))
        s[1:, 1:] = x.cumsum(0).cumsum(1)
        return s
    S, A = integ(rgb), integ(a)
    ys = np.floor(np.arange(h + 1) * H / float(h)).astype(int)
    xs = np.floor(np.arange(w + 1) * W / float(w)).astype(int)
    y0, y1 = ys[:-1, None], ys[1:, None]
    x0, x1 = xs[None, :-1], xs[None, 1:]
    def box(T):
        return T[y1, x1] - T[y0, x1] - T[y1, x0] + T[y0, x0]
    cs, ca = box(S), box(A)
    area = ((y1 - y0) * (x1 - x0))[..., None].astype(np.float64)
    out = np.zeros((h, w, 4), dtype=np.uint8)
    cov = ca / np.maximum(area, 1)
    col = cs / np.maximum(ca, 1e-9)
    on = cov[..., 0] >= 0.5
    out[..., :3] = np.clip(np.round(col), 0, 255).astype(np.uint8)
    out[..., 3] = np.where(on, 255, 0)
    out[~on] = 0
    return out


def seam_ratio(tex):
    """How much stronger the wrap-around edges are than an average neighbour step (per axis, the
    worse one). About 1 = tiles without a visible seam; a seam gives a clearly larger value."""
    t = tex[..., :3].astype(np.float64)
    def axis(t):
        inner = np.abs(np.diff(t, axis=1)).mean()
        edge = np.abs(t[:, -1] - t[:, 0]).mean()
        return edge / max(inner, 1e-6)
    return max(axis(t), axis(t.transpose(1, 0, 2)))


def axis_seam(t):
    """Seam ratio across the left/right wrap edge only (columns)."""
    t = t[..., :3].astype(np.float64)
    return np.abs(t[:, -1] - t[:, 0]).mean() / max(np.abs(np.diff(t, axis=1)).mean(), 1e-6)


def make_tileable(img, band=8, limit=1.5):
    """Hide a wrap-around seam: near an edge that shows one, cross-fade to the image shifted by
    half its size (whose edges are the image's continuous middle). Only axes with a seam change."""
    out = img.astype(np.float64)
    for ax in (1, 0):
        t = out if ax == 1 else out.transpose(1, 0, 2)
        if axis_seam(t) <= limit:
            continue
        n = t.shape[1]
        shifted = np.roll(t, n // 2, axis=1)
        d = np.minimum(np.arange(n) + 0.5, n - 0.5 - np.arange(n))      # distance to the nearer edge
        w = np.clip(d / float(band), 0, 1)[None, :, None]
        t = t * w + shifted * (1 - w)
        out = t if ax == 1 else t.transpose(1, 0, 2)
    return np.clip(np.round(out), 0, 255).astype(np.uint8)
