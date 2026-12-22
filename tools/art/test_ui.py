"""docs/ASSETS.md 5.7: HUD, icons, menus, font, logo, title background."""
import unittest
import numpy as np
from tools.art import ui_checks as U
from tools.pixgen.palette import P

# PROGRESSION_SPEC R5 (12 upgrades) and R16 (6 implants), short English snake names
UPGRADES = ["blood_mirror", "spark_trail", "data_harvest", "drum_mag", "coolant_loop",
            "bullet_reflection", "blood_rush", "ground_breaker", "mono_edge", "breaker",
            "second_pulse", "chrome_skin"]
IMPLANTS = ["weakpoint_optics", "data_optics", "scythe_arms", "subdermal_armor",
            "phantom_core", "reflex_tuner"]

UI = {"hud_frame_top_left": (128, 64, 1), "hud_frame_slot": (32, 32, 1),
      "card_frame": (128, 128, 1), "shop_frame": (256, 256, 1),
      "minimap_icons": (8, 8, 6), "font_main": (128, 64, 1), "logo_title": (256, 64, 1)}
for n in ("katana", "hammer", "pistol", "shotgun"):
    UI["icon_weapon_" + n] = (32, 32, 1)
for n in ("block", "short", "odbreak"):
    UI["icon_hack_" + n] = (32, 32, 1)
for n in ("burn", "slow", "blocked", "jammed", "stun", "odblocked"):
    UI["icon_status_" + n] = (16, 16, 1)
for n in UPGRADES:
    UI["icon_upgrade_" + n] = (32, 32, 1)
for n in IMPLANTS:
    UI["icon_implant_" + n] = (32, 32, 1)
for n in ("credits", "ram", "hp", "item"):
    UI["icon_pickup_" + n] = (16, 16, 2)


class UiTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from tools.art import ui
        ui.main()

    def test_every_file_has_the_listed_size_and_at_most_16_colours(self):
        self.assertEqual(len(UPGRADES), 12)
        self.assertEqual(len(IMPLANTS), 6)
        for name, (w, h, n) in UI.items():
            U.assert_asset(self, "ui", name, w, h, n, max_colors=16)

    def test_title_background_full_palette(self):
        U.assert_asset(self, "ui", "title_background", 480, 272, 1, max_colors=0)
        img = U.load("ui", "title_background")
        self.assertTrue(np.all(img[..., 3] == 255), "title background is opaque")
        self.assertGreater(len({tuple(c) for c in img[..., :3].reshape(-1, 3)}), 16)

    def test_icons_are_distinct_and_readable(self):
        names = [n for n in UI if n.startswith("icon_") and UI[n][0] == 32]
        imgs = [U.load("ui", n) for n in names]
        for i in range(len(imgs)):
            for j in range(i + 1, len(imgs)):
                self.assertFalse(np.array_equal(imgs[i], imgs[j]), "%s == %s" % (names[i], names[j]))
        light = {P["metal3"], P["metal4"]}
        for n, img in zip(names, imgs):
            inner = img[6:26, 6:26]
            cnt = sum(1 for c in inner.reshape(-1, 4) if c[3] and tuple(int(v) for v in c[:3]) in light)
            self.assertGreaterEqual(cnt, 25, n + ": light-metal glyph too small")

    def test_font_has_96_distinct_glyphs_space_is_empty(self):
        img = U.load("ui", "font_main")
        glyphs = [img[r * 8:(r + 1) * 8, c * 8:(c + 1) * 8] for r in range(6) for c in range(16)]
        self.assertEqual(len(glyphs), 96)
        self.assertFalse(np.any(glyphs[0][..., 3]), "space must be empty")
        seen = set()
        for i, g in enumerate(glyphs[1:], 33):
            self.assertTrue(np.any(g[..., 3]), "glyph %d empty" % i)
            key = g.tobytes()
            self.assertNotIn(key, seen, "glyph %r duplicates another" % chr(i))
            seen.add(key)

    def test_pickups_glint_between_frames(self):
        for n in ("credits", "ram", "hp", "item"):
            a, b = U.cells(U.load("ui", "icon_pickup_" + n), 16, 16)
            self.assertFalse(np.array_equal(a, b), n)

    def test_no_stray_single_pixels(self):
        for name in UI:
            if name != "font_main":   # the font has '.' and ':' by design
                self.assertEqual(U.isolated_pixels(U.load("ui", name)), 0, name)

    def test_preview(self):
        U.preview_exists(self, "ui")


if __name__ == "__main__":
    unittest.main()
