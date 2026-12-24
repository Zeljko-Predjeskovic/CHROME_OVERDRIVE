"""B23 city textures (docs/CITY_SPEC.md C33, C34; docs/ASSETS.md "City (B23)"): ground 32x32, facades
64x64 day/night, roofs 32x32; T8 palette, seamless tiling, day and night share the window grid."""
import os
import unittest
import numpy as np
from tools.pixgen.png import read_png
from tools.pixgen.sheet import FIX, check
from tools.pixgen.palette import P, RESERVED
from tools.sprite_pack import spec
from tools.sprite_pack.image import axis_seam

SEAM_LIMIT = 1.5
GROUND = ["tex_city_" + g for g in spec.CITY_GROUND]
FACADES = [(k, "tex_facade_%d_day" % k, "tex_facade_%d_night" % k) for k in range(8)]
ROOFS = ["tex_roof_%d" % k for k in range(4)]
WARM_LIGHT = {P["warm2"], P["warm3"], P["warm4"]}
NEON_LIGHT = {P["blue1"], P["blue2"], P["pink1"], P["pink2"], P["pink3"]}


def load(name):
    return read_png(os.path.join(FIX, "world", name + ".png"))


def lum(img):
    f = img[..., :3].astype(np.float64)
    return (f[..., 0] * 0.299 + f[..., 1] * 0.587 + f[..., 2] * 0.114).mean()


class CityWorldTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from tools.art import city_world
        cls.mod = city_world
        city_world.main()

    def all_names(self):
        return GROUND + [n for _, d, nn in FACADES for n in (d, nn)] + ROOFS

    def test_sizes(self):
        for n in GROUND + ROOFS:
            self.assertEqual(load(n).shape[:2], (32, 32), n)
        for _, d, nn in FACADES:
            self.assertEqual(load(d).shape[:2], (64, 64), d)
            self.assertEqual(load(nn).shape[:2], (64, 64), nn)

    def test_t8_palette_opaque_no_signal_colours(self):
        for n in self.all_names():
            img = load(n)
            self.assertEqual(check(img, max_colors=28), [], n)
            self.assertTrue((img[..., 3] == 255).all(), n + " must be opaque (a tiled texture)")
            cols = {tuple(int(v) for v in c) for c in img[..., :3].reshape(-1, 3)}
            self.assertFalse(cols & set(RESERVED), n)

    def test_ground_and_facades_tile_seamlessly(self):
        # the converter's edge metric (sprite_pack.image) on both axes
        for n in GROUND + ROOFS + [n for _, d, nn in FACADES for n in (d, nn)]:
            img = load(n)
            rx, ry = axis_seam(img), axis_seam(img.transpose(1, 0, 2))
            self.assertLessEqual(rx, SEAM_LIMIT, "%s seam x %.2f" % (n, rx))
            if n != "tex_city_road_line":   # lane line sits on the top edge; it repeats along u only
                self.assertLessEqual(ry, SEAM_LIMIT, "%s seam y %.2f" % (n, ry))

    def test_textures_are_not_flat(self):
        for n in self.all_names():
            self.assertGreaterEqual(len(np.unique(load(n)[..., :3].reshape(-1, 3), axis=0)), 4, n)

    def test_road_line_has_a_dashed_yellowish_line_and_road_does_not(self):
        line = {P["gang0"], P["gang1"], P["warm3"]}
        def count(img):
            return sum(1 for c in img[..., :3].reshape(-1, 3) if tuple(int(v) for v in c) in line)
        self.assertGreater(count(load("tex_city_road_line")), 20)
        self.assertEqual(count(load("tex_city_road_line")[3:]), 0, "the lane line must lie on the top edge (rows 0-2)")
        self.assertEqual(count(load("tex_city_road")), 0)

    def test_crosswalk_has_light_stripes(self):
        img = load("tex_city_crosswalk")
        light = (img[..., :3].astype(int).sum(-1) >= sum(P["metal3"]))
        self.assertGreater(light.mean(), 0.25)

    def test_water_reflects_neon(self):
        cols = {tuple(int(v) for v in c) for c in load("tex_city_water")[..., :3].reshape(-1, 3)}
        self.assertTrue(cols & NEON_LIGHT)

    def test_day_and_night_share_the_window_grid(self):
        for k, d, nn in FACADES:
            win = self.mod.window_mask(k)
            self.assertEqual(win.shape, (64, 64))
            self.assertGreater(win.sum(), 64, "style %d has windows" % k)
            dimg, nimg = load(d), load(nn)
            # outside the windows the two differ only by the darker wall, never in layout:
            # the night wall is darker
            self.assertLess(lum(nimg[~win]), lum(dimg[~win]), d)
            # at night some windows are lit warm, some cyan/blue, some magenta (varied)
            ncols = [tuple(int(v) for v in c) for c in nimg[win][:, :3]]
            self.assertTrue(any(c in WARM_LIGHT for c in ncols), "%s warm windows" % nn)
            self.assertTrue(any(c in {P["blue1"], P["blue2"]} for c in ncols), "%s cyan windows" % nn)
            self.assertTrue(any(c in {P["pink1"], P["pink2"], P["pink3"]} for c in ncols), "%s magenta windows" % nn)

    def test_one_floor_is_32_px(self):
        # the window rows repeat every 32 px: the mask is the same shifted by one floor
        for k, _, _ in FACADES:
            win = self.mod.window_mask(k)
            self.assertTrue(np.array_equal(win[:32], win[32:]), "style %d" % k)

    def test_eight_distinct_facade_styles(self):
        days = [load(d) for _, d, _ in FACADES]
        for i in range(8):
            for j in range(i + 1, 8):
                diff = (days[i][..., :3] != days[j][..., :3]).any(-1).mean()
                self.assertGreater(diff, 0.3, "styles %d and %d look alike" % (i, j))


if __name__ == "__main__":
    unittest.main()
