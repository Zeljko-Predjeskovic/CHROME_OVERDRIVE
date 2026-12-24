"""B23 city UI (docs/CITY_SPEC.md C14, C16, C18, C19; docs/ASSETS.md "City (B23)").

    python3 -m tools.art.city_ui     # assets/fix/ui/{ui_*,hud_clock_*,hud_job_arrow,icon_*}.png + docs/previews/city_ui.png

- ui_dialogue_frame (32 x 32): a 9-slice source for the 440 x 80 dialogue box. Corners are
  spec.CITY_UI_SLICE (10) px with circuit traces; the edges repeat along their length (stretch or
  tile), the centre is a faint scanline/dot texture with period PERIOD (4, divides the 12-px centre),
  so the code TILES the centre (nine_slice() below is the reference).
- ui_job_card: header scanlines with a dithered fall-off, the body darkens toward the bottom,
  circuit traces in the chamfered corners.
- ui_job_card (192 x 96): the job offer card; the code writes into JOB_CARD_LAYOUT.
- hud_clock_sun / hud_clock_moon (16 x 16): day / night (20:00-06:00, C14) next to the clock.
- hud_job_arrow (16 x 16, 8 frames): frame k points k * 45 degrees clockwise from screen east
  (0 E, 1 SE, 2 S, 3 SW, 4 W, 5 NW, 6 N, 7 NE), for the off-screen job marker (C18).
- icon_talk, icon_enter, icon_jobs, icon_hack (16 x 16): the prompt icons over things in reach.
Same panel language as ui.py (dark fill, neon rim, chamfered corners, navy outline)."""
import math
import numpy as np
from tools.pixgen.draw import Canvas
from tools.pixgen.sheet import save, preview, strip
from tools.art.ui_kit import (BAYER4, panel, chamfer_rect, fill_mask, tile, N0, N1, N2, N3, M1, M2, M3, M4,
                              K0, K1, K2, K3, B0, B1, B2, W1, W2, W3, W4, G0, G1)
from tools.sprite_pack import spec

GROUP = "ui"
SLICE = spec.CITY_UI_SLICE
# where the code draws on the job card (x, y, w, h)
JOB_CARD_LAYOUT = {"title": (40, 7, 144, 10), "kind": (8, 8, 24, 24), "danger": (40, 22, 70, 8),
                   "brief": (8, 38, 176, 32), "reward": (40, 78, 144, 10), "button": (8, 76, 26, 14)}


# ------------------------------------------------------------------ dialogue frame (9-slice source)
PERIOD = 4            # the centre texture repeats every 4 px (divides the 12-px centre: it tiles)
RULE = 8              # inset of the thin inner rule that frames the textured screen


def corner_mirror(cv, pts):
    """Plot (x, y, colour) detail pixels in the top-left corner and mirror them to the other three."""
    W, H = cv.w, cv.h
    for x, y, c in pts:
        for (xx, yy) in ((x, y), (W - 1 - x, y), (x, H - 1 - y), (W - 1 - x, H - 1 - y)):
            cv.px(xx, yy, c)


def dialogue_frame():
    cv = Canvas(32, 32)
    panel(cv, 0, 0, 31, 31, 4, B2, B0, fill=N1, bevel=N2)
    # inner light falloff: a second lit row/column under the bevel, a shade row/column bottom right
    cv.rect(5, 4, 22, 1, N2); cv.rect(3, 5, 1, 22, N2)
    cv.rect(5, 27, 22, 1, N0); cv.rect(28, 5, 1, 22, N0)
    # the thin inner rule around the screen area (runs along the edges, so it stretches)
    cv.rect(RULE, RULE, 32 - 2 * RULE, 1, B0); cv.rect(RULE, 31 - RULE, 32 - 2 * RULE, 1, B0)
    cv.rect(RULE, RULE, 1, 32 - 2 * RULE, B0); cv.rect(31 - RULE, RULE, 1, 32 - 2 * RULE, B0)
    # the centre: faint scanlines and a dot mesh, period 4 in both axes, only inside the slice centre
    for y in range(SLICE, 32 - SLICE):
        for x in range(SLICE, 32 - SLICE):
            if (y - SLICE) % PERIOD == 3:
                cv.px(x, y, N0)
            elif (y - SLICE) % PERIOD == 1 and (x - SLICE) % PERIOD == 1:
                cv.px(x, y, N2)
    # pink accent ticks on the rim and circuit traces in the corners (they must not repeat)
    corner_mirror(cv, [(1 + 5 + i, 1, K2) for i in range(3)] + [(1, 1 + 5 + i, K2) for i in range(3)])
    corner_mirror(cv, [(5, 6, B1), (6, 5, B1), (7, 5, B1), (5, 7, B1),          # trace along the chamfer
                       (8, 5, K2), (5, 8, K2),                                    # solder pads
                       (6, 6, N2), (7, 7, B1), (RULE, RULE, B2),                  # via into the rule corner
                       (9, 3, B1), (3, 9, B1)])                                   # stubs off the bevel
    return cv.a


