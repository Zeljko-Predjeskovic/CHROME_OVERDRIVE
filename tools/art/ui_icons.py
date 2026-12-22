"""Icon glyphs for docs/ASSETS.md 5.7 (weapons, hacks, status, upgrades, implants, pickups,
minimap). Glyphs are drawn with marker colours (ui_kit.METAL ...) and shaded by ui_kit.shade.
Tile rims: weapons blue; hacks pink; upgrades by rarity (common blue, rare pink, epic pink with
warm corner ticks); implants by slot (optics blue, body pink, nervous system blue with pink ticks)."""
import math
from tools.pixgen.draw import Canvas
from tools.art.ui_kit import (METAL, PINK, BLUE, WARM, RED, DARK, tile, glyph_on, shade,
                              N0, N1, N2, M1, M3, M4, K0, K1, K2, K3, B0, B1, B2, W2, W3, W4,
                              A1, E1, G1)


def G(size=32):
    return Canvas(size, size)


def thick(c, pts, col, w=2):
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        c.line(x0, y0, x1, y1, col, width=w)


def arc(c, cx, cy, r, w, a0, a1, col, sy=1.0):
    """Thick arc from a0 to a1 degrees (screen angles, clockwise)."""
    for yy in range(c.h):
        for xx in range(c.w):
            dx, dy = xx + 0.5 - cx, (yy + 0.5 - cy) / sy
            d = math.hypot(dx, dy)
            ang = math.degrees(math.atan2(dy, dx)) % 360
            if r - w <= d <= r and ((ang - a0) % 360) <= ((a1 - a0) % 360):
                c.px(xx, yy, col)


def clear(c, pts, w=1):
    """Cut a transparent line through a glyph (cracks)."""
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        c.line(x0, y0, x1, y1, (0, 0, 0, 0), width=w)


def ring(c, cx, cy, r, w, col):
    arc(c, cx, cy, r, w, 0, 359.99, col)


def bolt(c, x, y, s, col):
    """Lightning bolt with its top at (x, y), height about 20*s."""
    pts = [(x + 4 * s, y), (x - 4 * s, y + 11 * s), (x + 1 * s, y + 11 * s), (x - 3 * s, y + 21 * s),
           (x + 8 * s, y + 8 * s), (x + 3 * s, y + 8 * s), (x + 7 * s, y)]
    c.poly(pts, col)


def shield(c, x0, y0, x1, y1, col):
    cx = (x0 + x1) / 2
    c.poly([(x0, y0), (x1 + 1, y0), (x1 + 1, y0 + (y1 - y0) * 0.55), (cx + 0.5, y1 + 1),
            (x0, y0 + (y1 - y0) * 0.55)], col)


def heart(c, cx, cy, s, col):
    c.ellipse(cx - 3.5 * s, cy - 2 * s, 4 * s, 4 * s, col)
    c.ellipse(cx + 3.5 * s, cy - 2 * s, 4 * s, 4 * s, col)
    c.poly([(cx - 7.8 * s, cy - 1 * s), (cx + 7.8 * s, cy - 1 * s), (cx, cy + 8 * s)], col)


def drop(c, cx, cy, s, col):
    c.ellipse(cx, cy + 2 * s, 4.5 * s, 4.5 * s, col)
    c.poly([(cx - 4.2 * s, cy + 1 * s), (cx, cy - 7 * s), (cx + 4.2 * s, cy + 1 * s)], col)


def chip(c, x0, y0, n, col, pin=METAL):
    c.rect(x0, y0, n, n, col)
    for i in range(2, n - 1, 3):
        c.rect(x0 + i, y0 - 2, 1, 2, pin); c.rect(x0 + i, y0 + n, 1, 2, pin)
        c.rect(x0 - 2, y0 + i, 2, 1, pin); c.rect(x0 + n, y0 + i, 2, 1, pin)


def eye(c, cx, cy, rx, ry, col):
    c.poly([(cx - rx, cy), (cx - rx * 0.45, cy - ry), (cx + rx * 0.45, cy - ry), (cx + rx, cy),
            (cx + rx * 0.45, cy + ry), (cx - rx * 0.45, cy + ry)], col)


