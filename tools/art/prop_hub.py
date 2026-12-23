"""B21 hideout props (docs/HUB_SPEC.md H2, H24): the couch and the records wall.
Same kit and rules as the other props (prop.py, prop_facility.py): isometric boxes seen from
SE/above, light from the upper left, 1-px night outline, at most 16 colours, no signal colours (A4).
A worn-out hideout: warm leather and pink neon, a wall screen with blue/green rows of numbers.
Run from the repo root:
    python3 -m tools.art.prop_hub"""
from tools.pixgen.draw import Canvas
from tools.pixgen.palette import P as N
from tools.pixgen import sheet
from tools.art.prop_kit import Box
from tools.art.prop import edge

GROUP = "prop"


# ------------------------------------------------------------------ couch (64x32, 1 frame)
def couch():
    c = Canvas(64, 32)
    seat = Box(36, 30, 14, 5, 6)                         # the seat, long along the left face

    def seat_left(U, V):
        if V >= 4.5: return N["pink1"] if int(U) % 9 else N["pink0"]   # cushion seams
        return N["warm1"]
    seat.paint(c, "left", seat_left)
    seat.paint(c, "right", lambda U, V: N["warm0"])
    seat.paint(c, "top", lambda S, T: N["pink2"] if T < 3.2 else N["pink1"])
    back = Box(46, 22, 14, 2, 8)                          # the backrest behind the seat
    back.paint(c, "left", lambda U, V: N["pink1"] if V < 6.5 else N["pink2"])
    back.paint(c, "right", lambda U, V: N["warm0"])
    back.paint(c, "top", lambda S, T: N["pink3"] if S < 0.8 else N["pink2"])
    arm = Box(38, 30, 2, 5, 9)                            # the front armrest
    arm.paint(c, "left", lambda U, V: N["warm1"] if V < 7.5 else N["pink2"])
    arm.paint(c, "right", lambda U, V: N["warm0"])
    arm.paint(c, "top", lambda S, T: N["pink3"])
    c.rect(20, 17, 3, 2, N["blue1"])                      # a forgotten data stick on the seat
    c.outline()
    return c


# ------------------------------------------------------------------ records wall (32x64, 2 frames)
def records(frame):
    c = Canvas(32, 64)
    body = Box(13, 63, 3, 7, 50)                          # a tall flat screen, front = right face

    def screen(U, V):
        if edge(U, V, 14, 50, 1.2): return N["metal2"]
        if V < 6: return N["night2"]                      # the stand
        row = int(50 - V) // 4                           # rows of records, top down
        u = int(U) - 2
        if row == 1: return N["pink2"] if u < 8 else N["night1"]          # title bar
        if int(50 - V) % 4 == 0: return N["night1"]
        lit = (row * 5 + u * 3 + frame * 2) % 7 != 0
        if row % 2 and u < 9 and lit: return N["green1"]
        if u < 6 + (row * 3) % 4 and lit: return N["blue2"]
        return N["blue0"]
    body.paint(c, "right", screen)
    body.paint(c, "left", lambda U, V: N["night3"] if not edge(U, V, 6, 50, 1.0) else N["metal1"])
    body.paint(c, "top", lambda S, T: N["metal3"])
    c.rect(26, 54 - frame, 1, 2, N["green1"] if frame == 0 else N["green0"])   # status lamp
    c.outline()
    return c


def build():
    return {
        "prop_hub_couch": couch().a,
        "prop_hub_records": sheet.strip([records(0), records(1)]),
    }


def main():
    out = build()
    for name, img in out.items():
        sheet.save(GROUP, name, img, max_colors=16)
    sheet.preview("prop_hub", [[out["prop_hub_couch"], out["prop_hub_records"]]], scale=3)
    return out


if __name__ == "__main__":
    main()
