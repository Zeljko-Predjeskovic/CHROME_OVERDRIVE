"""B23 street props (docs/CITY_SPEC.md C8, C30, C34; docs/ASSETS.md "City (B23)"): sizes, frames,
16 colours from the palette, ground contact at the bottom centre, state frames really differ."""
import os
import unittest
import numpy as np
from tools.pixgen.png import read_png
from tools.pixgen.sheet import FIX, check, PREVIEW
from tools.pixgen.palette import P, RESERVED
from tools.sprite_pack import spec

D = os.path.join(FIX, "prop")
FLOOR = {"prop_entrance_marker", "prop_manhole", "prop_lamp_glow"}   # lie flat on the ground
FLOATING = {"prop_shard"}                                            # hovers above its spot


def load(name):
    return read_png(os.path.join(D, name + ".png"))


def frames(name):
    (w, h), n = spec.CITY_PROPS[name]
    img = load(name)
    return [img[:, k * w:(k + 1) * w] for k in range(n)]


class CityPropTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from tools.art import city_prop
        city_prop.main()

    def test_sizes_and_frame_counts(self):
        for n, ((w, h), f) in spec.CITY_PROPS.items():
            self.assertEqual(load(n).shape[:2], (h, w * f), n)

    def test_palette_16_colours_no_signal_colours_every_frame_drawn(self):
        for n in spec.CITY_PROPS:
            img = load(n)
            self.assertEqual(check(img, max_colors=16), [], n)
            cols = {tuple(int(v) for v in c) for c in img[img[..., 3] > 0][:, :3]}
            self.assertFalse(cols & set(RESERVED), n)
            for k, fr in enumerate(frames(n)):
                self.assertTrue(fr[..., 3].any(), "%s frame %d empty" % (n, k))

    def test_props_stand_on_the_bottom_row_at_the_centre(self):
        for n, ((w, h), _) in spec.CITY_PROPS.items():
            for k, fr in enumerate(frames(n)):
                rows = np.nonzero(fr[..., 3].any(axis=1))[0]
                if n in FLOATING:
                    self.assertGreaterEqual(rows.max(), h - 8, n)       # shadow on the ground
                else:
                    self.assertGreaterEqual(rows.max(), h - 3, "%s frame %d" % (n, k))
                cols = np.nonzero(fr[max(0, rows.max() - 3):, :, 3].any(axis=0))[0]
                self.assertLessEqual(abs((cols.min() + cols.max() + 1) / 2.0 - w / 2.0), max(3, w / 8.0),
                                     "%s frame %d off centre" % (n, k))

    def test_animated_and_state_frames_differ(self):
        for n, (_, f) in spec.CITY_PROPS.items():
            fr = frames(n)
            for k in range(1, f):
                self.assertFalse(np.array_equal(fr[0], fr[k]), "%s frame %d = frame 0" % (n, k))

    def test_billboard_pictures_differ_with_the_same_outline(self):
        a, b = load("prop_billboard"), load("prop_billboard_b")
        self.assertTrue(np.array_equal(a[..., 3] > 0, b[..., 3] > 0))
        self.assertGreater((a[..., :3] != b[..., :3]).any(-1).sum(), 200)

    def test_door_frame_0_locked_red_frame_1_open_green(self):
        shut, open_ = frames("prop_door_city")
        def has(img, c):
            return bool((img[..., :3] == np.array(c, dtype=np.uint8)).all(-1).any())
        self.assertTrue(has(shut, P["accent1"]))
        self.assertTrue(has(open_, P["green1"]))
        self.assertFalse(has(shut, P["green1"]))

    def test_glow_sprites_are_warm_or_cyan_only(self):
        warm = {P["warm0"], P["warm1"], P["warm2"], P["warm3"], P["warm4"]}
        img = load("prop_lamp_glow")
        cols = {tuple(int(v) for v in c) for c in img[img[..., 3] > 0][:, :3]}
        self.assertTrue(cols <= warm, cols - warm)
        cyan = {P["blue0"], P["blue1"], P["blue2"]}
        img = load("prop_entrance_marker")
        cols = {tuple(int(v) for v in c) for c in img[img[..., 3] > 0][:, :3]}
        self.assertTrue(cols <= cyan, cols - cyan)

    def test_contact_sheet(self):
        self.assertTrue(os.path.exists(os.path.join(PREVIEW, "city_prop.png")))


if __name__ == "__main__":
    unittest.main()
