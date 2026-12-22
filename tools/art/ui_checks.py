"""Shared checks for the tests of the fx, ui and xmb groups (docs/ASSETS.md 5.6-5.8)."""
import os
import numpy as np
from tools.pixgen.png import read_png
from tools.pixgen.sheet import FIX, PREVIEW, check


def load(group, name):
    p = os.path.join(FIX, group, name + ".png")
    if not os.path.exists(p):
        raise AssertionError("missing %s" % p)
    return read_png(p)


def isolated_pixels(img):
    """Opaque pixels with no opaque 8-neighbour (stray single pixels)."""
    op = img[..., 3] > 0
    p = np.pad(op, 1)
    n = np.zeros_like(op, dtype=np.int32)
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            if dx or dy:
                n += p[1 + dy:1 + dy + op.shape[0], 1 + dx:1 + dx + op.shape[1]]
    return int(np.sum(op & (n == 0)))


def cells(img, cw, ch):
    return [img[:ch, i * cw:(i + 1) * cw] for i in range(img.shape[1] // cw)]


def assert_asset(tc, group, name, w, h, frames=1, max_colors=16, fx=False):
    """File exists, is a strip of `frames` cells of w x h, passes sheet.check, every frame has pixels."""
    img = load(group, name)
    tc.assertEqual(img.shape[:2], (h, w * frames), name)
    tc.assertEqual(check(img, max_colors=max_colors, fx=fx), [], name)
    for i, c in enumerate(cells(img, w, h)):
        tc.assertTrue(np.any(c[..., 3] > 0), "%s frame %d is empty" % (name, i))
    return img


def preview_exists(tc, group):
    tc.assertTrue(os.path.exists(os.path.join(PREVIEW, group + ".png")), "preview for " + group)
