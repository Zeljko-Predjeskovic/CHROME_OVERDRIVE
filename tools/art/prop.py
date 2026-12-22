"""Prop group (docs/ASSETS.md 5.5): props as isometric billboards, NPCs (idle, S), neon signs.
Run from the repo root: python3 -m tools.art.prop"""
import math
import numpy as np
from tools.pixgen.draw import Canvas
from tools.pixgen.palette import P
from tools.pixgen import sheet
from tools.art.prop_kit import (Box, cylinder, Tubes, glyph_ra, glyph_bar, glyph_me, glyph_n,
                                glyph_k1, glyph_k2, glyph_k3, letter, rivet)

GROUP = "prop"
N = P  # short alias


def edge(U, V, L, H, w=1.0):
    return U < w or U >= L - w or V < w or V >= H - w


# ------------------------------------------------------------------ crates, barrel, dumpster
def crate_metal():
    c = Canvas(32, 32)
    b = Box(16, 31, 7, 7, 13)

    def left(U, V):
        if edge(U, V, 14, 13, 1.5): return N["metal2"]
        if (2.5 <= U < 3.5 or 10.5 <= U < 11.5) and 2.5 <= V < 10.5: return N["night4"]
        if 5 <= V < 7 and 4 <= U < 10: return N["gang0"]
        return N["metal1"]

    def right(U, V):
        if U >= 12.5: return N["pink1"]                       # neon rim light on the far edge
        if edge(U, V, 14, 13, 1.5): return N["night4"]
        if 5 <= U < 9 and 5 <= V < 8: return N["metal2"] if V >= 7 else N["metal0"]
        if (V < 2.5 or V >= 10.5) or (2.5 <= U < 3.5 or 10.5 <= U < 11.5): return N["night3"]
        return N["night3"] if (int(V) % 3 == 0) else N["metal0"]

    def top(S, T):
        if S < 0.8 or T < 0.8: return N["metal4"]
        if S >= 6.2 or T >= 6.2: return N["metal2"]
        if 3.2 <= S < 3.9: return N["metal1"]
        return N["metal3"]
    b.paint(c, "left", left); b.paint(c, "right", right); b.paint(c, "top", top)
    rivet(c, 4, 22, N["metal3"], N["night3"]); rivet(c, 13, 27, N["metal3"], N["night3"])
    c.outline()
    return c


def crate_wood():
    c = Canvas(32, 32)
    b = Box(16, 31, 7, 7, 13)

    def plank(U, V, L, base, dark, light):
        if edge(U, V, L, 13, 1.5): return light
        if abs((U - V * 1.0) - 0) < 0.8 or abs((U + V) - L) < 0.8: return light   # X brace
        if int(V) % 4 == 2: return dark
        return base

    b.paint(c, "left", lambda U, V: plank(U, V, 14, N["warm1"], N["warm0"], N["warm2"]))
    b.paint(c, "right", lambda U, V: N["pink1"] if U >= 12.5 else plank(U, V, 14, N["warm0"], N["night2"], N["warm1"]))

    def top(S, T):
        if S < 0.8 or T < 0.8: return N["warm3"]
        if int(T * 2) % 3 == 2: return N["warm1"]
        return N["warm2"]
    b.paint(c, "top", top)
    c.outline()
    return c


def barrel():
    c = Canvas(32, 32)
    cylinder(c, 16, 26, 9, 20, [N["night3"], N["accent0"], N["accent1"], N["warm2"]],
             top_ramp=[N["night2"], N["accent0"], N["accent0"]], ry=4)
    for yy in (12, 19):                      # ribs
        for x in range(8, 25):
            dy = int(round(4 * math.sqrt(max(0, 1 - ((x - 16) / 9.0) ** 2))))
            c.px(x, yy + dy, N["night2"] if x > 20 else N["warm1"])
            c.px(x, yy + dy + 1, N["accent0"] if x < 21 else N["night3"])
    c.ellipse(16, 6, 6, 2, N["night1"])      # lid recess
    c.rect(11, 5, 3, 1, N["metal1"])          # bung
    for y in range(9, 30):                    # rust streak
        if y % 5 != 0:
            c.px(19, y, N["warm1"])
    for x in range(22, 25):                   # pink rim light on the right
        for y in range(8, 29):
            if c.get(x, y)[3] and (c.get(x + 1, y)[3] == 0):
                c.px(x, y, N["pink1"])
    c.outline()
    return c


