"""Shared helpers for the ui / xmb groups: bevel shading by markers, icon tiles, the 8x8 font
(font_main) and the CHROME//OVERDRIVE logo. Everything is drawn at final size, palette only."""
import numpy as np
from tools.pixgen.draw import Canvas
from tools.pixgen.palette import P

N0, N1, N2, N3, N4 = (P["night%d" % i] for i in range(5))
M0, M1, M2, M3, M4 = (P["metal%d" % i] for i in range(5))
K0, K1, K2, K3 = (P["pink%d" % i] for i in range(4))
B0, B1, B2 = (P["blue%d" % i] for i in range(3))
W0, W1, W2, W3, W4 = (P["warm%d" % i] for i in range(5))
G0, G1 = P["gang0"], P["gang1"]
E0, E1 = P["green0"], P["green1"]
A0, A1 = P["accent0"], P["accent1"]

# Marker colours: drawn first, then turned into a 3-tone ramp lit from the top-left (A5).
METAL, PINK, BLUE, WARM, RED, DARK = ((1, 0, 0), (2, 0, 0), (3, 0, 0), (4, 0, 0), (5, 0, 0), (6, 0, 0))
RAMPS = {METAL: (M4, M3, M1), PINK: (K3, K2, K1), BLUE: (B2, B1, B0), WARM: (W4, W3, W1),
         RED: (A1, A1, A0), DARK: (M1, M0, N3)}


def shade(cv, ramps=RAMPS, outline=N0):
    """Replace marker pixels by their ramp: highlight where the top/left neighbour is not the same
    marker, shadow where the bottom/right neighbour is not, base elsewhere. Then a 1-px outline."""
    a = cv.a
    rgb = a[..., :3].astype(np.int32)
    keys = rgb[..., 0] * 65536 + rgb[..., 1] * 256 + rgb[..., 2]
    op = a[..., 3] > 0
    out = a.copy()
    for mk, (hi, base, lo) in ramps.items():
        k = mk[0] * 65536 + mk[1] * 256 + mk[2]
        m = op & (keys == k)
        if not m.any():
            continue
        p = np.pad(m, 1)
        up, left = p[:-2, 1:-1], p[1:-1, :-2]
        down, right = p[2:, 1:-1], p[1:-1, 2:]
        out[m, :3] = base
        out[m & ~(down & right), :3] = lo
        out[m & ~(up & left), :3] = hi
    cv.a = out
    if outline is not None:
        cv.outline(outline)
    return cv


def mask_of(cv):
    return cv.a[..., 3] > 0


def fill_mask(cv, m, c):
    cv.a[m, :3] = c[:3]
    cv.a[m, 3] = 255


def chamfer_rect(w, h, x0, y0, x1, y1, cut):
    """Boolean mask of the rectangle [x0..x1]x[y0..y1] with 45-degree cut corners."""
    yy, xx = np.mgrid[0:h, 0:w]
    m = (xx >= x0) & (xx <= x1) & (yy >= y0) & (yy <= y1)
    m &= (xx - x0) + (yy - y0) >= cut
    m &= (x1 - xx) + (yy - y0) >= cut
    m &= (xx - x0) + (y1 - yy) >= cut
    m &= (x1 - xx) + (y1 - yy) >= cut
    return m


def panel(cv, x0, y0, x1, y1, cut, rim, rim_dark, fill=N1, bevel=N2):
    """Dark panel with a 1-px neon rim, a darker inner rim and a lighter top bevel line."""
    h, w = cv.h, cv.w
    outer = chamfer_rect(w, h, x0, y0, x1, y1, cut)
    r1 = chamfer_rect(w, h, x0 + 1, y0 + 1, x1 - 1, y1 - 1, cut)
    r2 = chamfer_rect(w, h, x0 + 2, y0 + 2, x1 - 2, y1 - 2, cut)
    r3 = chamfer_rect(w, h, x0 + 3, y0 + 3, x1 - 3, y1 - 3, cut)
    fill_mask(cv, outer, N0)
    fill_mask(cv, r1, rim)
    fill_mask(cv, r2, rim_dark)
    fill_mask(cv, r3, fill)
    top = r3 & ~np.roll(r3, 1, axis=0)
    fill_mask(cv, top, bevel)
    return r3


