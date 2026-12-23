"""B20 stealth facility props and the hostage (docs/STEALTH_SPEC.md asset list, ASSETS A29/A30):
sizes, frames, palette, anchors, animations."""
import os
import unittest
import numpy as np
from tools.pixgen.png import read_png
from tools.pixgen.sheet import check, FIX
from tools.pixgen.palette import RESERVED, P

# name -> (cell w, cell h, frames); the names are fixed by docs/STEALTH_SPEC.md
SPEC = {
    "prop_terminal": (32, 64, 4), "prop_server_rack": (32, 64, 4), "prop_vault_door": (64, 64, 2),
    "prop_keycard": (16, 16, 2), "prop_door_locked": (64, 64, 2), "prop_exit_hatch": (64, 32, 2),
    "prop_camera": (32, 32, 2), "prop_cache": (32, 32, 1), "prop_desk": (64, 32, 1),
    "prop_locker": (32, 64, 1), "npc_hostage_s": (64, 64, 4),
}
ANIMATED = ("prop_terminal", "prop_server_rack", "prop_keycard", "prop_camera", "npc_hostage_s")
STATES = ("prop_vault_door", "prop_door_locked", "prop_exit_hatch")   # frame 0 shut, frame 1 open
D = os.path.join(FIX, "prop")


def load(name):
    return read_png(os.path.join(D, name + ".png"))


def frames(name):
    w, h, n = SPEC[name]
    img = load(name)
    return [img[:, k * w:(k + 1) * w] for k in range(n)]


class PropFacilityTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from tools.art import prop_facility
        prop_facility.main()

    def test_every_file_exists_with_exact_size(self):
        for n, (w, h, f) in SPEC.items():
            self.assertEqual(load(n).shape[:2], (h, w * f), n)

    def test_palette_16_colours_no_reserved_every_frame_drawn(self):
        for n in SPEC:
            img = load(n)
            self.assertEqual(check(img, max_colors=16), [], n)
            cols = {tuple(int(v) for v in c) for c in img[img[..., 3] > 0][:, :3]}
            self.assertFalse(cols & set(RESERVED), n)
            for k, fr in enumerate(frames(n)):
                self.assertTrue(fr[..., 3].any(), "%s frame %d empty" % (n, k))

    def test_animations_and_states_change_between_frames(self):
        for n in ANIMATED + STATES:
            fr = frames(n)
            for k in range(1, len(fr)):
                self.assertFalse(np.array_equal(fr[k - 1], fr[k]), "%s frames %d/%d equal" % (n, k - 1, k))

    def test_states_show_a_red_then_green_lamp(self):
        # locked = accent red lamp (not signal red, A4), open = green lamp
        for n in STATES:
            shut, open_ = frames(n)
            has = lambda a, c: bool(np.all(a[..., :3] == c, axis=-1)[a[..., 3] > 0].any())
            self.assertTrue(has(shut, P["accent1"]), n + " shut: no red lamp")
            self.assertTrue(has(open_, P["green1"]), n + " open: no green lamp")

    def test_props_stand_on_the_bottom_and_are_centred(self):
        for n, (w, h, f) in SPEC.items():
            if n.startswith("npc_"):
                continue
            for k, fr in enumerate(frames(n)):
                ys, xs = np.nonzero(fr[..., 3])
                self.assertGreaterEqual(ys.max(), h - 4, "%s frame %d floats" % (n, k))
                self.assertLessEqual(abs((xs.min() + xs.max() + 1) / 2.0 - w / 2.0), w * 0.2, "%s off centre" % n)

    def test_hostage_feet_on_row_58_centred_and_seated(self):
        for k, fr in enumerate(frames("npc_hostage_s")):
            ys, xs = np.nonzero(fr[..., 3])
            self.assertEqual(ys.max(), 58, "frame %d" % k)
            self.assertLessEqual(abs((xs.min() + xs.max()) / 2.0 - 32), 2, "frame %d" % k)
            self.assertLessEqual(ys.max() - ys.min() + 1, 40, "frame %d: a sitting figure is lower" % k)
            rope = np.all(fr[..., :3] == P["warm3"], axis=-1) & (fr[..., 3] > 0)
            self.assertGreaterEqual(int(rope.sum()), 12, "frame %d: rope not visible" % k)

    def test_preview_written(self):
        from tools.pixgen.sheet import PREVIEW
        self.assertTrue(os.path.exists(os.path.join(PREVIEW, "prop_facility.png")))


if __name__ == "__main__":
    unittest.main()
