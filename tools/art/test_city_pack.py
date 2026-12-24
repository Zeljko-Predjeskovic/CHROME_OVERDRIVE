"""B23: every city name of tools/sprite_pack/spec.CITY exists in assets/fix, packs with its cell,
frame count and anchor, and the city pages come after every run page (CITY_SPEC C80: the engine
loads at most GFX_PAGES_MAX pages, the run's art must never be the part that falls off)."""
import os
import re
import shutil
import tempfile
import unittest
from tools.pixgen.png import read_png
from tools.sprite_pack import build, pak, spec

FIX = build.FIX
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))


def gfx_pages_max():
    txt = open(os.path.join(ROOT, "src", "gfx.h")).read()
    return int(re.search(r"#define GFX_PAGES_MAX (\d+)", txt).group(1))


class CityPackTest(unittest.TestCase):
    def test_every_spec_name_exists_with_its_cell_and_frames(self):
        for stem, (group, (w, h), n) in spec.CITY.items():
            p = os.path.join(FIX, group, stem + ".png")
            self.assertTrue(os.path.exists(p), p)
            img = read_png(p)
            self.assertEqual(img.shape[:2], (h, w * n), stem)

    def test_spec_knows_every_city_name(self):
        for stem, (_, cell, n) in spec.CITY.items():
            name, d = spec.parse(stem)
            sp = spec.info(name)
            self.assertEqual(tuple(sp.cell), tuple(cell), stem)
            self.assertEqual(sp.frames or 1, n, stem)
            self.assertTrue(spec.is_city(name), stem)
            if stem.startswith(("civ_", "car_", "npc_")):
                self.assertIn(d, spec.DIRS, stem)
            self.assertEqual(sp.kind, "texture" if stem.startswith("tex_") else "sprite", stem)

    def test_city_pack_names_cells_frames_anchors(self):
        tmp = tempfile.mkdtemp()
        try:
            for stem, (group, _, _) in spec.CITY.items():
                os.makedirs(os.path.join(tmp, group), exist_ok=True)
                shutil.copy(os.path.join(FIX, group, stem + ".png"), os.path.join(tmp, group, stem + ".png"))
            warn = []
            items = build.collect(tmp, None, (), warn.append)
            pk = pak.read(build.build_pak(items, warn.append))
        finally:
            shutil.rmtree(tmp)
        self.assertEqual([w for w in warn if "colours" in w or "frames" in w or "cell" in w], [])
        for stem, (_, (w, h), n) in spec.CITY.items():
            name, d = spec.parse(stem)
            s = pk.find(name, d)
            self.assertIsNotNone(s, stem)
            self.assertEqual(tuple(s.cell), (w, h), stem)
            self.assertEqual(s.n_frames, n, stem)
            f = pk.frames[s.first_frame]
            pg = pk.pages[f.page]
            if stem.startswith("tex_"):
                self.assertEqual(pg.kind, pak.PAGE_TEXTURE, stem)
                self.assertEqual((pg.w, pg.h), (w, h), stem)
            if stem.startswith(("civ_", "npc_")):
                self.assertEqual(tuple(s.anchor), (32, 58), stem)
            elif stem.startswith("car_"):
                self.assertEqual(tuple(s.anchor), (48, 58), stem)
            elif stem.startswith("prop_"):
                self.assertEqual(tuple(s.anchor), (w // 2, h - 1), stem)

    def test_city_pages_come_after_every_run_page(self):
        items = build.collect(FIX, build.SRC, (), lambda m: None, hand_root=None)
        city = [i for i in items if spec.is_city(i.name)]
        run = [i for i in items if not spec.is_city(i.name)]
        self.assertTrue(city and run)
        self.assertGreater(min(build.priority(i.name) for i in city), max(build.priority(i.name) for i in run))
        pk_run = pak.read(build.build_pak(run))
        self.assertLessEqual(len(pk_run.pages), gfx_pages_max(), "the run's own pages must fit GFX_PAGES_MAX")


if __name__ == "__main__":
    unittest.main()


class PageLimitTest(unittest.TestCase):
    """C80: the engine drops every pak page past GFX_PAGES_MAX without a sound, so the built pak
    (run + city pages) has to fit the limit as a whole."""
    def test_the_built_pak_fits_gfx_pages_max(self):
        p = os.path.join(ROOT, "assets", "build", "chrome.pak")
        if not os.path.exists(p):
            self.skipTest("no assets/build/chrome.pak (make assets)")
        pk = pak.read(open(p, "rb").read())
        self.assertLessEqual(len(pk.pages), gfx_pages_max())
