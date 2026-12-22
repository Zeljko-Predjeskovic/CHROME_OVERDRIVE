"""docs/ASSETS.md 5.6: effect sprites, white/grey on transparent (A11). The engine tints them and
draws them additively, so brightness = intensity: white core, light grey body, dim grey tails.
Run from the repo root:  python3 -m tools.art.fx"""
import math
import numpy as np
from tools.pixgen.sheet import save, preview, strip
from tools.art.ui_kit import despeckle

GROUP = "fx"
WH, L1, L2, L3, L4 = (255,) * 3, (215,) * 3, (170,) * 3, (125,) * 3, (85,) * 3


class Fx:
    """A cell drawn with numpy masks over pixel centres."""
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.a = np.zeros((h, w, 4), dtype=np.uint8)
        yy, xx = np.mgrid[0:h, 0:w]
        self.x, self.y = xx + 0.5, yy + 0.5

    def put(self, m, c):
        self.a[m, :3] = c
        self.a[m, 3] = 255

    def polar(self, cx, cy, sy=1.0):
        dx, dy = self.x - cx, (self.y - cy) / sy
        return np.hypot(dx, dy), np.degrees(np.arctan2(dy, dx)) % 360

    def done(self):
        return despeckle(self.a)


def _in_arc(ang, a0, a1):
    return ((ang - a0) % 360) <= ((a1 - a0) % 360)


def crescent(f, cx, cy, r, thick, a0, a1, sy=1.0, cols=(WH, L1, L2), taper=True):
    """Sword-swing arc from angle a0 to a1 (clockwise in screen space): thickest at a1 (the head),
    thinning to a point at a0 (the tail). Bright leading edge, grey body, dim trailing edge."""
    d, ang = f.polar(cx, cy, sy)
    span = (a1 - a0) % 360
    t = ((ang - a0) % 360) / max(span, 1)
    inside = _in_arc(ang, a0, a1)
    th = thick * (t ** 0.7 if taper else 1.0)
    band = inside & (d <= r) & (d >= r - th)
    f.put(band & (d < r - th * 0.66), cols[2])
    f.put(band & (d >= r - th * 0.66) & (d < r - th * 0.3), cols[1])
    f.put(band & (d >= r - th * 0.3), cols[0])
    return band


def ring(f, cx, cy, r, w, sy=1.0, c=WH):
    d, _ = f.polar(cx, cy, sy)
    m = (d <= r) & (d >= r - w)
    f.put(m, c)
    return m


def disc(f, cx, cy, r, sy=1.0, c=WH):
    d, _ = f.polar(cx, cy, sy)
    m = d <= r
    f.put(m, c)
    return m


def ray(f, cx, cy, ang, r0, r1, w, c):
    """Thick line from radius r0 to r1 at angle ang (degrees)."""
    dx, dy = math.cos(math.radians(ang)), math.sin(math.radians(ang))
    px, py = f.x - cx, f.y - cy
    along = px * dx + py * dy
    across = np.abs(-px * dy + py * dx)
    width = w * (1 - (along - r0) / max(r1 - r0, 1) * 0.6)
    m = (along >= r0) & (along <= r1) & (across <= width / 2)
    f.put(m, c)
    return m


def star(f, cx, cy, r, w, n=4, rot=0, c=WH):
    for i in range(n):
        ray(f, cx, cy, rot + i * 360 / n, 0, r, w, c)


def blob(f, cx, cy, r, c, sy=1.0):
    disc(f, cx, cy, r, sy, c)


