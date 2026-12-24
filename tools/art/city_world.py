"""B23 open city "NEON ROW" textures (docs/CITY_SPEC.md C33, C34; docs/ASSETS.md "City (B23)").

    python3 -m tools.art.city_world     # assets/fix/world/tex_city_*, tex_facade_*, tex_roof_* + docs/previews/city_world.png

- Ground, 32 x 32, seen top-down, seamless (wrap-around drawing, periodic noise):
  tex_city_road, _road_line (dashed amber lane line along u on the top edge, rows 0-2), _sidewalk, _crosswalk
  (stripes along v), _plaza, _alley, _park, _water.
- Facades, 64 x 64 front views, tile in x and y, one floor = 32 px (two floors per tile):
  tex_facade_<style>_day / _night for the 8 styles of spec.CITY_FACADE_STYLES. Both variants are
  painted from the same material map, so the window grid is identical; at night the walls are one
  ramp step darker and the windows light up (warm, cyan-blue, magenta or dark, varied per window).
- Roofs, 32 x 32 top-down: tex_roof_0 tar with AC units, 1 gravel, 2 solar, 3 helipad marks.
Palette only (A7), no signal colours (A4), light from the top left (A5)."""
import numpy as np
from tools.pixgen.palette import P
from tools.pixgen.sheet import save, preview
from tools.art.world_common import WrapCanvas, rng, noise, ramp_map, despeckle, tile3x3
from tools.sprite_pack import spec
from tools.sprite_pack.image import axis_seam

GROUP = "world"
SEAM_LIMIT = 1.5


def C(n):
    return P[n]


def paint(c, mask, col):
    ys, xs = np.nonzero(mask)
    c.a[ys, xs, :3] = col
    c.a[ys, xs, 3] = 255


def from_array(arr):
    c = WrapCanvas(arr.shape[1], arr.shape[0])
    c.a = arr.copy()
    return c


def seams(a):
    return axis_seam(a), axis_seam(a.transpose(1, 0, 2))


def best_roll(arrs, max_shift=8):
    """(dy, dx) that moves every structure line of the given same-layout images off the wrap edge
    (the tiled picture is the same; the converter's seam metric compares the edge with the mean
    neighbour step, so a joint exactly on the edge would read as a seam)."""
    best, arg = None, (0, 0)
    for dy in range(max_shift):
        for dx in range(max_shift):
            s = max(max(seams(np.roll(np.roll(a, dy, 0), dx, 1))) for a in arrs)
            if best is None or s < best - 1e-9:
                best, arg = s, (dy, dx)
            if best <= 1.0:
                return arg
    return arg


def roll(a, d):
    return np.roll(np.roll(a, d[0], 0), d[1], 1)


# =========================================================================== ground (32 x 32)
def asphalt(seed, wet=0.0):
    """Dark wet asphalt with grit: fine 2-px grain, darker tar seams, a few lighter stones."""
    r = rng(seed)
    f = noise(32, 32, 4, seed, octaves=3)
    grain = r.rand(32, 16).repeat(2, 1)
    for y in range(1, 32, 2):
        grain[y] = np.roll(grain[y], 1)
    field = np.clip(f * 0.55 + grain * 0.45, 0, 1)
    c = from_array(ramp_map(field, [C("night1"), C("night2"), C("night2"), C("night3")], 0.0))
    stones = (r.rand(32, 32) > 0.955)
    for y, x in zip(*np.nonzero(stones)):
        c.px(x, y, C("night4")); c.px(x + 1, y, C("night3"))
    if wet:
        w = noise(32, 32, 2, seed + 5, octaves=2)
        sheen = (w > 1 - wet) & (field > 0.35)
        paint(c, sheen, C("night3"))
        paint(c, sheen & (w > 1 - wet * 0.45), C("blue0"))
    return c


def road():
    return asphalt(301, wet=0.14)


