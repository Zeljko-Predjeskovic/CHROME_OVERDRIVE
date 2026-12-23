"""World textures for the 3D modules and the far skyline (docs/ASSETS.md 5.4).

Run from the repo root:  python3 -m tools.art.world
Writes assets/fix/world/*.png and the contact sheet docs/previews/world.png.
Floors are seen top-down; walls are front views; light comes from the top left (A5).
Tiles are drawn on a WrapCanvas, so every line that crosses an edge continues on the other side and
the textures tile seamlessly by construction. tex_floor_asphalt_a comes from ChatGPT
(assets/src/world/) and is converted by the engine; b..d here copy its look."""
import numpy as np
from tools.pixgen.draw import Canvas
from tools.pixgen.palette import P
from tools.pixgen.sheet import save, preview
from tools.art.world_common import (WrapCanvas, rng, noise, ramp_map, despeckle, tile3x3,
                                    NIGHT, METAL, PINK, BLUE, WARM)

GROUP = "world"

# --------------------------------------------------------------------------- small pixel font
FONT = {  # 5x7, '#' = ink
    "A": [".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"],
    "3": ["####.", "....#", "....#", ".###.", "....#", "....#", "####."],
    "-": [".....", ".....", ".....", "#####", ".....", ".....", "....."],
    "0": [".###.", "#...#", "#..##", "#.#.#", "##..#", "#...#", ".###."],
    "7": ["#####", "....#", "...#.", "..#..", ".#...", ".#...", ".#..."],
    "O": [".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."],
    "V": ["#...#", "#...#", "#...#", "#...#", ".#.#.", ".#.#.", "..#.."],
    "R": ["####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"],
}


def text(c, s, x, y, col, scale=1, shadow=None):
    """Draw text with the 5x7 font; optional 1-px drop shadow to the lower right."""
    for layer, (ox, oy, cc) in enumerate(((1, 1, shadow), (0, 0, col))):
        if cc is None:
            continue
        cx = x
        for ch in s:
            g = FONT[ch]
            for gy, row in enumerate(g):
                for gx, v in enumerate(row):
                    if v == "#":
                        c.rect(cx + gx * scale + ox, y + gy * scale + oy, scale, scale, cc)
            cx += 6 * scale


def mask_paint(c, mask, col):
    ys, xs = np.nonzero(mask)
    c.a[ys, xs, :3] = col; c.a[ys, xs, 3] = 255


def from_array(arr, wrap=True):
    c = WrapCanvas(arr.shape[1], arr.shape[0]) if wrap else Canvas(arr.shape[1], arr.shape[0])
    c.a = arr.copy(); return c


def walk(c, x, y, steps, col, r, turn=0.25, dir0=None):
    """4-connected random walk (cracks, drips): never leaves diagonal-only steps."""
    d = dir0 if dir0 is not None else r.randint(4)
    for _ in range(steps):
        c.px(x, y, col)
        if r.rand() < turn:
            d = (d + (1 if r.rand() < 0.5 else 3)) % 4
        x += (1, 0, -1, 0)[d]; y += (0, 1, 0, -1)[d]
    return x, y


def voronoi(w, h, n, seed):
    """Toroidal Voronoi: (cell id, distance to border) per pixel, for asphalt plates."""
    r = rng(seed)
    pts = r.rand(n, 2) * (w, h)
    ys, xs = np.mgrid[0:h, 0:w]
    ds = []
    for px_, py_ in pts:
        dx = np.abs(xs - px_); dx = np.minimum(dx, w - dx)
        dy = np.abs(ys - py_); dy = np.minimum(dy, h - dy)
        ds.append(np.sqrt(dx * dx + dy * dy))
    ds = np.array(ds)
    order = np.argsort(ds, axis=0)
    d1 = np.take_along_axis(ds, order[:1], 0)[0]; d2 = np.take_along_axis(ds, order[1:2], 0)[0]
    return order[0], d2 - d1


# --------------------------------------------------------------------------- floors
def asphalt_base(seed, plates=7, crack=True):
    """Dark navy asphalt like tex_floor_asphalt_a: fine grain, lighter worn patches, broken cracks."""
    r = rng(seed + 9)
    f = noise(64, 64, 4, seed, octaves=4)
    grain = r.rand(64, 32).repeat(2, 1)                  # grain in 2-px clumps, so no lone pixels
    for y in range(1, 64, 2):
        grain[y] = np.roll(grain[y], 1)                   # brick-like offset of the clumps
    cell, border = voronoi(64, 64, plates, seed + 7)
    shade = rng(seed + 3).rand(plates)[cell] * 0.2 - 0.1
    field = np.clip(f * 0.5 + grain * 0.45 + 0.03 + shade, 0, 1)
    arr = ramp_map(field, [P["night1"], P["night2"], P["night2"], P["night3"]], 0.0)
    worn = noise(64, 64, 2, seed + 1, octaves=3)
    c = from_array(arr)
    sub = ramp_map(np.clip(noise(64, 64, 8, seed + 2, octaves=2) * 0.6 + grain * 0.4, 0, 1),
                   [P["night3"], P["night3"], P["night4"], P["metal0"]], 0.8)
    m = worn > 0.74
    c.a[m] = sub[m]
    if crack:
        keep = noise(64, 64, 4, seed + 4, octaves=2) > 0.38   # cracks are broken, not a full net
        b = (border < 1.0) & keep
        mask_paint(c, b, P["night0"])
        # light from the top left: the plate edge right below / right of a crack catches light
        lit = (~b) & (np.roll(b, 1, 0) | np.roll(b, 1, 1)) & (worn > 0.4)
        mask_paint(c, lit & ~m, P["night3"])
    return c


