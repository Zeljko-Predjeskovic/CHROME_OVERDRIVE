"""Tests for the enemy art (docs/ASSETS.md 5.2): generation runs, every file exists with the
exact strip size, passes the palette/colour checks, and the anchors hold."""
import os, unittest
import numpy as np
from tools.pixgen.png import read_png
from tools.pixgen.sheet import check, FIX

ALL5 = ("s", "se", "e", "ne", "n")
DEATH = ("s", "e")
DRONE_DIRS = ("s", "e", "n")

# (name, frames, directions, cell) straight from the ASSETS.md 5.2 table
HUMAN = 64
LIST = []
def _set(prefix, anims):
    for a, n in anims:
        LIST.append((prefix + "_" + a, n, DEATH if a == "death" else ALL5, HUMAN))
_set("punk", [("idle", 4), ("run", 6), ("attack", 5), ("hit", 2), ("stagger", 4), ("death", 6)])
_set("gunslinger", [("idle", 4), ("run", 6), ("aim", 2), ("shoot", 3), ("hack", 3), ("hit", 2),
                    ("stagger", 4), ("death", 6)])
_set("shield", [("idle", 4), ("run", 6), ("attack", 5), ("hit", 2), ("stagger", 4), ("death", 6),
                ("block", 2)])
# razor = the player's katana set without hammer (5.1), plus _od (2)
_set("razor", [("idle", 4), ("run", 6), ("dash", 3), ("katana_light1", 4), ("katana_light2", 4),
               ("katana_light3", 5), ("katana_heavy", 6), ("guard", 2), ("parry", 3), ("hit", 2),
               ("stagger", 4), ("death", 6), ("od", 2)])
for a, n in [("fly", 4), ("shoot", 3), ("low", 2), ("hit", 2), ("death", 5)]:
    LIST.append(("drone_" + a, n, DRONE_DIRS, 48))
# B20 (A30): the mini drone of the swarm, half size, the same animation names
for a, n in [("fly", 4), ("shoot", 3), ("low", 2), ("hit", 2), ("death", 5)]:
    LIST.append(("drone_mini_" + a, n, DRONE_DIRS, 24))
REFS = [("punk_ref", 256), ("gunslinger_ref", 256), ("shield_ref", 256), ("razor_ref", 256),
        ("drone_ref", 128)]

D = os.path.join(FIX, "enemy")

def load(name):
    return read_png(os.path.join(D, name + ".png"))

def cells(img, cw):
    return [img[:, i * cw:(i + 1) * cw] for i in range(img.shape[1] // cw)]

class EnemyArtTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from tools.art import enemy
        enemy.build(preview=True)

    def test_every_strip_exists_with_exact_size_and_passes_check(self):
        for name, n, dirs, cell in LIST:
            for d in dirs:
                img = load("%s_%s" % (name, d))
                self.assertEqual(img.shape[:2], (cell, cell * n), "%s_%s" % (name, d))
                self.assertEqual(check(img), [], "%s_%s" % (name, d))

    def test_refs(self):
        for name, size in REFS:
            img = load(name)
            self.assertEqual(img.shape[:2], (size, size), name)
            self.assertEqual(check(img), [], name)

    def test_no_extra_files(self):
        want = {"%s_%s.png" % (n, d) for n, _, ds, _ in LIST for d in ds} | {n + ".png" for n, _ in REFS}
        self.assertEqual(set(os.listdir(D)), want)

    def test_at_most_16_colours_per_character_over_all_files(self):
        for prefix in ("punk", "gunslinger", "shield", "razor", "drone"):
            cols = set()
            for f in os.listdir(D):
                if f.startswith(prefix + "_"):
                    img = read_png(os.path.join(D, f))
                    cols |= {tuple(int(v) for v in c) for c in img[img[..., 3] > 0][:, :3]}
            self.assertLessEqual(len(cols), 16, prefix)

    def test_feet_anchor_row_58_and_centred_in_idle(self):
        for prefix in ("punk", "gunslinger", "shield", "razor"):
            for d in ALL5:
                for c in cells(load("%s_idle_%s" % (prefix, d)), 64):
                    rows = np.nonzero(c[..., 3].any(1))[0]
                    self.assertEqual(rows.max(), 58, "%s_idle_%s" % (prefix, d))
                    legs = np.nonzero(c[46:58, :, 3])[1]        # leg area, no weapon
                    self.assertLessEqual(abs(legs.mean() - 32), 2.5, "%s_idle_%s" % (prefix, d))

    def test_figure_heights(self):
        # A1: figures 44-48 px, elite (razor) up to 52, measured in idle s without weapon reach
        for prefix, lo, hi in (("punk", 42, 49), ("gunslinger", 42, 49), ("shield", 42, 49),
                               ("razor", 46, 54)):
            c = cells(load("%s_idle_s" % prefix), 64)[0]
            rows = np.nonzero(c[..., 3].any(1))[0]
            h = rows.max() - rows.min() + 1
            self.assertTrue(lo <= h <= hi, "%s height %d" % (prefix, h))

    def test_drone_shadow_anchor(self):
        for d in DRONE_DIRS:
            for c in cells(load("drone_fly_%s" % d), 48):
                rows = np.nonzero(c[..., 3].any(1))[0]
                self.assertEqual(rows.max(), 41, d)                  # shadow rows 39..41, centre 40
                cols = np.nonzero(c[39:42, :, 3])[1]
                self.assertLessEqual(abs((cols.min() + cols.max()) / 2 - 23.5), 1, d)

    def test_mini_drone_is_half_size_with_its_shadow_on_row_20(self):
        for d in DRONE_DIRS:
            big = cells(load("drone_fly_%s" % d), 48)[0]
            for c in cells(load("drone_mini_fly_%s" % d), 24):
                rows = np.nonzero(c[..., 3].any(1))[0]
                self.assertEqual(rows.max(), 21, d)                  # shadow rows 20..21, centre 20
                cols = np.nonzero(c[20:22, :, 3])[1]
                self.assertLessEqual(abs((cols.min() + cols.max()) / 2 - 11.5), 1, d)
                w = np.nonzero(c[..., 3].any(0))[0]
                bw = np.nonzero(big[..., 3].any(0))[0]
                self.assertLessEqual(abs((w.max() - w.min() + 1) / float(bw.max() - bw.min() + 1) - 0.5), 0.12, d)

    def test_animations_move_and_attacks_start_with_a_windup(self):
        # every frame differs from the next one; frame 0 of an attack is not the idle pose
        for name, n, dirs, cell in LIST:
            for d in dirs:
                cs = cells(load("%s_%s" % (name, d)), cell)
                for i in range(len(cs) - 1):
                    self.assertFalse(np.array_equal(cs[i], cs[i + 1]), "%s_%s frame %d" % (name, d, i))
        for name in ("punk_attack", "shield_attack", "razor_katana_light1", "razor_katana_heavy",
                     "gunslinger_shoot"):
            idle = cells(load(name.split("_")[0] + "_idle_s"), 64)[0]
            first = cells(load(name + "_s"), 64)[0]
            self.assertGreater(int((idle[..., 3] != first[..., 3]).sum()), 40, name)

    def test_preview_written(self):
        from tools.pixgen.sheet import PREVIEW
        self.assertTrue(os.path.exists(os.path.join(PREVIEW, "enemy.png")))

if __name__ == "__main__":
    unittest.main()