def nine_slice(src, w, h, s):
    """Reference 9-slice of the source to w x h: corners kept, edges and centre TILED (the edges are
    uniform along their length, so tiling them is the same as stretching; the centre texture repeats)."""
    H, W = src.shape[:2]
    xs = np.concatenate([np.arange(s), s + np.arange(w - 2 * s) % (W - 2 * s), np.arange(W - s, W)])
    ys = np.concatenate([np.arange(s), s + np.arange(h - 2 * s) % (H - 2 * s), np.arange(H - s, H)])
    return src[ys][:, xs]


# ------------------------------------------------------------------ job card (192x96)
def job_card():
    cv = Canvas(192, 96)
    inner = panel(cv, 0, 0, 191, 95, 8, W3, W1, fill=N1, bevel=N2)
    yy, xx = np.mgrid[0:96, 0:192]
    fill_mask(cv, inner & (yy < 34), N2)                       # header band
    # header: a soft fall-off to the body (ordered dither N2 -> N1 over the last rows) and scanlines
    t = np.clip((yy - 22) / 12.0, 0, 1)
    fill_mask(cv, inner & (yy < 34) & (yy >= 22) & (t > BAYER4[yy % 4, xx % 4]), N1)
    fill_mask(cv, inner & (yy < 22) & (yy % 3 == 2) & (yy > 3), N1)
    # body: darkens toward the bottom (dither N1 -> N0) for depth
    t = np.clip((yy - 60) / 40.0, 0, 1) * 0.5
    fill_mask(cv, inner & (yy > 35) & (t > BAYER4[yy % 4, xx % 4]), N0)
    cv.rect(4, 34, 184, 1, W2)
    # circuit traces in the four chamfered corners: a trace parallel to the cut, runs along the rim
    # ending in solder pads, and a via
    for (cx, cy, dx, dy) in ((0, 0, 1, 1), (191, 0, -1, 1), (0, 95, 1, -1), (191, 95, -1, -1)):
        P_ = lambda x, y, c: cv.px(cx + dx * x, cy + dy * y, c)
        for i in range(6):
            P_(4 + i, 10 - i, W2)                                  # along the chamfer
        for i in range(8):
            P_(10 + i, 4, W2 if i < 5 else W1)                     # run along the top/bottom rim
        P_(4, 11, W2); P_(4, 12, W2); P_(4, 13, W1)                # run down/up the side rim
        P_(18, 4, K2); P_(4, 14, K2)                                # pads
        P_(7, 8, K2); P_(8, 8, W1); P_(8, 9, W1)                    # via with a stub
    x, y, w, h = JOB_CARD_LAYOUT["kind"]                        # icon well for the job kind
    panel(cv, x - 2, y - 2, x + w + 1, y + h + 1, 3, K2, K0, fill=N0, bevel=N1)
    x, y, w, h = JOB_CARD_LAYOUT["title"]
    cv.rect(x - 1, y + h, w, 1, N3)
    x, y, w, h = JOB_CARD_LAYOUT["danger"]                      # danger pips trough
    cv.rect(x - 1, y - 1, w + 2, h + 2, M1); cv.rect(x, y, w, h, N0)
    x, y, w, h = JOB_CARD_LAYOUT["brief"]
    fill_mask(cv, chamfer_rect(192, 96, x, y, x + w, y + h, 3), N0)
    for ry in range(y + 3, y + h - 1, 4):
        cv.rect(x + 3, ry, w - 6, 1, N1)
    x, y, w, h = JOB_CARD_LAYOUT["reward"]                      # reward strip
    fill_mask(cv, chamfer_rect(192, 96, x - 2, y - 2, x + w + 1, y + h + 1, 2), N2)
    cv.rect(x - 2, y - 2, 3, h + 4, W3)
    x, y, w, h = JOB_CARD_LAYOUT["button"]                      # accept button plate
    panel(cv, x, y, x + w, y + h, 2, B2, B0, fill=N2, bevel=N3)
    for i in range(8):                                          # hazard stripes in the header corner
        cv.poly([(150 + i * 5, 32), (154 + i * 5, 24), (156 + i * 5, 24), (152 + i * 5, 32)], W1 if i % 2 else K0)
    return cv.a


# ------------------------------------------------------------------ clock sun / moon (16x16)
def sun():
    cv = Canvas(16, 16)
    for k in range(8):                                          # rays
        a = k * math.pi / 4
        for r in (6.0, 7.0):
            cv.px(7.5 + r * math.cos(a), 7.5 + r * math.sin(a), G1 if r < 6.5 else G0)
    cv.ellipse(7.5, 7.5, 4.2, 4.2, W3)
    cv.ellipse(6.8, 6.8, 2.4, 2.4, W4)
    cv.px(9, 10, W2); cv.px(10, 9, W2); cv.px(10, 10, W2)
    cv.outline(N0)
    return cv.a


