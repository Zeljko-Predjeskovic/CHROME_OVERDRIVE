"""D16 (docs/EDITOR_SPEC.md): assets/hand/ wins over assets/fix/ wins over assets/src/, for images
and for the *_anchors.json hand positions."""
import json, os, shutil, tempfile, unittest
import numpy as np
from tools.pixgen.png import write_png
from tools.pixgen.palette import P
from tools.sprite_pack import build


def strip(colour, frames=4, cell=64):
    img = np.zeros((cell, cell * frames, 4), dtype=np.uint8)
    for k in range(frames):
        img[20:58, k * cell + 24:k * cell + 40, :3] = colour
        img[20:58, k * cell + 24:k * cell + 40, 3] = 255
    return img


def put(root, layer, group, stem, img):
    d = os.path.join(root, layer, group)
    os.makedirs(d, exist_ok=True)
    write_png(os.path.join(d, stem + ".png"), img)


def anchors(root, layer, x):
    d = os.path.join(root, layer, "player")
    os.makedirs(d, exist_ok=True)
    data = {"cell": 64, "player_idle": {"s": [{"gun": [x, 30 + k]} for k in range(4)]}}
    with open(os.path.join(d, "player_anchors.json"), "w") as f:
        json.dump(data, f)


class HandLayerTest(unittest.TestCase):
    def setUp(self):
        self.d = tempfile.mkdtemp()
        self.fix, self.src, self.hand = (os.path.join(self.d, l) for l in ("fix", "src", "hand"))
        put(self.d, "fix", "player", "player_idle_s", strip(P["blue1"]))
        put(self.d, "hand", "player", "player_idle_s", strip(P["pink2"]))
        put(self.d, "fix", "player", "player_run_s", strip(P["green1"], 6))
        put(self.d, "hand", "prop", "prop_only_hand", strip(P["warm2"], 1, 32)[:, :32])

    def tearDown(self):
        shutil.rmtree(self.d)

    def by_name(self, items):
        return {(i.name, i.dir): i for i in items}

    def test_hand_wins_over_fix(self):
        items = self.by_name(build.collect(self.fix, self.src, hand_root=self.hand))
        idle = items[("player_idle", "s")]
        self.assertEqual(idle.origin, "hand")
        self.assertTrue(idle.path.startswith(self.hand))
        on = idle.img[..., 3] > 0
        self.assertEqual({tuple(int(v) for v in c) for c in idle.img[on][:, :3]}, {P["pink2"]})

    def test_fix_still_used_where_no_hand_file_exists_and_hand_only_files_are_packed(self):
        items = self.by_name(build.collect(self.fix, self.src, hand_root=self.hand))
        self.assertEqual(items[("player_run", "s")].origin, "fix")
        self.assertEqual(items[("prop_only_hand", None)].origin, "hand")

    def test_hand_wins_over_src(self):
        put(self.d, "src", "player", "player_hit_s", strip(P["blue1"], 2))
        put(self.d, "hand", "player", "player_hit_s", strip(P["pink2"], 2))
        items = self.by_name(build.collect(self.fix, self.src, hand_root=self.hand))
        self.assertEqual(items[("player_hit", "s")].origin, "hand")

    def test_hand_anchors_win_over_fix_anchors(self):
        anchors(self.d, "fix", 10)
        anchors(self.d, "hand", 40)
        items = self.by_name(build.collect(self.fix, self.src, hand_root=self.hand))
        self.assertEqual(items[("player_idle", "s")].hands, [(40, 30), (40, 31), (40, 32), (40, 33)])

    def test_fix_anchors_used_when_hand_has_none(self):
        anchors(self.d, "fix", 10)
        items = self.by_name(build.collect(self.fix, self.src, hand_root=self.hand))
        self.assertEqual(items[("player_idle", "s")].hands[0], (10, 30))

    def test_trash_of_reverted_hand_files_is_ignored(self):
        put(self.d, "hand", ".trash/player", "player_run_s", strip(P["pink2"], 6))
        items = self.by_name(build.collect(self.fix, self.src, hand_root=self.hand))
        self.assertEqual(items[("player_run", "s")].origin, "fix")

    def test_default_hand_root_is_assets_hand_only_for_the_real_fix_root(self):
        self.assertEqual(build.HAND, os.path.join(build.ROOT, "assets", "hand"))
        # a test fix root must not pick up whatever is painted in the real assets/hand
        self.assertIsNone(build.hand_root_for(self.fix))
        self.assertEqual(build.hand_root_for(build.FIX), build.HAND)

    def test_build_counts_hand_items(self):
        st = build.build(self.fix, self.src, os.path.join(self.d, "out", "chrome.pak"), hand_root=self.hand)
        self.assertEqual(st["hand"], 2)
        self.assertEqual(st["fix"], 1)

    def test_size_rule_is_shared(self):
        self.assertEqual(build.size_problems("player_idle", (64, 64), 4), [])
        self.assertEqual(len(build.size_problems("player_idle", (64, 64), 3)), 1)
        self.assertEqual(len(build.size_problems("player_idle", (32, 64), 4)), 1)


if __name__ == "__main__":
    unittest.main()
