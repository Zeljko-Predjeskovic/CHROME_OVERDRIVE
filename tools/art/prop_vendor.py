"""B21 vendor props (docs/PROGRESSION_SPEC.md R94): the weapon dealer's rack, an isometric billboard like the
other props (one view from the game camera, SE). The clinic and the black market reuse
prop_cyberdoc_chair and prop_blackmarket_crate. Run from the repo root: python3 -m tools.art.prop_vendor"""
from tools.pixgen.draw import Canvas
from tools.pixgen.palette import P
from tools.pixgen import sheet
from tools.art.prop_kit import Box

GROUP = "prop"
N = P


def weapon_rack():
    c = Canvas(64, 64)
    b = Box(40, 62, 14, 5, 44)          # a tall cabinet; the left face looks at the camera

    def left(U, V):                      # pegboard in a metal frame
        if U < 1.5 or U >= 26.5 or V < 2 or V >= 42: return N["metal2"]
        if V < 6: return N["metal1"]                                  # drawer
        return N["night3"] if (int(U) % 3 == 1 and int(V) % 3 == 1) else N["night1"]

    def right(U, V):
        if U >= 8.5: return N["pink1"]                               # neon rim on the far edge
        return N["night4"] if V < 2 or V >= 42 else N["night3"]

    def top(S, T):
        if 1.0 <= T < 2.6 and S < 13: return N["blue2"]              # neon strip
        return N["metal3"] if S < 0.8 or T < 0.8 else N["metal2"]
    b.paint(c, "left", left); b.paint(c, "right", right); b.paint(c, "top", top)

    def at(U, V):                        # a point on the left face in screen pixels
        x, y = b.L(U, V)
        return int(x), int(y)

    def stroke(u0, v0, u1, v1, col, width=1):
        x0, y0 = at(u0, v0); x1, y1 = at(u1, v1)
        c.line(x0, y0, x1, y1, col, width)

    # rows on the pegboard, top to bottom: katana, shotgun, pistol and hammer
    stroke(3, 36, 19, 36, N["metal4"]); stroke(3, 35, 19, 35, N["metal2"])          # katana blade
    stroke(19, 38, 19, 33, N["accent0"]); stroke(20, 36, 25, 36, N["gang0"], 2)     # guard, wrapped grip
    stroke(3, 27, 17, 27, N["metal4"]); stroke(3, 26, 17, 26, N["metal1"])          # shotgun barrel
    stroke(17, 27, 25, 24, N["warm1"], 2); stroke(11, 25, 11, 23, N["night4"])      # stock, trigger
    stroke(3, 18, 9, 18, N["metal4"]); stroke(3, 17, 9, 17, N["metal3"])            # pistol
    stroke(8, 17, 9, 13, N["warm1"], 2)
    stroke(14, 15, 25, 15, N["warm1"])                                               # hammer haft
    x, y = at(14, 15); c.rect(x - 2, y - 3, 4, 7, N["metal3"]); c.rect(x - 2, y - 3, 1, 7, N["metal4"])
    # ammo boxes on the drawer
    x, y = at(20, 5); c.rect(x - 2, y - 3, 5, 3, N["gang1"]); c.rect(x - 2, y - 3, 5, 1, N["warm3"])
    c.outline()
    return c


def build():
    return {"prop_weapon_rack": weapon_rack().a}


def main():
    out = build()
    for name, img in out.items():
        sheet.save(GROUP, name, img, max_colors=16)
    sheet.preview("prop_vendor", [[out["prop_weapon_rack"]]], scale=3)
    return out


if __name__ == "__main__":
    main()