def moon():
    cv = Canvas(16, 16)
    cv.ellipse(7.5, 7.5, 5.6, 5.6, M3)
    cv.ellipse(5.8, 6.4, 2.6, 2.6, M4)
    for y in range(16):                                         # crescent: cut by an offset disc
        for x in range(16):
            if (x - 10.3) ** 2 + (y - 5.6) ** 2 <= 4.6 ** 2:
                cv.a[y, x] = 0
    for y in range(16):
        for x in range(16):
            if cv.a[y, x, 3] and (x - 10.3) ** 2 + (y - 5.6) ** 2 <= 5.6 ** 2:
                cv.px(x, y, M2)
    cv.px(4, 9, M2); cv.px(6, 11, M2)                           # craters
    cv.px(13, 12, B2); cv.px(12, 13, B1)                        # a star
    cv.outline(N0)
    return cv.a


# ------------------------------------------------------------------ job arrow (16x16, 8 directions)
def arrow(k):
    cv = Canvas(16, 16)
    a = k * math.pi / 4
    ca, sa = math.cos(a), math.sin(a)
    shape = [(6.5, 0.0), (-1.0, -6.0), (-1.0, -2.2), (-5.0, -2.2), (-5.0, 2.2), (-1.0, 2.2), (-1.0, 6.0)]
    pts = [(7.5 + x * ca - y * sa, 7.5 + x * sa + y * ca) for x, y in shape]
    cv.poly(pts, W3)
    hi = [(7.5 + x * ca - y * sa, 7.5 + x * sa + y * ca) for x, y in
          [(4.5, 0.0), (0.0, -3.5), (0.0, -1.2), (-4.0, -1.2), (-4.0, 0.0)]]
    cv.poly(hi + [hi[0]], W4)
    sh = cv.a[..., 3] > 0
    cv.outline(N0)
    # a 1-px shade on the lower-right side of the shaft (light from the top left)
    for y in range(15):
        for x in range(15):
            if sh[y, x] and not sh[y + 1, x] and tuple(cv.a[y, x, :3]) == tuple(W3):
                cv.px(x, y, G0)
    return cv.a


# ------------------------------------------------------------------ prompt icons (16x16)
def _icon(glyph, rim, rim_dark):
    cv = tile(16, rim, rim_dark)
    glyph(cv)
    return cv.a


def g_talk(cv):
    cv.rect(3, 4, 10, 6, M4); cv.rect(4, 3, 8, 1, M4); cv.rect(4, 10, 8, 1, M3)
    cv.rect(5, 11, 2, 1, M3); cv.px(4, 12, M3)                  # bubble tail
    for x in (5, 7, 9):
        cv.px(x + 1, 6, N1); cv.px(x + 1, 7, N1)


def g_enter(cv):
    cv.rect(8, 3, 5, 10, M2); cv.rect(8, 3, 5, 1, M4); cv.rect(9, 4, 3, 8, N0)   # doorway
    cv.rect(3, 7, 5, 2, B2)                                     # arrow into it
    cv.px(6, 6, B2); cv.px(6, 9, B2); cv.px(7, 7, B2); cv.px(7, 8, B2); cv.px(5, 5, B2); cv.px(5, 10, B2)


def g_jobs(cv):
    cv.rect(4, 3, 8, 10, M3); cv.rect(4, 3, 8, 1, M4); cv.rect(6, 2, 4, 2, W3)   # clipboard + clip
    for y in (6, 8, 10):
        cv.rect(5, y, 1, 1, W3); cv.rect(7, y, 4, 1, N2)


def g_hack(cv):
    cv.rect(5, 5, 6, 6, K1); cv.rect(5, 5, 6, 1, K3); cv.rect(6, 6, 4, 4, K2)     # chip
    for i in (6, 9):
        cv.px(i, 3, M3); cv.px(i, 4, M3); cv.px(i, 11, M3); cv.px(i, 12, M3)
        cv.px(3, i, M3); cv.px(4, i, M3); cv.px(11, i, M3); cv.px(12, i, M3)
    cv.px(7, 7, M4); cv.px(8, 8, M4)


def build():
    return {
        "ui_dialogue_frame": [dialogue_frame()],
        "ui_job_card": [job_card()],
        "hud_clock_sun": [sun()],
        "hud_clock_moon": [moon()],
        "hud_job_arrow": [arrow(k) for k in range(8)],
        "icon_talk": [_icon(g_talk, B2, B0)],
        "icon_enter": [_icon(g_enter, B2, B0)],
        "icon_jobs": [_icon(g_jobs, W3, W1)],
        "icon_hack": [_icon(g_hack, K2, K0)],
    }


def main():
    items = build()
    for name, frames in items.items():
        h, w = frames[0].shape[:2]
        save(GROUP, name, strip(frames), cell=(w, h), max_colors=15)
    box = nine_slice(items["ui_dialogue_frame"][0], 440, 80, SLICE)
    preview("city_ui", [
        [items["ui_dialogue_frame"][0], items["ui_job_card"][0]] + items["hud_clock_sun"] + items["hud_clock_moon"]
        + [items[n][0] for n in ("icon_talk", "icon_enter", "icon_jobs", "icon_hack")],
        items["hud_job_arrow"],
        [box],
    ], scale=2)
    return items


if __name__ == "__main__":
    main()
