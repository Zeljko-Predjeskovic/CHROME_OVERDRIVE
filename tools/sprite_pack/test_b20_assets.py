"""B20: the stealth assets, the mini drone and the new frames reach chrome.pak with the names of
docs/STEALTH_SPEC.md, their cells, frame counts, anchors and pixels (packed from assets/fix)."""
import os
import shutil
import tempfile
import unittest
import numpy as np
from tools.pixgen.png import read_png
from tools.sprite_pack import build, pak, spec

FIX = build.FIX
# pak name -> (group, file stem, dir, cell, frames, anchor)
WANT = {
    ("prop_terminal", None): ("prop", "prop_terminal", (32, 64), 4, (16, 63)),
    ("prop_server_rack", None): ("prop", "prop_server_rack", (32, 64), 4, (16, 63)),
    ("prop_vault_door", None): ("prop", "prop_vault_door", (64, 64), 2, (32, 63)),
    ("prop_keycard", None): ("prop", "prop_keycard", (16, 16), 2, (8, 15)),
    ("prop_door_locked", None): ("prop", "prop_door_locked", (64, 64), 2, (32, 63)),
    ("prop_exit_hatch", None): ("prop", "prop_exit_hatch", (64, 32), 2, (32, 31)),
    ("prop_camera", None): ("prop", "prop_camera", (32, 32), 2, (16, 31)),
    ("prop_cache", None): ("prop", "prop_cache", (32, 32), 1, (16, 31)),
    ("prop_desk", None): ("prop", "prop_desk", (64, 32), 1, (32, 31)),
    ("prop_locker", None): ("prop", "prop_locker", (32, 64), 1, (16, 63)),
    ("npc_hostage", "s"): ("prop", "npc_hostage_s", (64, 64), 4, (32, 58)),
    ("tex_floor_facility_a", None): ("world", "tex_floor_facility_a", (64, 64), 1, (0, 0)),
    ("tex_floor_facility_b", None): ("world", "tex_floor_facility_b", (64, 64), 1, (0, 0)),
    ("tex_wall_facility_a", None): ("world", "tex_wall_facility_a", (64, 128), 1, (0, 0)),
    ("hud_obj_panel", None): ("ui", "hud_obj_panel", (128, 40), 1, (0, 0)),
    ("hud_frame_bottom_right", None): ("ui", "hud_frame_bottom_right", (160, 32), 1, (0, 0)),
    ("icon_alert_suspicious", None): ("ui", "icon_alert_suspicious", (16, 16), 1, (0, 0)),
    ("icon_alert_spotted", None): ("ui", "icon_alert_spotted", (16, 16), 1, (0, 0)),
}
for n in ("icon_obj_code", "icon_obj_hostage", "icon_obj_data", "icon_obj_exit", "icon_keycard", "icon_camera_off"):
    WANT[(n, None)] = ("ui", n, (32, 32), 1, (0, 0))
for a, n in (("fly", 4), ("shoot", 3), ("low", 2), ("hit", 2), ("death", 5)):
    for d in ("s", "e", "n"):
        WANT[("drone_mini_" + a, d)] = ("enemy", "drone_mini_%s_%s" % (a, d), (24, 24), n, (12, 20))


class B20AssetsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp()
        for (group, stem, _, _, _) in WANT.values():
            os.makedirs(os.path.join(cls.tmp, group), exist_ok=True)
            shutil.copy(os.path.join(FIX, group, stem + ".png"), os.path.join(cls.tmp, group, stem + ".png"))
        cls.warn = []
        items = build.collect(cls.tmp, None, (), cls.warn.append)
        cls.pk = pak.read(build.build_pak(items, cls.warn.append))

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp)

    def test_every_name_is_in_the_pak_with_cell_frames_and_anchor(self):
        self.assertEqual(self.warn, [])
        for (name, d), (group, stem, cell, n, anchor) in WANT.items():
            s = self.pk.find(name, d)
            self.assertIsNotNone(s, "%s %s missing" % (name, d))
            self.assertEqual(s.cell, cell, name)
            self.assertEqual(s.n_frames if hasattr(s, "n_frames") else s.n, n, name)
            self.assertEqual(s.anchor, anchor, name)

    def test_pixels_survive_the_packing(self):
        for (name, d), (group, stem, cell, n, _) in WANT.items():
            src = read_png(os.path.join(FIX, group, stem + ".png"))
            s = self.pk.find(name, d)
            for k in range(n):
                got = pak.decode_frame(self.pk, s, k)
                want = src[:, k * cell[0]:(k + 1) * cell[0]]
                self.assertTrue(np.array_equal(got[..., 3] > 0, want[..., 3] > 0), "%s frame %d alpha" % (name, k))

    def test_textures_tile_on_their_own_page_and_ui_and_props_share_the_master_clut(self):
        for (name, d), (group, *_rest) in WANT.items():
            s = self.pk.find(name, d)
            f = self.pk.frames[s.first_frame]
            pg = self.pk.pages[f.page]
            if name.startswith("tex_"):
                self.assertEqual(pg.kind, pak.PAGE_TEXTURE, name)
                self.assertEqual((pg.w, pg.h), s.cell, name)
            elif name.startswith(("prop_", "hud_")):
                self.assertEqual(pg.fmt, 8, name)
            else:
                self.assertEqual(pg.fmt, 4, name)

    def test_spec_knows_the_mini_drone(self):
        self.assertEqual(spec.parse("drone_mini_fly_s"), ("drone_mini_fly", "s"))
        self.assertEqual(spec.info("drone_mini_fly").cell, (24, 24))
        self.assertEqual(spec.info("drone_fly").cell, (48, 48))


if __name__ == "__main__":
    unittest.main()
