"""Saving per docs/ASSETS.md A13 and checking A1/A3/A4. Generated art is already at final size,
so it goes to assets/fix/<group>/ (the folder for final-size pixel art)."""
import os
import numpy as np
from .png import write_png
from .palette import PALETTE, RESERVED

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
FIX = os.path.join(ROOT, "assets", "fix")
PREVIEW = os.path.join(ROOT, "docs", "previews")
DIRS = ("s", "se", "e", "ne", "n")

def strip(frames):
    """Frames (Canvas or arrays of equal size) side by side, left to right."""
    arrs = [f.a if hasattr(f, "a") else f for f in frames]
    return np.concatenate(arrs, axis=1)

def check(img, max_colors=16, fx=False, allow=()):
    """Return a list of problems: colours outside the palette, too many colours, reserved colours."""
    probs = []
    op = img[..., 3] > 0
    if np.any((img[..., 3] > 0) & (img[..., 3] < 255)):
        probs.append("semi-transparent pixels")
    cols = {tuple(int(v) for v in c) for c in img[op][:, :3]}
    pal = set(PALETTE) | set(allow)
    if fx:
        pal |= {(v, v, v) for v in range(256)}
    else:
        bad = cols & set(RESERVED)
        if bad: probs.append("reserved signal colours %s" % sorted(bad))
    off = cols - pal
    if off: probs.append("%d colours outside the palette" % len(off))
    if max_colors and len(cols) > max_colors: probs.append("%d colours > %d" % (len(cols), max_colors))
    return probs

def save(group, name, img, cell=None, max_colors=16, fx=False, allow=()):
    """Write assets/fix/<group>/<name>.png after checking it; raises on problems."""
    arr = img.a if hasattr(img, "a") else img
    if cell:
        cw, ch = cell
        if arr.shape[0] != ch or arr.shape[1] % cw:
            raise ValueError("%s: size %s is not a strip of %dx%d cells" % (name, arr.shape[:2], cw, ch))
    probs = check(arr, max_colors=max_colors, fx=fx, allow=allow)
    if probs:
        raise ValueError("%s: %s" % (name, "; ".join(probs)))
    d = os.path.join(FIX, group); os.makedirs(d, exist_ok=True)
    p = os.path.join(d, name + ".png"); write_png(p, arr)
    return p

def preview(path_name, rows, scale=3, bg=(18, 21, 40), gap=4):
    """Contact sheet for humans: rows = list of lists of images; written to docs/previews/."""
    rows = [[(i.a if hasattr(i, "a") else i) for i in r] for r in rows if r]
    W = max(sum(i.shape[1] for i in r) + gap * (len(r) + 1) for r in rows)
    H = sum(max(i.shape[0] for i in r) + gap for r in rows) + gap
    out = np.zeros((H, W, 4), dtype=np.uint8); out[..., :3] = bg; out[..., 3] = 255
    y = gap
    for r in rows:
        x = gap
        for i in r:
            h, w = i.shape[:2]
            m = i[..., 3] > 0
            out[y:y + h, x:x + w][m] = i[m]
            x += w + gap
        y += max(i.shape[0] for i in r) + gap
    if scale > 1:
        out = out.repeat(scale, 0).repeat(scale, 1)
    os.makedirs(PREVIEW, exist_ok=True)
    p = os.path.join(PREVIEW, path_name + ".png"); write_png(p, out)
    return p
