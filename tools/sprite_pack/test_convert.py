"""Source conversion (tools/sprite_pack/spec.py, image.py, build.py): names, ChatGPT-size sources
to final size, fix/ over src/, the user's asphalt texture."""
import os, tempfile, unittest
import numpy as np
from tools.pixgen.png import write_png, read_png
from tools.pixgen.palette import PALETTE, P
from tools.sprite_pack import spec, image, build

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
ASPHALT = os.path.join(ROOT, "assets", "src", "world", "tex_floor_asphalt_a.png")


def opaque_rows(cell):
    return np.where(cell[..., 3].any(axis=1))[0]


def opaque_cols(cell):
    return np.where(cell[..., 3].any(axis=0))[0]


class NamesTest(unittest.TestCase):
    def test_direction_suffix_only_for_character_groups(self):
        self.assertEqual(spec.parse("player_katana_light1_se"), ("player_katana_light1", "se"))
        self.assertEqual(spec.parse("drone_fly_n"), ("drone_fly", "n"))
        self.assertEqual(spec.parse("npc_merchant_idle_s"), ("npc_merchant_idle", "s"))
        self.assertEqual(spec.parse("neon_sign_e"), ("neon_sign_e", None))      # sign e, not "east"
        self.assertEqual(spec.parse("tex_floor_asphalt_a"), ("tex_floor_asphalt_a", None))
        self.assertEqual(spec.parse("fx_slash_light"), ("fx_slash_light", None))

    def test_cells_formats_and_anchors_follow_assets_md(self):
        s = spec.info("player_run")
        self.assertEqual((s.cell, s.fmt, s.anchor, s.frames), ((64, 64), 4, (32, 58), 6))
        self.assertEqual(spec.info("drone_fly").cell, (48, 48))
        self.assertEqual(spec.info("drone_fly").anchor, (24, 40))
        self.assertEqual(spec.info("boss_idle").anchor, (64, 116))
        self.assertEqual(spec.info("fx_slash_heavy").cell, (128, 64))
        self.assertEqual(spec.info("weapon_pistol").cell, (32, 16))
        self.assertEqual(spec.info("tex_floor_asphalt_a").kind, "texture")
        self.assertEqual(spec.info("tex_floor_asphalt_a").fmt, 8)
        self.assertEqual(spec.info("tex_wall_brick_a").cell, (64, 128))
        self.assertEqual(spec.info("prop_lantern").cell, (16, 32))
        self.assertEqual(spec.info("player_ref").kind, "ref")
        self.assertEqual(spec.info("ICON0").kind, "xmb")
        self.assertEqual(spec.info("player_katana_light3").frames, 5)
        self.assertEqual(spec.info("punk_attack").frames, 5)


class ImageTest(unittest.TestCase):
    def test_magenta_background_becomes_transparent(self):
        img = np.zeros((4, 4, 4), dtype=np.uint8)
        img[...] = (255, 0, 255, 255)
        img[1, 1] = (200, 60, 180, 255)
        img[2, 2] = (250, 8, 247, 255)            # jpeg-ish magenta noise is background too
        out = image.key_background(img)
        self.assertEqual(int(out[0, 0, 3]), 0)
        self.assertEqual(int(out[2, 2, 3]), 0)
        self.assertEqual(int(out[1, 1, 3]), 255)

    def test_area_resize_averages_blocks_and_alpha_coverage(self):
        img = np.zeros((4, 4, 4), dtype=np.uint8)
        img[:2, :2] = (100, 0, 0, 255)
        img[:2, 2:] = (0, 100, 0, 255); img[0, 2, 3] = 0; img[0, 3, 3] = 0; img[1, 3, 3] = 0   # 1 of 4 opaque
        img[2:, :2] = (0, 0, 100, 255)
        out = image.area_resize(img, 2, 2)
        self.assertEqual(tuple(int(v) for v in out[0, 0]), (100, 0, 0, 255))
        self.assertEqual(int(out[0, 1, 3]), 0)          # less than half covered: transparent
        self.assertEqual(tuple(int(v) for v in out[1, 0]), (0, 0, 100, 255))
        self.assertEqual(int(out[1, 1, 3]), 0)


