"""PSP GE texture layout, done offline so the PSP only copies bytes.

- swizzle: the GE reads textures in blocks of 16 bytes x 8 rows; a swizzled texture stores each block
  contiguously (blocks left to right, then the next band of 8 rows). Same order as gfx.c swizzle_to().
- T4: 4 bits per texel, the LOW nibble is the left (even) texel.
- T8: 1 byte per texel.
- CLUT: 32-bit entries 0xAABBGGRR (bytes R, G, B, A in memory), index 0 = transparent (all zero)."""
import struct
import numpy as np


def swizzle(data, width_bytes, height):
    """Linear rows of `width_bytes` -> PSP block order. width_bytes % 16 == 0, height % 8 == 0."""
    if width_bytes % 16 or height % 8 or width_bytes <= 0 or height <= 0:
        raise ValueError("swizzle needs rows of 16*n bytes and 8*n rows, got %d x %d" % (width_bytes, height))
    if len(data) != width_bytes * height:
        raise ValueError("swizzle: %d bytes, expected %d" % (len(data), width_bytes * height))
    a = np.frombuffer(bytes(data), dtype=np.uint8).reshape(height // 8, 8, width_bytes // 16, 16)
    return a.transpose(0, 2, 1, 3).tobytes()        # (band, block column, row in block, byte)


def unswizzle(data, width_bytes, height):
    a = np.frombuffer(bytes(data), dtype=np.uint8).reshape(height // 8, width_bytes // 16, 8, 16)
    return a.transpose(0, 2, 1, 3).tobytes()


def pack_t4(idx):
    idx = np.asarray(idx, dtype=np.uint8)
    if idx.max(initial=0) > 15:
        raise ValueError("T4 index over 15")
    if idx.shape[1] % 2:
        raise ValueError("T4 rows need an even width")
    lo, hi = idx[:, 0::2], idx[:, 1::2]
    return (lo | (hi << 4)).astype(np.uint8).tobytes()


def unpack_t4(data, w, h):
    b = np.frombuffer(bytes(data), dtype=np.uint8).reshape(h, w // 2)
    out = np.zeros((h, w), dtype=np.uint8)
    out[:, 0::2] = b & 15
    out[:, 1::2] = b >> 4
    return out


def pack_t8(idx):
    return np.asarray(idx, dtype=np.uint8).tobytes()


def clut_bytes(colours, entries):
    """colours: list of (r, g, b) for indices 1..n; index 0 is transparent."""
    if len(colours) + 1 > entries:
        raise ValueError("%d colours + transparent do not fit %d CLUT entries" % (len(colours), entries))
    words = [0] + [0xFF000000 | (b << 16) | (g << 8) | r for (r, g, b) in colours]
    words += [0] * (entries - len(words))
    return struct.pack("<%dI" % entries, *words)