# ------------------------------------------------------------------------------------------
def slash_light():
    frames = []
    # light katana arc, swinging from upper-left round to the right (the wind-up is in the body)
    for i, (a1, thick, cols) in enumerate([(250, 7, (WH, L1, L2)), (40, 13, (WH, WH, L1)),
                                           (60, 10, (L1, L2, L3)), (70, 6, (L2, L3, L4))]):
        f = Fx(64, 64)
        a0 = 170 if i < 2 else 200 + i * 25
        crescent(f, 32, 34, 27, thick, a0, a1, sy=0.8, cols=cols)
        if i == 3:   # last frame breaks into streaks
            d, ang = f.polar(32, 34, 0.8)
            f.a[(np.floor(ang / 9) % 2 == 0) & (f.a[..., 3] > 0)] = 0
        frames.append(f.done())
    return frames


def slash_heavy():
    frames = []
    spec = [(150, 230, 7, (L1, L2, L3)), (150, 330, 16, (WH, L1, L2)), (160, 30, 21, (WH, WH, L1)),
            (200, 40, 15, (L1, L2, L3)), (250, 45, 9, (L2, L3, L4))]
    for i, (a0, a1, thick, cols) in enumerate(spec):
        f = Fx(128, 64)
        crescent(f, 64, 30, 58, thick, a0, a1, sy=0.48, cols=cols)
        if i >= 2:
            crescent(f, 64, 30, 46, thick * 0.45, a0 + 30, a1 - 10, sy=0.48, cols=(L2, L3, L4))
        if i == 4:
            d, ang = f.polar(64, 30, 0.48)
            f.a[(np.floor(ang / 7) % 3 == 0) & (f.a[..., 3] > 0)] = 0
        frames.append(f.done())
    return frames


def slam_ring():
    frames = []
    rng = np.random.RandomState(7)
    debris = [(rng.uniform(0, 360), rng.uniform(0.6, 1.0)) for _ in range(14)]
    for i in range(6):
        f = Fx(128, 64)
        r = 12 + i * 10
        if i == 0:
            disc(f, 64, 40, 14, 0.42, L1)
            disc(f, 64, 40, 8, 0.42, WH)
        w = max(3, 9 - i)
        ring(f, 64, 40, r + 2, w + 2, 0.42, L3 if i > 2 else L2)
        ring(f, 64, 40, r, w, 0.42, WH if i < 3 else L1)
        ring(f, 64, 40, r - w + 1, 2, 0.42, L2)
        # dust haze inside the ring and short jagged ground cracks just inside it
        if 0 < i < 4:
            ring(f, 64, 40, r - w - 1, 3, 0.42, L4)
        for k in range(8):
            ang = k * 45 + 22 + (k % 2) * 9
            ray(f, 64, 40, ang, max(4, r - 14), r - w, 2.2, L3)
        # debris chunks flying up and out
        for (ang, s) in debris:
            rr = r * s + 6
            dx, dy = math.cos(math.radians(ang)) * rr, math.sin(math.radians(ang)) * rr * 0.42
            lift = 10 * math.sin(math.pi * min(1, (i + 0.5) / 5.5)) * s
            if i < 5:
                disc(f, 64 + dx, 40 + dy - lift, 1.6, 1.0, L1 if i < 3 else L2)
        if i == 5:
            d, ang = f.polar(64, 40, 0.42)
            f.a[(np.floor(ang / 12) % 2 == 0) & (f.a[..., 3] > 0)] = 0
        frames.append(f.done())
    return frames


def hit_spark():
    frames = []
    for i in range(4):
        f = Fx(32, 32)
        if i == 0:
            disc(f, 16, 16, 5, 1, L1); disc(f, 16, 16, 3, 1, WH)
            star(f, 16, 16, 9, 2.5, 4, 45, WH)
        elif i == 1:
            star(f, 16, 16, 15, 3, 4, 0, L1)
            star(f, 16, 16, 11, 2.5, 4, 45, WH)
            disc(f, 16, 16, 3, 1, WH)
        elif i == 2:
            for k in range(8):
                ray(f, 16, 16, k * 45 + 10, 7, 15, 2.2, L1 if k % 2 else L2)
        else:
            for k in range(8):
                ray(f, 16, 16, k * 45 + 20, 11, 16, 2, L3)
        frames.append(f.done())
    return frames