def dumpster():
    c = Canvas(64, 32)
    b = Box(38, 30, 13, 6, 11)

    def left(U, V):
        if V < 1.5: return N["night2"]                           # bottom rail
        if V >= 9.5: return N["green1"] if U < 1.5 else N["metal0"]   # rim
        if int(U) % 6 == 0: return N["night3"]                    # ribs
        if 8 <= U < 18 and 4 <= V < 6: return N["gang0"] if int(U) % 3 else N["green0"]   # stencil
        return N["green0"]

    def right(U, V):
        if U >= 10.5: return N["pink1"]
        if V >= 9.5: return N["night4"]
        return N["night3"] if int(U) % 6 else N["night2"]

    def top(S, T):                            # lid, half open seam, highlight on the front edges
        if S < 0.8 or T < 0.8: return N["metal2"]
        if 6.2 <= S < 7: return N["night2"]
        return N["metal0"] if T < 3 else N["night4"]
    b.paint(c, "left", left); b.paint(c, "right", right); b.paint(c, "top", top)
    for wx in (16, 34, 46):                                     # wheels under the bottom edge
        U = abs(38 - wx - 1)
        wy = int(30 - U / 2.0)
        c.rect(wx, wy - 1, 3, 2, N["night1"]); c.rect(wx, wy - 1, 3, 1, N["metal1"])
    # a trash bag on the lid
    c.ellipse(27, 7, 5, 3, N["night3"]); c.ellipse(26, 6, 3, 1.5, N["metal0"])
    c.outline()
    return c


# ------------------------------------------------------------------ vending, ac, pillar, lamp
def vending():
    c = Canvas(32, 64)
    b = Box(19, 63, 9, 6, 46)

    def front(U, V):                          # left face = the machine front
        if edge(U, V, 18, 46, 1.2): return N["metal2"]
        if 31 <= V < 43 and 2 <= U < 16:      # lit display window with drink rows
            if int(V) % 4 == 2: return N["night2"]
            col = int(U - 2) // 3
            if int(U - 2) % 3 == 2: return N["night1"]
            return [N["pink2"], N["blue2"], N["pink3"], N["metal3"], N["pink2"]][col % 5]
        if 25 <= V < 29 and 3 <= U < 11: return N["blue2"] if V >= 27 else N["blue1"]   # price screen
        if 25 <= V < 29 and 12 <= U < 15: return N["night0"]                            # coin slot
        if 5 <= V < 9 and 3 <= U < 15: return N["night0"] if V < 8 else N["metal0"]   # tray
        if 15 <= V < 22 and 3 <= U < 15: return N["pink1"] if int(V) % 2 else N["pink0"]  # logo panel
        return N["metal1"]

    def side(U, V):
        if U >= 10.8: return N["pink1"]
        if edge(U, V, 12, 46, 1.2): return N["night4"]
        if 22 <= V < 34 and 3 <= U < 9: return N["blue1"] if int(V) % 3 else N["night2"]  # sticker
        return N["night3"]

    def top(S, T):
        if S < 0.8 or T < 0.8: return N["metal4"]
        return N["metal3"]
    b.paint(c, "left", front); b.paint(c, "right", side); b.paint(c, "top", top)
    c.outline()
    return c


