"""B21 vendor props (docs/PROGRESSION_SPEC.md R94): the weapon dealer's rack. Size, palette, anchor, content."""
import os
import unittest
import numpy as np
from tools.pixgen.png import read_png
from tools.pixgen.sheet import check, FIX
from tools.pixgen.palette import RESERVED, P

SPEC = {"prop_weapon_rack": (64, 64, 1)}
D = os.path.join(FIX, "prop")


def load(name):
    return read_png(os.path.join(D, name + ".png"))


class PropVendorTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from tools.art import prop_vendor
        prop_vendor.main()

    def test_every_file_exists_with_exact_size(self):
        for n, (w, h, f) in SPEC.items():
            self.assertEqual(load(n).shape[:2], (h, w * f), n)

    def test_palette_16_colours_no_reserved(self):
        for n in SPEC:
            img = load(n)
            self.assertEqual(check(img, max_colors=16), [], n)
            cols = {tuple(int(v) for v in c) for c in img[img[..., 3] > 0][:, :3]}
            self.assertFalse(cols & set(RESERVED), n)

    def test_stands_on_the_bottom_and_is_centred(self):
        for n, (w, h, f) in SPEC.items():
            ys, xs = np.nonzero(load(n)[..., 3])
            self.assertGreaterEqual(ys.max(), h - 4, n + " floats")
            self.assertLessEqual(abs((xs.min() + xs.max() + 1) / 2.0 - w / 2.0), w * 0.2, n + " off centre")
            self.assertGreaterEqual(ys.max() - ys.min() + 1, 40, n + ": a tall rack, taller than the crates")

    def test_rack_shows_blades_and_a_neon_strip(self):
        img = load("prop_weapon_rack")
        has = lambda c: int((np.all(img[..., :3] == P[c], axis=-1) & (img[..., 3] > 0)).sum())
        self.assertGreaterEqual(has("metal4"), 12, "no blade / barrel highlights")
        self.assertGreaterEqual(has("blue2"), 6, "no neon strip")
        self.assertGreaterEqual(has("warm1") + has("gang0"), 4, "no grips")

    def test_preview_written(self):
        from tools.pixgen.sheet import PREVIEW
        self.assertTrue(os.path.exists(os.path.join(PREVIEW, "prop_vendor.png")))


if __name__ == "__main__":
    unittest.main()