class SrcConversionTest(unittest.TestCase):
    def chatgpt_strip(self, frames=4):
        """A 1536x1024 'ChatGPT' strip: magenta background, figures 180 px tall on one baseline."""
        img = np.zeros((1024, 1536, 4), dtype=np.uint8)
        img[...] = (255, 0, 255, 255)
        for k in range(frames):
            x0 = 120 + k * 340
            img[700:880, x0:x0 + 90] = P["pink1"] + (255,)
            img[700:720, x0:x0 + 90] = P["night0"] + (255,)
            if k == 2:                                   # a weapon reaching out to the right
                img[780:790, x0 + 90:x0 + 160] = P["metal3"] + (255,)
        return img

    def test_src_strip_is_cut_scaled_and_anchored(self):
        out = build.convert_src(self.chatgpt_strip(), "player_idle", "s")
        self.assertEqual(out.shape, (64, 64 * 4, 4))
        for k in range(4):
            cell = out[:, k * 64:(k + 1) * 64]
            rows = opaque_rows(cell)
            self.assertEqual(rows.max(), 58, "feet on row 58 in frame %d" % k)
            self.assertTrue(42 <= rows.max() - rows.min() + 1 <= 50)      # figure 44-48 px (A1)
            cols = opaque_cols(cell[50:59])                                # the feet are centred
            self.assertLessEqual(abs((cols.min() + cols.max()) / 2.0 - 31.5), 1.0)
        cols = {tuple(int(v) for v in c[:3]) for c in out[out[..., 3] > 0]}
        self.assertTrue(cols <= set(PALETTE))
        self.assertTrue(set(np.unique(out[..., 3])) <= {0, 255})

    def test_src_texture_is_resized_to_final_size_and_quantized(self):
        img = np.zeros((300, 300, 4), dtype=np.uint8)
        img[...] = (40, 42, 70, 255)
        out = build.convert_src(img, "tex_floor_concrete_a", None)
        self.assertEqual(out.shape, (64, 64, 4))
        self.assertTrue((out[..., 3] == 255).all())
        self.assertIn(tuple(int(v) for v in out[0, 0, :3]), PALETTE)


class PrecedenceTest(unittest.TestCase):
    def test_fix_file_wins_over_src_with_same_name(self):
        d = tempfile.mkdtemp()
        fix = os.path.join(d, "fix", "player"); src = os.path.join(d, "src", "player")
        os.makedirs(fix); os.makedirs(src)
        a = np.zeros((64, 256, 4), dtype=np.uint8); a[40:59, 20:40] = P["pink2"] + (255,)
        write_png(os.path.join(fix, "player_idle_s.png"), a)
        write_png(os.path.join(src, "player_idle_s.png"), np.full((1024, 1536, 4), 255, dtype=np.uint8))
        b = np.zeros((1024, 1024, 4), dtype=np.uint8); b[100:900, 100:900] = P["blue1"] + (255,)
        write_png(os.path.join(src, "player_ref.png"), b)
        write_png(os.path.join(src, "player_run_e.png"), self.strip6())
        items = build.collect(os.path.join(d, "fix"), os.path.join(d, "src"))
        by = {(i.name, i.dir): i for i in items}
        self.assertEqual(by[("player_idle", "s")].origin, "fix")
        self.assertEqual(by[("player_run", "e")].origin, "src")
        self.assertNotIn(("player_ref", None), by)        # reference sheets are not packed
        self.assertTrue(np.array_equal(by[("player_idle", "s")].img, a))

    def strip6(self):
        img = np.zeros((1024, 1536, 4), dtype=np.uint8); img[...] = (255, 0, 255, 255)
        for k in range(6):
            img[600:800, 40 + k * 250:120 + k * 250] = P["warm2"] + (255,)
        return img


class AsphaltTest(unittest.TestCase):
    """The first real case: the user's 1254x1254 ChatGPT texture to a 64x64 tileable T8 texture."""
    @classmethod
    def setUpClass(cls):
        cls.src = read_png(ASPHALT)
        cls.out = build.convert_src(cls.src, "tex_floor_asphalt_a", None)

    def test_size_palette_opaque(self):
        self.assertEqual(self.src.shape[:2], (1254, 1254))
        self.assertEqual(self.out.shape, (64, 64, 4))
        self.assertTrue((self.out[..., 3] == 255).all())
        cols = {tuple(int(v) for v in c[:3]) for c in self.out.reshape(-1, 4)}
        self.assertTrue(cols <= set(PALETTE))
        self.assertGreaterEqual(len(cols), 4)            # still a texture, not one flat colour

    def test_tiles_without_a_visible_seam(self):
        self.assertLessEqual(image.seam_ratio(self.out), 1.5)

    def test_floor_texture_has_no_neon_speckle(self):
        """B19: the source's tiny pink reflections become bright dots at 64 px that repeat every
        tile (a grid of confetti on the PSP); floor sources keep only the asphalt tones."""
        neon = {tuple(c) for g in ("pink", "blue", "accent") for c in
                [P[g + str(i)] for i in range(5) if (g + str(i)) in P]}
        cols = [tuple(int(v) for v in c[:3]) for c in self.out.reshape(-1, 4)]
        self.assertEqual(sum(c in neon for c in cols), 0)

    def test_seam_ratio_catches_a_seam(self):
        bad = self.out.copy(); bad[:, 32:, :3] = 0       # right half black: the wrap edge is a step
        self.assertGreater(image.seam_ratio(bad), 1.5)


if __name__ == "__main__":
    unittest.main()