def ac_unit():
    c = Canvas(32, 32)
    b = Box(21, 31, 10, 5, 14)
    def front(U, V):
        if edge(U, V, 20, 14, 1.2): return N["metal3"]
        d = math.hypot(U - 10, (V - 7) * 1.2)
        if d < 5.5:                           # fan grille
            if d < 1.4: return N["metal2"]
            ang = math.atan2(V - 7, U - 10)
            if int((ang + math.pi) / (math.pi / 3)) % 2: return N["night2"]
            return N["night4"] if d < 4.5 else N["night3"]
        if U >= 16 and int(V) % 2 == 0: return N["metal1"]
        return N["metal2"]

    def side(U, V):
        if U >= 8.8: return N["pink1"]
        if int(V) % 3 == 0: return N["night3"]
        return N["metal0"]

    def top(S, T):
        return N["metal4"] if (S < 0.8 or T < 0.8) else N["metal3"]
    b.paint(c, "left", front); b.paint(c, "right", side); b.paint(c, "top", top)
    # wall bracket feet and a pipe running down
    c.rect(26, 10, 2, 20, N["metal1"]); c.rect(26, 10, 1, 20, N["metal2"])
    c.outline()
    return c


def pillar():
    c = Canvas(32, 64)
    base = Box(16, 63, 7, 7, 6)
    shaft = Box(16, 57, 6, 6, 37)
    cap = Box(16, 21, 7, 7, 6)

    def stripes(U, V, light, dark):
        return light if int(U // 2) % 2 == 0 else dark
    base.paint(c, "left", lambda U, V: N["metal3"] if V >= 5 else stripes(U, V, N["gang0"], N["night2"]))
    base.paint(c, "right", lambda U, V: N["night4"] if V >= 5 else stripes(U, V, N["warm1"], N["night1"]))
    base.paint(c, "top", lambda S, T: N["metal2"])

    def left(U, V):
        if int(V) % 10 == 9: return N["metal0"]                  # concrete pour lines
        if 18 <= V < 20 and 1 <= U < 11: return N["pink2"] if V >= 19 else N["pink3"]   # neon strip
        if U < 1.5: return N["metal3"]
        if (int(U * 3 + V * 7) % 23) == 0: return N["metal0"]    # pits
        return N["metal1"]

    def right(U, V):
        if U >= 10.5: return N["pink1"]
        if int(V) % 10 == 9: return N["night2"]
        if 24 <= V < 32 and 3 <= U < 8: return N["night2"] if not (25 <= V < 31 and 4 <= U < 7) else N["night4"]
        return N["night3"]
    shaft.paint(c, "left", left); shaft.paint(c, "right", right)
    cap.paint(c, "left", lambda U, V: N["metal3"] if V >= 4 else N["metal2"])
    cap.paint(c, "right", lambda U, V: N["night4"])
    cap.paint(c, "top", lambda S, T: N["metal4"] if (S < 0.8 or T < 0.8) else N["metal3"])
    for y in range(23, 50):                   # cable down the right face
        c.px(25 if y < 36 else 26, y, N["night1"])
    c.outline()
    return c


def streetlamp():
    c = Canvas(16, 64)
    c.rect(3, 58, 7, 5, N["night3"]); c.rect(3, 58, 7, 1, N["metal1"]); c.rect(4, 57, 5, 1, N["metal0"])
    c.rect(5, 8, 3, 49, N["metal0"]); c.rect(5, 8, 1, 49, N["metal2"]); c.rect(7, 8, 1, 49, N["night3"])
    c.rect(6, 5, 6, 2, N["metal1"]); c.rect(6, 5, 6, 1, N["metal2"])      # arm
    c.rect(9, 7, 6, 3, N["night3"]); c.rect(9, 7, 6, 1, N["metal1"])      # head
    c.rect(10, 10, 4, 1, N["pink3"]); c.rect(9, 11, 6, 1, N["pink2"])     # lit lens
    c.rect(5, 30, 3, 6, N["night4"]); c.rect(5, 31, 3, 1, N["pink1"])     # small ad plate
    c.outline()
    return c


def lantern(frame):
    c = Canvas(16, 32)
    c.rect(7, 0, 2, 6, N["night3"])
    c.rect(5, 6, 6, 2, N["night2"]); c.rect(5, 6, 6, 1, N["night4"])
    body = [N["accent0"], N["accent1"], N["warm2"], N["warm3"]] if frame == 0 else \
           [N["accent0"], N["accent1"], N["accent1"], N["warm2"]]
    c.ellipse(8, 16, 6.5, 8.5, body[1])
    c.ellipse(7, 15, 4.5, 6.5, body[2])
    c.ellipse(7, 15, 2.5, 4, body[3])
    for x in range(1, 16):                    # dark right side
        for y in range(8, 26):
            if c.get(x, y)[3] and x >= 12:
                c.px(x, y, body[0])
    for y in (11, 15, 19, 23 - 1):            # ribs
        for x in range(2, 15):
            if c.get(x, y)[3] and c.get(x, y)[:3] != tuple(N["night2"]):
                c.px(x, y, N["accent0"])
    c.rect(5, 24, 6, 2, N["night2"]); c.rect(5, 24, 6, 1, N["night4"])
    c.rect(7, 26, 2, 4 if frame == 0 else 5, N["accent1"])                # tassel sways
    c.outline()
    return c


# ------------------------------------------------------------------ ramen stall
def ramen_stall():
    c = Canvas(128, 64)
    # back wall (inside the stall), warm light
    c.rect(14, 18, 96, 26, N["warm0"])
    c.rect(14, 36, 96, 8, N["warm1"])                  # light from the cooking line
    c.rect(14, 18, 96, 2, N["night1"])
    for mx in (20, 36, 84, 100):                       # menu boards
        c.rect(mx, 21, 8, 3, N["night1"]); c.rect(mx + 1, 22, 2, 1, N["warm3"]); c.rect(mx + 4, 22, 3, 1, N["warm3"])
    # cook behind the counter
    c.rect(64, 30, 10, 14, N["night2"]); c.rect(64, 30, 2, 14, N["night3"])
    c.ellipse(69, 26, 3.5, 4, N["night2"]); c.rect(65, 22, 8, 2, N["metal3"])   # head + headband
    for x in range(18, 106, 12):              # shelves with bowls
        c.rect(x, 26, 8, 1, N["warm1"])
        c.rect(x + 1, 24, 3, 2, N["warm3"]); c.rect(x + 5, 24, 2, 2, N["metal3"])
    c.rect(20, 30, 84, 1, N["warm1"])
    c.rect(40, 32, 22, 8, N["warm2"]); c.rect(40, 32, 22, 1, N["warm3"])   # pass-through window
    c.rect(43, 34, 4, 3, N["night1"]); c.rect(50, 34, 4, 3, N["night1"])
    # steam
    for sx in (30, 74, 88):
        for i, y in enumerate(range(31, 40)):
            c.px(sx + (1 if (i // 2) % 2 else 0), y, N["metal3"])
    # posts
    for x in (12, 112):
        c.rect(x, 10, 4, 46, N["warm0"]); c.rect(x, 10, 1, 46, N["warm1"])
    # counter (front face + top strip + side)
    c.rect(10, 44, 104, 4, N["warm2"]); c.rect(10, 44, 104, 1, N["warm3"])
    for bx in (22, 40, 58, 86, 100):                   # bowls on the counter
        c.rect(bx, 42, 6, 2, N["metal3"]); c.rect(bx + 1, 41, 4, 1, N["warm3"])
    c.poly([(114, 44), (122, 40), (122, 44), (114, 48)], N["warm1"])
    c.rect(10, 48, 104, 14, N["warm1"])
    for x in range(10, 114, 8):
        c.rect(x, 48, 1, 14, N["warm0"])
    c.rect(10, 48, 104, 1, N["pink2"])                 # neon strip under the counter edge
    c.poly([(114, 48), (122, 44), (122, 58), (114, 62)], N["warm0"])
    c.rect(10, 60, 104, 2, N["night2"])
    # noren curtain with decorative glyph marks
    for i, x in enumerate(range(14, 110, 16)):
        c.rect(x, 14, 15, 8, N["night3"]); c.rect(x, 14, 15, 1, N["night4"])
        c.rect(x + 6, 16, 3, 3, N["accent1"])
        c.rect(x + 14, 14, 1, 8, N["night1"])
    # roof: red slanted awning with stripes, dark eave
    c.poly([(2, 14), (126, 14), (118, 2), (10, 2)], N["accent1"])
    for x in range(4, 126, 10):
        c.poly([(x, 14), (x + 5, 14), (x + 4, 2), (x + 1, 2)], N["accent0"])
    c.rect(10, 2, 108, 1, N["warm2"])
    c.rect(2, 13, 124, 2, N["night1"])
    # lanterns at the roof corners
    for lx in (6, 118):
        c.rect(lx + 1, 15, 1, 3, N["night3"])
        c.ellipse(lx + 1.5, 23, 4.5, 5.5, N["accent1"])
        c.ellipse(lx + 1, 22, 2.5, 3.5, N["warm3"])
        c.rect(lx - 1, 21, 6, 1, N["accent0"])
    # small neon sign on the roof
    t = Tubes(128, 64)
    t.poly([(48, 6), (80, 6)], "pink"); t.poly([(48, 9), (80, 9)], "pink")
    housing = np.zeros((64, 128), dtype=bool); housing[4:12, 44:85] = True
    c.rect(44, 4, 41, 8, N["night1"])
    t.render(c, True, housing)
    # stools
    for sx in (24, 46, 68, 90):
        c.rect(sx + 2, 56, 2, 7, N["metal1"]); c.rect(sx + 2, 56, 1, 7, N["metal2"])
        c.ellipse(sx + 3, 55, 4.5, 1.6, N["accent1"]); c.rect(sx, 54, 6, 1, N["warm2"])
        c.rect(sx, 62, 6, 1, N["night3"])
    c.outline()
    return c


# ------------------------------------------------------------------ shop props
def merchant_stand():
    c = Canvas(64, 64)
    # back board with weapons
    c.poly([(8, 46), (8, 14), (44, 2), (44, 34)], N["night2"])
    for i in range(6):
        y0 = 18 + i * 5
        c.line(10, y0 - 1 + 0, 42, y0 - 11 - 0, N["night3"])
    for k, (gx, gy) in enumerate([(14, 22), (26, 18), (34, 14), (14, 32), (28, 28)]):
        col = N["metal3"] if k % 2 else N["metal2"]
        c.rect(gx, gy, 9, 2, col); c.rect(gx, gy, 9, 1, N["metal4"] if k % 2 else N["metal3"])
        c.rect(gx + 1, gy + 2, 2, 3, N["metal1"]); c.rect(gx + 5, gy + 2, 1, 2, N["metal1"])
    c.line(10, 12, 42, 1, N["pink2"])         # neon strip on top of the board
    c.line(10, 13, 42, 2, N["pink1"])
    # counter
    b = Box(30, 63, 15, 8, 14)
    def left(U, V):
        if V >= 12: return N["gang1"]
        if int(U) % 6 == 0: return N["warm0"]
        return N["warm1"]
    def right(U, V):
        if U >= 14.5: return N["pink1"]
        return N["night2"] if int(U) % 6 == 0 else N["warm0"]
    def top(S, T):
        if S < 0.8 or T < 0.8: return N["metal3"]
        if 3 <= S < 11 and 2 <= T < 6: return N["night1"]        # mat with items
        return N["metal2"]
    b.paint(c, "left", left); b.paint(c, "right", right); b.paint(c, "top", top)
    c.rect(17, 35, 8, 2, N["metal3"]); c.rect(17, 35, 8, 1, N["metal4"]); c.rect(18, 37, 2, 2, N["metal2"])   # pistol
    c.rect(26, 38, 4, 2, N["gang1"]); c.rect(26, 38, 4, 1, N["warm3"])                                         # ammo box
    # awning
    c.poly([(2, 12), (46, -2), (58, 4), (14, 18)], N["gang0"])
    for k in range(4):
        x = 6 + k * 11
        c.poly([(x, 12 - k * 3.5 + 0), (x + 5, 10 - k * 3.5), (x + 11, 13.5 - k * 3.5), (x + 6, 15.5 - k * 3.5)], N["gang1"])
    c.line(14, 18, 58, 4, N["warm0"])
    c.rect(56, 5, 2, 44, N["warm0"]) ; c.rect(56, 5, 1, 44, N["warm1"])     # pole
    c.outline()
    return c


def cyberdoc_chair():
    c = Canvas(64, 64)
    # floor plate
    b = Box(30, 63, 12, 10, 2)
    b.solid(c, N["metal2"], N["metal1"], N["night3"])
    # pedestal
    c.rect(26, 44, 7, 15, N["metal1"]); c.rect(26, 44, 2, 15, N["metal3"]); c.rect(31, 44, 2, 15, N["night3"])
    # seat (iso slab) and leg rest
    seat = Box(30, 46, 9, 6, 4)
    seat.paint(c, "left", lambda U, V: N["blue1"] if V >= 2 else N["blue0"])
    seat.paint(c, "right", lambda U, V: N["blue0"])
    seat.paint(c, "top", lambda S, T: N["blue2"] if S < 1 else N["blue1"])
    c.poly([(12, 46), (16, 40), (20, 41), (17, 48)], N["blue1"]); c.line(12, 46, 16, 40, N["blue2"])
    # reclined backrest + headrest
    c.poly([(36, 40), (48, 18), (54, 21), (43, 43)], N["blue1"])
    c.line(37, 39, 48, 19, N["blue2"]); c.line(43, 43, 54, 22, N["blue0"])
    c.ellipse(52, 16, 4, 3, N["blue1"]); c.ellipse(51, 15, 2, 1.5, N["blue2"])
    # armrest
    c.rect(22, 38, 12, 2, N["metal2"]); c.rect(22, 38, 12, 1, N["metal3"])
    # surgical arm with lamp and screen
    c.rect(8, 6, 2, 52, N["metal1"]); c.rect(8, 6, 1, 52, N["metal3"])
    c.line(9, 8, 30, 4, N["metal2"]); c.line(9, 9, 30, 5, N["metal0"])
    c.line(30, 5, 36, 12, N["metal1"])
    c.ellipse(37, 14, 4, 2, N["night3"]); c.rect(34, 15, 7, 1, N["blue2"])
    c.rect(2, 22, 10, 8, N["night2"]); c.rect(3, 23, 8, 6, N["blue0"])          # monitor
    c.line(4, 26, 6, 24, N["blue2"]); c.line(6, 24, 7, 27, N["blue2"]); c.line(7, 27, 9, 25, N["blue2"])
    c.rect(4, 58, 10, 3, N["night3"]); c.rect(4, 58, 10, 1, N["metal1"])       # pole foot
    c.outline()
    return c


def blackmarket_crate():
    c = Canvas(64, 32)
    b = Box(38, 30, 13, 6, 10)
    def left(U, V):
        if edge(U, V, 26, 10, 1.2): return N["metal1"]
        if 2 <= U < 4 or 22 <= U < 24: return N["metal0"]          # corner straps
        if 7 <= U < 19 and 4 <= V < 6: return N["metal3"] if int(U) % 3 else N["green0"]   # stencil
        return N["green0"]
    def right(U, V):
        if U >= 10.5: return N["pink1"]
        return N["night3"] if not edge(U, V, 12, 10, 1.2) else N["night4"]
    def top(S, T):                            # open: dark inside with glowing goods
        if S < 0.8 or T < 0.8 or S >= 12.2 or T >= 5.2: return N["metal1"]
        if 1.6 <= T < 2.4 and 2 <= S < 11: return N["pink3"] if S < 4 else N["pink2"]
        if 3.4 <= T < 4.2 and 3 <= S < 11: return N["blue2"] if S < 5 else N["blue1"]
        return N["night1"]
    b.paint(c, "left", left); b.paint(c, "right", right); b.paint(c, "top", top)
    # (open crate, goods glow pink and blue)
    c.outline()
    return c


# ------------------------------------------------------------------ neon signs
def sign_housing(w, h, x0, y0, x1, y1, hang=True, frame=True):
    c = Canvas(w, h)
    c.rect(x0, y0, x1 - x0, y1 - y0, N["metal0"])
    c.rect(x0 + 1, y0 + 1, x1 - x0 - 2, y1 - y0 - 2, N["night1"])
    c.rect(x0, y0, x1 - x0, 1, N["metal2"])
    c.rect(x0, y1 - 1, x1 - x0, 1, N["night3"])
    for x in (x0 + 2, x1 - 3):
        c.px(x, y0 + 2, N["metal1"]); c.px(x, y1 - 3, N["metal1"])
    if hang:
        for x in (x0 + 6, x1 - 7):
            c.rect(x, 0, 1, y0, N["night3"])
    housing = np.zeros((h, w), dtype=bool); housing[y0 + 1:y1 - 1, x0 + 1:x1 - 1] = True
    return c, housing


def neon(build):
    """build() -> (canvas, housing, tubes). Returns (on, off) canvases, both outlined."""
    res = []
    for on in (True, False):
        c, housing, t = build()
        t.render(c, on, housing)
        c.outline()
        res.append(c)
    return res


def sign_a():
    def b():
        c, hs = sign_housing(64, 32, 0, 4, 64, 31)
        t = Tubes(64, 32)
        t.poly([(4, 17), (17, 17)], "pink")                          # bowl rim
        t.poly([(5, 18), (7, 22), (10, 24), (13, 24), (16, 22), (16, 18)], "pink")
        t.poly([(8, 15), (7, 13), (8, 11), (7, 9)], "pink")          # steam
        t.poly([(13, 15), (12, 13), (13, 11), (12, 9)], "pink")
        x = 22
        for g in (glyph_ra, glyph_bar, glyph_me, glyph_n):
            g(t, x, 11, "pink"); x += 10
        return c, hs, t
    return neon(b)


def sign_b():
    def b():
        c, hs = sign_housing(64, 128, 18, 2, 46, 126, hang=False)
        for y in (10, 112):                                          # wall brackets
            c.rect(8, y, 10, 3, N["metal1"]); c.rect(8, y, 10, 1, N["metal2"]); c.rect(8, y - 4, 2, 11, N["night3"])
        t = Tubes(64, 128)
        t.poly([(21, 5), (42, 5), (42, 122), (21, 122), (21, 5)], "blue")   # border tube
        glyph_k1(t, 23, 12, "blue")
        glyph_k2(t, 23, 40, "blue")
        # wrench
        t.arc(36, 74, 5, 200, 520, "blue")
        t.poly([(33, 78), (25, 94), (28, 96), (36, 80)], "blue")
        t.poly([(24, 104), (39, 104)], "blue"); t.poly([(24, 110), (39, 110)], "blue")
        t.poly([(24, 116), (32, 116)], "blue")
        return c, hs, t
    return neon(b)


def sign_c():
    def b():
        c, hs = sign_housing(64, 64, 2, 6, 62, 63)
        t = Tubes(64, 64)
        t.arc(32, 28, 13, 160, 380, "pink")                            # cranium
        t.poly([(20, 33), (22, 38), (26, 40), (26, 46), (38, 46), (38, 40), (42, 38), (44, 33)], "pink")
        t.arc(26, 29, 3, 0, 360, "pink"); t.arc(38, 29, 3, 0, 360, "pink")
        t.poly([(31, 37), (32, 34), (33, 37)], "pink")
        for x in (29, 35):
            t.poly([(x, 42), (x, 46)], "pink")
        t.poly([(10, 47), (54, 57)], "pink"); t.poly([(54, 47), (10, 57)], "pink")   # crossbones
        return c, hs, t
    return neon(b)


def sign_d():
    def b():
        c, hs = sign_housing(64, 32, 0, 4, 64, 31)
        t = Tubes(64, 32)
        t.poly([(5, 14), (36, 14), (36, 8), (56, 17), (36, 26), (36, 20), (5, 20), (5, 14)], "blue")
        for x in (11, 19, 27):
            t.poly([(x, 17), (x + 3, 17)], "pink")
        return c, hs, t
    return neon(b)


def sign_e():
    def b():
        c, hs = sign_housing(64, 64, 4, 6, 60, 62)
        t = Tubes(64, 64)
        t.poly([(8, 10), (55, 10), (55, 57), (8, 57), (8, 10)], "pink")
        glyph_k3(t, 20, 21, "pink")
        return c, hs, t
    return neon(b)


def sign_f():
    def b():
        c, hs = sign_housing(64, 32, 0, 4, 64, 31)
        t = Tubes(64, 32)
        t.poly([(4, 9), (16, 9), (10, 16), (4, 9)], "pink")          # glass
        t.poly([(10, 16), (10, 23)], "pink"); t.poly([(6, 24), (14, 24)], "pink")
        x = 23
        for ch in "BAR":
            letter(t, ch, x, 10, "blue"); x += 13
        return c, hs, t
    return neon(b)


from tools.art.prop_npc import npc  # noqa: E402


# ------------------------------------------------------------------ main
def main():
    out = {}
    out["prop_crate_a"] = crate_metal()
    out["prop_crate_b"] = crate_wood()
    out["prop_barrel"] = barrel()
    out["prop_dumpster"] = dumpster()
    out["prop_vending"] = vending()
    out["prop_ramen_stall"] = ramen_stall()
    out["prop_lantern"] = sheet.strip([lantern(0), lantern(1)])
    out["prop_streetlamp"] = streetlamp()
    out["prop_ac_unit"] = ac_unit()
    out["prop_pillar"] = pillar()
    out["prop_merchant_stand"] = merchant_stand()
    out["prop_cyberdoc_chair"] = cyberdoc_chair()
    out["prop_blackmarket_crate"] = blackmarket_crate()
    for k in ("merchant", "cyberdoc", "fixer"):
        out["npc_%s_s" % k] = sheet.strip([npc(k, f) for f in range(4)])
    for name, fn in zip("abcdef", (sign_a, sign_b, sign_c, sign_d, sign_e, sign_f)):
        on, off = fn()
        out["neon_sign_" + name] = on
        out["neon_sign_%s_off" % name] = off
    get = lambda n: out[n].a if hasattr(out[n], "a") else out[n]
    rows = [
        [get(n) for n in ("prop_crate_a", "prop_crate_b", "prop_barrel", "prop_ac_unit", "prop_lantern",
                          "prop_streetlamp", "prop_vending", "prop_pillar", "prop_dumpster", "prop_blackmarket_crate")],
        [get(n) for n in ("prop_ramen_stall", "prop_merchant_stand", "prop_cyberdoc_chair")],
        [get(n) for n in ("npc_merchant_s", "npc_cyberdoc_s", "npc_fixer_s")],
        [get("neon_sign_" + n) for n in "abcdef"],
        [get("neon_sign_%s_off" % n) for n in "abcdef"],
    ]
    sheet.preview(GROUP, rows, scale=3)
    for name, img in out.items():
        sheet.save(GROUP, name, img, max_colors=16)
    return out


if __name__ == "__main__":
    main()