def make(glyph_fn, rim=B2, rim_dark=B0, accent=None, size=32):
    t = tile(size, rim, rim_dark, accent)
    g = G(size)
    glyph_fn(g)
    return glyph_on(t, g).a


# ---------------------------------------------------------------- weapons (blue rim)
def g_katana(c):
    thick(c, [(12, 20), (25, 7)], METAL, 3)            # blade
    c.line(14, 19, 26, 7, METAL)
    c.poly([(8, 17), (11, 14), (18, 21), (15, 24)], WARM)  # tsuba
    thick(c, [(11, 21), (6, 26)], RED, 3)               # wrapped grip (player accent)
    c.rect(5, 26, 2, 2, METAL)


def g_hammer(c):
    thick(c, [(16, 13), (16, 27)], DARK, 3)             # handle
    c.rect(7, 6, 19, 9, METAL)                          # head
    c.rect(5, 8, 2, 5, METAL); c.rect(26, 8, 2, 5, METAL)
    c.rect(9, 9, 15, 2, PINK)                           # glowing mono-strip
    c.rect(14, 26, 5, 2, METAL)


def g_pistol(c):
    c.rect(6, 10, 21, 6, METAL)                         # slide
    c.rect(26, 11, 2, 3, METAL)
    c.rect(8, 11, 12, 1, BLUE)                          # light strip on the slide
    c.poly([(9, 15), (16, 15), (14, 26), (8, 26)], METAL)  # grip
    c.rect(16, 16, 5, 2, DARK); c.rect(19, 18, 2, 3, DARK)  # trigger guard


def g_shotgun(c):
    c.rect(9, 10, 20, 4, METAL)                         # barrel
    c.rect(14, 14, 9, 3, DARK)                          # pump
    c.poly([(3, 11), (10, 10), (11, 17), (7, 22), (3, 21)], METAL)   # stock
    c.rect(11, 14, 3, 5, METAL)                         # grip
    c.rect(10, 11, 12, 1, BLUE)


# ---------------------------------------------------------------- hacks (pink rim)
def g_hack_block(c):
    arc(c, 16, 14, 7, 3, 180, 360, METAL)               # shackle
    c.rect(9, 13, 3, 3, METAL); c.rect(20, 13, 3, 3, METAL)
    c.rect(7, 15, 18, 12, METAL)                        # body
    c.rect(15, 18, 3, 3, PINK); c.rect(16, 21, 1, 3, PINK)   # keyhole


def g_hack_short(c):
    chip(c, 9, 15, 13, DARK)
    bolt(c, 15, 4, 1.05, METAL)


def g_hack_odbreak(c):
    c.rect(8, 5, 17, 3, METAL); c.rect(8, 25, 17, 3, METAL)
    c.poly([(10, 8), (23, 8), (17, 16), (16, 16)], METAL)
    c.poly([(16, 16), (17, 16), (23, 25), (10, 25)], METAL)
    c.poly([(12, 21), (21, 21), (23, 25), (10, 25)], PINK)   # sand
    clear(c, [(7, 13), (12, 16), (10, 18), (16, 19), (14, 22), (20, 21), (26, 24)], 2)


# ---------------------------------------------------------------- status (16x16)
def s_burn(c):
    c.poly([(8, 1), (12, 7), (11, 5), (14, 11), (11, 15), (5, 15), (2, 11), (5, 6), (6, 9)], WARM)
    c.poly([(8, 8), (10, 12), (8, 14), (6, 12)], METAL)


def s_slow(c):
    ring(c, 8, 8, 6.5, 2.2, METAL)
    c.rect(7, 4, 2, 5, METAL); c.rect(8, 7, 3, 2, BLUE)


def s_blocked(c):
    ring(c, 8, 8, 6.5, 2.2, METAL)
    thick(c, [(4, 4), (12, 12)], PINK, 2)


def s_jammed(c):
    c.rect(2, 4, 11, 3, METAL); c.poly([(3, 6), (7, 6), (6, 12), (3, 12)], METAL)
    thick(c, [(9, 8), (14, 13)], PINK, 2); thick(c, [(14, 8), (9, 13)], PINK, 2)