def tile(size=32, rim=B2, rim_dark=B0, accent=None):
    """Icon tile (sheet c, 'Icons - UI / Skills / Items'): dark tile, neon rim, chamfered corners.
    accent: optional second rim colour drawn on the top-left and bottom-right corner cuts."""
    cv = Canvas(size, size)
    cut = 3 if size >= 32 else 2
    panel(cv, 0, 0, size - 1, size - 1, cut, rim, rim_dark)
    if accent is not None:
        # small accent ticks along the rim at the top-left and bottom-right corners
        L = 5 if size >= 32 else 3
        cv.rect(cut + 1, 1, L, 1, accent); cv.rect(1, cut + 1, 1, L, accent)
        cv.rect(size - cut - 1 - L, size - 2, L, 1, accent); cv.rect(size - 2, size - cut - 1 - L, 1, L, accent)
    return cv


def glyph_on(tile_cv, glyph_cv, dx=0, dy=0):
    """Shade a marker-drawn glyph and paste it onto a tile."""
    shade(glyph_cv)
    tile_cv.paste(glyph_cv, dx, dy)
    return tile_cv


def despeckle(img):
    """Remove opaque pixels that have no opaque 8-neighbour (A5: no stray single pixels)."""
    op = img[..., 3] > 0
    p = np.pad(op, 1)
    n = np.zeros(op.shape, dtype=np.int32)
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            if dx or dy:
                n += p[1 + dy:1 + dy + op.shape[0], 1 + dx:1 + dx + op.shape[1]]
    out = img.copy()
    out[op & (n == 0)] = 0
    return out


BAYER4 = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0


def dither(t, x, y):
    """Ordered dither: True where a pixel at (x, y) with blend factor t (0..1) takes the 2nd colour."""
    return t > BAYER4[y % 4, x % 4]


