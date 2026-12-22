"""Rainy neon street at night (title_background, XMB PIC1 / ICON0): sky with pink haze, skyline
with a mega tower and beacon, near buildings with invented neon signs (A14: no real brands) and
warm lanterns, a wet street with broken reflections, rain, and the player seen from behind."""
import numpy as np
from tools.pixgen.draw import Canvas
from tools.art.ui_kit import (dither, N0, N1, N2, N3, N4, M0, M1, M2, M3, M4, K0, K1, K2, K3,
                              B0, B1, B2, W1, W2, W3, W4, A0, A1)

DARKER = {K3: K1, K2: K1, K1: K0, K0: N2, B2: B1, B1: B0, B0: N2, W4: W2, W3: W1, W2: W1, W1: N3,
          M4: M1, M3: M0, M2: N4, M1: N3, M0: N3, A1: A0, A0: N2}


def sky(cv, horizon, rng):
    stops = [N0, N0, N1, N2, N3, K0, K1]
    for y in range(horizon):
        t = y / max(1, horizon - 1) * (len(stops) - 1)
        i = min(int(t), len(stops) - 2)
        f = t - i
        for x in range(cv.w):
            cv.px(x, y, stops[i + 1] if dither(f, x, y) else stops[i])


def window_grid(cv, x0, y0, x1, y1, rng, lit=0.25, cols=(W2, W1, B1, K1), step=(4, 5), size=(2, 2)):
    for y in range(int(y0), int(y1) - size[1], step[1]):
        for x in range(int(x0), int(x1) - size[0], step[0]):
            if rng.rand() < lit:
                cv.rect(x, y, size[0], size[1], cols[rng.randint(0, len(cols))])


