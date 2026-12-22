"""Tests for the prop group (docs/ASSETS.md 5.5): sizes, palette, NPC anchor, lantern, neon on/off."""
import os
import unittest
import numpy as np
from tools.pixgen.png import read_png
from tools.pixgen.sheet import check, FIX
from tools.pixgen.palette import RESERVED

# name -> (cell w, cell h, frames)
SPEC = {
    "prop_crate_a": (32, 32, 1), "prop_crate_b": (32, 32, 1), "prop_barrel": (32, 32, 1),
    "prop_dumpster": (64, 32, 1), "prop_vending": (32, 64, 1), "prop_ramen_stall": (128, 64, 1),
    "prop_lantern": (16, 32, 2), "prop_streetlamp": (16, 64, 1), "prop_ac_unit": (32, 32, 1),
    "prop_pillar": (32, 64, 1), "prop_merchant_stand": (64, 64, 1),
    "prop_cyberdoc_chair": (64, 64, 1), "prop_blackmarket_crate": (64, 32, 1),
    "npc_merchant_s": (64, 64, 4), "npc_cyberdoc_s": (64, 64, 4), "npc_fixer_s": (64, 64, 4),
    "neon_sign_a": (64, 32, 1), "neon_sign_b": (64, 128, 1), "neon_sign_c": (64, 64, 1),
    "neon_sign_d": (64, 32, 1), "neon_sign_e": (64, 64, 1), "neon_sign_f": (64, 32, 1),
}
NEON = [n for n in SPEC if n.startswith("neon_")]
NPCS = [n for n in SPEC if n.startswith("npc_")]
D = os.path.join(FIX, "prop")


def load(name):
    return read_png(os.path.join(D, name + ".png"))


class PropTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from tools.art import prop
        prop.main()

    def test_every_file_exists_with_exact_size(self):
        for n, (w, h, f) in SPEC.items():
            img = load(n)
            self.assertEqual(img.shape[:2], (h, w * f), n)
        for n in NEON:
            self.assertEqual(load(n + "_off").shape, load(n).shape, n)

    def test_palette_colours_and_no_reserved(self):
        names = list(SPEC) + [n + "_off" for n in NEON]
        for n in names:
            img = load(n)
            self.assertEqual(check(img, max_colors=16), [], n)
            cols = {tuple(int(v) for v in c) for c in img[img[..., 3] > 0][:, :3]}
            self.assertFalse(cols & set(RESERVED), n)
            self.assertTrue(img[..., 3].any(), n + " is empty")

    def test_npc_feet_anchor_and_centre(self):
        for n in NPCS:
            img = load(n)
            for f in range(4):
                cell = img[:, f * 64:(f + 1) * 64, 3] > 0
                ys, xs = np.nonzero(cell)
                self.assertEqual(ys.max(), 58, "%s frame %d" % (n, f))
                self.assertLessEqual(abs((xs.min() + xs.max()) / 2 - 32), 2, "%s frame %d" % (n, f))

    def test_npc_idle_moves(self):
        for n in NPCS:
            img = load(n)
            frames = [img[:, f * 64:(f + 1) * 64] for f in range(4)]
            self.assertTrue(any(not np.array_equal(frames[0], fr) for fr in frames[1:]), n)

    def test_lantern_frames_differ(self):
        img = load("prop_lantern")
        self.assertFalse(np.array_equal(img[:, :16], img[:, 16:]))

    def test_neon_off_is_darker(self):
        def bright(a):
            m = a[..., 3] > 0
            return a[m][:, :3].astype(float).sum(1).mean()
        for n in NEON:
            self.assertLess(bright(load(n + "_off")), bright(load(n)), n)

    def test_props_stand_on_the_bottom(self):
        for n, (w, h, f) in SPEC.items():
            if n.startswith(("prop_", "npc_")) and n != "prop_lantern":
                img = load(n)
                ys = np.nonzero(img[..., 3])[0]
                self.assertGreaterEqual(ys.max(), h - 6, n)


if __name__ == "__main__":
    unittest.main()
