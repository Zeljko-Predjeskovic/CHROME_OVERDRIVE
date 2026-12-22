"""Placeholder sprites for the engine until the art branches are merged (NOT final art, never in
assets/fix). python3 -m tools.sprite_pack.testdata.make_placeholders writes testdata/fix/**;
python3 -m tools.sprite_pack --testdata packs them after assets/fix and assets/src.
Each figure is a simple block body with a head that faces the cell's direction, feet on row 58
(row 40 for the drone), so anchors, directions, mirroring and frame timing are easy to check."""
import os
import numpy as np
from ...pixgen.png import write_png
from ...pixgen.palette import P

OUT = os.path.join(os.path.dirname(__file__), "fix")
FACE = {"s": (0, 1), "se": (1, 1), "e": (1, 0), "ne": (1, -1), "n": (0, -1)}


def box(a, x0, y0, x1, y1, c):
    a[max(0, y0):y1, max(0, x0):x1] = c + (255,)


def figure(cell, k, n, d, body, accent, feet=58, lean=0):
    a = np.zeros((cell, cell, 4), dtype=np.uint8)
    cx = cell // 2
    fx, fy = FACE[d]
    bob = (k % 2) if n > 1 else 0
    box(a, cx - 7, feet - 34 + bob, cx + 7, feet - 4, P["night0"])
    box(a, cx - 6, feet - 33 + bob, cx + 6, feet - 5, body)
    box(a, cx - 6 + lean, feet - 4, cx - 1 + lean, feet + 1, P["night0"])     # legs
    box(a, cx + 1 - lean, feet - 4, cx + 6 - lean, feet + 1, P["night0"])
    box(a, cx - 5, feet - 44 + bob, cx + 5, feet - 34 + bob, P["warm3"])       # head
    if fy >= 0:
        box(a, cx - 4 + 3 * fx, feet - 40 + bob, cx + 4 + 3 * fx, feet - 38 + bob, accent)   # visor
    box(a, cx + 7 * fx - 1, feet - 22, cx + 7 * fx + 2, feet - 19, accent)    # hand / weapon side
    # frame marker: k+1 small pips at the top left, to read the frame number on screen
    for i in range(k + 1):
        box(a, 2 + 3 * i, 2, 4 + 3 * i, 4, P["green1"])
    return a


def strip(frames):
    return np.concatenate(frames, axis=1)


def save(group, name, img):
    d = os.path.join(OUT, group)
    os.makedirs(d, exist_ok=True)
    write_png(os.path.join(d, name + ".png"), img)


def main():
    for d in FACE:
        save("player", "player_idle_" + d, strip([figure(64, k, 4, d, P["night3"], P["accent1"]) for k in range(4)]))
        save("player", "player_run_" + d, strip([figure(64, k, 6, d, P["night3"], P["accent1"], lean=(k % 3) - 1) for k in range(6)]))
        save("player", "player_katana_light1_" + d, strip([figure(64, k, 4, d, P["night3"], P["metal3"]) for k in range(4)]))
        save("enemy", "punk_idle_" + d, strip([figure(64, k, 4, d, P["gang0"], P["pink2"]) for k in range(4)]))
        save("enemy", "punk_attack_" + d, strip([figure(64, k, 5, d, P["gang0"], P["metal3"]) for k in range(5)]))
    for d in ("s", "e", "n"):
        fr = []
        for k in range(4):
            a = np.zeros((48, 48, 4), dtype=np.uint8)
            box(a, 14, 26, 34, 36, P["night0"]); box(a, 15, 27, 33, 35, P["metal2"])
            box(a, 10 + (k % 2) * 2, 24, 16, 26, P["metal4"]); box(a, 32 - (k % 2) * 2, 24, 38, 26, P["metal4"])
            fx, fy = FACE[d]
            if fy >= 0:
                box(a, 22 + 6 * fx, 30, 26 + 6 * fx, 33, P["accent1"])
            box(a, 18, 39, 30, 41, P["night1"])                                 # shadow on row 40
            fr.append(a)
        save("enemy", "drone_fly_" + d, strip(fr))
    fx = []
    for k in range(4):
        a = np.zeros((64, 64, 4), dtype=np.uint8)
        t = np.linspace(-1.2 + 0.3 * k, 0.4 + 0.3 * k, 40)
        for th in t:
            x, y = int(32 + 24 * np.cos(th)), int(32 + 24 * np.sin(th))
            a[y - 1:y + 1, x - 1:x + 1] = (230, 230, 230, 255)
        fx.append(a)
    save("fx", "fx_slash_light", strip(fx))
    for d in FACE:
        w = np.zeros((16, 64, 4), dtype=np.uint8)
        for k in range(2):
            box(w, 32 * k + 6, 6, 32 * k + 22 - 2 * k, 10, P["metal1"]); box(w, 32 * k + 6, 6, 32 * k + 9, 13, P["metal0"])
        save("player", "weapon_pistol_" + d, w)


if __name__ == "__main__":
    main()