def road_line():
    """The road with a worn dashed lane line along u on the TOP edge (rows 0-1, shade on row 2):
    18 px paint, 14 px gap. The renderer turns the tile in quarter turns so the line lies on the
    side of the road cell it needs; it repeats along u only (the v wrap is not used)."""
    c = asphalt(301, wet=0.14)
    wear = noise(32, 32, 4, 303, octaves=2)
    for x in range(32):
        if (x + 7) % 32 >= 18:
            continue
        for y in (0, 1):
            if wear[y, x] < 0.82:
                c.px(x, y, C("warm3") if wear[y, x] < 0.6 else C("gang1"))
        c.px(x, 2, C("gang0") if wear[2, x] < 0.7 else C("night1"))        # lower edge in shade
    return c


def sidewalk():
    """Concrete slabs of 16 px with bevelled joints; the joint at row 23 is the kerb stone's lit edge."""
    c = from_array(ramp_map(noise(32, 32, 4, 311, octaves=3),
                            [C("night4"), C("metal0"), C("metal0"), C("metal1")], 0.8))
    for k in (7, 23):
        for i in range(32):
            c.px(k, i, C("night2")); c.px(k + 1, i, C("metal1")); c.px(k - 1, i, C("night3"))
    for i in range(32):
        c.px(i, 7, C("night2")); c.px(i, 8, C("metal1")); c.px(i, 6, C("night3"))
        c.px(i, 22, C("night2")); c.px(i, 23, C("night2")); c.px(i, 24, C("metal2")); c.px(i, 25, C("metal1"))
    st = noise(32, 32, 2, 312, octaves=2) > 0.78
    paint(c, st & (c.a[..., 0] == C("metal0")[0]), C("night4"))
    r = rng(313)
    for _ in range(3):                                   # gum dots
        x, y = r.randint(32), r.randint(32)
        if c.get(x, y)[0] == C("metal0")[0]:
            c.px(x, y, C("night3")); c.px(x + 1, y, C("night3"))
    return c


def crosswalk():
    """Zebra stripes along v (8 px paint, 8 px asphalt), worn and wet."""
    c = asphalt(321, wet=0.1)
    wear = noise(32, 32, 4, 322, octaves=3)
    for y in range(32):
        for x in range(32):
            k = (x + 4) % 16
            if k < 8 and wear[y, x] < 0.84:
                col = C("metal3")
                if k == 7:
                    col = C("metal2")                      # right edge in shade
                elif k == 0 and wear[y, x] < 0.4:
                    col = C("metal4")
                elif wear[y, x] > 0.68:
                    col = C("metal1")
                c.px(x, y, col)
    return c


def plaza():
    """Patterned plaza tiles: 8 px stones in two tones, a pink-stone diamond inlay every 16 px."""
    c = WrapCanvas(32, 32)
    n = noise(32, 32, 4, 331, octaves=2)
    for y in range(32):
        for x in range(32):
            tx, ty = (x + 4) // 8, (y + 4) // 8
            u, v = (x + 4) % 8, (y + 4) % 8
            base = C("metal0") if (tx + ty) % 2 else C("night4")
            if n[y, x] > 0.75:
                base = C("night4") if base == C("metal0") else C("night3")
            col = base
            if u == 0 or v == 0:
                col = C("night2")                          # joint
            elif u == 1 or v == 1:
                col = C("metal1") if base == C("metal0") else C("metal0")   # lit bevel
            c.px(x, y, col)
    for cx, cy in ((12, 12), (28, 28)):                    # inlays on the joint crossings
        for dy in range(-2, 3):
            for dx in range(-2, 3):
                if abs(dx) + abs(dy) <= 2:
                    c.px(cx + dx, cy + dy, C("pink0") if abs(dx) + abs(dy) == 2 else C("pink1"))
        c.px(cx - 1, cy - 1, C("pink2"))
    return c


def voronoi32(n, seed):
    r = rng(seed)
    pts = r.rand(n, 2) * 32
    ys, xs = np.mgrid[0:32, 0:32]
    ds = []
    for px_, py_ in pts:
        dx = np.abs(xs - px_); dx = np.minimum(dx, 32 - dx)
        dy = np.abs(ys - py_); dy = np.minimum(dy, 32 - dy)
        ds.append(np.sqrt(dx * dx * 1.0 + dy * dy * 1.6))
    ds = np.array(ds)
    o = np.argsort(ds, 0)
    d1 = np.take_along_axis(ds, o[:1], 0)[0]; d2 = np.take_along_axis(ds, o[1:2], 0)[0]
    return o[0], d2 - d1