def parry_flash():
    frames = []
    for i in range(4):
        f = Fx(64, 64)
        if i == 0:
            star(f, 32, 32, 14, 4, 4, 0, L1); disc(f, 32, 32, 5, 1, WH)
        elif i == 1:
            star(f, 32, 32, 30, 5, 4, 0, WH)
            star(f, 32, 32, 16, 3, 4, 45, L1)
            ring(f, 32, 32, 14, 3, 1, L1)
            disc(f, 32, 32, 7, 1, WH)
        elif i == 2:
            ring(f, 32, 32, 22, 3, 1, L1)
            star(f, 32, 32, 26, 3, 4, 0, L2)
            disc(f, 32, 32, 4, 1, L1)
        else:
            ring(f, 32, 32, 29, 2, 1, L3)
            d, ang = f.polar(32, 32)
            f.a[(np.floor(ang / 15) % 2 == 0) & (f.a[..., 3] > 0)] = 0
            star(f, 32, 32, 8, 2, 4, 0, L2)
        frames.append(f.done())
    return frames


def muzzle():
    """Pointing screen-right from the muzzle at the left edge (the engine rotates it)."""
    frames = []
    for i in range(2):
        f = Fx(16, 16)
        if i == 0:
            ray(f, 1, 8, 0, 0, 15, 7, L1); ray(f, 1, 8, 0, 0, 11, 4, WH)
            ray(f, 3, 8, -40, 0, 8, 2.5, L2); ray(f, 3, 8, 40, 0, 8, 2.5, L2)
        else:
            ray(f, 1, 8, 0, 0, 11, 5, L2); ray(f, 1, 8, 0, 0, 7, 3, WH)
            ray(f, 2, 8, -55, 0, 6, 2, L3); ray(f, 2, 8, 55, 0, 6, 2, L3)
        frames.append(f.done())
    return frames


def bullet():
    f = Fx(8, 8)
    f.put((f.y > 3) & (f.y < 5) & (f.x > 0.5), L2)
    f.put((f.y > 2.5) & (f.y < 5.5) & (f.x > 4), L1)
    f.put((f.y > 3) & (f.y < 5) & (f.x > 5), WH)
    return [f.done()]


def shock_trail():
    frames = []
    rng = np.random.RandomState(3)
    for i in range(4):
        f = Fx(32, 16)
        pts = [(0, 8)]
        x = 0
        while x < 32:
            x += rng.randint(3, 6)
            pts.append((x, 8 + rng.randint(-5, 6)))
        outer = np.zeros((16, 32), dtype=bool); core = np.zeros_like(outer)
        for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
            n = max(abs(x1 - x0), abs(y1 - y0)) * 2 + 1
            for k in range(n + 1):
                t = k / n
                cx, cy = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
                outer |= (np.abs(f.x - cx - 0.5) < 1.3) & (np.abs(f.y - cy - 0.5) < 1.3)
                core |= (np.abs(f.x - cx - 0.5) < 0.8) & (np.abs(f.y - cy - 0.5) < 0.8)
        f.put(outer, L2 if i == 3 else L1)
        f.put(core, L1 if i == 3 else WH)
        if i >= 2:   # fades from the tail (left) end
            f.a[f.x[..., ] < (i - 1) * 9] = 0
        frames.append(f.done())
    return frames


GLYPH_CHARS = "01<>#$%/=+"


