"""B23 city UI (docs/CITY_SPEC.md C16, C18, C19, C14): the dialogue 9-slice frame, the job card, the
clock sun/moon, the job arrow and the prompt icons."""
import os
import unittest
import numpy as np
from tools.pixgen.png import read_png
from tools.pixgen.sheet import FIX, check, PREVIEW
from tools.pixgen.palette import RESERVED
from tools.sprite_pack import spec

D = os.path.join(FIX, "ui")


def load(name):
    return read_png(os.path.join(D, name + ".png"))


class CityUiTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from tools.art import city_ui
        cls.mod = city_ui
        city_ui.main()

    def test_sizes_frames_t4_palette(self):
        for n, ((w, h), f) in spec.CITY_UI.items():
            img = load(n)
            self.assertEqual(img.shape[:2], (h, w * f), n)
            self.assertEqual(check(img, max_colors=15), [], n)
            cols = {tuple(int(v) for v in c) for c in img[img[..., 3] > 0][:, :3]}
            self.assertFalse(cols & set(RESERVED), n)
            for k in range(f):
                self.assertTrue(img[:, k * w:(k + 1) * w, 3].any(), "%s frame %d" % (n, k))

    def test_dialogue_frame_is_a_clean_9_slice(self):
        img = load("ui_dialogue_frame")
        s = spec.CITY_UI_SLICE
        mid = img[s:32 - s, s:32 - s]
        n = 32 - 2 * s
        # the centre carries a texture (not one flat fill) that repeats with a period dividing it, so it tiles
        self.assertGreaterEqual(len(np.unique(mid.reshape(-1, 4), axis=0)), 2)
        p = self.mod.PERIOD
        self.assertEqual(n % p, 0)
        self.assertTrue((mid == np.roll(mid, p, axis=0)).all() and (mid == np.roll(mid, p, axis=1)).all())
        self.assertTrue((mid[..., 3] == 255).all())
        # the edges repeat along their length (stretchable): every column of the top edge is equal
        for edge in (img[:s, s:32 - s], img[32 - s:, s:32 - s]):
            self.assertTrue((edge == edge[:, :1]).all())
        for edge in (img[s:32 - s, :s], img[s:32 - s, 32 - s:]):
            self.assertTrue((edge == edge[:1]).all())
        # corners opaque at the rim, the frame has an outline
        self.assertTrue(img[s, 0, 3] and img[0, s, 3])

    def test_dialogue_corners_carry_circuit_details(self):
        from tools.pixgen.palette import P
        img = load("ui_dialogue_frame")
        s = spec.CITY_UI_SLICE
        for c in (img[:s, :s], img[:s, -s:], img[-s:, :s], img[-s:, -s:]):
            cols = {tuple(int(v) for v in px) for px in c[c[..., 3] > 0][:, :3]}
            self.assertIn(P["blue1"], cols)              # the circuit trace
            self.assertIn(P["pink2"], cols)              # pads / rim ticks

    def test_job_card_has_texture_and_corner_traces(self):
        from tools.pixgen.palette import P
        img = load("ui_job_card")
        self.assertGreaterEqual(len(np.unique(img[40:95, 2:190].reshape(-1, 4), axis=0)), 8)
        for c in (img[:16, -20:], img[-16:, :20], img[-16:, -20:]):
            cols = {tuple(int(v) for v in px) for px in c[c[..., 3] > 0][:, :3]}
            self.assertIn(P["pink2"], cols)

    def test_dialogue_box_tiles_the_centre(self):
        src = load("ui_dialogue_frame")
        s = spec.CITY_UI_SLICE
        box = self.mod.nine_slice(src, 440, 80, s)
        mid = src[s:32 - s, s:32 - s]
        n = 32 - 2 * s
        want = np.tile(mid, ((80 - 2 * s) // n + 1, (440 - 2 * s) // n + 1, 1))[:80 - 2 * s, :440 - 2 * s]
        self.assertTrue((box[s:80 - s, s:440 - s] == want).all())

    def test_dialogue_box_stretches_to_440x80(self):
        box = self.mod.nine_slice(load("ui_dialogue_frame"), 440, 80, spec.CITY_UI_SLICE)
        self.assertEqual(box.shape[:2], (80, 440))
        self.assertTrue((box[40, :, 3] > 0).all() and (box[:, 220, 3] > 0).all())   # only the chamfers are cut
        self.assertTrue((box[6:74, 6:434, 3] > 0).all())

    def test_arrow_frames_point_eight_ways(self):
        img = load("hud_job_arrow")
        fr = [img[:, k * 16:(k + 1) * 16] for k in range(8)]
        for k in range(8):
            for j in range(k + 1, 8):
                self.assertFalse(np.array_equal(fr[k], fr[j]))
        # frame 0 points right (east): the pointed tip is the thin end on the right; frame 4 points left
        def side(f):
            op = f[..., 3] > 0
            cols = np.nonzero(op.any(0))[0]
            return op[:, cols[0]].sum() - op[:, cols[-1]].sum()     # > 0: thin end on the right
        self.assertGreater(side(fr[0]), 0)
        self.assertLess(side(fr[4]), 0)
        rows = lambda f: np.nonzero((f[..., 3] > 0).any(1))[0]
        r2 = rows(fr[2]); op2 = fr[2][..., 3] > 0                     # frame 2 points down (south)
        self.assertGreater(op2[r2[0]].sum(), op2[r2[-1]].sum())

    def test_job_card_layout_inside(self):
        for k, (x, y, w, h) in self.mod.JOB_CARD_LAYOUT.items():
            self.assertTrue(0 <= x and 0 <= y and x + w <= 192 and y + h <= 96, k)

    def test_contact_sheet(self):
        self.assertTrue(os.path.exists(os.path.join(PREVIEW, "city_ui.png")))


if __name__ == "__main__":
    unittest.main()
