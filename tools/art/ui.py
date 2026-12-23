"""docs/ASSETS.md 5.7: HUD frames, icons, card and shop frames, minimap icons, font, logo, title
background. Bars, numbers and text are drawn by code; the frames leave dark troughs for them.
Run from the repo root:  python3 -m tools.art.ui"""
import numpy as np
from tools.pixgen.draw import Canvas
from tools.pixgen.sheet import save, preview, strip
from tools.art import ui_icons as I
from tools.art.ui_kit import (panel, chamfer_rect, fill_mask, font_atlas, logo, N0, N1, N2, N3,
                              M1, M2, M3, M4, K0, K1, K2, K3, B0, B1, B2, W3)
from tools.art.ui_scene import scene

GROUP = "ui"

# Where the code draws into the frames (x, y, w, h), for the engine.
HUD_LAYOUT = {
    "portrait": (6, 6, 36, 40),        # inside the octagon
    "hp_bar": (52, 13, 68, 7),         # dark trough for the HP bar
    "ram_bar": (52, 31, 60, 4),        # dark trough for the RAM bar
    "hp_label": (52, 4, 68, 8),        # text line above the HP bar
    "ram_label": (52, 22, 60, 8),      # text line above the RAM bar
}
CARD_LAYOUT = {"title": (10, 8, 108, 12), "icon": (48, 28, 32, 32), "text": (10, 68, 108, 50)}
# B20 (A32): the list is one dark panel; the code draws rows of ROW_H, the icon of the chosen item
# in the detail well and the prices (the 5 drawn slots did not fit 4 shop items and 6 implants).
SHOP_LAYOUT = {"title": (12, 7, 170, 14), "list": (10, 30, 150, 190), "row_h": 20,
               "detail": (168, 30, 78, 190), "icon": (175, 38, 64, 64), "footer": (10, 228, 236, 18)}
# B20 (A31): bottom-right level / credits frame, the mirror of the top-left frame's bar panel
HUD_BR_LAYOUT = {"xp_bar": (44, 7, 72, 4), "lv_text": (14, 4, 28, 8), "cr_text": (14, 18, 70, 8),
                 "cw_text": (96, 18, 52, 8)}


def trough(cv, x, y, w, h, rim=M1):
    cv.rect(x - 1, y - 1, w + 2, h + 2, rim)
    cv.rect(x, y, w, h, N0)
    cv.rect(x, y, w, 1, N1)


def hud_frame_top_left():
    cv = Canvas(128, 64)
    # bar panel with a slanted right end
    m = np.zeros((64, 128), dtype=bool)
    yy, xx = np.mgrid[0:64, 0:128]
    m |= (xx >= 30) & (yy >= 2) & (yy <= 40) & (xx <= 126 - (yy - 2) * 0.35)
    fill_mask(cv, m, N0)
    m1 = (xx >= 31) & (yy >= 3) & (yy <= 39) & (xx <= 125 - (yy - 2) * 0.35)
    fill_mask(cv, m1, B2)
    m2 = (xx >= 32) & (yy >= 4) & (yy <= 38) & (xx <= 124 - (yy - 2) * 0.35)
    fill_mask(cv, m2, B0)
    m3 = (xx >= 33) & (yy >= 5) & (yy <= 37) & (xx <= 123 - (yy - 2) * 0.35)
    fill_mask(cv, m3, N1)
    cv.rect(33, 5, 88, 1, N2)
    for k, (x, y, w, h) in enumerate((HUD_LAYOUT["hp_bar"], HUD_LAYOUT["ram_bar"])):
        trough(cv, x, y, w, h)
        for t in range(x + 8, x + w, 8):                 # segment ticks under the bar
            cv.rect(t, y + h + 2, 1, 2, M1)
    cv.rect(46, 26, 72, 1, N2)                          # divider between HP and RAM
    # small pink accent on the slanted end
    for i in range(10):
        cv.rect(int(112 - i * 0.35), 30 + i, 3, 1, K2)
    # portrait octagon over the panel's left end
    oct_ = chamfer_rect(128, 64, 1, 1, 46, 50, 12)
    fill_mask(cv, oct_, N0)
    fill_mask(cv, chamfer_rect(128, 64, 2, 2, 45, 49, 12), B2)
    fill_mask(cv, chamfer_rect(128, 64, 3, 3, 44, 48, 11), B1)
    fill_mask(cv, chamfer_rect(128, 64, 4, 4, 43, 47, 11), B0)
    fill_mask(cv, chamfer_rect(128, 64, 5, 5, 42, 46, 10), N1)
    cv.rect(14, 5, 20, 1, N2)
    # pink corner accents on the octagon
    cv.rect(2, 20, 1, 12, K2); cv.rect(45, 20, 1, 12, K2)
    return cv.a


