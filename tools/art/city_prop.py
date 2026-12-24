"""B23 street props for the open city "NEON ROW" (docs/CITY_SPEC.md C8, C30, C34; docs/ASSETS.md
"City (B23)"). Same kit and rules as prop.py / prop_facility.py: isometric boxes seen from SE/above,
light from the upper left, 1-px night outline, at most 16 colours, no signal colours (A4), anchored at
the bottom centre of the cell.

    python3 -m tools.art.city_prop     # assets/fix/prop/prop_*.png + docs/previews/city_prop.png

Frames: prop_traffic_light 0 green / 1 red; prop_jobboard and prop_city_terminal 2 screen frames;
prop_door_city 0 locked (red keypad lamp) / 1 open (green); prop_entrance_marker 2-frame pulse;
prop_shard 4-frame spin; prop_street_cam 0 on (lamp lit) / 1 off (hacked); prop_billboard and
prop_billboard_b are the two pictures the hack flips between (same outline)."""
import math
import numpy as np
from tools.pixgen.draw import Canvas
from tools.pixgen.palette import P as N
from tools.pixgen import sheet
from tools.art.prop_kit import Box, cylinder
from tools.art.prop import edge
from tools.sprite_pack import spec

GROUP = "prop"


def pole(c, x, y0, y1, light="metal2", mid="metal0", dark="night3"):
    """A 3-px pole from y0 down to y1 (exclusive), lit on the left."""
    c.rect(x, y0, 1, y1 - y0, N[light]); c.rect(x + 1, y0, 1, y1 - y0, N[mid]); c.rect(x + 2, y0, 1, y1 - y0, N[dark])


