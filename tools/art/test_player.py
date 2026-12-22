"""Tests for the player art (docs/ASSETS.md 5.1). The expected list is written out here on purpose,
independent of the generator, so a missing or wrongly sized file goes red."""
import json, os, unittest
import numpy as np
from tools.pixgen.png import read_png
from tools.pixgen.sheet import check, FIX, PREVIEW
from tools.pixgen.palette import P

D5 = ("s", "se", "e", "ne", "n")
# name: (cell w, cell h, frames, directions)
EXPECTED = {
    "player_idle": (64, 64, 4, D5), "player_run": (64, 64, 6, D5), "player_dash": (64, 64, 3, D5),
    "player_katana_light1": (64, 64, 4, D5), "player_katana_light2": (64, 64, 4, D5),
    "player_katana_light3": (64, 64, 5, D5), "player_katana_heavy": (64, 64, 6, D5),
    "player_hammer_light1": (64, 64, 5, D5), "player_hammer_light2": (64, 64, 5, D5),
    "player_hammer_heavy": (64, 64, 7, D5),
    "player_guard": (64, 64, 2, D5), "player_parry": (64, 64, 3, D5), "player_shoot": (64, 64, 3, D5),
    "player_hack": (64, 64, 3, D5), "player_armblade": (64, 64, 4, D5), "player_switch": (64, 64, 2, D5),
    "player_hit": (64, 64, 2, D5), "player_stagger": (64, 64, 4, D5),
    "player_finisher_katana": (64, 64, 8, ("s", "e", "n")), "player_death": (64, 64, 6, ("s", "e")),
    "weapon_pistol": (32, 16, 2, D5), "weapon_shotgun": (32, 16, 2, D5),
}
SINGLE = {"player_ref": (256, 256), "portrait_player": (64, 64)}
DIR = os.path.join(FIX, "player")


def files():
    for name, (w, h, n, dirs) in EXPECTED.items():
        for d in dirs:
            yield "%s_%s" % (name, d), (w * n, h), w


class PlayerArtTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from tools.art import player          # generation must run without errors
        player.main(quiet=True)

    def load(self, name):
        p = os.path.join(DIR, name + ".png")
        self.assertTrue(os.path.exists(p), "missing " + p)
        return read_png(p)

    def test_every_listed_file_exists_with_exact_size(self):
        for name, (w, h), _ in files():
            img = self.load(name)
            self.assertEqual((img.shape[1], img.shape[0]), (w, h), name)
        for name, (w, h) in SINGLE.items():
            img = self.load(name)
            self.assertEqual((img.shape[1], img.shape[0]), (w, h), name)

    def test_no_unlisted_files(self):
        want = {n for n, _, _ in files()} | set(SINGLE) | {"player_anchors"}
        have = {os.path.splitext(f)[0] for f in os.listdir(DIR)}
        self.assertEqual(have - want, set())

    def test_palette_colour_count_and_reserved_colours(self):
        for name, _, _ in files():
            self.assertEqual(check(self.load(name)), [], name)
        for name in SINGLE:
            self.assertEqual(check(self.load(name)), [], name)

    def test_feet_anchor_row_58_and_centred_in_idle(self):
        for d in D5:
            img = self.load("player_idle_" + d)
            for f in range(4):
                cell = img[:, f * 64:(f + 1) * 64]
                ys, xs = np.nonzero(cell[..., 3])
                self.assertEqual(ys.max(), 58, "idle_%s frame %d" % (d, f))
                # body (rows of hips/legs, weapon excluded by taking the torso band) centred on 32
                band = np.nonzero(cell[30:40, :, 3])[1]
                centre = (band.min() + band.max()) / 2.0
                self.assertLessEqual(abs(centre - 32), 4.5, "idle_%s frame %d centre %.1f" % (d, f, centre))

    def test_every_frame_has_a_figure_and_uses_the_outline(self):
        for name, _, w in files():
            img = self.load(name)
            for f in range(img.shape[1] // w):
                cell = img[:, f * w:(f + 1) * w]
                self.assertGreater(int(cell[..., 3].astype(bool).sum()), 20 if w == 32 else 300, "%s f%d" % (name, f))
                self.assertTrue(np.any(np.all(cell[..., :3] == P["night0"], -1) & (cell[..., 3] > 0)), name)

    def test_no_single_stray_pixels(self):
        for name, _, _ in files():
            a = self.load(name)[..., 3] > 0
            n = np.zeros(a.shape, dtype=int)
            pad = np.pad(a, 1)
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    if dx or dy:
                        n += pad[1 + dy:1 + dy + a.shape[0], 1 + dx:1 + dx + a.shape[1]]
            self.assertFalse(np.any(a & (n == 0)), name)

    def test_attacks_change_between_frames(self):
        # a wind-up first frame that differs from the strike frame (H1)
        for name in ("player_katana_light1", "player_hammer_light1", "player_hammer_heavy", "player_katana_heavy"):
            img = self.load(name + "_se")
            f0, f2 = img[:, :64], img[:, 128:192]
            self.assertGreater(int(np.any(f0 != f2, -1).sum()), 150, name)

    def test_anchor_file_has_hands_for_shoot(self):
        with open(os.path.join(DIR, "player_anchors.json")) as f:
            j = json.load(f)
        for d in D5:
            hands = j["player_shoot"][d]
            self.assertEqual(len(hands), 3)
            for h in hands:
                self.assertTrue(0 <= h["gun"][0] < 64 and 0 <= h["gun"][1] < 64)
        self.assertEqual(j["weapon_grip"], [16, 8])

    def test_preview_written(self):
        self.assertTrue(os.path.exists(os.path.join(PREVIEW, "player.png")))


if __name__ == "__main__":
    unittest.main()