def alley():
    """Grimy cobbles (toroidal Voronoi stones, dark grout) with a puddle catching pink and blue."""
    cell, border = voronoi32(14, 341)
    tone = rng(342).rand(14)[cell]
    lit = np.clip(tone * 0.5 + noise(32, 32, 4, 343, octaves=2) * 0.5, 0, 1)
    c = from_array(ramp_map(lit, [C("night2"), C("night3"), C("night3"), C("night4")], 0.6))
    grout = border < 1.2
    paint(c, grout, C("night1"))
    hi = (~grout) & np.roll(grout, 1, 0) & np.roll(~grout, -1, 0)
    paint(c, hi, C("night4"))
    grime = noise(32, 32, 2, 344, octaves=2) > 0.72
    paint(c, grime & ~grout, C("night2"))
    pud = noise(32, 32, 2, 345, octaves=2)
    water = pud > 0.74
    rim = (np.roll(water, 1, 0) | np.roll(water, -1, 0) | np.roll(water, 1, 1) | np.roll(water, -1, 1)) & ~water
    paint(c, rim, C("night2"))
    paint(c, water, C("night1"))
    ys, xs = np.nonzero(water)
    r = rng(346)
    for y, x in zip(ys, xs):                               # a few neon glints in the puddle
        if r.rand() < 0.12:
            c.px(x, y, C("pink1") if r.rand() < 0.6 else C("blue1"))
    return c


def park():
    """Dark grass: clumps of blades lit from the top left, a little dirt."""
    f = noise(32, 32, 4, 351, octaves=3)
    c = from_array(ramp_map(f, [C("night1"), C("night2"), C("green0"), C("green0")], 0.9))
    r = rng(352)
    for _ in range(46):
        x, y = r.randint(32), r.randint(32)
        h = r.randint(2, 4)
        for k in range(h):
            c.px(x, y - k, C("green0") if k < h - 1 else C("green1"))
        c.px(x + 1, y, C("night2"))
    dirt = noise(32, 32, 2, 353, octaves=2) > 0.88
    paint(c, dirt, C("night3"))
    return c


