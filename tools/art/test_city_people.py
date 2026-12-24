"""B23 city people (docs/CITY_SPEC.md C35, C38; docs/ASSETS.md "City (B23)"): the five new NPCs,
civilians a-f, cars a-c and the eight portraits. Sizes, frame counts, T4 colour limit, feet on row 58
and centre column 32, wheels on row 58."""
import os
import unittest
import numpy as np
from tools.pixgen.png import read_png
from tools.pixgen.sheet import FIX, check, PREVIEW
from tools.pixgen.palette import RESERVED
from tools.sprite_pack import spec

DIRS = spec.DIRS
T4 = 15                      # 16 CLUT entries, index 0 transparent (A16)


def load(group, stem):
    return read_png(os.path.join(FIX, group, stem + ".png"))


def cells(img, w):
    return [img[:, k * w:(k + 1) * w] for k in range(img.shape[1] // w)]


def colours(img):
    return {tuple(int(v) for v in c) for c in img[img[..., 3] > 0][:, :3]}


def feet(fr):
    rows = np.nonzero(fr[..., 3].any(axis=1))[0]
    low = rows.max()
    cols = np.nonzero(fr[low - 2:low + 1, :, 3].any(axis=0))[0]
    return low, (cols.min() + cols.max() + 1) / 2.0


class CityPeopleTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from tools.art import city_people
        city_people.main()

    def people(self):
        out = ["npc_%s_s" % n for n in spec.CITY_NPCS]
        for c in spec.CITY_CIVS:
            out += ["civ_%s_walk_%s" % (c, d) for d in DIRS] + ["civ_%s_idle_s" % c]
        return out

    def test_sizes_and_frames(self):
        for stem in self.people():
            _, cell, n = spec.CITY[stem]
            self.assertEqual(load("prop", stem).shape[:2], (64, 64 * n), stem)
        for c in spec.CITY_CARS:
            for d in DIRS:
                self.assertEqual(load("prop", "car_%s_%s" % (c, d)).shape[:2], (64, 96))
        for n in spec.CITY_PORTRAITS:
            self.assertEqual(load("ui", "portrait_" + n).shape[:2], (64, 64))

    def test_t4_colour_limit_palette_no_signal_colours(self):
        stems = [("prop", s) for s in self.people()] + \
                [("prop", "car_%s_%s" % (c, d)) for c in spec.CITY_CARS for d in DIRS] + \
                [("ui", "portrait_" + n) for n in spec.CITY_PORTRAITS]
        for g, s in stems:
            img = load(g, s)
            self.assertEqual(check(img, max_colors=T4), [], s)
            self.assertFalse(colours(img) & set(RESERVED), s)

    def test_every_frame_drawn_and_animated(self):
        for stem in self.people():
            fr = cells(load("prop", stem), 64)
            for k, f in enumerate(fr):
                self.assertTrue(f[..., 3].any(), "%s frame %d empty" % (stem, k))
            self.assertFalse(all(np.array_equal(fr[0], f) for f in fr[1:]), stem + " does not move")

    def test_figures_stand_on_row_58_centre_32(self):
        for stem in ["npc_%s_s" % n for n in spec.CITY_NPCS] + ["civ_%s_idle_s" % c for c in spec.CITY_CIVS]:
            for k, f in enumerate(cells(load("prop", stem), 64)):
                low, cx = feet(f)
                self.assertEqual(low, 58, "%s frame %d feet row %d" % (stem, k, low))
                self.assertLessEqual(abs(cx - 32), 3, "%s frame %d centre %.1f" % (stem, k, cx))
        for c in spec.CITY_CIVS:
            for d in DIRS:
                lows = [feet(f)[0] for f in cells(load("prop", "civ_%s_walk_%s" % (c, d)), 64)]
                self.assertEqual(max(lows), 58, "civ_%s_walk_%s" % (c, d))   # a foot down every cycle
                self.assertGreaterEqual(min(lows), 55, "civ_%s_walk_%s" % (c, d))   # bob <= 3 px

    def test_figure_height_fits_the_cast(self):
        for stem in ["npc_%s_s" % n for n in spec.CITY_NPCS] + ["civ_%s_idle_s" % c for c in spec.CITY_CIVS]:
            f = cells(load("prop", stem), 64)[0]
            rows = np.nonzero(f[..., 3].any(axis=1))[0]
            self.assertTrue(36 <= rows.max() - rows.min() + 1 <= 52, "%s %d px" % (stem, rows.max() - rows.min() + 1))

    def test_civilians_are_distinct(self):
        imgs = [cells(load("prop", "civ_%s_idle_s" % c), 64)[0] for c in spec.CITY_CIVS]
        for i in range(len(imgs)):
            for j in range(i + 1, len(imgs)):
                a, b = imgs[i], imgs[j]
                sil = ((a[..., 3] > 0) != (b[..., 3] > 0)).sum()
                col = (colours(a) ^ colours(b))
                self.assertTrue(sil >= 25 or len(col) >= 4, "civ %s and %s look alike" % ("abcdef"[i], "abcdef"[j]))

    def test_cars_stand_on_row_58_with_lights(self):
        from tools.pixgen.palette import P
        lights = {P["warm4"], P["metal4"], P["warm3"]}
        tail = {P["accent1"], P["pink2"], P["pink3"]}
        for c in spec.CITY_CARS:
            for d in DIRS:
                img = load("prop", "car_%s_%s" % (c, d))
                rows = np.nonzero(img[..., 3].any(axis=1))[0]
                self.assertEqual(rows.max(), 58, "car_%s_%s bottom row %d" % (c, d, rows.max()))
                cols = colours(img)
                if d in ("s", "se", "e"):
                    self.assertTrue(cols & lights, "car_%s_%s headlights" % (c, d))
                if d in ("n", "ne", "e"):
                    self.assertTrue(cols & tail, "car_%s_%s taillights" % (c, d))

    def test_portraits_are_busts_filling_the_frame(self):
        for n in spec.CITY_PORTRAITS:
            img = load("ui", "portrait_" + n)
            op = img[..., 3] > 0
            self.assertGreater(op.mean(), 0.35, n)
            self.assertTrue(op[63].any(), n + " bust reaches the bottom edge")

    def test_contact_sheet(self):
        self.assertTrue(os.path.exists(os.path.join(PREVIEW, "city_people.png")))


if __name__ == "__main__":
    unittest.main()
