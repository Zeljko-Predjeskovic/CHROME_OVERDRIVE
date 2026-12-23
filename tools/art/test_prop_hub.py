"""B21 hideout props (docs/HUB_SPEC.md H2, H24): sizes, frames, palette, ground contact and
the archive spec (cell, frames, bottom-centre anchor)."""
import os
import unittest
import numpy as np
from tools.pixgen.png import read_png
from tools.pixgen.sheet import check, FIX
from tools.pixgen.palette import RESERVED
from tools.sprite_pack import spec

# name -> (cell w, cell h, frames); the names are used by src/game/draw_hub.c
SPEC = {"prop_hub_couch": (64, 32, 1), "prop_hub_records": (32, 64, 2)}
D = os.path.join(FIX, "prop")


def load(name):
    return read_png(os.path.join(D, name + ".png"))


def frames(name):
    w, h, n = SPEC[name]
    img = load(name)
    return [img[:, k * w:(k + 1) * w] for k in range(n)]


class PropHubTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from tools.art import prop_hub
        prop_hub.main()

    def test_every_file_exists_with_exact_size(self):
        for n, (w, h, f) in SPEC.items():
            self.assertEqual(load(n).shape[:2], (h, w * f), n)

    def test_palette_16_colours_no_reserved_every_frame_drawn(self):
        for n in SPEC:
            img = load(n)
            self.assertEqual(check(img, max_colors=16), [], n)
            cols = {tuple(int(v) for v in c) for c in img[img[..., 3] > 0][:, :3]}
            self.assertFalse(cols & set(RESERVED), n)
            for k, fr in enumerate(frames(n)):
                self.assertTrue(fr[..., 3].any(), "%s frame %d empty" % (n, k))

    def test_records_screen_flickers(self):
        a, b = frames("prop_hub_records")
        self.assertFalse(np.array_equal(a, b))

    def test_props_stand_on_the_bottom_row_near_the_centre(self):
        for n in SPEC:
            w, h, _ = SPEC[n]
            fr = frames(n)[0]
            rows = np.nonzero(fr[..., 3].any(axis=1))[0]
            self.assertGreaterEqual(rows.max(), h - 3, n)          # touches the ground (anchor row h-1)
            cols = np.nonzero(fr[h - 3:, :, 3].any(axis=0))[0]
            self.assertLess(abs((cols.min() + cols.max()) / 2 - w / 2), w / 4, n)

    def test_archive_spec_knows_cells_and_frames(self):
        for n, (w, h, f) in SPEC.items():
            self.assertEqual(spec.CELLS.get(n), (w, h), n)
            self.assertEqual(spec.FRAMES.get(n, 1), f, n)


if __name__ == "__main__":
    unittest.main()