def s_stun(c):
    for a in (0, 90, 180, 270):
        x, y = 8 + 6 * math.cos(math.radians(a)), 8 + 6 * math.sin(math.radians(a))
        c.poly([(8, 8), (x, y), (8 + 2, 8 + 2)], METAL)
    c.poly([(8, 1), (10, 6), (15, 8), (10, 10), (8, 15), (6, 10), (1, 8), (6, 6)], METAL)
    c.rect(7, 7, 2, 2, WARM)


def s_odblocked(c):
    c.poly([(9, 1), (4, 9), (7, 9), (5, 15), (12, 6), (9, 6), (11, 1)], METAL)
    thick(c, [(2, 3), (14, 13)], PINK, 2)


STATUS = [("burn", s_burn), ("slow", s_slow), ("blocked", s_blocked), ("jammed", s_jammed),
          ("stun", s_stun), ("odblocked", s_odblocked)]


def status(fn):
    """16x16 status icons have no tile (too small): a shaded, outlined glyph on transparent."""
    g = G(16)
    fn(g)
    return shade(g).a


# ---------------------------------------------------------------- upgrades (R5)
def u_blood_mirror(c):
    shield(c, 7, 5, 24, 26, METAL)
    clear(c, [(10, 8), (21, 8)])
    drop(c, 15.5, 15, 1.0, RED)


def u_spark_trail(c):
    c.poly([(19, 7), (27, 16), (19, 25), (19, 20), (13, 20), (13, 12), (19, 12)], METAL)   # arrow
    thick(c, [(3, 16), (6, 12), (8, 19), (11, 13)], BLUE, 2)                              # sparks


def u_data_harvest(c):
    chip(c, 8, 6, 15, METAL)
    c.rect(11, 9, 9, 9, DARK)
    c.poly([(12, 19), (19, 19), (19, 22), (22, 22), (15.5, 28), (9, 22), (12, 22)], BLUE)


def u_drum_mag(c):
    ring(c, 16, 16, 11, 5, METAL)
    for k in range(8):
        a = math.radians(k * 45 + 22)
        x, y = 16 + 8.5 * math.cos(a), 16 + 8.5 * math.sin(a)
        c.rect(round(x) - 1, round(y) - 1, 2, 2, WARM)
    c.rect(14, 14, 4, 4, DARK)


def u_coolant_loop(c):
    for a in (0, 60, 120):
        r = math.radians(a)
        dx, dy = 11 * math.cos(r), 11 * math.sin(r)
        thick(c, [(16 - dx, 16 - dy), (16 + dx, 16 + dy)], METAL, 3)
    for a in range(0, 360, 60):
        r = math.radians(a)
        x, y = 16 + 8 * math.cos(r), 16 + 8 * math.sin(r)
        c.rect(round(x) - 1, round(y) - 1, 3, 3, BLUE)
    c.rect(14, 14, 4, 4, BLUE)


def u_bullet_reflection(c):
    thick(c, [(9, 27), (9, 4)], METAL, 3)                   # upright blade
    c.rect(5, 24, 9, 2, METAL)
    thick(c, [(26, 8), (12, 15), (26, 22)], BLUE, 2)        # bullet path bouncing off
    c.poly([(22, 19), (28, 23), (22, 26)], WARM)           # bullet flying back


def u_blood_rush(c):
    drop(c, 13, 16, 1.4, RED)
    bolt(c, 20, 5, 0.85, METAL)


def u_ground_breaker(c):
    c.rect(9, 4, 14, 8, METAL); thick(c, [(16, 12), (16, 18)], DARK, 3)
    c.rect(3, 22, 26, 3, METAL)                             # ground
    clear(c, [(16, 22), (14, 24)], 1); clear(c, [(10, 22), (8, 25)], 1); clear(c, [(22, 22), (24, 25)], 1)
    thick(c, [(6, 19), (9, 16)], PINK, 2); thick(c, [(26, 19), (23, 16)], PINK, 2)


def u_mono_edge(c):
    c.poly([(5, 27), (24, 5), (27, 5), (27, 8), (8, 27)], METAL)
    c.line(7, 27, 27, 7, BLUE)
    c.poly([(9, 7), (10, 10), (13, 11), (10, 12), (9, 15), (8, 12), (5, 11), (8, 10)], METAL)


def u_breaker(c):
    shield(c, 6, 5, 25, 27, METAL)
    clear(c, [(16, 4), (13, 11), (18, 15), (14, 21), (16, 28)], 2)
    c.rect(9, 9, 2, 8, PINK)