def glyph_sign(cv, x, y, w, h, border, inner, glyph, rng, vertical=True):
    """A neon sign with invented block glyphs (no real writing)."""
    cv.rect(x - 1, y - 1, w + 2, h + 2, N0)
    cv.rect(x, y, w, h, border)
    cv.rect(x + 1, y + 1, w - 2, h - 2, inner)
    n = max(1, (h - 4) // (w - 2)) if vertical else max(1, (w - 4) // (h - 2))
    cell = (w - 6) if vertical else (h - 6)
    if cell < 2:
        return
    for k in range(n):
        gx = x + 3 if vertical else x + 3 + k * (cell + 2)
        gy = y + 3 + k * (cell + 2) if vertical else y + 3
        if gx + cell > x + w - 2 or gy + cell > y + h - 2:
            break
        for _ in range(3):   # three random strokes per glyph
            if rng.rand() < 0.5:
                cv.rect(gx, gy + rng.randint(0, cell - 1), cell, 1 + (cell > 8), glyph)
            else:
                cv.rect(gx + rng.randint(0, cell - 1), gy, 1 + (cell > 8), cell, glyph)


def lantern(cv, x, y, r):
    cv.ellipse(x, y, r + 1, r * 1.3 + 1, N0)
    cv.ellipse(x, y, r, r * 1.3, W3)
    cv.ellipse(x - r * 0.25, y - r * 0.3, r * 0.5, r * 0.6, W4)
    cv.rect(x - r * 0.6, y - r * 1.3 - 1, r * 1.2 + 1, 1, W1)
    cv.rect(x - r * 0.6, y + r * 1.3, r * 1.2 + 1, 1, W1)


def player_back(cv, cx, feet, H):
    """Player from behind: long coat, spiky light hair, katana held low (rim lit pink/blue)."""
    s = H / 120.0
    fig = Canvas(cv.w, cv.h)
    P = lambda pts, c: fig.poly([(cx + x * s, feet - y * s) for x, y in pts], c)
    P([(-12, 0), (-6, 0), (-4, 40), (-11, 40)], N1)                 # legs
    P([(6, 0), (12, 0), (11, 40), (4, 40)], N1)
    P([(-14, 0), (-5, 0), (-5, 4), (-14, 3)], N0)                    # boots
    P([(5, 0), (14, 0), (14, 3), (5, 4)], N0)
    P([(-24, 22), (-2, 20), (0, 30), (2, 20), (24, 22), (17, 90), (-17, 90)], N2)   # coat
    P([(-17, 90), (17, 90), (15, 82), (-15, 82)], N3)                 # collar
    P([(-16, 60), (16, 60), (16, 56), (-16, 56)], A0)                 # belt
    P([(-1, 22), (1, 22), (0, 60)], A0)                              # lining in the slit
    P([(-19, 88), (19, 88), (21, 96), (-21, 96)], N3)                # shoulders
    P([(-21, 96), (-27, 66), (-21, 64), (-15, 90)], N1)              # left arm
    P([(21, 96), (27, 70), (21, 66), (15, 90)], N1)                  # right arm
    P([(-5, 96), (5, 96), (5, 101), (-5, 101)], N1)                  # neck
    fig.ellipse(cx, feet - 108 * s, 8 * s, 9 * s, N1)                # head
    # hair: spikes pointing up and out
    for (bx, tx, ty) in ((-8, -16, 112), (-6, -12, 122), (-2, -5, 125), (2, 3, 127), (6, 11, 123),
                         (8, 17, 114), (-8, -14, 104), (8, 15, 105)):
        P([(bx - 3, 104), (tx, ty), (bx + 4, 106)], M3)
    fig.ellipse(cx, feet - 110 * s, 8 * s, 6 * s, M3)
    # katana in the right hand, pointing down-right
    for i in range(int(46 * s)):
        x, y = cx + (25 + i * 0.75) * s, feet - (68 - i * 1.15) * s
        fig.rect(x, y, max(1, 2 * s), max(1, 2 * s), M2)
    fig.rect(cx + 23 * s, feet - 72 * s, 4 * s, 6 * s, W1)          # grip
    m = fig.a[..., 3] > 0
    # rim light: pink from the sign on the left, blue from the right, hair highlight on top
    p = np.pad(m, 1)
    left_edge = m & ~p[1:-1, :-2]
    right_edge = m & ~p[1:-1, 2:]
    top_edge = m & ~p[:-2, 1:-1]
    a = fig.a
    hair = np.all(a[..., :3] == M3, axis=-1) & m
    a[left_edge & ~hair, :3] = K2
    a[right_edge & ~hair, :3] = B1
    a[hair & top_edge, :3] = M4
    a[hair & right_edge, :3] = M2
    blade = np.all(a[..., :3] == M2, axis=-1) & m
    a[blade & top_edge, :3] = B2
    fig.outline(N0)
    return fig


def reflect(cv, horizon, top, bottom, rng, xjit=True):
    """Mirror the band above the horizon onto the street, darker and broken by ripples."""
    a = cv.a
    for y in range(top, bottom):
        src = horizon - (y - horizon) * 2 - 2
        if src < 0 or (y - top) % 3 == 2:
            continue
        dx = rng.randint(-1, 2) if xjit else 0
        row = a[src].copy()
        for x in range(cv.w):
            c = tuple(int(v) for v in row[(x - dx) % cv.w, :3])
            if c in DARKER and c not in (N0, N1, N2, N3, K0, B0):
                d = DARKER[c]
                if dither(0.5, x, y) or y - horizon < 6:
                    cv.px(x, y, d)


def rain(cv, rng, n, length, cols, y0=0):
    for _ in range(n):
        x, y = rng.randint(-10, cv.w), rng.randint(y0, cv.h)
        c = cols[rng.randint(0, len(cols))]
        for k in range(length):
            cv.px(x + k // 3, y + k, c)


def scene(w=480, h=272, seed=1, player=True, tower_x=0.62):
    rng = np.random.RandomState(seed)
    s = h / 272.0
    cv = Canvas(w, h)
    hz = int(h * 0.70)                                           # street horizon
    sky(cv, hz, rng)
    # skyline in two layers: far (lighter, taller) and near (darker)
    for layer, (col, hr, lit, wc) in enumerate(((N2, (0.30, 0.55), 0.10, (B0, K0, N3)),
                                                 (N1, (0.12, 0.36), 0.18, (B1, K1, W1, B0)))):
        x = -int(rng.randint(0, 12) * s)
        while x < w:
            bw = int(rng.randint(10, 32) * s) + 2
            bh = int(h * rng.uniform(*hr))
            cv.rect(x, hz - bh, bw, bh, col)
            window_grid(cv, x + 2, hz - bh + 3, x + bw - 1, hz - 2, rng, lit, wc, (3, 4), (1, 2))
            if rng.rand() < 0.3:
                cv.rect(x + bw // 2, hz - bh - int(8 * s), 1, int(8 * s), col)
            x += bw + int(rng.randint(0, 6) * s)
    # mega tower with beacon
    tx, tw = int(w * tower_x), max(8, int(w * 0.075))
    ttop = int(h * 0.22)
    cv.rect(tx, ttop, tw, hz - ttop, N1)
    cv.rect(tx + tw // 4, ttop - int(18 * s), tw // 2, int(18 * s), N1)
    cv.rect(tx + tw // 2, ttop - int(34 * s), 1 + int(s), int(16 * s), N2)
    for yy in range(ttop + 4, hz - 4, max(3, int(6 * s))):
        cv.rect(tx + 2, yy, tw - 4, 1, B0 if (yy // 6) % 3 else K0)
    cv.rect(tx, ttop, 1, hz - ttop, K0)
    bx, by = tx + tw // 2, ttop - int(34 * s)
    for r, c in ((7 * s, K0), (4.5 * s, K1), (2.6 * s, K2), (1.4 * s, K3)):
        cv.ellipse(bx, by, max(1.2, r), max(1.2, r), c)
    # near buildings, left and right
    lw, rx = int(w * 0.27), int(w * 0.79)
    cv.rect(0, int(h * 0.04), lw, hz, N1)
    cv.rect(lw - int(6 * s), int(h * 0.04), int(6 * s), hz, N2)
    cv.rect(rx, int(h * 0.10), w - rx, hz, N1)
    cv.rect(rx, int(h * 0.10), int(4 * s), hz, N2)
    window_grid(cv, 4 * s, h * 0.08, lw - 12 * s, hz - 50 * s, rng, 0.35, (W1, W2, B0, N3), (int(8 * s) + 2, int(9 * s) + 2), (max(2, int(4 * s)), max(2, int(5 * s))))
    window_grid(cv, rx + 8 * s, h * 0.14, w - 4 * s, hz - 50 * s, rng, 0.35, (B0, B1, K0, N3), (int(8 * s) + 2, int(9 * s) + 2), (max(2, int(4 * s)), max(2, int(5 * s))))
    # neon signs (invented glyphs)
    glyph_sign(cv, lw - int(30 * s), int(h * 0.14), max(8, int(16 * s)), int(h * 0.40), K2, K0, K3, rng, True)
    glyph_sign(cv, rx + int(16 * s), int(h * 0.30), int(w * 0.13), max(8, int(16 * s)), B2, B0, B2, rng, False)
    glyph_sign(cv, rx + int(30 * s), int(h * 0.44), max(8, int(12 * s)), int(h * 0.16), K2, K0, K3, rng, True)
    # ground-floor shop with warm light and lanterns (left)
    shop_y = hz - int(42 * s)
    cv.rect(int(6 * s), shop_y, lw - int(40 * s), int(38 * s), W1)
    cv.rect(int(8 * s), shop_y + 2, lw - int(44 * s), int(34 * s), W2)
    for k in range(4):
        cv.rect(int(8 * s) + k * int((lw - 44 * s) / 4), shop_y + 2, 1 + int(s), int(34 * s), W1)
    cv.rect(int(8 * s), shop_y + int(24 * s), lw - int(44 * s), int(12 * s), W1)      # counter
    cv.rect(int(8 * s), shop_y + int(24 * s), lw - int(44 * s), 1, W3)
    cook = int(40 * s)                                                                 # the cook
    cv.ellipse(cook, shop_y + int(10 * s), 3 * s, 3.5 * s, N1)
    cv.rect(cook - int(5 * s), shop_y + int(14 * s), int(10 * s), int(10 * s), N1)
    for k in range(3):                                                                 # stools
        sx = int((20 + k * 22) * s)
        cv.rect(sx, shop_y + int(36 * s), int(6 * s), max(1, int(2 * s)), K1)
        cv.rect(sx + int(2 * s), shop_y + int(38 * s), max(1, int(2 * s)), int(4 * s), N0)
    cv.rect(int(4 * s), shop_y - int(6 * s), lw - int(34 * s), int(5 * s), K1)
    cv.rect(int(4 * s), shop_y - int(6 * s), lw - int(34 * s), 1, K3)
    for k in range(3):
        lantern(cv, int(18 * s) + k * int(34 * s), shop_y - int(12 * s), max(2, 4 * s))
    # cables
    for k in range(3):
        y0 = int(h * (0.18 + 0.09 * k))
        for xx in range(lw, rx):
            t = (xx - lw) / max(1, rx - lw)
            cv.px(xx, y0 + int(14 * s * 4 * t * (1 - t)) + k, N0)
    # street
    for y in range(hz, h):
        for xx in range(w):
            t = (y - hz) / (h - hz)
            cv.px(xx, y, N2 if dither(0.25 + t * 0.4, xx, y) else N1)
    cv.rect(0, hz, w, 1, N3)
    vx = w // 2
    for k in range(-6, 7):                                       # street seams to the vanishing point
        for y in range(hz + 2, h):
            t = (y - hz) / (h - hz)
            cv.px(vx + k * 40 * s * t * 3, y, N3 if k % 3 else N4)
    reflect(cv, hz, hz + 1, h, rng)
    if player:
        fig = player_back(cv, int(w * 0.5), int(h * 0.94), h * 0.38)
        refl = fig.a[::-1].copy()
        shift = int(h * 0.94) * 2 - h + 1
        cv.paste(fig, 0, 0)
        # dark reflection of the figure below the feet
        for y in range(int(h * 0.94) + 1, h):
            sy = y - shift
            if 0 <= sy < h and (y % 3):
                m = refl[sy, :, 3] > 0
                xs = np.nonzero(m)[0]
                for xx in xs:
                    c = tuple(int(v) for v in refl[sy, xx, :3])
                    cv.px(xx, y, DARKER.get(c, N0) if c not in (N1,) else N0)
    rain(cv, rng, int(w * h / 260), max(3, int(6 * s)), (M0, N4, B0))
    rain(cv, rng, int(w * h / 900), max(4, int(9 * s)), (M1, M0))
    cv.a[..., 3] = 255
    return cv