def foot(c, cx, y, w=7):
    c.rect(cx - w // 2, y - 2, w, 2, N["night3"]); c.rect(cx - w // 2, y - 2, w, 1, N["metal1"])


# ------------------------------------------------------------------ hydrant (16x32)
def hydrant():
    c = Canvas(16, 32)
    ramp = [N["gang0"], N["gang1"], N["warm3"], N["warm4"]]
    c.ellipse(8, 29, 5, 2, N["night3"])                                  # base flange
    cylinder(c, 8, 28, 4, 4, [N["night3"], N["night4"], N["metal1"], N["metal2"]])
    cylinder(c, 8, 24, 3.5, 11, ramp)
    c.ellipse(8, 13, 4, 2, N["gang0"]); c.ellipse(8, 12, 3, 1.5, N["gang1"])   # cap dome
    c.rect(7, 9, 3, 2, N["gang1"]); c.px(7, 9, N["warm3"])                    # top nut
    for x0, col in ((3, N["gang1"]), (12, N["gang0"])):                        # side nozzles
        c.rect(x0, 17, 2, 3, col)
    c.rect(6, 18, 4, 3, N["gang0"]); c.rect(7, 19, 2, 1, N["night1"])        # front cap
    c.rect(5, 22, 7, 1, N["gang0"])                                          # band
    c.outline()
    return c


# ------------------------------------------------------------------ bench (64x32)
def bench():
    c = Canvas(64, 32)
    for x in (16, 44):                                                   # cast legs
        c.rect(x, 22, 3, 8, N["night2"]); c.rect(x, 22, 1, 8, N["metal0"])
    seat = Box(37, 24, 14, 4, 2)

    def seat_left(U, V):
        return N["warm2"] if int(U) % 5 else N["warm0"]
    seat.paint(c, "left", seat_left)
    seat.paint(c, "right", lambda U, V: N["warm0"])
    seat.paint(c, "top", lambda S, T: N["warm3"] if int(T * 2) % 3 else N["warm1"])
    back = Box(45, 13, 14, 1, 7)
    back.paint(c, "left", lambda U, V: N["warm2"] if int(V) % 3 else N["warm1"])
    back.paint(c, "right", lambda U, V: N["warm0"])
    back.paint(c, "top", lambda S, T: N["warm3"])
    for x in (21, 47):                                                   # back supports
        c.rect(x, 12, 2, 12, N["night2"]); c.px(x, 12, N["metal1"])
    c.rect(26, 7, 6, 1, N["pink1"])                                      # a sticker
    c.outline()
    return c


# ------------------------------------------------------------------ bus stop (64x64)
def busstop():
    c = Canvas(64, 64)
    # back glass wall along the left face, an ad panel at the right end, a roof slab
    wall = Box(40, 56, 14, 2, 34)

    def glass(U, V):
        if edge(U, V, 28, 34, 1.0): return N["metal1"]
        if 2 <= U < 10 and 4 <= V < 30:                                   # lit ad panel
            if edge(U - 2, V - 4, 8, 26, 1.0): return N["metal2"]
            v = int(V)
            if 18 <= v < 26: return N["pink2"] if (int(U) + v) % 5 else N["pink3"]
            if 8 <= v < 16: return N["blue1"] if int(U) % 3 else N["blue2"]
            return N["pink1"]
        if int(U + V) % 13 == 0: return N["blue1"]                         # reflection streaks
        return N["blue0"]
    wall.paint(c, "left", glass)
    wall.paint(c, "right", lambda U, V: N["metal0"])
    wall.paint(c, "top", lambda S, T: N["metal2"])
    roof = Box(46, 23, 17, 7, 3)
    roof.paint(c, "left", lambda U, V: N["metal1"] if V > 1 else N["night3"])
    roof.paint(c, "right", lambda U, V: N["night4"])
    roof.paint(c, "top", lambda S, T: N["metal3"] if (S < 0.8 or T < 0.8) else N["metal2"])
    for x, y in ((11, 40), (51, 39)):                                    # front posts (symmetric)
        c.rect(x, y - 21, 2, 24 + (63 - y) - 2, N["metal1"]); c.rect(x, y - 21, 1, 24 + (63 - y) - 2, N["metal3"])
    seat = Box(42, 52, 10, 2, 2)                                         # the bench inside
    seat.paint(c, "left", lambda U, V: N["night3"])
    seat.paint(c, "right", lambda U, V: N["night2"])
    seat.paint(c, "top", lambda S, T: N["metal2"])
    c.rect(20, 52, 2, 6, N["night2"]); c.rect(36, 52, 2, 6, N["night2"])
    c.rect(26, 16, 12, 4, N["night1"]); c.rect(27, 17, 10, 2, N["blue2"])   # route plate on the roof edge
    c.rect(27, 17, 1, 2, N["metal4"])
    c.outline()
    return c


# ------------------------------------------------------------------ billboard (64x64, A / B)
def billboard(pic):
    c = Canvas(64, 64)
    for x in (22, 40):                                                   # two legs, symmetric
        pole(c, x, 30, 61, "metal1", "night4", "night2")
        foot(c, x + 1, 63, 7)
    c.rect(20, 41, 24, 1, N["night2"])                                   # cross brace
    panel = Box(32 - 13, 37, 1, 14, 30)                                  # picture on the right face

    def face(U, V):
        if edge(U, V, 28, 30, 1.2): return N["metal2"] if V > 28 else N["metal0"]
        u, v = U - 2, 27 - V                                             # picture coordinates, top down
        if pic == 0:                                                     # "NOODLE" ad: bowl, steam, glyph bars
            if 15 <= v < 22 and (u - 12) ** 2 / 64.0 + (v - 15) ** 2 / 49.0 <= 1:
                return N["warm2"] if u < 11 else N["warm1"]
            if 14 <= v < 16 and 3 <= u < 21: return N["warm3"]
            if 5 <= v < 13 and int(u) in (8, 12, 16) and (int(v) + int(u)) % 3: return N["metal3"]
            if v < 4 and 2 <= u < 22 and int(u) % 4 != 3: return N["pink2"]
            return N["pink0"] if int(v) % 2 else N["pink1"]
        else:                                                            # "CHROME EYE" ad: a blue eye
            d = math.hypot(u - 12, (v - 12) * 1.5)
            if d < 3: return N["night0"]
            if d < 5.5: return N["blue2"]
            if d < 7.5 and abs(v - 12) < 5: return N["metal3"]
            if 22 <= v < 25 and 4 <= u < 20 and int(u) % 3 != 2: return N["blue2"]
            return N["blue0"] if int(u + v) % 2 else N["night2"]
    panel.paint(c, "right", face)
    panel.paint(c, "left", lambda U, V: N["night3"])
    panel.paint(c, "top", lambda S, T: N["metal2"])
    c.rect(18, 4, 30, 1, N["night3"])                                    # lamp rail
    for x in (22, 32, 42):
        c.px(x, 5, N["warm3"])
    c.outline()
    return c


# ------------------------------------------------------------------ trash bags (32x32)
def trashbags():
    c = Canvas(32, 32)
    for cx, cy, rx, ry, k in ((11, 24, 7, 6, 0), (21, 25, 7, 5, 1), (16, 18, 6, 5, 2)):
        base = (N["night3"], N["night2"], N["night4"])[k]
        c.ellipse(cx, cy, rx, ry, base)
        c.ellipse(cx - 2, cy - 2, rx - 3, ry - 3, N["metal0"] if k != 1 else N["night3"])
        c.px(cx - 3, cy - 3, N["metal1"])
        c.rect(cx - 1, cy - ry - 1, 2, 2, base); c.px(cx, cy - ry - 2, N["night1"])   # tied knot
    c.rect(24, 27, 3, 3, N["warm1"]); c.rect(24, 27, 3, 1, N["warm3"])     # a crushed cup
    c.rect(5, 29, 22, 1, N["night1"])
    c.outline()
    return c


# ------------------------------------------------------------------ street sign (16x64)
def streetsign():
    c = Canvas(16, 64)
    pole(c, 7, 6, 62)
    foot(c, 8, 64, 7)
    for y, col, hi in ((6, "green0", "green1"), (13, "blue0", "blue1")):
        x0 = 1 if y == 6 else 4
        c.rect(x0, y, 11, 5, N[col]); c.rect(x0, y, 11, 1, N[hi])
        for k in range(4):                                               # street name dots
            c.rect(x0 + 2 + k * 2, y + 2, 1, 1, N["metal4"])
    c.rect(6, 4, 5, 2, N["metal1"])
    c.outline()
    return c


# ------------------------------------------------------------------ traffic light (32x64, green / red)
def traffic_light(frame):
    c = Canvas(32, 64)
    pole(c, 15, 22, 62)
    foot(c, 16, 64, 9)
    head = Box(14, 24, 3, 3, 18)

    def face(U, V):
        if edge(U, V, 6, 18, 0.9): return N["night3"]
        for k, (vy, on_col) in enumerate(((14, "accent1"), (9, "gang1"), (4, "green1"))):
            if math.hypot(U - 3, V - vy) < 1.8:
                lit = (frame == 0 and k == 2) or (frame == 1 and k == 0)
                return N[on_col] if lit else N["night1"]
        return N["night2"]
    head.paint(c, "left", face)
    head.paint(c, "right", lambda U, V: N["night1"])
    head.paint(c, "top", lambda S, T: N["metal1"])
    c.rect(7, 9, 3, 1, N["metal0"])                                      # visors
    c.rect(18, 22, 6, 4, N["night3"]); c.rect(19, 23, 4, 2, N["metal3"] if frame == 0 else N["night1"])  # walk lamp
    c.outline()
    return c


# ------------------------------------------------------------------ manhole (32x16)
def manhole():
    c = Canvas(32, 16)
    c.ellipse(16, 8, 14, 6.5, N["night3"])
    c.ellipse(16, 8, 12, 5.5, N["night2"])
    for y in range(3, 14):
        for x in range(4, 29):
            if ((x - 16) / 12.0) ** 2 + ((y - 8) / 5.5) ** 2 <= 0.85:
                if (x + y * 2) % 4 == 0:
                    c.px(x, y, N["night4"])
                elif (x - y * 2) % 4 == 0:
                    c.px(x, y, N["night1"])
    c.rect(13, 7, 6, 2, N["night3"]); c.rect(13, 7, 6, 1, N["metal0"])     # label plate
    c.px(6, 5, N["metal1"]); c.px(7, 4, N["metal1"])                          # rim glint top left
    c.outline()
    return c


# ------------------------------------------------------------------ job board (32x64, 2 frames)
def jobboard(frame):
    c = Canvas(32, 64)
    base = Box(16 - 2, 63, 6, 4, 8)
    base.paint(c, "left", lambda U, V: N["metal1"] if not edge(U, V, 12, 8, 1) else N["metal2"])
    base.paint(c, "right", lambda U, V: N["night4"])
    base.paint(c, "top", lambda S, T: N["metal2"])
    body = Box(18, 55, 8, 3, 46)

    def screen(U, V):
        if edge(U, V, 16, 46, 1.4): return N["metal2"] if V > 44 else N["metal0"]
        u, v = int(U) - 2, int(44 - V)                                   # top down
        if v < 7:                                                         # header band "JOBS"
            if 2 <= v < 5 and u % 3 != 2 and u < 11: return N["pink3"] if frame == 0 else N["pink2"]
            return N["pink1"]
        if v % 6 == 1: return N["night2"]
        row = (v - 7) // 6
        lit = (row + frame) % 4 != 0
        if (v % 6) in (3, 4) and u < 9 - row % 3 and lit: return N["warm3"] if row % 2 else N["blue2"]
        if (v % 6) == 3 and u >= 10: return N["warm3"] if lit else N["night3"]
        return N["blue0"] if lit or v % 2 else N["night1"]
    body.paint(c, "left", screen)
    body.paint(c, "right", lambda U, V: N["blue1"] if U < 1.5 else N["night3"])
    body.paint(c, "top", lambda S, T: N["metal3"])
    c.rect(21, 12, 1, 30, N["blue1"] if frame == 0 else N["blue2"])     # side light strip
    c.outline()
    return c


# ------------------------------------------------------------------ city terminal (32x64, 2 frames)
def city_terminal(frame):
    c = Canvas(32, 64)
    body = Box(18, 63, 5, 4, 34)

    def front(U, V):
        if edge(U, V, 10, 34, 1.2): return N["metal2"]
        if 20 <= V < 31 and 2 <= U < 9:                                   # screen
            v = int(30 - V)
            if frame == 1 and v % 3 == 0: return N["blue2"]
            if v % 2 == 0 and int(U) < 4 + (v * 3) % 5: return N["green1"]
            return N["blue0"]
        if 9 <= V < 17 and 2 <= U < 9:                                    # keypad
            return N["metal3"] if (int(U) + int(V)) % 2 else N["night3"]
        if 5 <= V < 7 and 3 <= U < 8: return N["night0"]                   # card slot
        return N["metal1"]
    body.paint(c, "left", front)
    body.paint(c, "right", lambda U, V: N["night4"] if U < 6.5 else N["night3"])
    body.paint(c, "top", lambda S, T: N["metal3"] if S < 0.8 else N["metal2"])
    c.rect(11, 26, 7, 1, N["night1"])                                    # hood shadow
    c.rect(20, 40, 1, 3, N["blue2"] if frame == 0 else N["blue1"])      # status lamp
    c.rect(14, 22, 5, 2, N["pink1"])                                     # sticker
    c.outline()
    return c


# ------------------------------------------------------------------ steel door (32x64, locked / open)
def door_city(frame):
    c = Canvas(32, 64)
    c.rect(2, 10, 28, 54, N["night2"])                                   # frame in the wall
    c.rect(2, 10, 28, 2, N["metal1"]); c.rect(2, 10, 2, 54, N["metal0"]); c.rect(28, 10, 2, 54, N["night1"])
    if frame == 0:
        c.rect(5, 13, 20, 50, N["metal1"])
        c.rect(5, 13, 20, 1, N["metal3"]); c.rect(5, 13, 1, 50, N["metal2"]); c.rect(24, 13, 1, 50, N["night4"])
        for y in (24, 40, 54):                                            # reinforcement bars
            c.rect(6, y, 18, 2, N["metal0"]); c.rect(6, y, 18, 1, N["metal2"])
        for y in (16, 60):
            for x in (8, 21):
                c.px(x, y, N["metal3"])
        c.rect(7, 30, 3, 6, N["night3"])                                  # handle
        c.rect(7, 30, 1, 6, N["metal2"])
        c.rect(14, 4, 4, 1, N["accent0"])                                 # warning light above
    else:
        c.rect(5, 13, 20, 50, N["night0"])                                # dark opening
        c.rect(5, 13, 20, 50, N["night1"]); c.rect(7, 15, 16, 48, N["night0"])
        c.rect(5, 13, 3, 50, N["metal1"]); c.rect(5, 13, 1, 50, N["metal3"])   # door slid into the jamb
        c.rect(9, 58, 12, 5, N["night2"])                                 # light on the floor inside
        c.rect(14, 4, 4, 1, N["green0"])
    # keypad on the wall to the right
    c.rect(25, 30, 4, 8, N["night3"]); c.rect(25, 30, 4, 1, N["metal1"])
    c.rect(26, 32, 2, 1, N["accent1"] if frame == 0 else N["green1"])
    for y in (34, 36):
        c.px(26, y, N["metal2"]); c.px(27, y, N["metal2"])
    c.outline()
    return c


# ------------------------------------------------------------------ entrance marker (32x16, pulse)
def entrance_marker(frame):
    c = Canvas(32, 16)
    rx, ry = (13.0, 6.0) if frame == 0 else (15.0, 7.0)
    for y in range(16):
        for x in range(32):
            d = math.hypot((x + 0.5 - 16) / rx, (y + 0.5 - 8) / ry)
            if d > 1.0:
                continue
            if d > 0.86:
                col = N["blue2"] if frame == 1 else N["blue1"]
            elif d > 0.7:
                col = N["blue1"] if frame == 1 else N["blue0"]
            elif d > 0.5 and (x + y) % 2 == 0:
                col = N["blue0"]
            else:
                continue
            c.px(x, y, col)
    return c


# ------------------------------------------------------------------ data shard (16x32, 4-frame spin)
def shard(frame):
    c = Canvas(16, 32)
    c.ellipse(8, 29, 4 - (frame % 2), 1.4, N["night1"])                 # shadow on the ground
    c.ellipse(8, 29, 2, 0.8, N["blue0"])
    hw = [5.5, 3.6, 1.2, 3.6][frame]                                     # half width as it turns
    cy, top, bot = 13, 2, 24
    bob = (0, -1, -1, 0)[frame]
    pts_l = [(8, top + bob), (8 - hw, cy + bob), (8, bot + bob)]
    pts_r = [(8, top + bob), (8 + hw, cy + bob), (8, bot + bob)]
    c.poly(pts_l, N["blue2"] if frame != 2 else N["blue1"])
    c.poly(pts_r, N["blue1"] if frame != 2 else N["blue2"])
    c.line(8, top + 1 + bob, 8, bot - 1 + bob, N["metal4"] if frame in (0, 2) else N["blue2"])
    c.px(8 - int(hw / 2), cy - 3 + bob, N["metal4"])
    c.px(8, cy + bob, N["pink3"])                                        # data core
    c.px(8, cy + 1 + bob, N["pink2"])
    c.outline()
    return c


# ------------------------------------------------------------------ street camera (32x64, on / off)
def street_cam(frame):
    c = Canvas(32, 64)
    pole(c, 15, 14, 62)
    foot(c, 16, 64, 9)
    c.rect(15, 12, 9, 2, N["metal1"]); c.rect(15, 12, 9, 1, N["metal2"])   # arm to the right
    b = Box(20, 24, 6, 3, 7)                                              # housing, lens toward the camera

    def front(U, V):
        if U < 5.0:
            d = math.hypot(U - 2.4, V - 3.5)
            if d < 1.1: return N["accent1"] if frame == 0 else N["blue0"]
            if d < 3.2: return N["night0"] if d < 2.2 else N["night2"]
        return N["metal3"] if V > 5.5 else N["metal2"]
    b.paint(c, "left", front)
    b.paint(c, "right", lambda U, V: N["metal0"])
    b.paint(c, "top", lambda S, T: N["metal4"] if S < 0.8 else N["metal3"])
    c.rect(8, 13, 9, 1, N["metal3"])                                     # sun hood
    if frame == 0:
        c.rect(14, 30, 3, 1, N["accent0"])                                # REC tag on the pole
    else:
        c.rect(14, 30, 3, 1, N["blue1"])                                  # hacked: blue loop tag
    c.outline()
    return c


# ------------------------------------------------------------------ lamp glow (64x32, additive)
def lamp_glow():
    """A pool of warm light on the ground for street lamps at night; drawn additively, so dark warm
    tones at the rim fade out and the bright core lifts the ground."""
    c = Canvas(64, 32)
    bay = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0
    ramp = [N["warm0"], N["warm1"], N["warm2"], N["warm3"]]
    for y in range(32):
        for x in range(64):
            d = math.hypot((x + 0.5 - 32) / 32.0, (y + 0.5 - 16) / 16.0)
            if d >= 1.0:
                continue
            t = (1.0 - d) ** 1.4 * len(ramp)
            if t + (bay[y % 4, x % 4] - 0.5) * 0.9 < 0.35:
                continue
            k = int(np.clip(np.floor(t + (bay[y % 4, x % 4] - 0.5) * 0.9), 0, len(ramp) - 1))
            c.px(x, y, ramp[k])
    return c


def build():
    st = sheet.strip
    out = {
        "prop_hydrant": hydrant(), "prop_bench": bench(), "prop_busstop": busstop(),
        "prop_billboard": billboard(0), "prop_billboard_b": billboard(1), "prop_trashbags": trashbags(),
        "prop_streetsign": streetsign(), "prop_traffic_light": st([traffic_light(0), traffic_light(1)]),
        "prop_manhole": manhole(), "prop_jobboard": st([jobboard(0), jobboard(1)]),
        "prop_city_terminal": st([city_terminal(0), city_terminal(1)]),
        "prop_door_city": st([door_city(0), door_city(1)]),
        "prop_entrance_marker": st([entrance_marker(0), entrance_marker(1)]),
        "prop_shard": st([shard(k) for k in range(4)]),
        "prop_street_cam": st([street_cam(0), street_cam(1)]),
        "prop_lamp_glow": lamp_glow(),
    }
    return {k: (v.a if hasattr(v, "a") else v) for k, v in out.items()}


def main():
    out = build()
    for name, img in out.items():
        (w, h), _ = spec.CITY_PROPS[name]
        sheet.save(GROUP, name, img, cell=(w, h), max_colors=16)
    sheet.preview("city_prop", [
        [out[n] for n in ("prop_hydrant", "prop_bench", "prop_trashbags", "prop_manhole", "prop_streetsign",
                          "prop_traffic_light", "prop_street_cam")],
        [out[n] for n in ("prop_busstop", "prop_billboard", "prop_billboard_b", "prop_jobboard",
                          "prop_city_terminal", "prop_door_city")],
        [out[n] for n in ("prop_entrance_marker", "prop_shard", "prop_lamp_glow")],
    ], scale=3)
    return out


if __name__ == "__main__":
    main()