def u_second_pulse(c):
    for x0, col in ((5, METAL), (15, METAL)):
        c.poly([(x0, 6), (x0 + 6, 6), (x0 + 13, 16), (x0 + 6, 26), (x0, 26), (x0 + 7, 16)], col)
    c.rect(3, 15, 4, 2, PINK)


def u_chrome_skin(c):
    heart(c, 16, 15, 1.4, METAL)
    c.rect(14, 10, 4, 12, BLUE); c.rect(10, 14, 12, 4, BLUE)


UPGRADES = [  # (file name, glyph, rarity) -- PROGRESSION_SPEC 3.2 (R5), same order
    ("blood_mirror", u_blood_mirror, "rare"),          # Blutspiegel
    ("spark_trail", u_spark_trail, "rare"),            # Funkenspur
    ("data_harvest", u_data_harvest, "common"),        # Datenernte
    ("drum_mag", u_drum_mag, "common"),                # Trommelmagazin
    ("coolant_loop", u_coolant_loop, "common"),        # Kuehlkreislauf
    ("bullet_reflection", u_bullet_reflection, "epic"),  # Bullet Reflection
    ("blood_rush", u_blood_rush, "rare"),              # Blutrausch
    ("ground_breaker", u_ground_breaker, "epic"),      # Bodenbrecher
    ("mono_edge", u_mono_edge, "common"),              # Monoschliff
    ("breaker", u_breaker, "common"),                  # Brecher
    ("second_pulse", u_second_pulse, "epic"),          # Zweiter Puls
    ("chrome_skin", u_chrome_skin, "common"),          # Chromhaut
]
RARITY = {"common": (B2, B0, None), "rare": (K2, K0, None), "epic": (K2, K0, W3)}


# ---------------------------------------------------------------- implants (R16)
def i_weakpoint_optics(c):
    eye(c, 16, 16, 12, 7, METAL)
    c.ellipse(16, 16, 4, 4, DARK)
    c.rect(15, 4, 2, 6, PINK); c.rect(15, 22, 2, 6, PINK)
    c.rect(2, 15, 3, 2, PINK); c.rect(27, 15, 3, 2, PINK)
    c.rect(15, 15, 2, 2, PINK)


def i_data_optics(c):
    c.poly([(4, 11), (28, 11), (26, 21), (6, 21)], METAL)      # visor
    c.rect(7, 14, 18, 4, BLUE)
    for x in (9, 13, 17, 21):
        c.rect(x, 14, 2, 1, METAL)
    c.rect(8, 23, 2, 4, DARK); c.rect(22, 23, 2, 4, DARK); c.rect(8, 26, 16, 2, DARK)


def i_scythe_arms(c):
    c.poly([(5, 27), (12, 20), (16, 24), (9, 29)], DARK)       # forearm
    arc(c, 22, 20, 15, 4, 200, 300, METAL)                    # curved blade
    c.poly([(11, 19), (15, 15), (19, 19), (15, 23)], PINK)


def i_subdermal_armor(c):
    for (x, y) in ((10, 9), (22, 9), (16, 16), (10, 23), (22, 23)):
        c.poly([(x - 5, y), (x - 2.5, y - 4.5), (x + 2.5, y - 4.5), (x + 5, y), (x + 2.5, y + 4.5),
                (x - 2.5, y + 4.5)], METAL)
    c.rect(15, 15, 3, 3, PINK)


def i_phantom_core(c):
    c.poly([(16, 3), (27, 9.5), (27, 22.5), (16, 29), (5, 22.5), (5, 9.5)], METAL)
    c.poly([(16, 7), (23, 11), (23, 21), (16, 25), (9, 21), (9, 11)], DARK)
    bolt(c, 15, 8, 0.75, PINK)


def i_reflex_tuner(c):
    arc(c, 16, 19, 13, 4, 180, 360, METAL)
    for a in (195, 225, 255, 285, 315, 345):
        r = math.radians(a)
        c.rect(round(16 + 6.5 * math.cos(r)) - 1, round(19 + 6.5 * math.sin(r)) - 1, 2, 2, BLUE)
    thick(c, [(16, 20), (23, 10)], PINK, 2)
    c.rect(13, 19, 7, 5, METAL)
    c.rect(4, 25, 25, 3, METAL)


