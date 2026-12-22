"""Tests for the boss group (docs/ASSETS.md 5.3): miniboss "Enforcer" and the Chrome Jackals boss."""
import os, unittest
import numpy as np
from tools.pixgen.png import read_png
from tools.pixgen.sheet import check, FIX, PREVIEW
from tools.pixgen.palette import P

DIRS = ("s", "e", "n")
MINI = {"idle": 4, "walk": 6, "attack_a": 6, "attack_b": 6, "attack_c": 6, "hit": 2, "stagger": 4, "death": 8}
BOSS = {"idle": 4, "walk": 6, "attack_a": 6, "attack_b": 6, "attack_c": 6, "phase": 8}
CELL = 128
FEET_ROW = 116


def expected():
    """name -> (width, height) for every file of the group."""
    out = {"miniboss_ref": (512, 512), "boss_ref": (512, 512)}
    for a, n in MINI.items():
        for d in DIRS:
            out["miniboss_%s_%s" % (a, d)] = (CELL * n, CELL)
    for ph in (1, 2, 3):
        for a, n in BOSS.items():
            for d in DIRS:
                out["boss_p%d_%s_%s" % (ph, a, d)] = (CELL * n, CELL)
    return out


def cells(img):
    return [img[:, i:i + CELL] for i in range(0, img.shape[1], CELL)]


def load(name):
    return read_png(os.path.join(FIX, "boss", name + ".png"))


class BossArtTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from tools.art import boss
        cls.written = boss.generate()

    def test_every_file_exists_with_the_exact_size(self):
        for name, (w, h) in expected().items():
            img = load(name)
            self.assertEqual(img.shape[:2], (h, w), name)
        self.assertEqual(set(self.written), set(expected()))

    def test_palette_colour_count_and_reserved_colours(self):
        for name in expected():
            self.assertEqual(check(load(name), max_colors=16), [], name)

    def test_boss_phases_share_one_16_colour_clut(self):
        cols = set()
        for name in expected():
            if name.startswith("boss_"):
                img = load(name)
                cols |= {tuple(int(v) for v in c) for c in img[img[..., 3] > 0][:, :3]}
        self.assertLessEqual(len(cols), 16)

    def test_feet_anchor_and_centre_in_idle(self):
        names = ["miniboss_idle_%s" % d for d in DIRS]
        names += ["boss_p%d_idle_%s" % (p, d) for p in (1, 2, 3) for d in DIRS]
        for name in names:
            for i, c in enumerate(cells(load(name))):
                ys, xs = np.nonzero(c[..., 3])
                self.assertEqual(ys.max(), FEET_ROW, "%s frame %d" % (name, i))
                # body mass centred on column 64 (weapons may stick out, so use the median column)
                self.assertLessEqual(abs(np.median(xs) - 64), 5, "%s frame %d" % (name, i))

    def test_figure_heights(self):
        for name, limit in (("miniboss_idle_s", 96), ("boss_p1_idle_s", 110)):
            c = cells(load(name))[0]
            ys, _ = np.nonzero(c[..., 3])
            h = ys.max() - ys.min() + 1
            self.assertLessEqual(h, limit + 2, name)        # + outline
            self.assertGreaterEqual(h, limit - 14, name)    # big, not a small figure in a big cell

    def test_frames_are_different_and_attacks_start_with_a_wind_up(self):
        for pre, anims in (("miniboss", MINI), ("boss_p1", BOSS), ("boss_p3", BOSS)):
            idle = cells(load("%s_idle_s" % pre))[0]
            for a in anims:
                fr = cells(load("%s_%s_s" % (pre, a)))
                for i in range(1, len(fr)):
                    self.assertFalse(np.array_equal(fr[i], fr[i - 1]), "%s_%s frame %d" % (pre, a, i))
                if a.startswith("attack"):
                    diff = np.count_nonzero(fr[0][..., 3] != idle[..., 3])
                    self.assertGreater(diff, 150, "%s_%s: frame 0 must be a clear wind-up" % (pre, a))

    def test_miniboss_slam_has_a_flat_ring_on_the_ground(self):
        idle = cells(load("miniboss_idle_s"))[0]
        _, xs0 = np.nonzero(idle[..., 3])
        for i in (4, 5):
            c = cells(load("miniboss_attack_c_s"))[i]
            ys, xs = np.nonzero(c[..., 3])
            self.assertGreater(xs.max() - xs.min(), (xs0.max() - xs0.min()) + 20)
            low = c[FEET_ROW - 30:FEET_ROW + 8]           # the ring lies flat around the feet
            pink = np.all(low[..., :3] == P["pink3"], -1) | np.all(low[..., :3] == P["pink2"], -1)
            self.assertGreater(np.count_nonzero(pink), 40)

    def test_phase_looks_differ(self):
        def count(name, col):
            img = load(name)
            return np.count_nonzero(np.all(img[..., :3] == col, -1) & (img[..., 3] > 0))
        p1o = count("boss_p1_idle_s", P["gang1"]) + count("boss_p1_idle_s", P["gang0"])
        p2o = count("boss_p2_idle_s", P["gang1"]) + count("boss_p2_idle_s", P["gang0"])
        self.assertGreater(p1o, p2o)                      # the gang coat is torn off in phase 2
        pink = lambda n: count(n, P["pink3"]) + count(n, P["pink2"])
        self.assertGreater(pink("boss_p3_idle_s"), 2 * pink("boss_p2_idle_s"))   # overdrive: more neon
        def chest_metal(n):        # chrome in the middle of the torso (the coat covers it in phase 1)
            c = cells(load(n))[0][40:80, 54:74]
            return sum(np.count_nonzero(np.all(c[..., :3] == P[k], -1)) for k in ("metal2", "metal3", "metal4"))
        self.assertGreater(chest_metal("boss_p2_idle_s"), chest_metal("boss_p1_idle_s") * 1.3)

    def test_no_stray_single_pixels(self):
        for name in ("miniboss_idle_s", "boss_p1_idle_e", "boss_p3_attack_a_n"):
            img = load(name)
            op = img[..., 3] > 0
            n = np.zeros(op.shape, dtype=int)
            n[1:] += op[:-1]; n[:-1] += op[1:]; n[:, 1:] += op[:, :-1]; n[:, :-1] += op[:, 1:]
            self.assertEqual(np.count_nonzero(op & (n == 0)), 0, name)

    def test_preview_written(self):
        self.assertTrue(os.path.exists(os.path.join(PREVIEW, "boss.png")))


if __name__ == "__main__":
    unittest.main()