def hud_frame_slot():
    cv = Canvas(32, 32)
    panel(cv, 0, 0, 31, 31, 3, B2, B0)
    inner = chamfer_rect(32, 32, 4, 4, 27, 27, 2)
    cv.a[inner] = 0                                     # the icon shows through
    for (x, y, dx, dy) in ((0, 0, 1, 1), (31, 0, -1, 1), (0, 31, 1, -1), (31, 31, -1, -1)):
        for i in range(6):                              # light-metal corner brackets
            cv.px(x + dx * (3 + i), y + dy * 1, M3)
            cv.px(x + dx * 1, y + dy * (3 + i), M3)
    return cv.a


def card_frame():
    cv = Canvas(128, 128)
    inner = panel(cv, 0, 0, 127, 127, 8, K2, K0)
    # header band
    fill_mask(cv, inner & (np.mgrid[0:128, 0:128][0] < 24), N2)
    cv.rect(4, 24, 120, 1, K1)
    for i in range(6):                                  # hazard stripes on the right of the header
        cv.rect(100 + i * 4, 6, 2, 3, K1)
    # icon well
    panel(cv, 46, 26, 81, 61, 3, B2, B0, fill=N0, bevel=N1)
    # text area with faint scan lines
    fill_mask(cv, chamfer_rect(128, 128, 8, 66, 119, 120, 3), N0)
    for y in range(68, 119, 4):
        cv.rect(9, y, 110, 1, N1)
    # corner brackets
    for (x, y, dx, dy) in ((3, 3, 1, 1), (124, 3, -1, 1), (3, 124, 1, -1), (124, 124, -1, -1)):
        for i in range(10):
            cv.px(x + dx * (6 + i), y + dy * 0, M3)
            cv.px(x, y + dy * (6 + i), M3)
    return cv.a


def shop_frame():
    cv = Canvas(256, 256)
    panel(cv, 0, 0, 255, 255, 10, B2, B0)
    yy, xx = np.mgrid[0:256, 0:256]
    # title bar
    fill_mask(cv, chamfer_rect(256, 256, 4, 4, 251, 24, 6), N2)
    cv.rect(4, 25, 248, 1, K2)
    cv.rect(4, 26, 248, 1, K0)
    for i in range(8):                                  # hazard stripes, right of the title
        cv.poly([(196 + i * 7, 22), (200 + i * 7, 6), (203 + i * 7, 6), (199 + i * 7, 22)], K1 if i % 2 else K0)
    # item list: one dark panel with faint row lines (the code draws the rows, B20)
    x, y, w, h = SHOP_LAYOUT["list"]
    fill_mask(cv, chamfer_rect(256, 256, x, y, x + w, y + h, 4), N0)
    for ry in range(y + SHOP_LAYOUT["row_h"], y + h - 4, SHOP_LAYOUT["row_h"]):
        cv.rect(x + 6, ry, w - 12, 1, N1)
    # detail panel
    x, y, w, h = SHOP_LAYOUT["detail"]
    fill_mask(cv, chamfer_rect(256, 256, x, y, x + w, y + h, 4), N0)
    ix, iy, iw, ih = SHOP_LAYOUT["icon"]
    panel(cv, ix - 2, iy - 2, ix + iw + 1, iy + ih + 1, 4, K2, K0, fill=N1, bevel=N2)
    for yy_ in range(iy + ih + 10, y + h - 4, 4):
        cv.rect(x + 4, yy_, w - 8, 1, N1)
    # footer for button hints
    fx, fy, fw, fh = SHOP_LAYOUT["footer"]
    fill_mask(cv, chamfer_rect(256, 256, fx, fy, fx + fw, fy + fh, 4), N2)
    cv.rect(fx + 4, fy + 2, 30, 1, B1)
    # side lights
    for k in range(6):
        cv.rect(1, 60 + k * 24, 1, 10, B1); cv.rect(254, 60 + k * 24, 1, 10, B1)
    return cv.a