def hack_glyphs():
    """Data glyphs (font_main characters) rising and flickering (the upload)."""
    from tools.art.ui_kit import FONT
    frames = []
    rng = np.random.RandomState(11)
    cols = [(1 + k * 8 + rng.randint(0, 2), rng.randint(0, len(GLYPH_CHARS)), rng.randint(0, 4))
            for k in range(4)]
    for i in range(6):
        f = Fx(32, 32)
        for k, (x, g, ph) in enumerate(cols):
            for j in range(2):          # two characters per column, 14 px apart
                y = 30 - ((i * 5 + ph * 4 + j * 15 + k * 3) % 34)
                bm = FONT[GLYPH_CHARS[(g + i + k + j * 3) % len(GLYPH_CHARS)]]
                c = WH if (i + k + j) % 3 == 0 else (L1 if (i + k + j) % 3 == 1 else L2)
                if y < 3 or y > 22:
                    c = L3
                for gy, row in enumerate(bm[:7]):
                    for gx, on in enumerate(row):
                        if on:
                            f.put((f.x > x + gx) & (f.x < x + gx + 1) & (f.y > y + gy) & (f.y < y + gy + 1), c)
        sy = (i * 6 + 2) % 32      # a thin scan bar sweeping down
        f.put((f.y > sy) & (f.y < sy + 1) & (f.x > 1) & (f.x < 31), L3)
        frames.append(f.done())
    return frames


def od_glitch():
    frames = []
    rng = np.random.RandomState(5)
    for i in range(4):
        f = Fx(64, 64)
        for _ in range(9 + i * 2):
            y = rng.randint(2, 60); h = rng.choice([1, 2, 2, 3])
            x = rng.randint(0, 40); w = rng.randint(8, 30)
            c = [WH, L1, L2, L3][rng.randint(0, 4)]
            f.put((f.y > y) & (f.y < y + h) & (f.x > x) & (f.x < x + w), c)
            if rng.rand() < 0.5:   # pixel-block noise next to the bar
                bx = x + w + rng.randint(1, 4)
                f.put((f.y > y) & (f.y < y + 2) & (f.x > bx) & (f.x < bx + 2), L1)
        frames.append(f.done())
    return frames


def dust():
    frames = []
    puffs = [(10, 11, 3.0), (17, 10, 3.6), (24, 11, 2.8), (6, 12, 2.2)]
    for i in range(4):
        f = Fx(32, 16)
        for k, (x, y, r) in enumerate(puffs):
            g = 1 + i * 0.35
            rr = r * g
            dx = (x - 16) * i * 0.25
            cy = y - i * 1.2
            c = [L1, L2, L3, L4][i]
            disc(f, x + dx, cy, rr, 0.75, c)
            if i < 2:
                disc(f, x + dx - rr * 0.3, cy - rr * 0.3, rr * 0.45, 0.75, WH if i == 0 else L1)
            if i == 3:
                d, ang = f.polar(x + dx, cy, 0.75)
                f.a[(d < rr * 0.55) & (np.abs(f.x - x - dx) < rr)] = 0
        frames.append(f.done())
    return frames


def explosion_small():
    frames = []
    rng = np.random.RandomState(9)
    chunks = [(rng.uniform(0, 360), rng.uniform(0.5, 1.0)) for _ in range(10)]
    for i in range(6):
        f = Fx(64, 64)
        cx, cy = 32, 34
        if i == 0:
            disc(f, cx, cy, 7, 1, L1); disc(f, cx, cy, 4, 1, WH)
            star(f, cx, cy, 12, 3, 4, 45, WH)
        elif i in (1, 2):
            r = 13 + i * 4
            for k, (ang, s) in enumerate(chunks):   # lumpy fireball
                ox = math.cos(math.radians(ang)) * r * 0.5 * s
                oy = math.sin(math.radians(ang)) * r * 0.5 * s
                disc(f, cx + ox, cy + oy, r * 0.45, 1, L2)
            disc(f, cx, cy, r * 0.75, 1, L1)
            disc(f, cx - 2, cy - 2, r * 0.45, 1, WH)
            ring(f, cx, cy, r + 6, 2, 1, L3 if i == 2 else L2)
        else:
            r = 16 + i * 3
            for k, (ang, s) in enumerate(chunks):   # smoke puffs drifting up
                ox = math.cos(math.radians(ang)) * r * 0.6 * s
                oy = math.sin(math.radians(ang)) * r * 0.5 * s - (i - 2) * 3
                disc(f, cx + ox, cy + oy, 6 - (i - 3) * 1.2, 1, [L2, L3, L4][i - 3])
            if i == 3:
                disc(f, cx, cy, 5, 1, L1)
        # sparks flying out
        if i < 5:
            for k, (ang, s) in enumerate(chunks[:6]):
                rr = 8 + i * 6 * s + 6
                x, y = cx + math.cos(math.radians(ang + 30)) * rr, cy + math.sin(math.radians(ang + 30)) * rr
                ray(f, x, y, ang + 30, -2, 2, 2.2, L1 if i < 3 else L3)
        if i == 5:
            d, ang = f.polar(cx, cy)
            f.a[(np.floor(f.y / 2) % 2 == 0) & (np.floor(f.x / 2) % 2 == 0)] = 0
        frames.append(f.done())
    return frames


