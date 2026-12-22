import os, sys, tempfile, unittest
import numpy as np
sys.path.insert(0, os.path.abspath(os.path.join(os.path.dirname(__file__), "..")))
from pixgen.png import read_png, write_png
from pixgen.palette import PALETTE, RESERVED, quantize, P
from pixgen.draw import Canvas
from pixgen.sheet import check, strip

class PixgenTest(unittest.TestCase):
    def test_palette_is_the_a7_table_and_has_no_reserved(self):
        self.assertEqual(len(PALETTE), 28)          # A7 table; A3 allows up to 32, 4 slots free
        self.assertEqual(len(set(PALETTE)), 28)
        self.assertFalse(set(PALETTE) & set(RESERVED))

    def test_png_round_trip(self):
        img = np.random.RandomState(1).randint(0, 256, (17, 23, 4)).astype(np.uint8)
        p = os.path.join(tempfile.mkdtemp(), "t.png")
        write_png(p, img)
        self.assertTrue(np.array_equal(read_png(p), img))

    def test_quantize_snaps_to_palette_and_binary_alpha(self):
        img = np.zeros((2, 2, 4), dtype=np.uint8)
        img[0, 0] = (250, 120, 210, 200); img[0, 1] = (9, 9, 9, 40)
        q = quantize(img)
        self.assertIn(tuple(int(v) for v in q[0, 0, :3]), PALETTE)
        self.assertEqual(q[0, 0, 3], 255); self.assertEqual(q[0, 1, 3], 0)

    def test_outline_surrounds_shape(self):
        c = Canvas(5, 5); c.px(2, 2, P["pink2"]); c.outline()
        self.assertEqual(c.get(2, 1)[3], 255); self.assertEqual(c.get(1, 1)[3], 0)

    def test_check_finds_reserved_and_too_many_colours(self):
        c = Canvas(40, 1)
        for i, col in enumerate(PALETTE[:20]): c.px(i, 0, col)
        self.assertTrue(any("colours >" in p for p in check(c.a)))
        c2 = Canvas(1, 1); c2.px(0, 0, RESERVED[1])
        self.assertTrue(any("reserved" in p for p in check(c2.a)))
        self.assertTrue(check(c2.a, fx=True))           # A11: fx are white/grey only, red is wrong there too
        c3 = Canvas(1, 1); c3.px(0, 0, (255, 255, 255))
        self.assertEqual(check(c3.a, fx=True), [])       # white is fine for fx
        self.assertTrue(check(c3.a))                     # but reserved on a character (A4)

    def test_strip_puts_frames_side_by_side(self):
        self.assertEqual(strip([Canvas(64, 64), Canvas(64, 64)]).shape, (64, 128, 4))

if __name__ == "__main__":
    unittest.main()
