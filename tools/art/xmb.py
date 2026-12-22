"""docs/ASSETS.md 5.8: PSP XMB images for EBOOT.PBP. File names are lowercase (A13):
icon0.png (ICON0, 144x80), pic1.png (PIC1, 480x272), pic0.png (PIC0, 310x180, over PIC1).
Run from the repo root:  python3 -m tools.art.xmb"""
import numpy as np
from tools.pixgen.draw import Canvas
from tools.pixgen.sheet import save, preview
from tools.art.ui_kit import logo, text, dither, N0, N1, N2, M3, M4, K1, K2, K3, B1, B2
from tools.art.ui_scene import scene

GROUP = "xmb"


def half(img):
    """Nearest-neighbour 1/2 downscale of the logo (its 4-px strokes become 2 px)."""
    return img[::2, ::2].copy()


def icon0():
    cv = scene(144, 80, seed=5, player=False, tower_x=0.70)
    # a dark band behind the logo so it reads on the XMB, with dithered edges
    for y in range(17, 63):
        t = min(1.0, min(y - 17, 62 - y) / 4.0)
        for x in range(144):
            if dither(t, x, y):
                cv.px(x, y, N0)
    lg = half(logo().a)
    cv.paste(lg, (144 - lg.shape[1]) // 2, 24)
    cv.rect(0, 0, 144, 1, K2); cv.rect(0, 79, 144, 1, B2)
    cv.a[..., 3] = 255
    return cv.a


def pic1():
    """XMB background: the street without the player, mirrored so the dark sky side and the calm
    street are left, where the XMB writes its text (the sign glyphs are invented, so mirroring is fine)."""
    cv = scene(480, 272, seed=8, player=False, tower_x=0.30)
    return cv.a[:, ::-1].copy()


def pic0():
    """Info image over PIC1: the logo, a subtitle line and a thin neon frame; transparent rest."""
    cv = Canvas(310, 180)
    lg = logo().a
    cv.paste(lg, (310 - 256) // 2, 40)
    cv.rect(40, 110, 230, 2, K2); cv.rect(40, 112, 230, 1, K1)
    sub = "UNDERCITY"
    text(cv, (310 - len(sub) * 12) // 2, 120, sub, M4, scale=2, shadow=N0)
    tag = "A NEON ACTION ROGUELIKE"
    text(cv, (310 - len(tag) * 6) // 2, 142, tag, B2, scale=1, shadow=N0)
    for (x, y, dx, dy) in ((4, 4, 1, 1), (305, 4, -1, 1), (4, 175, 1, -1), (305, 175, -1, -1)):
        for i in range(18):
            cv.rect(x + dx * i, y, 1, 2, M3)
            cv.rect(x, y + dy * i, 2, 1, M3)
    return cv.a


def main():
    imgs = {"icon0": icon0(), "pic1": pic1(), "pic0": pic0()}
    for name, img in imgs.items():
        save(GROUP, name, img, max_colors=0)
    # preview: PIC0 shown over PIC1 as the XMB does, next to ICON0
    comp = imgs["pic1"].copy()
    p0 = imgs["pic0"]; m = p0[..., 3] > 0
    comp[50:50 + 180, 150:150 + 310][m] = p0[m]
    preview(GROUP, [[imgs["icon0"], imgs["pic0"]], [comp]], scale=2)


if __name__ == "__main__":
    main()
