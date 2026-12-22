"""chrome.pak round trip (tools/sprite_pack/pak.py + build.py): write, read back, decode every frame."""
import os, struct, tempfile, unittest
import numpy as np
from tools.pixgen.png import write_png
from tools.pixgen.palette import P
from tools.sprite_pack import build, pak


def fixture_root():
    d = tempfile.mkdtemp()
    fix = os.path.join(d, "fix")
    os.makedirs(os.path.join(fix, "player")); os.makedirs(os.path.join(fix, "fx")); os.makedirs(os.path.join(fix, "world"))
    rnd = np.random.RandomState(3)
    cols = [P[k] for k in ("night0", "night2", "pink2", "pink3", "warm3", "metal2", "accent1")]
    for dname in ("s", "e"):
        a = np.zeros((64, 64 * 4, 4), dtype=np.uint8)
        for k in range(4):
            for y in range(14, 59):
                for x in range(22 + k, 42):
                    if rnd.rand() < 0.8:
                        a[y, k * 64 + x] = cols[rnd.randint(len(cols))] + (255,)
        a[58, 30:34, :] = P["night0"] + (255,)
        write_png(os.path.join(fix, "player", "player_idle_%s.png" % dname), a)
    fx = np.zeros((32, 32 * 4, 4), dtype=np.uint8)
    for k in range(4):
        fx[10:20, k * 32 + 8 + k:k * 32 + 20, :3] = 200 + k * 10; fx[10:20, k * 32 + 8 + k:k * 32 + 20, 3] = 255
    write_png(os.path.join(fix, "fx", "fx_hit_spark.png"), fx)
    t = np.zeros((64, 64, 4), dtype=np.uint8); t[..., 3] = 255
    t[..., :3] = P["night2"]; t[::7, :, :3] = P["metal1"]; t[:, ::9, :3] = P["pink0"]
    write_png(os.path.join(fix, "world", "tex_floor_test_a.png"), t)
    import json
    with open(os.path.join(fix, "player", "player_anchors.json"), "w") as f:
        json.dump({"cell": 64, "player_idle": {"e": [{"L": [30, 34], "R": [40, 33], "gun": [40 + k, 33]} for k in range(4)]}}, f)
    return d


class PakRoundTripTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.root = fixture_root()
        cls.items = build.collect(os.path.join(cls.root, "fix"), os.path.join(cls.root, "src"))
        cls.data = build.build_pak(cls.items)
        cls.pak = pak.read(cls.data)

    def test_header_version_alignment(self):
        self.assertEqual(self.data[:4], b"CHPK")
        self.assertEqual(struct.unpack_from("<HH", self.data, 4), (pak.VERSION, pak.HEADER_BYTES))
        self.assertEqual(struct.unpack_from("<I", self.data, 8)[0], len(self.data))
        self.assertEqual(len(self.data) % 16, 0)
        for pg in self.pak.pages:
            self.assertEqual(pg.off_pixels % 16, 0); self.assertEqual(pg.off_clut % 16, 0)

    def test_sprites_sorted_and_found(self):
        keys = [(s.name.encode(), pak.DIR_NAMES.index(s.dir)) for s in self.pak.sprites]   # the C binary search order
        self.assertEqual(keys, sorted(keys))
        s = self.pak.find("player_idle", "e")
        self.assertIsNotNone(s)
        self.assertEqual((s.n_frames, s.cell, s.anchor), (4, (64, 64), (32, 58)))
        self.assertIsNone(self.pak.find("player_idle", "n"))
        self.assertEqual(self.pak.find("tex_floor_test_a", None).flags & pak.SF_TEXTURE, pak.SF_TEXTURE)

    def test_every_frame_decodes_back_to_the_source(self):
        for it in self.items:
            s = self.pak.find(it.name, it.dir)
            cw, ch = s.cell
            for k in range(s.n_frames):
                got = pak.decode_frame(self.pak, s, k)
                want = it.img[:, k * cw:(k + 1) * cw]
                self.assertTrue(np.array_equal(got[..., 3] > 0, want[..., 3] > 0), (it.name, it.dir, k))
                m = want[..., 3] > 0
                self.assertTrue(np.array_equal(got[m][:, :3], want[m][:, :3]), (it.name, it.dir, k))

    def test_gun_hand_anchors_from_the_art_json(self):
        s = self.pak.find("player_idle", "e")
        self.assertEqual([self.pak.frames[s.first_frame + k].hand for k in range(4)],
                         [(40 + k) | (33 << 8) for k in range(4)])
        s = self.pak.find("player_idle", "s")
        self.assertEqual(self.pak.frames[s.first_frame].hand, pak.NO_HAND)

    def test_formats_t4_for_characters_t8_for_textures(self):
        s = self.pak.find("player_idle", "s"); f = self.pak.frames[s.first_frame]
        self.assertEqual(self.pak.pages[f.page].fmt, 4)
        self.assertLessEqual(self.pak.pages[f.page].clut_entries, 16)
        t = self.pak.find("tex_floor_test_a", None); tf = self.pak.frames[t.first_frame]
        pg = self.pak.pages[tf.page]
        self.assertEqual((pg.fmt, pg.w, pg.h, pg.kind), (8, 64, 64, pak.PAGE_TEXTURE))   # own page: tiles with REPEAT

    def test_corrupt_or_wrong_version_is_rejected(self):
        bad = bytearray(self.data); bad[len(bad) // 2] ^= 0x55
        with self.assertRaises(ValueError):
            pak.read(bytes(bad))
        old = bytearray(self.data); struct.pack_into("<H", old, 4, pak.VERSION + 1)
        with self.assertRaises(ValueError):
            pak.read(bytes(old))
        with self.assertRaises(ValueError):
            pak.read(self.data[:-16])

    def test_build_writes_file_and_c_test_fixture(self):
        out = os.path.join(self.root, "build", "chrome.pak")
        st = build.build(os.path.join(self.root, "fix"), os.path.join(self.root, "src"), out)
        with open(out, "rb") as f:
            self.assertEqual(f.read(), self.data)
        self.assertEqual(st["sprites"], len(self.items))

    def test_c_fixture_is_current(self):
        """tests/data/mini.pak (read by the C tests in tests/test_pak.c) is exactly this build.
        After a format change: UPDATE_FIXTURE=1 make test-tools."""
        path = os.path.join(os.path.dirname(__file__), "..", "..", "tests", "data", "mini.pak")
        if os.environ.get("UPDATE_FIXTURE"):
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "wb") as f:
                f.write(self.data)
        with open(path, "rb") as f:
            self.assertEqual(f.read(), self.data)


if __name__ == "__main__":
    unittest.main()


class ColourBinTest(unittest.TestCase):
    def test_t4_pages_never_hold_more_than_15_colours(self):
        """Two strips of one family with 10 different colours each cannot share a 16-entry CLUT."""
        d = tempfile.mkdtemp()
        os.makedirs(os.path.join(d, "fix", "enemy"))
        keys = sorted(P)   # palette colours: fix files are snapped to the A7 palette
        for n, dname in enumerate(("s", "e")):
            a = np.zeros((64, 64, 4), dtype=np.uint8)
            for k in range(10):
                a[10 + 4 * k:14 + 4 * k, 20:44] = P[keys[n * 10 + k]] + (255,)
            write_png(os.path.join(d, "fix", "enemy", "punk_idle_%s.png" % dname), a)
        items = build.collect(os.path.join(d, "fix"), os.path.join(d, "src"))
        pk = pak.read(build.build_pak(items))
        pages = {pk.frames[pk.find("punk_idle", dn).first_frame].page for dn in ("s", "e")}
        self.assertEqual(len(pages), 2)
        for it in items:
            got = pak.decode_frame(pk, pk.find(it.name, it.dir), 0)
            m = it.img[..., 3] > 0
            self.assertTrue(np.array_equal(got[m][:, :3], it.img[m][:, :3]))