# ---------------------------------------------------------------------------------------------
# font_main: own 5x7 design (caps rows 0-6, descenders row 7), squared cyber look, ASCII 32-127.
_F = r"""
 |.....|.....|.....|.....|.....|.....|.....|.....
!|..#..|..#..|..#..|..#..|..#..|.....|..#..|.....
"|.#.#.|.#.#.|.#.#.|.....|.....|.....|.....|.....
#|.#.#.|.#.#.|#####|.#.#.|#####|.#.#.|.#.#.|.....
$|..#..|.####|#.#..|.###.|..#.#|####.|..#..|.....
%|##..#|##.#.|...#.|..#..|.#...|.#.##|#..##|.....
&|.##..|#..#.|#.#..|.#...|#.#.#|#..#.|.##.#|.....
'|..#..|..#..|..#..|.....|.....|.....|.....|.....
(|...#.|..#..|.#...|.#...|.#...|..#..|...#.|.....
)|.#...|..#..|...#.|...#.|...#.|..#..|.#...|.....
*|.....|..#..|#.#.#|.###.|#.#.#|..#..|.....|.....
+|.....|..#..|..#..|#####|..#..|..#..|.....|.....
,|.....|.....|.....|.....|.....|..##.|..##.|.##..
-|.....|.....|.....|.###.|.....|.....|.....|.....
.|.....|.....|.....|.....|.....|.##..|.##..|.....
/|....#|....#|...#.|..#..|.#...|#....|#....|.....
0|.###.|#...#|#..##|#.#.#|##..#|#...#|.###.|.....
1|..#..|.##..|#.#..|..#..|..#..|..#..|#####|.....
2|.###.|#...#|....#|...#.|..#..|.#...|#####|.....
3|####.|....#|....#|.###.|....#|....#|####.|.....
4|...#.|..##.|.#.#.|#..#.|#####|...#.|...#.|.....
5|#####|#....|####.|....#|....#|#...#|.###.|.....
6|..##.|.#...|#....|####.|#...#|#...#|.###.|.....
7|#####|....#|...#.|..#..|..#..|..#..|..#..|.....
8|.###.|#...#|#...#|.###.|#...#|#...#|.###.|.....
9|.###.|#...#|#...#|.####|....#|...#.|.##..|.....
:|.....|.##..|.##..|.....|.##..|.##..|.....|.....
;|.....|.##..|.##..|.....|.##..|..#..|.#...|.....
<|...#.|..#..|.#...|#....|.#...|..#..|...#.|.....
=|.....|.....|#####|.....|#####|.....|.....|.....
>|.#...|..#..|...#.|....#|...#.|..#..|.#...|.....
?|.###.|#...#|....#|...#.|..#..|.....|..#..|.....
@|.###.|#...#|#.###|#.#.#|#.###|#....|.####|.....
A|.###.|#...#|#...#|#####|#...#|#...#|#...#|.....
B|####.|#...#|#...#|####.|#...#|#...#|####.|.....
C|.####|#....|#....|#....|#....|#....|.####|.....
D|###..|#..#.|#...#|#...#|#...#|#..#.|###..|.....
E|#####|#....|#....|####.|#....|#....|#####|.....
F|#####|#....|#....|####.|#....|#....|#....|.....
G|.####|#....|#....|#.###|#...#|#...#|.###.|.....
H|#...#|#...#|#...#|#####|#...#|#...#|#...#|.....
I|#####|..#..|..#..|..#..|..#..|..#..|#####|.....
J|..###|....#|....#|....#|#...#|#...#|.###.|.....
K|#...#|#..#.|#.#..|##...|#.#..|#..#.|#...#|.....
L|#....|#....|#....|#....|#....|#....|#####|.....
M|#...#|##.##|#.#.#|#.#.#|#...#|#...#|#...#|.....
N|#...#|##..#|#.#.#|#..##|#...#|#...#|#...#|.....
O|.###.|#...#|#...#|#...#|#...#|#...#|.###.|.....
P|####.|#...#|#...#|####.|#....|#....|#....|.....
Q|.###.|#...#|#...#|#...#|#.#.#|#..#.|.##.#|.....
R|####.|#...#|#...#|####.|#.#..|#..#.|#...#|.....
S|.####|#....|#....|.###.|....#|....#|####.|.....
T|#####|..#..|..#..|..#..|..#..|..#..|..#..|.....
U|#...#|#...#|#...#|#...#|#...#|#...#|.###.|.....
V|#...#|#...#|#...#|#...#|#...#|.#.#.|..#..|.....
W|#...#|#...#|#...#|#.#.#|#.#.#|##.##|#...#|.....
X|#...#|#...#|.#.#.|..#..|.#.#.|#...#|#...#|.....
Y|#...#|#...#|.#.#.|..#..|..#..|..#..|..#..|.....
Z|#####|....#|...#.|..#..|.#...|#....|#####|.....
[|.###.|.#...|.#...|.#...|.#...|.#...|.###.|.....
\|#....|#....|.#...|..#..|...#.|....#|....#|.....
]|.###.|...#.|...#.|...#.|...#.|...#.|.###.|.....
^|..#..|.#.#.|#...#|.....|.....|.....|.....|.....
_|.....|.....|.....|.....|.....|.....|.....|#####
`|.#...|..#..|.....|.....|.....|.....|.....|.....
a|.....|.....|.###.|....#|.####|#...#|.####|.....
b|#....|#....|####.|#...#|#...#|#...#|####.|.....
c|.....|.....|.####|#....|#....|#....|.####|.....
d|....#|....#|.####|#...#|#...#|#...#|.####|.....
e|.....|.....|.###.|#...#|#####|#....|.####|.....
f|..##.|.#...|####.|.#...|.#...|.#...|.#...|.....
g|.....|.....|.####|#...#|#...#|.####|....#|.###.
h|#....|#....|####.|#...#|#...#|#...#|#...#|.....
i|..#..|.....|.##..|..#..|..#..|..#..|.###.|.....
j|...#.|.....|..##.|...#.|...#.|...#.|#..#.|.##..
k|#....|#....|#..#.|#.#..|##...|#.#..|#..#.|.....
l|.##..|..#..|..#..|..#..|..#..|..#..|..##.|.....
m|.....|.....|##.#.|#.#.#|#.#.#|#.#.#|#...#|.....
n|.....|.....|####.|#...#|#...#|#...#|#...#|.....
o|.....|.....|.###.|#...#|#...#|#...#|.###.|.....
p|.....|.....|####.|#...#|#...#|####.|#....|#....
q|.....|.....|.####|#...#|#...#|.####|....#|....#
r|.....|.....|#.##.|##..#|#....|#....|#....|.....
s|.....|.....|.####|#....|.###.|....#|####.|.....
t|.#...|.#...|####.|.#...|.#...|.#...|..##.|.....
u|.....|.....|#...#|#...#|#...#|#...#|.####|.....
v|.....|.....|#...#|#...#|#...#|.#.#.|..#..|.....
w|.....|.....|#...#|#...#|#.#.#|#.#.#|.#.#.|.....
x|.....|.....|#...#|.#.#.|..#..|.#.#.|#...#|.....
y|.....|.....|#...#|#...#|#...#|.####|....#|.###.
z|.....|.....|#####|...#.|..#..|.#...|#####|.....
{|...##|..#..|..#..|.#...|..#..|..#..|...##|.....
||..#..|..#..|..#..|..#..|..#..|..#..|..#..|..#..
}|##...|..#..|..#..|...#.|..#..|..#..|##...|.....
~|.....|.....|.#...|#.#.#|...#.|.....|.....|.....
"""

