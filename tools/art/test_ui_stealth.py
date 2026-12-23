"""B20 UI art (docs/STEALTH_SPEC.md asset list, ASSETS A31/A32): alert marks, objective icons,
keycard, camera-off, the objective panel; the bottom-right level frame and the shop frame with
code-drawn rows. Layout numbers are shared with src/game/hud_art.h (checked here)."""
import os
import re
import unittest
import numpy as np
from tools.art import ui_checks as U
from tools.pixgen.palette import P
from tools.pixgen.sheet import ROOT

STEALTH = {"icon_alert_suspicious": (16, 16), "icon_alert_spotted": (16, 16),
           "icon_obj_code": (32, 32), "icon_obj_hostage": (32, 32), "icon_obj_data": (32, 32),
           "icon_obj_exit": (32, 32), "icon_keycard": (32, 32), "icon_camera_off": (32, 32),
           "hud_obj_panel": (128, 40)}
B20 = dict(STEALTH, hud_frame_bottom_right=(160, 32))
LIGHT = {P["metal3"], P["metal4"]}


def light_count(img):
    return sum(1 for c in img.reshape(-1, 4) if c[3] and tuple(int(v) for v in c[:3]) in LIGHT)


def c_defines():
    with open(os.path.join(ROOT, "src", "game", "hud_art.h")) as f:
        return {m.group(1): int(m.group(2)) for m in re.finditer(r"#define (HUD_\w+)\s+(-?\d+)\b", f.read())}


class UiStealthTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from tools.art import ui, ui_stealth
        ui.main()
        ui_stealth.main()

    def test_sizes_palette_16_colours_no_strays(self):
        for name, (w, h) in B20.items():
            img = U.assert_asset(self, "ui", name, w, h, 1, max_colors=16)
            self.assertEqual(U.isolated_pixels(img), 0, name)

    def test_icons_distinct_with_a_readable_light_glyph(self):
        names = [n for n in STEALTH if n.startswith("icon_")]
        imgs = [U.load("ui", n) for n in names]
        for i in range(len(imgs)):
            for j in range(i + 1, len(imgs)):
                self.assertFalse(np.array_equal(imgs[i], imgs[j]), names[i] + " == " + names[j])
        for n, img in zip(names, imgs):
            if STEALTH[n][0] == 32:
                self.assertGreaterEqual(light_count(img[6:26, 6:26]), 25, n)

    def test_alert_marks_differ_in_colour(self):
        # "?" is warm (suspicious), "!" is red (spotted); both carry a bright highlight
        q, x = U.load("ui", "icon_alert_suspicious"), U.load("ui", "icon_alert_spotted")
        cols = lambda a: {tuple(int(v) for v in c[:3]) for c in a.reshape(-1, 4) if c[3]}
        self.assertIn(P["warm3"], cols(q))
        self.assertIn(P["accent1"], cols(x))
        self.assertNotIn(P["accent1"], cols(q))
        for a in (q, x):
            ys = np.nonzero(a[..., 3])[0]
            self.assertGreaterEqual(ys.max() - ys.min() + 1, 12, "mark too small")

    def test_objective_panel_has_a_see_through_icon_well_and_dark_troughs(self):
        from tools.art.ui_stealth import HUD_OBJ_LAYOUT as L
        img = U.load("ui", "hud_obj_panel")
        x, y, w, h = L["icon"]
        self.assertTrue(np.all(img[y + 2:y + h - 2, x + 2:x + w - 2, 3] == 0), "icon well must be transparent")
        for key in ("text", "bar"):
            x, y, w, h = L[key]
            inner = img[y:y + h, x:x + w]
            self.assertTrue(np.all(inner[..., 3] == 255), key)
            self.assertTrue(np.all(np.all(inner[1:, :, :3] == P["night0"], axis=-1)), key + " trough is not dark")

    def test_bottom_right_frame_has_the_xp_trough(self):
        from tools.art.ui import HUD_BR_LAYOUT as L
        img = U.load("ui", "hud_frame_bottom_right")
        x, y, w, h = L["xp_bar"]
        self.assertTrue(np.all(np.all(img[y + 1:y + h, x:x + w, :3] == P["night0"], axis=-1)))
        self.assertTrue(np.all(img[y:y + h, x:x + w, 3] == 255))

    def test_shop_frame_list_is_free_for_code_rows(self):
        # B20: the list area is one dark panel (rows, icons and prices are drawn by the code)
        from tools.art.ui import SHOP_LAYOUT as L
        img = U.load("ui", "shop_frame")
        x, y, w, h = L["list"]
        inner = img[y + 4:y + h - 4, x + 4:x + w - 4]
        dark = {P["night0"], P["night1"]}
        n = sum(1 for c in inner.reshape(-1, 4) if tuple(int(v) for v in c[:3]) in dark)
        self.assertGreater(n, inner.shape[0] * inner.shape[1] * 0.97)

    def test_c_header_uses_the_same_layout(self):
        from tools.art.ui import SHOP_LAYOUT, CARD_LAYOUT, HUD_BR_LAYOUT
        from tools.art.ui_stealth import HUD_OBJ_LAYOUT
        d = c_defines()
        for prefix, lay in (("HUD_SHOP_", SHOP_LAYOUT), ("HUD_CARD_", CARD_LAYOUT), ("HUD_BR_", HUD_BR_LAYOUT),
                            ("HUD_OBJ_", HUD_OBJ_LAYOUT)):
            for key, val in lay.items():
                if isinstance(val, tuple):
                    for suffix, v in zip(("X", "Y", "W", "H"), val):
                        self.assertEqual(d.get("%s%s_%s" % (prefix, key.upper(), suffix)), v, prefix + key + suffix)
                else:
                    self.assertEqual(d.get(prefix + key.upper()), val, prefix + key)

    def test_preview(self):
        U.preview_exists(self, "ui_stealth")


if __name__ == "__main__":
    unittest.main()
