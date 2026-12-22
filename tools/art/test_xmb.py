"""docs/ASSETS.md 5.8: PSP XMB images (fixed sizes of EBOOT.PBP). Files are lowercase (A13)."""
import unittest
import numpy as np
from tools.art import ui_checks as U

XMB = {"icon0": (144, 80), "pic1": (480, 272), "pic0": (310, 180)}


class XmbTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from tools.art import xmb
        xmb.main()

    def test_sizes_and_palette(self):
        for name, (w, h) in XMB.items():
            U.assert_asset(self, "xmb", name, w, h, 1, max_colors=0)

    def test_icon0_and_pic1_are_opaque(self):
        for name in ("icon0", "pic1"):
            self.assertTrue(np.all(U.load("xmb", name)[..., 3] == 255), name)

    def test_pic0_leaves_room_for_the_background(self):
        a = U.load("xmb", "pic0")[..., 3]
        self.assertGreater(np.mean(a == 0), 0.3)

    def test_preview(self):
        U.preview_exists(self, "xmb")


if __name__ == "__main__":
    unittest.main()