def water():
    """Dark harbour water: wave bands, neon reflections broken into horizontal dashes."""
    f = noise(32, 32, 4, 361, octaves=3)
    c = from_array(ramp_map(f, [C("night0"), C("night1"), C("night1"), C("blue0")], 0.7))
    for y in range(0, 32, 4):                              # wave crests: short lighter dashes
        for x in range(32):
            if (x + y * 3 + int(f[y, x] * 6)) % 9 < 3:
                c.px(x, y + (x // 9) % 2, C("night2"))
    r = rng(362)
    glints = [(4, 5, "pink"), (19, 9, "blue"), (9, 21, "blue"), (25, 26, "pink"), (28, 15, "pink")]
    for gx, gy, k in glints:                               # neon glints: short broken dashes
        col, hi = (C("pink1"), C("pink2")) if k == "pink" else (C("blue1"), C("blue2"))
        for dy in range(0, 5):
            if r.rand() < 0.3:
                continue
            half = max(0, 2 - abs(dy - 2)) + r.randint(0, 2)
            jx = gx + r.randint(-1, 2)
            for x in range(jx - half, jx + half + 1):
                c.px(x, gy + dy, hi if x == jx and dy == 2 else col)
    return c


GROUND = {"road": road, "road_line": road_line, "sidewalk": sidewalk, "crosswalk": crosswalk,
          "plaza": plaza, "alley": alley, "park": park, "water": water}


# =========================================================================== facades (64 x 64)
# A facade is a material map: per pixel a palette colour name for the day wall, plus a window id
# (-1 = wall). Night darkens every wall colour by one ramp step (DARKER) and lights the windows.
DARKER = {
    "metal4": "metal2", "metal3": "metal1", "metal2": "metal0", "metal1": "night4", "metal0": "night3",
    "night4": "night2", "night3": "night2", "night2": "night1", "night1": "night0", "night0": "night0",
    "warm4": "warm2", "warm3": "warm1", "warm2": "warm1", "warm1": "warm0", "warm0": "night1",
    "gang1": "gang0", "gang0": "warm0", "accent1": "accent0", "accent0": "night1",
    "blue2": "blue1", "blue1": "blue0", "blue0": "night1", "pink3": "pink2", "pink2": "pink1",
    "pink1": "pink0", "pink0": "night1", "green1": "green0", "green0": "night1",
}
# night signs keep (or gain) their glow: wall names in GLOW go to these colours at night
GLOW = {"pink1": "pink3", "pink0": "pink2", "blue0": "blue2", "blue1": "blue2"}


class Facade:
    def __init__(self, base):
        self.mat = np.full((64, 64), base, dtype=object)
        self.win = np.full((64, 64), -1, dtype=int)
        self.glow = np.zeros((64, 64), dtype=bool)        # neon strips: brighter at night
        self.wins = 0

    def rect(self, x, y, w, h, m, glow=False):
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                self.mat[yy % 64, xx % 64] = m
                self.glow[yy % 64, xx % 64] = glow

    def px(self, x, y, m):
        self.mat[y % 64, x % 64] = m

    def field(self, f, names, mask=None):
        """Paint a noise field through a ramp of colour names (ordered dither)."""
        h, w = f.shape
        t = np.tile(np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0,
                    (h // 4, w // 4))
        idx = np.clip(np.floor(f * len(names) + (t - 0.5) * 0.8).astype(int), 0, len(names) - 1)
        for y in range(h):
            for x in range(w):
                if mask is None or mask[y, x]:
                    self.mat[y, x] = names[idx[y, x]]

    def window(self, x, y, w, h, frame="night1", sill="metal1", sill_hi="metal3", per_floor=True):
        """A window with a dark frame and a sill; repeats on both floors when per_floor."""
        for fy in ((0, 32) if per_floor else (0,)):
            self.rect(x - 1, y + fy - 1, w + 2, h + 2, frame)
            for yy in range(y + fy, y + fy + h):
                for xx in range(x, x + w):
                    self.win[yy % 64, xx % 64] = self.wins
            self.rect(x - 1, y + fy + h + 1, w + 2, 1, sill_hi)
            self.rect(x - 1, y + fy + h + 2, w + 2, 1, sill)
            self.wins += 1


def _concrete():
    f = Facade("metal0")
    f.field(noise(64, 64, 4, 401, octaves=3), ["night4", "metal0", "metal0", "metal1"])
    for fy in (0, 32):                                    # floor slab band, lit top edge
        f.rect(0, fy + 27, 64, 1, "metal2"); f.rect(0, fy + 28, 64, 2, "metal1"); f.rect(0, fy + 30, 64, 1, "night3")
        for x in (3, 35):                                  # panel joints
            f.rect(x, fy, 1, 27, "night3"); f.rect(x + 1, fy, 1, 27, "metal1")
    st = noise(64, 64, 2, 402, octaves=2) > 0.78         # water stains under the sills
    for y, x in zip(*np.nonzero(st)):
        if f.mat[y, x] in ("metal0", "metal1"):
            f.mat[y, x] = "night4"
    for x in (10, 42):
        f.window(x, 6, 14, 15)
    return f


def _glass():
    f = Facade("blue0")
    for fy in (0, 32):
        f.rect(0, fy + 24, 64, 8, "night3")                # spandrel between floors
        f.rect(0, fy + 24, 64, 1, "metal2"); f.rect(0, fy + 31, 64, 1, "night2")
        for i in range(4):                                 # panes between mullions
            x0 = 2 + i * 16
            f.rect(x0 - 2, fy, 2, 24, "metal1"); f.px(x0 - 2, fy + 3, "metal3")
            for yy in range(fy + 1, fy + 23):
                for xx in range(x0, x0 + 14):
                    f.win[yy, xx % 64] = f.wins
            f.rect(x0, fy, 14, 1, "metal2"); f.rect(x0, fy + 23, 14, 1, "night2")
            f.wins += 1
    return f


def _brick():
    f = Facade("warm0")
    r = rng(421)
    for y in range(64):
        row = (y + 1) // 4
        for x in range(64):
            if (y + 1) % 4 == 0:
                f.mat[y, x] = "night2"
                continue
            xo = (x + 2 + (4 if row % 2 else 0)) % 8
            if xo == 0:
                f.mat[y, x] = "night2"
                continue
            k = (row * 7 + (x + 2 + (4 if row % 2 else 0)) // 8 * 3) % 5
            f.mat[y, x] = ("warm1", "warm0", "warm1", "accent0", "warm1")[k]
            if (y + 1) % 4 == 1 and f.mat[y, x] == "warm1":
                f.mat[y, x] = "warm2"                      # lit top row of a brick
    for x in (8, 40):
        f.window(x, 7, 14, 16, frame="night1", sill="night3", sill_hi="metal1")
        for fy in (0, 32):
            f.rect(x - 2, fy + 5, 18, 1, "metal0")         # lintel
    for fy in (0, 32):                                     # fire escape landing + ladder
        f.rect(26, fy + 25, 12, 1, "metal1"); f.rect(26, fy + 26, 12, 1, "night1")
        for x in range(26, 38, 3):
            f.rect(x, fy + 20, 1, 5, "night1")
        f.rect(26, fy + 19, 12, 1, "night1")
        for y in range(fy + 27, fy + 32):
            f.px(36, y, "night1")
    return f


def _warehouse():
    f = Facade("metal1")
    rust = noise(64, 64, 4, 431, octaves=3)
    for y in range(64):
        for x in range(64):
            k = (x + 1) % 4
            m = ("metal2", "metal1", "metal0", "night4")[k]
            if rust[y, x] > 0.72 and k != 3:
                m = "warm1" if rust[y, x] < 0.84 else "warm0"
            f.mat[y, x] = m
    for fy in (0, 32):
        f.rect(0, fy + 28, 64, 1, "metal3"); f.rect(0, fy + 29, 64, 2, "metal0"); f.rect(0, fy + 31, 64, 1, "night2")
        for x in range(5, 64, 16):
            f.px(x, fy + 29, "metal3"); f.px(x + 8, fy + 29, "metal3")
    for x in (6, 22, 38, 54):                              # high strip windows
        f.window(x, 5, 6, 6, frame="night1", sill="night3", sill_hi="metal2")
    return f


def _shopfront():
    f = Facade("night3")
    f.field(noise(64, 64, 4, 441, octaves=2), ["night3", "night3", "night4"])
    # upper half: an apartment floor; lower half: the shop with a neon strip and a big window
    f.rect(0, 26, 64, 2, "metal0"); f.rect(0, 26, 64, 1, "metal2")
    f.rect(0, 32, 64, 5, "night1")                         # sign band
    for x in range(2, 62):                                 # neon tube over the shop (off by day)
        f.px(x, 34, "pink1"); f.glow[34, x] = True
    for x in range(6, 30, 4):
        f.px(x, 33, "blue0"); f.glow[33, x] = True; f.px(x + 1, 33, "blue0"); f.glow[33, x + 1] = True
    f.rect(0, 62, 64, 2, "metal0"); f.rect(0, 62, 64, 1, "metal2")
    # windows: one floor = 32 px, so both floors share the same window columns
    for x in (6, 38):
        f.window(x, 8, 20, 14, frame="night1", sill="night2", sill_hi="metal1")
    for x in (6, 38):                                      # shop frames on the lower floor
        f.rect(x - 2, 38, 1, 24, "metal1"); f.rect(x + 21, 38, 1, 24, "metal0")
    return f


def _megatower():
    f = Facade("night2")
    f.field(noise(64, 64, 4, 451, octaves=2), ["night2", "night2", "night3"])
    for fy in (0, 32):
        f.rect(0, fy + 15, 64, 1, "night1"); f.rect(0, fy + 31, 64, 1, "night1")
        f.rect(0, fy + 16, 64, 1, "night3")
        for x in range(4, 64, 16):
            f.rect(x, fy + 26, 9, 1, "blue1", glow=True)    # running light lines
    for x in (5, 13, 21, 37, 45, 53):
        for y in (3, 19):
            f.window(x, y, 4, 7, frame="night1", sill="night2", sill_hi="night3")
    for x in (29, 61):                                     # structural rib
        f.rect(x, 0, 2, 64, "night3"); f.rect(x, 0, 1, 64, "metal0")
    return f


def _shanty():
    f = Facade("night3")
    r = rng(461)
    patches = [(0, 0, 22, 32, "warm1"), (22, 0, 24, 18, "metal0"), (46, 0, 18, 32, "pink0"),
               (22, 18, 24, 14, "night4"), (0, 32, 30, 32, "metal1"), (30, 32, 18, 20, "warm0"),
               (48, 32, 16, 32, "night4"), (30, 52, 18, 12, "pink0")]
    for x, y, w, h, m in patches:
        f.rect(x, y, w, h, m)
        if m in ("metal1", "metal0"):                       # corrugation
            for xx in range(x, x + w, 3):
                f.rect(xx, y, 1, h, "night4" if m == "metal1" else "night3")
        if m == "night4":                                   # planks
            for yy in range(y + 2, y + h, 4):
                f.rect(x, yy, w, 1, "night2")
        f.rect(x, y, w, 1, "metal2" if m != "pink0" else "pink1")   # patch edge catching light
        f.rect(x, y + h - 1, w, 1, "night1")
        f.rect(x + w - 1, y, 1, h, "night1")
        for k in range(3):                                  # nails / rivets
            f.px(x + 2 + r.randint(max(1, w - 4)), y + 2 + r.randint(max(1, h - 4)), "metal3")
    for x, y, w, h in ((5, 7, 10, 10), (27, 4, 8, 8), (50, 10, 9, 12)):
        f.window(x, y, w, h, frame="night1", sill="night2", sill_hi="metal2")
    for x in range(64):                                     # sagging cable
        y = 26 + int(round(2.5 * np.sin(np.pi * ((x + 10) % 64) / 64.0)))
        f.px(x, y, "night0")
    return f


def _corp():
    f = Facade("metal3")
    f.field(noise(64, 64, 4, 471, octaves=2), ["metal3", "metal3", "metal4"])
    for fy in (0, 32):
        f.rect(0, fy + 4, 64, 1, "metal2")                  # panel seams
        f.rect(0, fy + 20, 64, 1, "metal2")
        f.rect(0, fy + 21, 64, 1, "metal4")
        f.rect(0, fy + 27, 64, 2, "accent1"); f.rect(0, fy + 29, 64, 1, "accent0")   # corp stripe
        for x in (14, 46):
            f.rect(x, fy + 5, 1, 15, "metal2"); f.rect(x + 1, fy + 5, 1, 15, "metal4")
    for x in (3, 19, 35, 51):                               # ribbon windows
        f.window(x, 9, 10, 7, frame="metal1", sill="metal2", sill_hi="metal4")
    return f


STYLES = [_concrete, _glass, _brick, _warehouse, _shopfront, _megatower, _shanty, _corp]


def _night_light(style, nwin):
    """Per window: warm / blue / pink / dark, varied; the first three are one of each (shuffled)."""
    r = rng(500 + style)
    kinds = ["warm", "blue", "pink"]
    r.shuffle(kinds)
    out = []
    for i in range(nwin):
        if i < 3:
            out.append(kinds[i])
        else:
            v = r.rand()
            out.append("warm" if v < 0.42 else "blue" if v < 0.62 else "pink" if v < 0.74 else "dark")
    return out


LIGHT = {  # (top glare, body, lower body, blind lines)
    "warm": ("warm4", "warm3", "warm2", "warm2"),
    "blue": ("blue2", "blue1", "blue1", "blue0"),
    "pink": ("pink3", "pink2", "pink1", "pink1"),
}


def render_facade(style, night):
    f = STYLES[style]()
    out = WrapCanvas(64, 64)
    kinds = _night_light(style, f.wins)
    # bounding boxes of the windows (for glare/blinds placement)
    boxes = {}
    for y, x in zip(*np.nonzero(f.win >= 0)):
        i = f.win[y, x]
        x0, y0, x1, y1 = boxes.get(i, (x, y, x, y))
        boxes[i] = (min(x0, x), min(y0, y), max(x1, x), max(y1, y))
    for y in range(64):
        for x in range(64):
            i = f.win[y, x]
            if i < 0:
                m = f.mat[y, x]
                if night:
                    m = GLOW.get(m, DARKER[m]) if f.glow[y, x] else DARKER[m]
                out.px(x, y, C(m))
                continue
            x0, y0, x1, y1 = boxes[i]
            u, v = x - x0, y - y0
            if not night:                                  # dark glass reflecting the street
                col = "blue0" if (u + v) % 9 else "night2"
                if v == 0:
                    col = "night1"
                if 0 <= (u + (y1 - y)) - (x1 - x0) // 2 <= 1:
                    col = "blue1"                          # diagonal reflection streak
            else:
                k = kinds[i]
                if k == "dark":
                    col = "night1" if (u + v) % 7 else "night2"
                else:
                    top, body, low, blind = LIGHT[k]
                    col = body
                    if v > (y1 - y0) * 0.65:
                        col = low
                    if v % 4 == 3 and (y1 - y0) >= 6:
                        col = blind
                    if v <= 1 and u <= max(1, (x1 - x0) // 3):
                        col = top
                    if (k == "warm" and (y1 - y0) >= 10 and (x1 - x0) >= 8
                            and u >= (x1 - x0) - 5 and u <= (x1 - x0) - 2 and v >= (y1 - y0) - 6):
                        col = "warm1"                      # a silhouette in a warm room
            out.px(x, y, C(col))
    return out.a, f.win >= 0


_ROLL = {}


def facade_pair(style):
    """(day, night, window mask), rolled together so no structure line sits on the wrap edge."""
    d, m = render_facade(style, False)
    n, _ = render_facade(style, True)
    d = despeckle(d); n = despeckle(n)
    if style not in _ROLL:
        _ROLL[style] = best_roll([d, n])
    r = _ROLL[style]
    return roll(d, r), roll(n, r), roll(m, r)


def window_mask(style):
    """The window grid of a facade style (64 x 64 bool, the same for day and night)."""
    return facade_pair(style)[2]


# =========================================================================== roofs (32 x 32)
def roof_tar():
    """Tar roof with seams and an AC unit (box with a fan grille), lit from the top left."""
    c = from_array(ramp_map(noise(32, 32, 4, 601, octaves=3), [C("night1"), C("night2"), C("night2"), C("night3")], 0.6))
    for i in range(32):
        c.px(i, 20, C("night1")); c.px(i, 21, C("night3"))
    x0, y0 = 8, 5
    c.rect(x0 + 1, y0 + 1, 13, 11, C("night0"))            # shadow to the lower right
    c.rect(x0, y0, 13, 11, C("metal1"))
    c.rect(x0, y0, 13, 1, C("metal3")); c.rect(x0, y0, 1, 11, C("metal2"))
    c.rect(x0 + 12, y0, 1, 11, C("metal0")); c.rect(x0, y0 + 10, 13, 1, C("metal0"))
    for yy in range(y0 + 2, y0 + 9):                       # fan grille
        for xx in range(x0 + 2, x0 + 9):
            if (xx - x0 - 5) ** 2 + (yy - y0 - 5) ** 2 <= 10:
                c.px(xx, yy, C("night1") if (xx + yy) % 2 else C("metal0"))
    c.px(x0 + 5, y0 + 5, C("metal3"))
    for yy in range(y0 + 2, y0 + 9, 2):
        c.rect(x0 + 10, yy, 2, 1, C("night2"))              # vents
    c.rect(24, 25, 3, 3, C("metal0")); c.rect(24, 25, 3, 1, C("metal2"))   # vent pipe
    return c


def roof_gravel():
    r = rng(611)
    f = np.clip(noise(32, 32, 4, 612, octaves=2) * 0.5 + r.rand(32, 32) * 0.5, 0, 1)
    c = from_array(ramp_map(f, [C("night3"), C("night4"), C("metal0"), C("metal1")], 0.0))
    for _ in range(14):
        x, y = r.randint(32), r.randint(32)
        c.px(x, y, C("metal2")); c.px(x + 1, y + 1, C("night2"))
    return c


def roof_solar():
    """Solar panels: blue cells in metal frames, a glint per panel, a walkway gap."""
    c = from_array(ramp_map(noise(32, 32, 4, 621, octaves=2), [C("night2"), C("night3"), C("night3")], 0.6))
    for py in (2, 18):
        c.rect(2, py, 28, 13, C("metal1"))
        c.rect(2, py, 28, 1, C("metal3"))
        for cy in range(2):
            for cx in range(4):
                x, y = 3 + cx * 7, py + 1 + cy * 6
                c.rect(x, y, 6, 5, C("blue0"))
                c.rect(x, y, 6, 1, C("blue1"))
                c.px(x + 1, y + 1, C("blue2"))
        c.rect(2, py + 13, 28, 1, C("night0"))
    return c


def roof_helipad():
    """Helipad marks: a worn amber ring and an 'H' in light paint on dark concrete."""
    c = from_array(ramp_map(noise(32, 32, 4, 631, octaves=3), [C("night2"), C("night3"), C("night3"), C("night4")], 0.7))
    wear = noise(32, 32, 4, 632, octaves=2)
    for y in range(32):
        for x in range(32):
            d = np.hypot(x - 15.5, y - 15.5)
            if 12.0 <= d < 14.0 and wear[y, x] < 0.8:
                c.px(x, y, C("gang1") if d < 13.0 else C("gang0"))
    for x, y, w, h in ((10, 9, 3, 14), (19, 9, 3, 14), (13, 14, 6, 3)):
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                if wear[yy, xx] < 0.85:
                    c.px(xx, yy, C("metal3") if xx > x or w > 3 else C("metal4"))
    return c


ROOFS = [roof_tar, roof_gravel, roof_solar, roof_helipad]


# =========================================================================== build
def build():
    out = {}
    for g, fn in GROUND.items():
        a = despeckle(fn().a)
        d = best_roll([a], 4)
        if g == "road_line":            # the lane line stays on the top edge: roll along u only
            d = (0, d[1])
        out["tex_city_" + g] = roll(a, d)
    for k in range(len(spec.CITY_FACADE_STYLES)):
        d, n, _ = facade_pair(k)
        out["tex_facade_%d_day" % k] = d
        out["tex_facade_%d_night" % k] = n
    for k, fn in enumerate(ROOFS):
        a = despeckle(fn().a)
        out["tex_roof_%d" % k] = roll(a, best_roll([a], 4))
    return out


def main():
    out = build()
    for name, a in out.items():
        save(GROUP, name, a, max_colors=28)
    rows = [[out["tex_city_" + g] for g in spec.CITY_GROUND],
            [tile3x3(out["tex_city_" + g]) for g in spec.CITY_GROUND[:4]],
            [tile3x3(out["tex_city_" + g]) for g in spec.CITY_GROUND[4:]]]
    for half in (range(0, 4), range(4, 8)):
        rows.append([np.tile(out["tex_facade_%d_day" % k], (2, 2, 1)) for k in half])
        rows.append([np.tile(out["tex_facade_%d_night" % k], (2, 2, 1)) for k in half])
    rows.append([tile3x3(out["tex_roof_%d" % k]) for k in range(4)])
    preview("city_world", rows, scale=2)
    return out


if __name__ == "__main__":
    main()
