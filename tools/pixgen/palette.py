"""The approved master palette (docs/ASSETS.md A7) and the reserved signal colours (A4)."""
import numpy as np

def _hex(h): return (int(h[1:3], 16), int(h[3:5], 16), int(h[5:7], 16))

GROUPS = {
    "night":  ["#08091A", "#121528", "#1E2036", "#2A2D48", "#3A3D5E"],
    "metal":  ["#4A4E6E", "#62678A", "#7E84A6", "#A3A9C4", "#CDD2E4"],
    "pink":   ["#5E1048", "#A3207A", "#E03CB4", "#FF7AD8"],
    "blue":   ["#10305E", "#1E5AA8", "#3C8CF0"],
    "warm":   ["#4A2418", "#8A4428", "#C8743C", "#F0B070", "#FFD8A8"],
    "gang":   ["#B04A10", "#E87A20"],
    "green":  ["#1E6040", "#3CC080"],
    "accent": ["#7A1E2E", "#C83048"],
}
PALETTE = [_hex(c) for g in GROUPS.values() for c in g]          # 28 colours (A7 table; A3: at most 32)
P = {name + str(i): _hex(c) for name, g in GROUPS.items() for i, c in enumerate(g)}   # e.g. P["night0"]
RESERVED = [_hex(c) for c in ("#FFFFFF", "#FF3240", "#FFDC3C", "#28E6FF", "#BE50FF")]
OUTLINE = P["night0"]
WHITE_FX = (255, 255, 255)   # only for fx_* sprites, tinted by code (A11)

_PAL = np.array(PALETTE, dtype=np.int32)

def quantize(img, palette=None, alpha_cut=128):
    """Map every opaque pixel to the nearest palette colour; alpha becomes 0 or 255."""
    pal = _PAL if palette is None else np.array(palette, dtype=np.int32)
    out = img.copy()
    rgb = img[..., :3].astype(np.int32)
    d = ((rgb[..., None, :] - pal[None, None, :, :]) ** 2).sum(-1)
    out[..., :3] = pal[d.argmin(-1)].astype(np.uint8)
    out[..., 3] = np.where(img[..., 3] >= alpha_cut, 255, 0)
    out[out[..., 3] == 0] = 0
    return out