def splat(seed, drips):
    """Splatter: a spray of drops (frame 1), a spread (2), fading drops on the floor (3)."""
    frames = []
    rng = np.random.RandomState(seed)
    drops = [(rng.uniform(-160, 40), rng.uniform(5, 15), rng.uniform(1.6, 3.2)) for _ in range(12)]
    for i in range(3):
        f = Fx(32, 32)
        for ang, dist, r in drops:
            d = dist * (0.5 + 0.35 * i)
            x = 16 + math.cos(math.radians(ang)) * d
            y = 18 + math.sin(math.radians(ang)) * d * 0.8 + (i * i) * 1.5
            rr = r * (1.1 if i == 1 else (0.9 if i == 0 else 0.8))
            c = [WH, L1, L2][i]
            disc(f, x, y, rr, 1, c)
            if drips and i >= 1:       # oil: stretched drips
                ray(f, x, y, 90, 0, 2 + i * 1.5, rr * 1.2, c)
        if i == 0:
            disc(f, 16, 18, 5, 1, WH)
        if i == 2:                     # the floor stain
            disc(f, 16, 24, 6.5, 0.45, L3)
            disc(f, 14, 23.5, 3.5, 0.45, L2)
        frames.append(f.done())
    return frames


def puddle_ripple():
    frames = []
    for i in range(4):
        f = Fx(16, 8)
        if i == 0:
            disc(f, 8, 4, 2, 0.5, WH)
            f.put((np.abs(f.x - 8) < 0.6) & (f.y < 3.5) & (f.y > 1), L1)
        else:
            ring(f, 8, 4, 2.5 + i * 1.8, 1.25, 0.45, [WH, L1, L2][i - 1])
            if i < 3:
                ring(f, 8, 4, 1.5 + i * 0.6, 1.0, 0.5, L3)
        frames.append(f.done())
    return frames


def build():
    """name -> list of frames (numpy RGBA)."""
    return {
        "fx_slash_light": slash_light(), "fx_slash_heavy": slash_heavy(), "fx_slam_ring": slam_ring(),
        "fx_hit_spark": hit_spark(), "fx_parry_flash": parry_flash(), "fx_muzzle": muzzle(),
        "fx_bullet": bullet(), "fx_shock_trail": shock_trail(), "fx_hack_glyphs": hack_glyphs(),
        "fx_od_glitch": od_glitch(), "fx_dust": dust(), "fx_explosion_small": explosion_small(),
        "fx_oil_splat": splat(21, True), "fx_blood_splat": splat(4, False),
        "fx_puddle_ripple": puddle_ripple(),
    }


def main():
    rows = []
    for name, frames in build().items():
        h, w = frames[0].shape[:2]
        save(GROUP, name, strip(frames), cell=(w, h), fx=True)
        rows.append(frames)
    preview(GROUP, rows, scale=3)


if __name__ == "__main__":
    main()