def hud_frame_bottom_right():
    """B20 (A31): level / XP / credits frame for the bottom right, the top-left bar panel mirrored:
    slanted left end with the pink accent, dark troughs drawn where HUD_BR_LAYOUT says."""
    cv = Canvas(160, 32)
    yy, xx = np.mgrid[0:32, 0:160]
    for k, col in enumerate((N0, B2, B0, N1)):
        m = (yy >= 1 + k) & (yy <= 30 - k) & (xx <= 158 - k) & (xx >= 2 + k + (30 - yy) * 0.35)
        fill_mask(cv, m, col)
    cv.rect(14, 4, 140, 1, N2)
    x, y, w, h = HUD_BR_LAYOUT["xp_bar"]
    trough(cv, x, y, w, h)
    for t in range(x + 8, x + w, 8):
        cv.rect(t, y + h + 2, 1, 2, M1)
    cv.rect(12, 15, 142, 1, N2)                          # divider between the two lines
    for i in range(10):                                  # pink accent on the slanted end
        cv.rect(int(6 + (9 - i) * 0.35) + 2, 18 + i, 3, 1, K2)
    for i in range(4):                                   # side lights on the right edge
        cv.rect(156, 6 + i * 6, 1, 3, B1)
    return cv.a


def build():
    out = {}   # name -> (frames, max_colors)
    out["hud_frame_top_left"] = ([hud_frame_top_left()], 16)
    out["hud_frame_slot"] = ([hud_frame_slot()], 16)
    for n, fn in I.WEAPONS:
        out["icon_weapon_" + n] = ([I.make(fn, B2, B0)], 16)
    for n, fn in I.HACKS:
        out["icon_hack_" + n] = ([I.make(fn, K2, K0)], 16)
    for n, fn in I.STATUS:
        out["icon_status_" + n] = ([I.status(fn)], 16)
    for n, fn, rar in I.UPGRADES:
        out["icon_upgrade_" + n] = ([I.make(fn, *I.RARITY[rar])], 16)
    for n, fn, slot in I.IMPLANTS:
        out["icon_implant_" + n] = ([I.make(fn, *I.SLOT[slot])], 16)
    for n, fn in I.PICKUPS:
        out["icon_pickup_" + n] = ([I.pickup(fn, 0), I.pickup(fn, 1)], 16)
    out["card_frame"] = ([card_frame()], 16)
    out["shop_frame"] = ([shop_frame()], 16)
    out["hud_frame_bottom_right"] = ([hud_frame_bottom_right()], 16)
    out["minimap_icons"] = (I.minimap(), 16)
    out["font_main"] = ([font_atlas().a], 16)
    out["logo_title"] = ([logo().a], 16)
    out["title_background"] = ([scene(480, 272, seed=3).a], 0)
    return out


def main():
    items = build()
    for name, (frames, mc) in items.items():
        h, w = frames[0].shape[:2]
        save(GROUP, name, strip(frames), cell=(w, h), max_colors=mc)
    row = lambda pre: [f for n, (fr, _) in items.items() if n.startswith(pre) for f in fr]
    preview(GROUP, [
        row("icon_weapon_") + row("icon_hack_") + row("icon_status_") + row("icon_pickup_") + items["minimap_icons"][0],
        row("icon_upgrade_"),
        row("icon_implant_") + items["hud_frame_slot"][0] + items["hud_frame_top_left"][0],
        items["card_frame"][0] + items["font_main"][0] + items["logo_title"][0],
        items["shop_frame"][0] + items["title_background"][0],
        items["hud_frame_bottom_right"][0],
    ], scale=3)


if __name__ == "__main__":
    main()
