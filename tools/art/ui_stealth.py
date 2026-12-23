"""B20 stealth UI (docs/STEALTH_SPEC.md S19, ASSETS A31): alert marks over guards, objective and
keycard icons, the camera-off hack icon and the objective panel (top right). Same kit as ui.py:
marker glyphs shaded from the top left on icon tiles, panels with neon rims, palette only.
Run from the repo root:  python3 -m tools.art.ui_stealth"""
import numpy as np
from tools.pixgen.draw import Canvas
from tools.pixgen.sheet import save, preview
from tools.art import ui_icons as I
from tools.art.ui_kit import (METAL, PINK, BLUE, WARM, RED, DARK, shade, panel, chamfer_rect, fill_mask,
                              N0, N1, N2, M1, K2, K0, B0, B1, B2, W3)
from tools.art.ui import trough

GROUP = "ui"

# where the code draws into hud_obj_panel (x, y, w, h); mirrored in src/game/hud_art.h
HUD_OBJ_LAYOUT = {"icon": (4, 4, 32, 32), "text": (42, 8, 76, 9), "bar": (42, 26, 76, 4)}


# ---------------------------------------------------------------- alert marks (16x16, over a guard)
def a_suspicious(c):
    I.thick(c, [(5, 5), (6, 3), (9, 2), (11, 3), (12, 5), (11, 7), (9, 8), (8, 9), (8, 10)], WARM, 3)
    c.rect(7, 12, 3, 3, WARM)


def a_spotted(c):
    c.poly([(6, 1), (11, 1), (10, 10), (7, 10)], RED)
    c.rect(7, 12, 3, 3, RED)


def mark(fn):
    g = I.G(16)
    fn(g)
    shade(g)
    for y in range(16):                       # a bright highlight line on the lit side
        xs = [x for x in range(16) if g.a[y, x, 3] and tuple(g.a[y, x, :3]) != N0]
        if xs and y % 3 != 2:
            g.px(xs[0], y, (205, 210, 228))   # metal4
    return g.a


# ---------------------------------------------------------------- objective icons (32x32 tiles)
def o_code(c):
    c.rect(6, 5, 21, 15, METAL)               # monitor
    c.rect(8, 7, 17, 11, DARK)
    for i, x in enumerate((10, 15, 20)):      # code digits on the screen
        c.rect(x, 9, 3, 7, BLUE)
        if i == 1:
            c.rect(x + 1, 11, 1, 3, DARK)
    c.rect(14, 20, 5, 3, METAL)               # stand
    c.rect(9, 23, 15, 3, METAL)


def o_hostage(c):
    c.ellipse(16, 9, 5, 5, METAL)             # head
    c.poly([(6, 27), (8, 17), (24, 17), (26, 27)], METAL)   # shoulders
    c.rect(6, 20, 21, 3, WARM)                # rope
    c.rect(13, 10, 7, 2, DARK)                # gag


def o_data(c):
    for y in (6, 12, 18):                     # a database stack
        c.ellipse(13, y + 3, 8, 3, METAL)
        c.rect(5, y + 3, 17, 3, METAL)
    c.ellipse(13, 9, 6, 1.5, DARK)
    c.rect(24, 6, 3, 11, BLUE)                # download arrow
    c.poly([(21, 16), (29, 16), (25, 22)], BLUE)


def o_exit(c):
    c.rect(5, 4, 15, 24, METAL)               # door frame
    c.rect(8, 7, 9, 21, DARK)
    c.poly([(12, 14), (22, 14), (22, 10), (29, 17), (22, 24), (22, 20), (12, 20)], BLUE)   # arrow out


def o_keycard(c):
    c.poly([(4, 10), (24, 4), (28, 19), (8, 25)], METAL)    # the card, tilted
    c.poly([(8, 13), (14, 11), (16, 17), (10, 19)], WARM)   # chip
    c.line(17, 20, 26, 17, BLUE, width=2)                    # magnetic stripe


def o_camera_off(c):
    c.rect(6, 9, 17, 10, METAL)               # camera body
    c.poly([(23, 10), (28, 7), (28, 21), (23, 18)], METAL)   # lens hood
    c.rect(9, 19, 3, 6, METAL); c.rect(6, 24, 9, 3, METAL)  # mount
    c.ellipse(12, 14, 2.5, 2.5, DARK)
    I.thick(c, [(4, 4), (28, 27)], PINK, 3)  # crossed out


ICONS = [("icon_obj_code", o_code, (B2, B0, None)), ("icon_obj_hostage", o_hostage, (B2, B0, None)),
         ("icon_obj_data", o_data, (B2, B0, None)), ("icon_obj_exit", o_exit, (B2, B0, None)),
         ("icon_keycard", o_keycard, (B2, B0, W3)), ("icon_camera_off", o_camera_off, (K2, K0, None))]


# ---------------------------------------------------------------- objective panel (top right)
def hud_obj_panel():
    """Same look as hud_frame_top_left: dark panel with blue rims and a slanted left end, a
    see-through well for a 32x32 objective icon, a text trough and a progress trough."""
    cv = Canvas(128, 40)
    yy, xx = np.mgrid[0:40, 0:128]
    for k, col in enumerate((N0, B2, B0, N1)):
        m = (yy >= 1 + k) & (yy <= 38 - k) & (xx <= 126 - k) & (xx >= 1 + k)
        m &= (xx - 1) + (yy - 1) >= 6          # chamfered corners
        m &= (126 - xx) + (38 - yy) >= 6
        fill_mask(cv, m, col)
    cv.rect(40, 4, 80, 1, N2)
    for key in ("text", "bar"):
        trough(cv, *HUD_OBJ_LAYOUT[key])
    x, y, w, h = HUD_OBJ_LAYOUT["icon"]
    well = chamfer_rect(128, 40, x - 1, y - 1, x + w, y + h, 3)
    fill_mask(cv, well, N0)
    cv.a[chamfer_rect(128, 40, x, y, x + w - 1, y + h - 1, 3)] = 0
    for i in range(6):                         # pink accent ticks on the right end
        cv.rect(121, 12 + i * 3, 2, 1, K2)
    cv.rect(42, 19, 1, 3, M1); cv.rect(60, 19, 1, 3, M1); cv.rect(78, 19, 1, 3, M1)
    return cv.a


def build():
    out = {"icon_alert_suspicious": mark(a_suspicious), "icon_alert_spotted": mark(a_spotted)}
    for name, fn, rims in ICONS:
        out[name] = I.make(fn, *rims)
    out["hud_obj_panel"] = hud_obj_panel()
    return out


def main():
    out = build()
    for name, img in out.items():
        save(GROUP, name, img, cell=(img.shape[1], img.shape[0]), max_colors=16)
    preview("ui_stealth", [[out["icon_alert_suspicious"], out["icon_alert_spotted"]] +
                           [out[n] for n, _, _ in ICONS], [out["hud_obj_panel"]]], scale=3)
    return out


if __name__ == "__main__":
    main()
