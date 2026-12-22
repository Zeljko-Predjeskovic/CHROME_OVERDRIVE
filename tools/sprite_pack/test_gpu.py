"""PSP texture layout: swizzle, T4 nibble order, CLUT byte order (tools/sprite_pack/gpu.py)."""
import struct, unittest
import numpy as np
from tools.sprite_pack import gpu


class SwizzleTest(unittest.TestCase):
    # A T8 texture 32 texels (= 32 bytes) wide and 16 rows high is 2 x 2 blocks of 16 bytes x 8 rows.
    # Hand-computed: block (bx, by) starts at (bx + by * 2) * 128; inside it row r, byte x is at r * 16 + x.
    HAND = [   # (output byte offset, source x, source y)
        (0, 0, 0), (15, 15, 0), (16, 0, 1), (127, 15, 7),
        (128, 16, 0), (143, 31, 0), (144, 16, 1), (255, 31, 7),
        (256, 0, 8), (383, 15, 15), (384, 16, 8), (511, 31, 15),
    ]

    def test_swizzle_matches_hand_computed_32x16(self):
        xs = np.tile(np.arange(32, dtype=np.uint8), (16, 1))        # value = x
        ys = np.repeat(np.arange(16, dtype=np.uint8)[:, None], 32, 1)  # value = y
        ox = gpu.swizzle(xs.tobytes(), 32, 16)
        oy = gpu.swizzle(ys.tobytes(), 32, 16)
        self.assertEqual(len(ox), 512)
        for off, x, y in self.HAND:
            self.assertEqual((ox[off], oy[off]), (x, y), "offset %d" % off)

    def test_swizzle_is_a_permutation(self):
        data = bytes(range(256)) * 4                    # 64 bytes x 16 rows
        out = gpu.swizzle(data, 64, 16)
        self.assertEqual(sorted(out), sorted(data))
        self.assertNotEqual(out, data)

    def test_swizzle_rejects_bad_sizes(self):
        with self.assertRaises(ValueError):
            gpu.swizzle(bytes(24 * 8), 24, 8)          # row not a multiple of 16 bytes
        with self.assertRaises(ValueError):
            gpu.swizzle(bytes(16 * 4), 16, 4)          # fewer than 8 rows


class PixelFormatTest(unittest.TestCase):
    def test_t4_low_nibble_is_the_left_texel(self):
        idx = np.zeros((1, 4), dtype=np.uint8)
        idx[0] = (1, 2, 3, 15)
        self.assertEqual(gpu.pack_t4(idx), bytes([0x21, 0xF3]))

    def test_t4_rejects_index_over_15(self):
        with self.assertRaises(ValueError):
            gpu.pack_t4(np.array([[16, 0]], dtype=np.uint8))

    def test_t8_is_one_byte_per_texel_row_major(self):
        idx = np.array([[1, 2], [3, 4]], dtype=np.uint8)
        self.assertEqual(gpu.pack_t8(idx), bytes([1, 2, 3, 4]))

    def test_clut_is_32bit_abgr_with_transparent_index_0(self):
        b = gpu.clut_bytes([(0x11, 0x22, 0x33), (0xFF, 0x00, 0x80)], entries=16)
        self.assertEqual(len(b), 64)
        words = struct.unpack("<16I", b)
        self.assertEqual(words[0], 0x00000000)               # index 0: transparent
        self.assertEqual(words[1], 0xFF332211)               # 0xAABBGGRR
        self.assertEqual(words[2], 0xFF8000FF)
        self.assertEqual(words[3], 0)                        # unused entries stay 0
        self.assertEqual(b[4:8], bytes([0x11, 0x22, 0x33, 0xFF]))   # bytes in memory: R G B A

    def test_clut_rejects_too_many_colours(self):
        with self.assertRaises(ValueError):
            gpu.clut_bytes([(i, i, i) for i in range(16)], entries=16)   # 16 + transparent > 16


if __name__ == "__main__":
    unittest.main()
