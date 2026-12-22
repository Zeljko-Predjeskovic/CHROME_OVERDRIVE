"""docs/ASSETS.md 5.6: every fx_* file, white/grey only on transparent (A11)."""
import unittest
import numpy as np
from tools.art import ui_checks as U

# name: (cell w, cell h, frames)   -- the table of ASSETS.md 5.6
FX = {
    "fx_slash_light": (64, 64, 4),
    "fx_slash_heavy": (128, 64, 5),
    "fx_slam_ring": (128, 64, 6),
    "fx_hit_spark": (32, 32, 4),
    "fx_parry_flash": (64, 64, 4),
    "fx_muzzle": (16, 16, 2),
    "fx_bullet": (8, 8, 1),
    "fx_shock_trail": (32, 16, 4),
    "fx_hack_glyphs": (32, 32, 6),
    "fx_od_glitch": (64, 64, 4),
    "fx_dust": (32, 16, 4),
    "fx_explosion_small": (64, 64, 6),
    "fx_oil_splat": (32, 32, 3),
    "fx_blood_splat": (32, 32, 3),
    "fx_puddle_ripple": (16, 8, 4),
}


class FxTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from tools.art import fx
        fx.main()

    def test_every_file_has_the_listed_size_and_passes_the_fx_check(self):
        for name, (w, h, n) in FX.items():
            U.assert_asset(self, "fx", name, w, h, n, max_colors=16, fx=True)

    def test_only_white_and_grey(self):
        for name in FX:
            img = U.load("fx", name)
            op = img[..., 3] > 0
            rgb = img[op][:, :3].astype(int)
            self.assertTrue(np.all((rgb[:, 0] == rgb[:, 1]) & (rgb[:, 1] == rgb[:, 2])), name)
            self.assertGreaterEqual(rgb.max(), 230, name + " needs a bright core")

    def test_frames_differ_so_the_animation_moves(self):
        for name, (w, h, n) in FX.items():
            cs = U.cells(U.load("fx", name), w, h)
            for i in range(1, len(cs)):
                self.assertFalse(np.array_equal(cs[i - 1], cs[i]), "%s frames %d/%d" % (name, i - 1, i))

    def test_no_stray_single_pixels(self):
        for name in FX:
            self.assertEqual(U.isolated_pixels(U.load("fx", name)), 0, name)

    def test_preview(self):
        U.preview_exists(self, "fx")


if __name__ == "__main__":
    unittest.main()
