"""Atlas packing (tools/sprite_pack/atlas.py): no overlap, inside the page, power-of-two pages."""
import random, unittest
from tools.sprite_pack import atlas


def overlaps(a, b):
    return a[0] < b[0] + b[2] and b[0] < a[0] + a[2] and a[1] < b[1] + b[3] and b[1] < a[1] + a[3]


class AtlasTest(unittest.TestCase):
    def check(self, sizes, max_w, max_h, min_w=16):
        place, pages = atlas.pack(sizes, max_w, max_h, min_w=min_w)
        self.assertEqual(len(place), len(sizes))
        for (w, h) in pages:
            self.assertTrue(w & (w - 1) == 0 and h & (h - 1) == 0, (w, h))
            self.assertLessEqual(w, max_w); self.assertLessEqual(h, max_h)
            self.assertGreaterEqual(w, min_w); self.assertGreaterEqual(h, 8)
        rects = {}
        for (pg, x, y), (w, h) in zip(place, sizes):
            pw, ph = pages[pg]
            self.assertTrue(0 <= x and x + w <= pw and 0 <= y and y + h <= ph, (pg, x, y, w, h, pw, ph))
            for r in rects.get(pg, []):
                self.assertFalse(overlaps((x, y, w, h), r), "overlap on page %d" % pg)
            rects.setdefault(pg, []).append((x, y, w, h))
        return place, pages

    def test_random_rects_never_overlap(self):
        rnd = random.Random(7)
        sizes = [(rnd.randint(1, 64), rnd.randint(1, 64)) for _ in range(300)]
        place, pages = self.check(sizes, 256, 256)
        self.assertGreater(len(pages), 1)            # 300 rects do not fit one 256 page

    def test_page_shrinks_to_smallest_power_of_two(self):
        place, pages = self.check([(64, 64)] * 2, 512, 512, min_w=32)
        self.assertEqual(pages, [(128, 64)])

    def test_min_width_is_kept(self):
        place, pages = self.check([(8, 8)], 512, 512, min_w=32)
        self.assertEqual(pages, [(32, 8)])

    def test_empty_rects_take_no_space(self):
        place, pages = self.check([(0, 0), (16, 16)], 64, 64)
        self.assertEqual(len(pages), 1)

    def test_too_big_raises(self):
        with self.assertRaises(ValueError):
            atlas.pack([(600, 10)], 512, 512)


if __name__ == "__main__":
    unittest.main()