IMPLANTS = [  # (file name, glyph, slot) -- PROGRESSION_SPEC 6.3 (R16), same order
    ("weakpoint_optics", i_weakpoint_optics, "optics"),   # Schwachstellen-Optik
    ("data_optics", i_data_optics, "optics"),             # Daten-Optik
    ("scythe_arms", i_scythe_arms, "body"),               # Scythe-Arme
    ("subdermal_armor", i_subdermal_armor, "body"),       # Subdermal-Panzerung
    ("phantom_core", i_phantom_core, "nerve"),            # Overdrive-Kern Phantom
    ("reflex_tuner", i_reflex_tuner, "nerve"),            # Reflex-Tuner
]
SLOT = {"optics": (B2, B0, None), "body": (K2, K0, None), "nerve": (B2, B0, K3)}

WEAPONS = [("katana", g_katana), ("hammer", g_hammer), ("pistol", g_pistol), ("shotgun", g_shotgun)]
HACKS = [("block", g_hack_block), ("short", g_hack_short), ("odbreak", g_hack_odbreak)]


# ---------------------------------------------------------------- pickups (16x16, 2 frames)
def p_credits(c):
    c.poly([(5, 3), (11, 3), (14, 6), (14, 11), (11, 14), (5, 14), (2, 11), (2, 6)], WARM)
    c.rect(6, 6, 4, 2, DARK); c.rect(6, 6, 2, 6, DARK); c.rect(6, 10, 4, 2, DARK)


def p_ram(c):
    c.rect(2, 4, 12, 7, BLUE)
    c.rect(4, 6, 3, 3, DARK); c.rect(9, 6, 3, 3, DARK)
    for x in range(3, 14, 2):
        c.rect(x, 11, 1, 3, WARM)


def p_hp(c):
    c.rect(2, 3, 12, 11, RED)
    c.rect(7, 4, 2, 9, METAL); c.rect(4, 7, 8, 3, METAL)


def p_item(c):
    c.rect(2, 4, 12, 10, WARM)
    c.rect(2, 7, 12, 2, PINK)
    c.rect(7, 4, 2, 10, DARK)


PICKUPS = [("credits", p_credits), ("ram", p_ram), ("hp", p_hp), ("item", p_item)]


def pickup(fn, frame):
    g = G(16)
    fn(g)
    shade(g)
    if frame == 1:   # glint: a diagonal shine across the item and a small 4-point sparkle
        op = g.a[..., 3] > 0
        for k in range(16):
            for d in (0, 1):
                x, y = 3 + k - d, 13 - k
                if 0 <= x < 16 and 0 <= y < 16 and op[y, x] and tuple(g.a[y, x, :3]) != N0:
                    g.px(x, y, M4)
        for (x, y) in ((12, 0), (12, 1), (12, 2), (11, 1), (13, 1)):
            g.px(x, y, M4)
    return g.a


# ---------------------------------------------------------------- minimap (8x8 each)
def minimap():
    cells = []
    def cell(draw):
        c = Canvas(8, 8); draw(c); c.outline(N0); cells.append(c.a)
    cell(lambda c: (c.rect(2, 1, 1, 6, M3), c.poly([(3, 1), (7, 2.5), (3, 4.5)], E1)))       # start: flag
    cell(lambda c: (c.line(1, 1, 6, 6, A1, 2), c.line(6, 1, 1, 6, A1, 2)))                  # fight: X
    cell(lambda c: (c.rect(1, 2, 6, 5, W3), c.rect(3, 1, 2, 1, W3), c.rect(3, 4, 2, 1, W2)))  # shop: bag
    cell(lambda c: (c.rect(1, 1, 6, 4, K2), c.rect(2, 5, 4, 2, K2),                          # elite: skull
                    c.rect(2, 2, 1, 2, N0), c.rect(5, 2, 1, 2, N0)))
    cell(lambda c: (c.rect(1, 1, 6, 6, B1), c.rect(2, 2, 4, 5, N1),                          # exit: door
                    c.poly([(3, 3), (6, 4.5), (3, 6)], B2)))
    cell(lambda c: c.poly([(3.5, 0.5), (7, 4), (3.5, 7.5), (0, 4)], M4))                     # player
    return cells
