"""B23 car details (docs/CITY_SPEC.md C35, docs/ASSETS.md "City (B23)"): the front and back views are
wide enough, windows carry reflections, the side views show wheel rims with a highlight, the taxi has
its roof sign, the van a side logo and the sedan a rear wing. (Sizes, colour limit, wheels on row 58
and lights: test_city_people.)"""
import os
import unittest
import numpy as np
from tools.pixgen.png import read_png
from tools.pixgen.sheet import FIX
from tools.pixgen.palette import P
from tools.sprite_pack import spec

D = os.path.join(FIX, "prop")


def load(c, d):
    return read_png(os.path.join(D, "car_%s_%s.png" % (c, d)))


def colours(img):
    return {tuple(int(v) for v in c) for c in img[img[..., 3] > 0][:, :3]}


def span(img):
    cols = np.nonzero(img[..., 3].any(0))[0]
    return cols.min(), cols.max()


class CityCarsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from tools.art import city_people
        city_people.main()

    def test_end_views_are_not_narrow(self):
        for c in spec.CITY_CARS:
            for d in ("s", "n"):
                a, b = span(load(c, d))
                self.assertGreaterEqual(b - a + 1, 36, "car_%s_%s only %d px wide" % (c, d, b - a + 1))

    def test_windows_have_reflections(self):
        views = [(c, d) for c in "ac" for d in spec.DIRS] + [("b", d) for d in ("s", "se", "e", "ne")]
        for c, d in views:                                     # every view that shows glass (the van's back has none)
            cols = colours(load(c, d))
            self.assertIn(P["blue1"], cols, "car_%s_%s glass streaks" % (c, d))
            self.assertIn(P["metal4"], cols, "car_%s_%s glass glint" % (c, d))

    def test_side_view_rims(self):
        for c in spec.CITY_CARS:
            img = load(c, "e")
            low = img[48:59]                                   # wheel band
            cols = colours(low)
            self.assertIn(P["metal2"], cols, "car_%s_e rim" % c)
            self.assertIn(P["metal4"], cols, "car_%s_e rim highlight" % c)

    def test_taxi_roof_sign_is_lit_with_lettering(self):
        for d in spec.DIRS:
            img = load("a", d)
            top = img[:np.nonzero(img[..., 3].any(1))[0].min() + 10]
            cols = colours(top)
            self.assertTrue({P["pink2"], P["pink3"]} <= cols, "car_a_%s sign" % d)
        for d in ("s", "n", "se", "ne"):                      # the letter blocks show on its faces
            img = load("a", d)
            top = img[:np.nonzero(img[..., 3].any(1))[0].min() + 10]
            self.assertIn(P["pink1"], colours(top), "car_a_%s sign letters" % d)

    def test_van_side_logo(self):
        for d in ("se", "e", "ne"):
            self.assertIn(P["gang1"], colours(load("b", d)), "car_b_%s logo" % d)

    def test_sedan_rear_wing(self):
        img = load("c", "e")                                   # facing east: the rear is on the left
        op = img[..., 3] > 0
        a, b = span(img)
        top = lambda x0, x1: min(np.nonzero(op[:, x])[0].min() for x in range(x0, x1))
        rear, boot = top(a, a + 5), top(a + 11, a + 16)
        self.assertLessEqual(rear, boot - 3, "the wing rises over the boot lid")


if __name__ == "__main__":
    unittest.main()