def asphalt_b():
    """Cracked: many plates, extra branching hairline cracks, a pothole."""
    c = asphalt_base(21, plates=14)
    r = rng(22)
    for _ in range(7):
        walk(c, r.randint(64), r.randint(64), r.randint(10, 22), P["night0"], r, turn=0.35)
    # pothole: dark centre, rim lit on the lower right (it's a hole, so the far wall is lit)
    cx, cy = 44, 18
    for y in range(-6, 7):
        for x in range(-8, 9):
            d = (x / 8.0) ** 2 + (y / 6.0) ** 2
            if d <= 1.0:
                c.px(cx + x, cy + y, P["night0"] if d < 0.55 else (P["night4"] if x + y > 3 else P["night1"]))
    for x, y in ((40, 17), (41, 17), (46, 20), (47, 20), (43, 15), (44, 15)):
        c.px(x, y, P["night2"])
    return c


def asphalt_c():
    """Oil: dark glossy stains with a thin rainbow sheen at the edge, tyre marks."""
    c = asphalt_base(31, plates=8)
    oil = noise(64, 64, 2, 33, octaves=3)
    core = oil > 0.68
    rim = (oil > 0.62) & ~core
    mask_paint(c, rim, P["night1"])
    mask_paint(c, core, P["night0"])
    sheen = (oil > 0.66) & (oil < 0.69)
    hue = noise(64, 64, 4, 34, octaves=1)
    mask_paint(c, sheen & (hue < 0.35), P["blue0"])
    mask_paint(c, sheen & (hue >= 0.35) & (hue < 0.65), P["pink0"])
    mask_paint(c, sheen & (hue >= 0.65), P["green0"])
    gloss = (oil > 0.78) & (noise(64, 64, 8, 35, octaves=1) > 0.6)
    mask_paint(c, gloss, P["night3"])
    # two parallel tyre marks crossing the tile (wrap keeps them continuous)
    r = rng(36)
    for off in (0, 9):
        for x in range(64):
            y = 40 + off + int(round(3 * np.sin(x * 2 * np.pi / 64)))
            if r.rand() < 0.8:
                c.px(x, y, P["night1"]); c.px(x, y + 1, P["night1"])
    return c