FONT = {}
for _line in _F.strip("\n").split("\n"):
    _ch, _rows = _line[0], _line[2:].split("|")
    FONT[_ch] = [[c == "#" for c in r] for r in _rows]
FONT["\x7f"] = [[True] * 5 for _ in range(7)] + [[False] * 5]   # DEL: solid cursor block


def font_atlas(color=M4, shadow=N0):
    """128x64 atlas, 16 columns x 6 rows, char code 32 + row*16 + col; glyph at x+1, shadow +1/+1."""
    cv = Canvas(128, 64)
    for code in range(32, 128):
        i = code - 32
        ox, oy = (i % 16) * 8 + 1, (i // 16) * 8
        bm = FONT[chr(code)]
        for y, row in enumerate(bm):
            for x, on in enumerate(row):
                if on and y + 1 < 8:
                    cv.px(ox + x + 1, oy + y + 1, shadow)
        for y, row in enumerate(bm):
            for x, on in enumerate(row):
                if on:
                    cv.px(ox + x, oy + y, color)
    return cv


def text(cv, x, y, s, color=M4, scale=1, shadow=N0):
    """Draw text with the font (6 px advance at scale 1)."""
    for layer, (c, off) in enumerate(((shadow, scale), (color, 0))):
        if c is None:
            continue
        cx = x
        for ch in s:
            bm = FONT.get(ch, FONT["?"])
            for yy, row in enumerate(bm):
                for xx, on in enumerate(row):
                    if on:
                        cv.rect(cx + xx * scale + off, y + yy * scale + off, scale, scale, c)
            cx += 6 * scale
    return cv


# ---------------------------------------------------------------------------------------------
# Logo: thick chamfered strokes on a 4x6 unit grid, italic, chrome ramp / pink ramp.
LOGO_GLYPHS = {
    "C": [[(4, 0), (1, 0), (0, 1), (0, 5), (1, 6), (4, 6)]],
    "H": [[(0, 0), (0, 6)], [(4, 0), (4, 6)], [(0, 3), (4, 3)]],
    "R": [[(0, 6), (0, 0), (3, 0), (4, 1), (4, 2), (3, 3), (0, 3)], [(2, 3), (4, 5), (4, 6)]],
    "O": [[(1, 0), (3, 0), (4, 1), (4, 5), (3, 6), (1, 6), (0, 5), (0, 1), (1, 0)]],
    "M": [[(0, 6), (0, 0), (2, 2), (4, 0), (4, 6)]],
    "E": [[(4, 0), (0, 0), (0, 6), (4, 6)], [(0, 3), (3, 3)]],
    "/": [[(0, 6), (3.5, 0)]],
    "V": [[(0, 0), (0, 4), (2, 6), (4, 4), (4, 0)]],
    "D": [[(0, 0), (3, 0), (4, 1), (4, 5), (3, 6), (0, 6), (0, 0)]],
    "I": [[(0, 0), (0, 6)]],
}
LOGO_WIDTH = {"/": 2.5, "I": 0}


def _stroke(m, pts, unit_x, unit_y, ox, oy, sw, slant, H):
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        X0, Y0, X1, Y1 = ox + x0 * unit_x, oy + y0 * unit_y, ox + x1 * unit_x, oy + y1 * unit_y
        n = int(max(abs(X1 - X0), abs(Y1 - Y0))) + 1
        for i in range(n):
            t = i / max(1, n - 1)
            X, Y = X0 + (X1 - X0) * t, Y0 + (Y1 - Y0) * t
            sx = int(round(X + (H - Y) * slant))
            m[int(round(Y)):int(round(Y)) + sw, sx:sx + sw] = True


def logo_word(word, w, h, ox, oy, unit_x=4, unit_y=4, sw=4, gap=4, slant=0.25):
    """Boolean mask of a word in logo letters; returns (mask, right edge)."""
    m = np.zeros((h, w), dtype=bool)
    x = ox
    H = oy + 6 * unit_y
    for ch in word:
        for pts in LOGO_GLYPHS[ch]:
            _stroke(m, pts, unit_x, unit_y, x, oy, sw, slant, H)
        x += LOGO_WIDTH.get(ch, 4) * unit_x + sw + gap
    return m, x


def colour_word(cv, m, y0, y1, ramp, line, shadow):
    """Chrome-style fill: light top half, a dark horizon line, darker lower half; extruded shadow."""
    h = cv.h
    sh = np.zeros_like(m)
    sh[2:, 2:] = m[:-2, :-2]
    sh[1:, 1:] |= m[:-1, :-1]
    fill_mask(cv, sh & ~m, shadow)
    mid = (y0 + y1) // 2
    hi, base, lo, dark = ramp
    rows = np.arange(h)[:, None]
    fill_mask(cv, m & (rows < y0 + 3), hi)
    fill_mask(cv, m & (rows >= y0 + 3) & (rows < mid), base)
    fill_mask(cv, m & (rows == mid), line)
    fill_mask(cv, m & (rows > mid) & (rows < y1 - 3), lo)
    fill_mask(cv, m & (rows >= y1 - 3), dark)
    # rim light on the left edges of strokes (top-left light, A5)
    left = m & ~np.roll(m, 1, axis=1)
    fill_mask(cv, left & (rows < mid), hi)


def logo(w=256, h=64):
    """CHROME// in light metal over OVERDRIVE in pink, italic, 1-px night outline (A5)."""
    cv = Canvas(w, h)
    m1, r1 = logo_word("CHROME//", w, h, 6, 3)
    m2, r2 = logo_word("OVERDRIVE", w, h, 0, 33)
    shift = (w - r2) // 2 + 2
    m2 = np.roll(m2, shift, axis=1)
    m1 = np.roll(m1, max(0, shift - 6), axis=1)
    colour_word(cv, m1, 3, 31, (M4, M3, M2, M1), M0, N2)
    colour_word(cv, m2, 33, 61, (K3, K2, K2, K1), K0, N2)
    cv.outline(N0)
    return cv
