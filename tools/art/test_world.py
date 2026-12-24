"""Tests for the 'world' art group (docs/ASSETS.md 5.4): sizes, palette, seamless tiling."""
import os, unittest
import numpy as np
from tools.pixgen.png import read_png
from tools.pixgen.sheet import FIX, check
from tools.pixgen.palette import P
from tools.art.world_common import seam_ratio, stray_pixels

# name -> (w, h, tiling): "xy" tiles both ways, "x" only horizontally, None = module (no tiling)
EXPECTED = {
    "tex_floor_asphalt_b": (64, 64, "xy"), "tex_floor_asphalt_c": (64, 64, "xy"),
    "tex_floor_asphalt_d": (64, 64, "xy"),
    "tex_floor_concrete_a": (64, 64, "xy"), "tex_floor_concrete_b": (64, 64, "xy"),
    "tex_floor_metal_grate": (64, 64, "xy"),
    "tex_floor_markings_a": (64, 64, "xy"), "tex_floor_markings_b": (64, 64, "xy"),
    "tex_floor_markings_c": (64, 64, "xy"),
    "tex_wall_brick_a": (64, 128, "xy"), "tex_wall_brick_b": (64, 128, "xy"),
    "tex_wall_concrete_a": (64, 128, "xy"), "tex_wall_concrete_b": (64, 128, "xy"),
    "tex_wall_shutter": (64, 64, "x"),
    "tex_wall_window_lit": (64, 64, "xy"), "tex_wall_window_dark": (64, 64, "xy"),
    "tex_wall_graffiti_a": (64, 64, "xy"), "tex_wall_graffiti_b": (64, 64, "xy"),
    "tex_wall_graffiti_c": (64, 64, "xy"),
    "tex_roof_edge": (64, 32, "x"), "tex_railing": (64, 32, "x"), "tex_pipe_cable": (64, 32, "x"),
    "tex_door_module_closed": (64, 64, None), "tex_door_module_open": (64, 64, None),
    "tex_skyline_far_a": (256, 128, "x"), "tex_skyline_far_b": (256, 128, "x"),
    # B20 stealth facility (docs/STEALTH_SPEC.md, ASSETS A29): calm interior floor and wall
    "tex_floor_facility_a": (64, 64, "xy"), "tex_floor_facility_b": (64, 64, "xy"),
    "tex_wall_facility_a": (64, 128, "xy"),
}
# B20 (A33): the converter's edge metric (tools/sprite_pack/image.axis_seam: jump across the wrap
# edge / MEAN jump between neighbouring columns) on every tiling axis. Modules are not tiled:
# doors, and the shutter (a guide rail on both sides by design).
MODULE_X = {"tex_wall_shutter", "tex_door_module_closed", "tex_door_module_open"}
SEAM_LIMIT = 1.5
TRANSPARENT_OK = {"tex_railing", "tex_pipe_cable", "tex_skyline_far_a", "tex_skyline_far_b"}


def load(name):
    return read_png(os.path.join(FIX, "world", name + ".png"))


class WorldArtTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from tools.art import world
        world.main()

    def test_every_file_exists_with_exact_size_and_clean_palette(self):
        for name, (w, h, _) in EXPECTED.items():
            img = load(name)
            self.assertEqual(img.shape[:2], (h, w), name)
            self.assertEqual(check(img, max_colors=28), [], name)

    def test_only_overlays_have_transparency(self):
        for name in EXPECTED:
            alpha = load(name)[..., 3]
            if name in TRANSPARENT_OK:
                self.assertTrue((alpha == 0).any(), name + " should have transparent parts")
                self.assertTrue((alpha == 255).any(), name)
            else:
                self.assertTrue((alpha == 255).all(), name + " must be fully opaque")

    def test_seamless_tiling(self):
        # the jump across the wrap-around edge must look like any other neighbouring line
        for name, (_, _, tiling) in EXPECTED.items():
            if not tiling:
                continue
            img = load(name)
            sx, sy = seam_ratio(img)
            self.assertLessEqual(sx, 1.0, "%s horizontal seam %.2f" % (name, sx))
            if tiling == "xy":
                self.assertLessEqual(sy, 1.0, "%s vertical seam %.2f" % (name, sy))

    def test_wrap_edges_continue_by_the_converter_metric(self):
        # every tex_* file must be listed, and its left/right (and top/bottom for "xy") edges continue
        from tools.sprite_pack.image import axis_seam
        files = sorted(f[:-4] for f in os.listdir(os.path.join(FIX, "world")) if f.startswith("tex_"))
        from tools.sprite_pack import spec
        for name in files:
            if spec.is_city(name):      # B23 city textures: same axis_seam limit in test_city_world
                continue
            self.assertIn(name, EXPECTED, name + " has no tiling entry")
            tiling = EXPECTED[name][2]
            img = load(name)
            if tiling and name not in MODULE_X:
                self.assertLessEqual(axis_seam(img), SEAM_LIMIT, "%s: left/right edge %.2f" % (name, axis_seam(img)))
            if tiling == "xy":
                sy = axis_seam(img.transpose(1, 0, 2))
                self.assertLessEqual(sy, SEAM_LIMIT, "%s: top/bottom edge %.2f" % (name, sy))

    def test_converter_metric_detects_a_cut(self):
        from tools.sprite_pack.image import axis_seam
        from tools.art.world_common import noise, ramp_map, NIGHT
        big = ramp_map(noise(128, 128, 4, 5, octaves=3), NIGHT, 0.5)
        self.assertGreater(axis_seam(np.roll(big, 37, axis=1)[:64, :64]), SEAM_LIMIT)

    def test_seam_score_detects_a_real_seam(self):
        # guard for the measure itself: a gradient tile has an obvious seam
        g = np.zeros((64, 64, 4), dtype=np.uint8); g[..., 3] = 255
        g[..., 0] = np.arange(64)[None, :] * 4
        self.assertGreater(seam_ratio(g)[0], 10)
        # and a tile cut out of a larger noise image (not periodic) has a visible seam too
        from tools.art.world_common import noise, ramp_map, NIGHT
        big = ramp_map(noise(128, 128, 4, 5, octaves=3), NIGHT, 0.5)
        self.assertGreater(max(seam_ratio(big[:64, :64])), 1.0)

    def test_few_stray_pixels(self):
        for name, (w, h, tiling) in EXPECTED.items():
            n = stray_pixels(load(name), wrap=bool(tiling))
            self.assertLess(n, w * h * 0.03, "%s: %d stray pixels" % (name, n))

    def test_variants_differ_and_lit_window_is_brighter(self):
        for a, b in (("tex_floor_asphalt_b", "tex_floor_asphalt_c"), ("tex_floor_asphalt_c", "tex_floor_asphalt_d"),
                     ("tex_wall_brick_a", "tex_wall_brick_b"), ("tex_door_module_closed", "tex_door_module_open"),
                     ("tex_skyline_far_a", "tex_skyline_far_b")):
            self.assertFalse(np.array_equal(load(a), load(b)), a + " == " + b)
        lit = load("tex_wall_window_lit")[..., :3].astype(float).mean()
        dark = load("tex_wall_window_dark")[..., :3].astype(float).mean()
        self.assertGreater(lit, dark + 10)

    def test_markings_use_dark_yellow_not_signal_yellow(self):
        img = load("tex_floor_markings_a")
        px = [tuple(int(v) for v in c) for c in img[..., :3].reshape(-1, 3)]
        yellow = sum(1 for c in px if c in (P["warm3"], P["gang1"]))
        self.assertGreater(yellow, len(px) * 0.15)       # the stripes really are dark yellow paint

    def test_preview_written(self):
        from tools.pixgen.sheet import PREVIEW
        self.assertTrue(os.path.exists(os.path.join(PREVIEW, "world.png")))


if __name__ == "__main__":
    unittest.main()