def asphalt_d():
    """Wet: puddles reflecting blue neon as vertical smears broken by ripples (like a's pink)."""
    c = asphalt_base(41, plates=8)
    r = rng(44)
    ys, xs = np.mgrid[0:64, 0:64]
    pud = noise(64, 64, 4, 43, octaves=2)
    water = np.zeros((64, 64), bool)
    smears = ((16, 4, 26, BLUE, 9, 15), (46, 36, 22, BLUE, 8, 13), (34, 52, 12, PINK, 6, 7))
    for sx, sy, h, col, rx, ry in smears:
        dx = (xs - sx + 32) % 64 - 32; dy = (ys - (sy + h // 2) + 32) % 64 - 32
        water |= (dx / rx) ** 2 + (dy / ry) ** 2 < 0.4 + 1.2 * pud
    rim = (np.roll(water, 1, 0) | np.roll(water, -1, 0) | np.roll(water, 1, 1) | np.roll(water, -1, 1)) & ~water
    mask_paint(c, rim, P["night3"])
    mask_paint(c, water, P["night1"])
    mask_paint(c, water & (pud > 0.7), P["night0"])
    for sx, sy, h, col, _, _ in smears:
        for y in range(sy, sy + h):
            if r.rand() < 0.18:     # ripple gaps make the reflection shimmer
                continue
            t = 1 - abs((y - sy) / h * 2 - 1)
            half = int(1 + 3 * t * r.rand() + 3 * t)
            jx = sx + r.randint(-2, 3)
            for x in range(jx - half, jx + half + 1):
                if not water[y % 64, x % 64]:
                    continue
                e = abs(x - jx) / max(half, 1)
                k = len(col) - 1 if e < 0.3 and t > 0.45 else (1 if e < 0.75 else 0)
                c.px(x, y, col[k])
    return c


def concrete_a():
    """Sidewalk: 2x2 slabs of 32 px, bevelled (lit top-left edges), stains and a cracked slab."""
    arr = ramp_map(noise(64, 64, 4, 51, octaves=4), [P["night4"], P["metal0"], P["metal0"], P["metal1"]], 0.9)
    c = from_array(arr)
    for k in (16, 48):
        for i in range(64):
            c.px(k, i, P["night2"]); c.px(i, k, P["night2"])
            c.px(k + 1, i, P["metal1"]); c.px(i, k + 1, P["metal1"])
            c.px(k - 1, i, P["night3"]); c.px(i, k - 1, P["night3"])
    for k in (16, 48):             # corners of the joints
        c.px(k, k, P["night2"])
    st = noise(64, 64, 2, 52, octaves=3) > 0.74
    mask_paint(c, st & (c.a[..., 0] != P["night2"][0]), P["night3"])
    r = rng(53)
    walk(c, 40, 40, 26, P["night2"], r, turn=0.3)
    walk(c, 12, 48, 10, P["night2"], r, turn=0.3)
    # chewing-gum like dark dots (2x1, no single pixels)
    for _ in range(6):
        x, y = r.randint(64), r.randint(64)
        c.px(x, y, P["night3"]); c.px(x + 1, y, P["night3"])
    return c


def concrete_b():
    """Smaller 16-px pavers in darker stone, one broken, faint pink reflection on wet joints."""
    arr = ramp_map(noise(64, 64, 4, 61, octaves=3), [P["night3"], P["night4"], P["night4"], P["metal0"]], 0.9)
    c = from_array(arr)
    r = rng(62)
    for ty in range(4):
        for tx in range(4):
            x0, y0 = tx * 16, ty * 16
            tone = r.randint(3)
            if tone == 0:
                for y in range(y0 + 2, y0 + 15):
                    for x in range(x0 + 2, x0 + 15):
                        if c.get(x, y)[0] == P["metal0"][0]:
                            c.px(x, y, P["night4"])
            for i in range(16):
                c.px(x0, y0 + i, P["night1"]); c.px(x0 + i, y0, P["night1"])
                c.px(x0 + 1, y0 + i, P["metal0"]); c.px(x0 + i, y0 + 1, P["metal0"])
                c.px(x0 + 15, y0 + i, P["night2"]); c.px(x0 + i, y0 + 15, P["night2"])
            c.px(x0 + 1, y0 + 1, P["metal1"])
    # broken paver
    for y in range(36, 46):
        for x in range(20, 20 + (46 - y)):
            c.px(x, y, P["night1"] if (x + y) % 5 else P["night2"])
    # wet joints catching a pink sign
    for i in range(6, 28):
        if i % 4 != 3:
            c.px(48, i, P["pink0"])
    return c


def metal_grate():
    """Tread plate around a sunk drain grate with slots and corner bolts."""
    c = WrapCanvas(64, 64)
    c.rect(0, 0, 64, 64, P["metal0"])
    for y in range(0, 64, 8):          # raised diamond tread, period 8
        for x in range(0, 64, 8):
            ox = 4 if (y // 8) % 2 else 0
            c.px(x + ox, y + 2, P["metal2"]); c.px(x + ox + 1, y + 2, P["metal2"])
            c.px(x + ox + 1, y + 3, P["metal1"]); c.px(x + ox + 2, y + 3, P["night3"])
    wear = noise(64, 64, 2, 71, octaves=2) > 0.7
    m = wear & (c.a[..., 0] == P["metal0"][0])
    mask_paint(c, m, P["night4"])
    # frame
    c.rect(10, 10, 44, 44, P["metal1"])
    c.rect(10, 10, 44, 1, P["metal3"]); c.rect(10, 10, 1, 44, P["metal3"])
    c.rect(10, 53, 44, 1, P["night2"]); c.rect(53, 10, 1, 44, P["night2"])
    c.rect(13, 13, 38, 38, P["night0"])
    # bars: 2 px lit metal, 2 px slot; the slots show a faint blue sheen of water deep down
    for y in range(14, 50, 4):
        c.rect(14, y, 36, 2, P["metal1"]); c.rect(14, y, 36, 1, P["metal2"])
        c.rect(14, y + 2, 36, 2, P["night0"])
        if y in (26, 34):
            c.rect(22, y + 2, 12, 1, P["blue0"])
    c.rect(31, 14, 2, 36, P["metal0"]); c.rect(31, 14, 1, 36, P["metal1"])     # centre spine
    for bx, by in ((11, 11), (51, 11), (11, 51), (51, 51)):
        c.rect(bx, by, 2, 2, P["metal2"]); c.px(bx + 1, by + 1, P["night2"])
    # rust bleed at the lower right
    for x, y in ((50, 50), (49, 50), (50, 49), (48, 51), (49, 51)):
        c.px(x, y, P["warm1"])
    return c


def markings_a():
    """Warning stripes (dark yellow, A4: not signal yellow), worn by traffic."""
    c = asphalt_base(81, plates=7)
    wear = noise(64, 64, 4, 82, octaves=3)
    for y in range(64):
        for x in range(64):
            k = (x + y) % 32
            if k < 12 and wear[y, x] < 0.78:
                col = P["warm3"]
                if k >= 10:
                    col = P["warm2"]          # lower-right edge of each stripe in shade
                elif k == 0:
                    col = P["warm4"] if wear[y, x] < 0.3 else P["warm3"]
                elif wear[y, x] > 0.62:
                    col = P["gang1"]
                c.px(x, y, col)
    return c


def markings_b():
    """Painted bay number "A-3" with a bay line on top; worn paint."""
    c = asphalt_base(91, plates=7)
    paint = WrapCanvas(64, 64)
    paint.rect(0, 3, 64, 3, P["metal3"])
    text(paint, "A-3", 6, 20, P["metal3"], scale=3)
    wear = noise(64, 64, 4, 92, octaves=3)
    m = paint.a[..., 3] > 0
    mask_paint(c, m & (wear < 0.86), P["metal3"])
    mask_paint(c, m & (wear >= 0.66) & (wear < 0.86), P["metal2"])
    mask_paint(c, m & (wear < 0.2), P["metal4"])
    # shadow side of the letters (paint is flat, but the road is wet: darker rim to the lower right)
    sh = np.roll(np.roll(m, 1, 0), 1, 1) & ~m
    mask_paint(c, sh, P["night1"])
    return c


def markings_c():
    """Double dark-yellow centre line and a painted direction arrow."""
    c = asphalt_base(101, plates=8)
    wear = noise(64, 64, 4, 102, octaves=3)
    paint = np.zeros((64, 64), bool)
    paint[6:8, :] = True; paint[10:12, :] = True
    arrow = Canvas(64, 64)
    arrow.rect(14, 38, 24, 6, (1, 1, 1))
    arrow.poly([(36, 30), (50, 41), (36, 52)], (1, 1, 1))
    am = arrow.a[..., 3] > 0
    yellow = paint & (wear < 0.8)
    mask_paint(c, yellow, P["warm3"])
    mask_paint(c, yellow & (wear > 0.6), P["warm2"])
    white = am & (wear < 0.75)
    mask_paint(c, white, P["metal3"])
    mask_paint(c, white & (wear > 0.55), P["metal2"])
    sh = np.roll(np.roll(am, 1, 0), 1, 1) & ~am
    mask_paint(c, sh & (wear < 0.75), P["night1"])
    return c


# --------------------------------------------------------------------------- walls
def bricks(seed, ramp, mortar, damage=0.0, streaks=0):
    c = WrapCanvas(64, 128)
    r = rng(seed)
    tex = noise(64, 128, 4, seed + 1, octaves=3)
    for row in range(16):
        y0 = row * 8; off = 8 if row % 2 else 0
        for b in range(4):
            x0 = b * 16 + off
            base = r.randint(len(ramp) - 1)
            for y in range(8):
                for x in range(16):
                    X, Y = x0 + x, y0 + y
                    if y == 7 or x == 15:
                        c.px(X, Y, mortar); continue
                    k = base
                    if y == 0 or x == 0:
                        k = min(base + 1, len(ramp) - 1)            # lit top-left edge
                    elif y == 6 or x == 14:
                        k = max(base - 1, 0)
                    elif tex[Y % 128, X % 64] > 0.72:
                        k = max(base - 1, 0)
                    c.px(X, Y, ramp[k])
            if r.rand() < damage:   # chipped brick: missing corner shows the dark mortar bed
                cx = x0 + (0 if r.rand() < 0.5 else 10)
                c.rect(cx, y0 + 1, 5, 4, P["night1"])
                c.rect(cx, y0 + 1, 5, 1, mortar)
    for _ in range(streaks):        # grime runs down from window sills / pipes
        x = r.randint(64); y = r.randint(128); ln = r.randint(14, 40)
        for i in range(ln):
            if r.rand() < 0.85:
                c.px(x, y + i, P["night1"])
            if i < ln // 2:
                c.px(x + 1, y + i, P["night1"])
    return c


def brick_a():
    return bricks(111, [P["warm0"], P["accent0"], P["warm1"], P["accent1"]], P["night2"], damage=0.08)


def brick_b():
    c = bricks(121, [P["night2"], P["warm0"], P["accent0"], P["warm1"]], P["night1"], damage=0.18, streaks=9)
    # faded paint rest of an old sign, invented, a few blue letters' stubs
    for x in range(18, 46, 6):
        c.rect(x, 58, 4, 2, P["blue0"])
    return c


def concrete_wall(seed, ramp, pw, ph, bolts=True, streaks=6):
    arr = ramp_map(noise(64, 128, 4, seed, octaves=4), ramp, 0.9)
    c = from_array(arr)
    r = rng(seed + 1)
    for py in range(0, 128, ph):
        off = (pw // 2) if (py // ph) % 2 and not bolts else 0
        for i in range(64):
            c.px(i, py, P["night1"]); c.px(i, py + 1, ramp[-1])
            c.px(i, py - 1, P["night2"])
        for px_ in range(0, 64, pw):
            for i in range(ph):
                c.px(px_ + off, py + i, P["night1"]); c.px(px_ + off + 1, py + i, ramp[-1])
                c.px(px_ + off - 1, py + i, P["night2"])
            c.px(px_ + off, py, P["night1"]); c.px(px_ + off + 1, py + 1, ramp[-1])
            if bolts:
                for bx, by in ((px_ + 4, py + 4), (px_ + pw - 6, py + 4), (px_ + 4, py + ph - 6), (px_ + pw - 6, py + ph - 6)):
                    c.px(bx, by, P["metal2"]); c.px(bx + 1, by, P["metal1"])
                    c.px(bx, by + 1, P["metal1"]); c.px(bx + 1, by + 1, P["night2"])
                    ln = r.randint(3, 12)      # rust/water streak under each bolt
                    for k in range(ln):
                        c.px(bx + 1, by + 2 + k, P["night2"] if k < ln - 2 else P["night3"])
    for _ in range(streaks):
        x = r.randint(64); y = r.randint(128); ln = r.randint(10, 30)
        for i in range(ln):
            c.px(x, y + i, P["night2"]); c.px(x + 1, y + i, P["night2"] if i < ln // 2 else P["night3"])
    return c


def concrete_wall_a():
    return concrete_wall(131, [P["night3"], P["night4"], P["night4"], P["metal0"]], 32, 64)


def concrete_wall_b():
    c = concrete_wall(141, [P["night4"], P["metal0"], P["metal0"], P["metal1"]], 32, 16, bolts=False, streaks=4)
    # a pipe running down the wall
    for y in range(128):
        c.px(50, y, P["night1"]); c.px(51, y, P["metal2"]); c.px(52, y, P["metal1"])
        c.px(53, y, P["metal0"]); c.px(54, y, P["night1"])
        if y % 32 == 10:
            c.rect(49, y, 7, 2, P["metal1"]); c.rect(49, y, 7, 1, P["metal3"])
    return c


def shutter():
    """Roller shutter: housing on top, slats, guide rails at the sides, handle, rust."""
    c = WrapCanvas(64, 64)
    for y in range(8, 60):
        k = (y - 8) % 4
        c.rect(0, y, 64, 1, (P["metal2"], P["metal1"], P["metal1"], P["night3"])[k])
    rust = noise(64, 64, 4, 151, octaves=3)
    m = (rust > 0.74); m[:8] = False; m[60:] = False
    mask_paint(c, m & (np.arange(64)[:, None] % 4 != 3), P["warm1"])
    mask_paint(c, (rust > 0.84) & m, P["warm0"])
    # invented spray tag on the slats
    text(c, "07", 38, 30, P["pink1"], scale=1)
    c.rect(0, 0, 64, 8, P["metal1"]); c.rect(0, 1, 64, 1, P["metal3"]); c.rect(0, 2, 64, 1, P["metal2"])
    c.rect(0, 6, 64, 1, P["night2"]); c.rect(0, 7, 64, 1, P["night1"])
    c.rect(0, 0, 64, 1, P["night1"])
    c.rect(0, 60, 64, 4, P["metal0"]); c.rect(0, 60, 64, 1, P["metal2"]); c.rect(0, 63, 64, 1, P["night1"])
    c.rect(28, 58, 8, 3, P["metal3"]); c.rect(28, 60, 8, 1, P["metal1"])
    for gx in (0, 62):                # guide rails; both edges are rails, so it still tiles
        c.rect(gx, 8, 2, 52, P["metal0"]); c.rect(gx, 8, 1, 52, P["metal2"] if gx == 0 else P["night2"])
    c.rect(1, 8, 1, 52, P["night1"]); c.rect(62, 8, 1, 52, P["metal1"])
    return c


def window(lit):
    arr = ramp_map(noise(64, 64, 4, 161, octaves=3), [P["night2"], P["night3"], P["night3"], P["night4"]], 0.9)
    c = from_array(arr)
    # outer frame and deep reveal
    c.rect(11, 9, 42, 44, P["night0"])
    c.rect(12, 10, 40, 42, P["metal0"])
    c.rect(12, 10, 40, 1, P["metal2"]); c.rect(12, 10, 1, 42, P["metal1"])
    c.rect(15, 13, 34, 36, P["night0"])
    for (x0, y0) in ((16, 14), (33, 14), (16, 32), (33, 32)):
        w, h = 15, 16
        for y in range(h):
            for x in range(w):
                if lit:
                    col = P["warm3"] if y < 6 else (P["warm2"] if y > 12 else P["warm3"])
                    if (y % 4) == 3:
                        col = P["warm2"]                 # blinds
                    if y < 2 and x < 6:
                        col = P["warm4"]                 # lamp glare top-left
                else:
                    col = P["blue0"] if (x + y) % 11 else P["blue1"]
                    if y < 3:
                        col = P["night1"]
                    if (y % 4) == 3:
                        col = P["night1"]
                c.px(x0 + x, y0 + y, col)
        if lit:      # silhouette of a plant / person in one pane
            if (x0, y0) == (33, 32):
                c.rect(38, 38, 6, 10, P["warm1"]); c.rect(39, 35, 4, 4, P["warm1"])
        else:        # diagonal reflection of the street
            for i in range(5):
                c.px(x0 + 3 + i, y0 + 10 - i, P["blue1"]); c.px(x0 + 4 + i, y0 + 10 - i, P["blue1"])
    # sill with light on top
    c.rect(10, 52, 44, 3, P["metal1"]); c.rect(10, 52, 44, 1, P["metal3"]); c.rect(10, 55, 44, 1, P["night1"])
    if lit:      # warm spill on the sill and a glow edge on the frame
        c.rect(16, 52, 32, 1, P["warm3"])
        c.rect(14, 12, 36, 1, P["warm1"])
    return c


def graffiti_wall(seed):
    arr = ramp_map(noise(64, 64, 4, seed, octaves=3), [P["night3"], P["night4"], P["night4"], P["metal0"]], 0.9)
    return from_array(arr)


def blob_letter(c, cx, cy, rx, ry, fill, hi, edge):
    c.ellipse(cx, cy, rx + 1, ry + 1, edge)
    c.ellipse(cx, cy, rx, ry, fill)
    c.ellipse(cx - rx // 3, cy - ry // 3, max(1, rx // 3), max(1, ry // 3), hi)


def graffiti_a():
    """Bubble letters 'OVR' in pink with highlights and drips (invented tag)."""
    c = graffiti_wall(171)
    layer = Canvas(64, 64)
    # O
    blob_letter(layer, 14, 30, 9, 12, P["pink2"], P["pink3"], P["pink0"])
    layer.ellipse(14, 30, 3, 5, P["pink0"])
    # V
    layer.poly([(23, 16), (33, 16), (35, 44), (29, 44)], P["pink0"])
    layer.poly([(24, 17), (32, 17), (34, 43), (30, 43)], P["pink2"])
    layer.poly([(35, 16), (45, 16), (35, 44), (31, 40)], P["pink0"])
    layer.poly([(36, 17), (44, 17), (35, 42), (32, 39)], P["pink2"])
    layer.rect(25, 18, 2, 8, P["pink3"]); layer.rect(38, 18, 2, 6, P["pink3"])
    # R
    blob_letter(layer, 52, 24, 7, 7, P["pink2"], P["pink3"], P["pink0"])
    layer.rect(45, 18, 5, 27, P["pink0"]); layer.rect(46, 19, 3, 25, P["pink2"])
    layer.poly([(50, 30), (56, 30), (61, 44), (55, 44)], P["pink0"])
    layer.poly([(51, 31), (55, 31), (60, 43), (56, 43)], P["pink2"])
    layer.ellipse(52, 24, 2, 2, P["pink0"])
    layer.outline(P["night0"])
    for x, ln in ((10, 7), (20, 5), (33, 9), (49, 6), (58, 4)):   # paint drips
        y = 44 if x != 10 else 43
        while layer.get(x, y)[3]:
            y += 1
        for i in range(ln):
            layer.px(x, y + i, P["pink1"]); layer.px(x + 1, y + i, P["night0"]) if i == ln - 1 else None
    c.paste(layer, 0, 0)
    # spray dust specks in pairs
    r = rng(172)
    for _ in range(10):
        x, y = r.randint(64), r.randint(64)
        if not layer.get(x, y)[3]:
            c.px(x, y, P["pink0"]); c.px(x + 1, y, P["pink0"])
    return c


def graffiti_b():
    """Stencil: an invented robot mask face in blue with a pink X over one eye."""
    c = graffiti_wall(181)
    s = Canvas(64, 64)
    s.rect(18, 12, 28, 34, P["blue1"])
    s.rect(16, 18, 2, 18, P["blue1"]); s.rect(46, 18, 2, 18, P["blue1"])
    s.rect(18, 12, 28, 2, P["blue2"])
    s.rect(22, 22, 7, 5, P["night1"]); s.rect(35, 22, 7, 5, P["night1"])
    s.rect(24, 24, 2, 2, P["blue2"])
    s.rect(24, 34, 16, 2, P["night1"])
    for x in range(24, 40, 3):
        s.rect(x, 36, 1, 4, P["night1"])
    s.rect(24, 40, 16, 1, P["night1"])
    s.rect(22, 46, 4, 6, P["blue0"]); s.rect(38, 46, 4, 6, P["blue0"])     # stencil bridges / neck
    for i in range(9):            # pink X over the right eye
        s.rect(33 + i, 19 + i, 2, 2, P["pink2"]); s.rect(41 - i, 19 + i, 2, 2, P["pink2"])
    s.outline(P["night1"])
    c.paste(s, 0, 0)
    for x, y0, ln in ((20, 46, 8), (44, 46, 6), (31, 47, 10)):
        for i in range(ln):
            c.px(x, y0 + i, P["blue0"])
            c.px(x + 1, y0 + i, P["blue0"])
    return c


def graffiti_c():
    """Wild-style tag: green zigzag letters with orange highlights, arrow and stars."""
    c = graffiti_wall(191)
    t = Canvas(64, 64)
    pts = [(6, 40), (14, 18), (20, 36), (28, 14), (34, 38), (42, 16), (48, 34), (58, 22)]
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        t.line(x0, y0, x1, y1, P["green1"], width=4)
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        t.line(x0, y0 - 1, x1, y1 - 1, P["gang1"], width=1)
    # arrow head at the end
    t.poly([(54, 14), (63, 20), (56, 28)], P["green1"])
    t.outline(P["green0"]); t.outline(P["night0"])
    c.paste(t, 0, 0)
    for sx, sy in ((10, 52), (50, 48)):      # 4-point stars
        c.rect(sx - 1, sy, 3, 1, P["gang1"]); c.rect(sx, sy - 1, 1, 3, P["gang1"])
        c.px(sx, sy - 2, P["gang0"]); c.px(sx, sy + 2, P["gang0"])
    return c


def roof_edge():
    """Parapet: coping stones on top, wall face below with drip stains, dark drip edge."""
    c = WrapCanvas(64, 32)
    arr = ramp_map(noise(64, 32, 4, 201, octaves=3), [P["night2"], P["night3"], P["night3"], P["night4"]], 0.9)
    c.a = arr
    c.rect(0, 0, 64, 7, P["metal1"])
    c.rect(0, 0, 64, 1, P["metal3"]); c.rect(0, 1, 64, 1, P["metal2"])
    c.rect(0, 5, 64, 1, P["metal0"]); c.rect(0, 6, 64, 1, P["night1"])
    c.rect(0, 7, 64, 1, P["night0"]); c.rect(0, 8, 64, 1, P["night2"])
    for x in range(0, 64, 16):
        c.rect(x, 0, 1, 7, P["night2"]); c.rect(x + 1, 1, 1, 5, P["metal3"])
    r = rng(202)
    for _ in range(8):
        x = r.randint(64); ln = r.randint(4, 16)
        for i in range(ln):
            c.px(x, 9 + i, P["night1"] if i < ln - 3 else P["night2"])
    c.rect(0, 29, 64, 1, P["night1"]); c.rect(0, 30, 64, 2, P["night0"])
    # small moss tufts on the coping joints
    for x in (16, 48):
        c.rect(x - 1, 6, 3, 1, P["green0"])
    return c


def railing():
    """Yellow steel railing (like the sheets), transparent between the bars."""
    c = Canvas(64, 32)
    def bar(y, h):
        c.rect(0, y, 64, h, P["gang0"]); c.rect(0, y, 64, 1, P["warm3"]); c.rect(0, y + h - 1, 64, 1, P["warm1"])
    bar(2, 4); bar(16, 3)
    for px_ in (6, 38):
        c.rect(px_, 2, 4, 30, P["gang0"]); c.rect(px_, 6, 1, 26, P["warm3"]); c.rect(px_ + 3, 6, 1, 26, P["warm1"])
        c.rect(px_ - 1, 29, 6, 3, P["metal1"]); c.rect(px_ - 1, 29, 6, 1, P["metal2"])
    for x in range(64):            # worn paint: dark spots on the top rail
        if (x * 7) % 23 < 3:
            c.px(x, 4, P["warm1"]); c.px(x + 1, 4, P["warm1"])
    c.outline(P["night0"])
    return c


def sag(c, x0, y0, span, depth, col, thick=1):
    """4-connected sagging cable across the whole tile width (starts and ends at y0)."""
    prev = None
    for x in range(span):
        t = x / span
        y = int(round(y0 + depth * 4 * t * (1 - t)))
        if prev is not None and abs(y - prev) > 1:
            lo, hi = sorted((prev, y))
            for yy in range(lo, hi + 1):
                c.px(x0 + x, yy, col)
        for k in range(thick):
            c.px(x0 + x, y + k, col)
        if prev is not None and y != prev:
            c.px(x0 + x, prev, col)
        prev = y


def pipe_cable():
    c = WrapCanvas(64, 32)
    for i, col in enumerate((P["night1"], P["metal3"], P["metal2"], P["metal2"], P["metal1"], P["metal1"], P["metal0"], P["night3"], P["night1"])):
        c.rect(0, 3 + i, 64, 1, col)
    for i, col in enumerate((P["night1"], P["warm3"], P["warm2"], P["warm1"], P["warm0"], P["night1"])):
        c.rect(0, 13 + i, 64, 1, col)
    for bx in (12, 44):             # clamps
        c.rect(bx, 2, 4, 11, P["metal0"]); c.rect(bx, 2, 1, 11, P["metal2"]); c.rect(bx + 3, 2, 1, 11, P["night2"])
        c.rect(bx, 12, 4, 8, P["night2"]); c.rect(bx, 12, 1, 8, P["metal1"])
    c.rect(28, 13, 6, 6, P["warm1"]); c.rect(28, 13, 6, 1, P["warm3"]); c.rect(33, 13, 1, 6, P["warm0"])  # joint
    sag(c, 0, 20, 64, 8, P["night1"])
    sag(c, 0, 21, 64, 6, P["night2"])
    sag(c, 0, 22, 64, 9, P["pink0"])
    for x, y in ((20, 26), (21, 26)):          # a tag on the cable
        c.px(x, y, P["gang1"]); c.px(x, y + 1, P["gang0"])
    c.a[c.a[..., 3] > 0, 3] = 255
    out = Canvas(64, 32); out.a = c.a.copy(); out.outline(P["night0"])
    return out


def door(open_):
    arr = ramp_map(noise(64, 64, 4, 211, octaves=3), [P["night2"], P["night3"], P["night3"], P["night4"]], 0.9)
    c = from_array(arr, wrap=False)
    c.rect(16, 12, 32, 52, P["night0"])
    c.rect(17, 13, 30, 51, P["metal0"])
    c.rect(17, 13, 30, 1, P["metal2"]); c.rect(17, 13, 1, 51, P["metal1"]); c.rect(46, 13, 1, 51, P["night2"])
    c.rect(20, 16, 24, 48, P["night0"])
    # light bar above the door (pink neon, A4 ok: pink belongs to the world)
    c.rect(22, 6, 20, 4, P["night0"]); c.rect(23, 7, 18, 2, P["pink2"]); c.rect(25, 7, 14, 1, P["pink3"])
    c.rect(20, 10, 24, 1, P["pink0"])
    if not open_:
        c.rect(21, 17, 22, 47, P["warm0"])
        c.rect(21, 17, 22, 1, P["warm1"]); c.rect(21, 17, 1, 47, P["warm1"])
        c.rect(31, 17, 1, 47, P["night1"]); c.rect(32, 17, 1, 47, P["warm1"])
        for y in (24, 40, 56):
            c.rect(23, y, 7, 1, P["night1"]); c.rect(34, y, 7, 1, P["night1"])
            c.rect(23, y + 1, 7, 1, P["accent0"]); c.rect(34, y + 1, 7, 1, P["accent0"])
        c.rect(28, 36, 2, 5, P["metal2"]); c.rect(34, 36, 2, 5, P["metal2"])
        c.rect(50, 34, 4, 6, P["night0"]); c.rect(51, 35, 2, 2, P["blue2"]); c.rect(51, 37, 2, 2, P["blue0"])
    else:
        c.rect(21, 17, 22, 47, P["night1"])
        for y in range(17, 64):
            if y > 50:
                c.rect(21, y, 22, 1, P["night2"])
        c.rect(24, 58, 16, 6, P["pink0"]); c.rect(28, 60, 8, 4, P["pink1"])   # light spill from inside
        c.rect(21, 17, 4, 47, P["warm0"]); c.rect(21, 17, 1, 47, P["warm1"])   # door slid into pocket
        c.rect(50, 34, 4, 6, P["night0"]); c.rect(51, 35, 2, 2, P["green1"]); c.rect(51, 37, 2, 2, P["green0"])
    return c


# --------------------------------------------------------------------------- skyline
def skyline(seed, body, edge, win_cols, ymin, ymax, signs):
    c = WrapCanvas(256, 128)
    r = rng(seed)
    x = 0
    while x < 256:
        w = r.randint(12, 36)
        top = r.randint(ymin, ymax)
        for xx in range(x, x + w):
            for yy in range(top, 128):
                c.px(xx, yy, body)
        for yy in range(top, 128):
            c.px(x, yy, edge)                          # lit left edge (light from top-left)
        c.rect(x, top, w, 1, edge)
        if r.rand() < 0.5:                             # stepped crown
            cw = w // 2; cx = x + (w - cw) // 2; ch = r.randint(4, 12)
            for xx in range(cx, cx + cw):
                for yy in range(top - ch, top):
                    c.px(xx, yy, body)
            c.rect(cx, top - ch, cw, 1, edge)
            top -= ch
        if r.rand() < 0.6:                             # antenna with a beacon
            ax = x + r.randint(3, max(4, w - 3)); ah = r.randint(6, 16)
            for yy in range(top - ah, top):
                c.px(ax, yy, body)
            c.rect(ax - 1, top - ah - 2, 2, 2, P["pink3"] if r.rand() < 0.6 else P["blue2"])
        # windows: rows of 2x1 lights, some floors dark
        pat = r.randint(3)
        for yy in range(top + 4, 126, 4 if pat else 3):
            if r.rand() < 0.35:
                continue
            for xx in range(x + 3, x + w - 3, 4):
                if r.rand() < 0.45:
                    col = win_cols[r.randint(len(win_cols))]
                    c.px(xx, yy, col); c.px(xx + 1, yy, col)
        x += w + (r.randint(0, 3) if r.rand() < 0.3 else 0)
    for sx, sy, h, col in signs:                       # vertical neon banners on towers
        c.rect(sx - 1, sy - 1, 5, h + 2, P["night0"])
        c.rect(sx, sy, 3, h, col[1])
        for yy in range(sy + 1, sy + h - 1, 4):
            c.rect(sx, yy, 3, 2, col[-1])
    return c


def skyline_a():
    return skyline(221, P["night1"], P["night2"], [P["warm2"], P["blue1"], P["pink1"], P["night3"]], 30, 90,
                   [(60, 50, 22, PINK), (190, 60, 16, BLUE)])


def skyline_b():
    return skyline(231, P["night2"], P["night3"], [P["warm3"], P["warm2"], P["blue2"], P["pink2"]], 10, 70,
                   [(30, 34, 30, PINK), (120, 44, 24, BLUE), (220, 30, 26, PINK)])


# --------------------------------------------------------------------------- main
# --------------------------------------------------------------------------- B20 stealth facility
def facility_floor(seed, strip):
    """Corporate interior floor (STEALTH_SPEC, A29): 32-px panels with quiet joints at 16/48 (away
    from the wrap edge), a faint brushed grain, small screw heads at the panel corners. strip=True
    adds a thin blue guide line and a vent grille (variant b). Calm: no neon specks."""
    arr = ramp_map(noise(64, 64, 4, seed, octaves=3), [P["night4"], P["metal0"], P["metal0"], P["metal0"]], 0.6)
    c = from_array(arr)
    for k in (16, 48):
        for i in range(64):
            c.px(k, i, P["night2"]); c.px(i, k, P["night2"])
            c.px(k + 1, i, P["metal1"]); c.px(i, k + 1, P["metal1"])
    for k in (16, 48):
        c.px(k, k, P["night2"])
    for (x, y) in ((20, 20), (44, 20), (20, 44), (44, 44), (52, 52), (12, 52), (52, 12), (12, 12)):
        c.px(x, y, P["night3"]); c.px(x + 1, y, P["metal1"])
    if strip:
        for i in range(64):              # guide line in the middle of a panel row
            c.px(i, 31, P["blue0"]); c.px(i, 32, P["blue1"]); c.px(i, 33, P["blue0"])
        for y in range(54, 62, 2):       # vent grille in the lower right panel
            for x in range(24, 40):
                c.px(x, y, P["night1"]); c.px(x, y + 1, P["metal1"] if x < 39 else P["night2"])
        c.rect(23, 53, 18, 1, P["night2"])
    return c


def facility_floor_a():
    return facility_floor(301, False)


def facility_floor_b():
    return facility_floor(311, True)


def facility_wall_a():
    """Corporate wall front (64 x 128): smooth panels 32 wide (joints at 16/48), horizontal joints
    at rows 32 and 96, a darker wainscot band with a blue light line between them. Rows 0 and 127
    lie inside the same panel, so the wall tiles in both directions."""
    arr = ramp_map(noise(64, 128, 4, 321, octaves=3), [P["metal0"], P["metal1"], P["metal1"], P["metal1"]], 0.5)
    c = from_array(arr)
    for y in range(67, 95):              # wainscot: darker lower panel band
        for x in range(64):
            if c.get(x, y)[0] == P["metal1"][0]:
                c.px(x, y, P["metal0"])
    for i in range(64):
        for y, col in ((31, P["night2"]), (32, P["night3"]), (33, P["metal2"]),
                       (95, P["night2"]), (96, P["night3"]), (97, P["metal2"]),
                       (64, P["night2"]), (65, P["blue1"]), (66, P["night2"])):
            c.px(i, y, col)
    for k in (16, 48):
        for y in range(128):
            if y in (31, 32, 33, 64, 65, 66, 95, 96, 97):
                continue
            c.px(k, y, P["night3"]); c.px(k + 1, y, P["metal2"])
    for (x, y) in ((22, 40), (54, 40), (22, 104), (54, 104)):   # small fixing bolts
        c.px(x, y, P["metal3"]); c.px(x + 1, y, P["night3"])
    c.rect(26, 72, 12, 6, P["night2"]); c.rect(27, 73, 10, 4, P["night1"])   # access panel
    c.rect(28, 74, 3, 1, P["blue1"]); c.rect(32, 74, 3, 1, P["blue1"])
    return c


def roll(c, dy, dx):
    """B20 (A33): move a grid's joint lines away from the wrap edge (the converter's seam metric
    compares the edge with the AVERAGE column jump; a joint on the edge looked like a seam).
    The tiled picture is the same."""
    a = c.a if hasattr(c, "a") else c
    return np.roll(np.roll(a, dy, axis=0), dx, axis=1)


def build():
    """name -> (image array, tiling) for every file of the group."""
    items = {
        "tex_floor_asphalt_b": (asphalt_b(), "xy"), "tex_floor_asphalt_c": (asphalt_c(), "xy"),
        "tex_floor_asphalt_d": (asphalt_d(), "xy"),
        "tex_floor_concrete_a": (concrete_a(), "xy"), "tex_floor_concrete_b": (roll(concrete_b(), 8, 8), "xy"),
        "tex_floor_metal_grate": (metal_grate(), "xy"),
        "tex_floor_markings_a": (markings_a(), "xy"), "tex_floor_markings_b": (markings_b(), "xy"),
        "tex_floor_markings_c": (markings_c(), "xy"),
        "tex_wall_brick_a": (roll(brick_a(), 4, 4), "xy"), "tex_wall_brick_b": (roll(brick_b(), 4, 4), "xy"),
        "tex_wall_concrete_a": (roll(concrete_wall_a(), 32, 16), "xy"), "tex_wall_concrete_b": (concrete_wall_b(), "xy"),
        "tex_wall_shutter": (shutter(), "x"),
        "tex_wall_window_lit": (window(True), "xy"), "tex_wall_window_dark": (window(False), "xy"),
        "tex_wall_graffiti_a": (graffiti_a(), "xy"), "tex_wall_graffiti_b": (graffiti_b(), "xy"),
        "tex_wall_graffiti_c": (graffiti_c(), "xy"),
        "tex_roof_edge": (roll(roof_edge(), 0, 8), "x"), "tex_railing": (railing(), "x"), "tex_pipe_cable": (pipe_cable(), "x"),
        "tex_door_module_closed": (door(False), None), "tex_door_module_open": (door(True), None),
        "tex_skyline_far_a": (skyline_a(), "x"), "tex_skyline_far_b": (skyline_b(), "x"),
        "tex_floor_facility_a": (facility_floor_a(), "xy"), "tex_floor_facility_b": (facility_floor_b(), "xy"),
        "tex_wall_facility_a": (facility_wall_a(), "xy"),
    }
    out = {}
    for name, (img, tiling) in items.items():
        a = img.a if hasattr(img, "a") else img
        if not name.startswith("tex_skyline") and name not in ("tex_railing", "tex_pipe_cable"):
            a = despeckle(a, wrap=bool(tiling))
        out[name] = (a, tiling)
    return out


def main():
    items = build()
    for name, (a, _) in items.items():
        save(GROUP, name, a, max_colors=28)
    # contact sheet: each texture, then a 3x3 tiling (or 3x1 for strips) to judge the seams
    rows, row = [], []
    for name, (a, tiling) in items.items():
        if tiling == "xy" and a.shape[0] <= 64:
            row += [a, tile3x3(a)]
        elif tiling == "xy":
            row += [a, np.tile(a, (1, 3, 1))]
        elif tiling == "x" and a.shape[1] <= 64:
            row += [a, np.tile(a, (1, 3, 1))]
        else:
            row += [a]
        if sum(i.shape[1] for i in row) > 520:
            rows.append(row); row = []
    rows.append(row)
    preview(GROUP, rows, scale=3)


if __name__ == "__main__":
    main()
