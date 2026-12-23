"""B20 stealth facility props and the hostage (docs/STEALTH_SPEC.md asset list, docs/ASSETS.md A29/A30).
Same kit and rules as the street props (prop.py): isometric boxes seen from SE/above, light from the
upper left, 1-px night outline, at most 16 colours, no signal colours (A4). Corporate interior: cool
metal and night tones, blue screens, green for code text, accent red / green for lock lamps.
State props: frame 0 = shut / locked, frame 1 = open. Run from the repo root:
    python3 -m tools.art.prop_facility"""
import math
from tools.pixgen.draw import Canvas
from tools.pixgen.palette import P as N
from tools.pixgen import sheet
from tools.art.prop_kit import Box, rivet
from tools.art.prop import edge

GROUP = "prop"
CLEAR = (0, 0, 0, 0)


# ------------------------------------------------------------------ terminal (4 frames: screen flicker)
def terminal(frame):
    c = Canvas(32, 64)
    body = Box(17, 63, 6, 5, 30)

    def left(U, V):
        if edge(U, V, 12, 30, 1.2): return N["metal2"]
        if 18 <= V < 22 and 3 <= U < 9: return N["night1"] if V < 21 else N["metal1"]   # keyboard slot
        if 6 <= V < 9 and 2 <= U < 10: return N["blue1"] if frame % 2 == 0 else N["blue0"]  # status strip
        return N["metal1"]
    body.paint(c, "left", left)
    body.paint(c, "right", lambda U, V: N["night4"] if not edge(U, V, 10, 30, 1.2) else N["night3"])
    body.paint(c, "top", lambda S, T: N["metal3"] if (S < 0.8 or T < 0.8) else N["metal2"])
    head = Box(17, 33, 7, 5, 22)
    scroll = frame % 4

    def screen(U, V):
        if edge(U, V, 14, 22, 1.5): return N["metal2"] if V > 1.5 else N["metal0"]
        u, v = int(U) - 2, int(21 - V) - 2          # screen pixel, top down
        if frame == 2 and v % 3 == 1: return N["blue1"]       # flicker: a bright scan band
        row = (v + scroll) % 4
        if row == 1 and (u * 7 + v * 3 + scroll) % 5 != 0 and u < 8 + (v * 5) % 3: return N["green1"]
        if row == 3 and u < 4: return N["green0"]
        return N["blue0"] if v % 2 else N["night1"]
    head.paint(c, "left", screen)
    head.paint(c, "right", lambda U, V: N["night3"] if U < 8.5 else N["blue0"])
    head.paint(c, "top", lambda S, T: N["metal3"] if (S < 0.8 or T < 0.8) else N["metal2"])
    c.rect(20, 37, 1, 2, N["green1"] if frame != 3 else N["green0"])     # power lamp on the side
    c.outline()
    return c


# ------------------------------------------------------------------ server rack (4 frames: LEDs)
LED_ON = [N["green1"], N["blue2"], N["gang1"]]


def server_rack(frame):
    c = Canvas(32, 64)
    b = Box(18, 63, 6, 6, 52)

    def front(U, V):
        if edge(U, V, 12, 52, 1.2): return N["metal1"]
        unit = int(V - 2) // 6
        if int(V - 2) % 6 == 5: return N["night1"]               # gap between units
        if U >= 9:                                                # LED column
            k = (unit * 5 + int(U) * 3 + frame * 7) % 9
            if int(V - 2) % 6 == 2 and k < 4:
                return LED_ON[(unit + int(U)) % 3]
            return N["night2"]
        if int(V - 2) % 6 in (1, 3) and 2 <= U < 8: return N["night1"]   # vents
        return N["night3"]
    b.paint(c, "left", front)
    b.paint(c, "right", lambda U, V: N["night2"] if int(V) % 4 else N["night1"])
    b.paint(c, "top", lambda S, T: N["metal2"] if (S < 0.8 or T < 0.8) else N["metal1"])
    # cables over the top edge to the right
    c.line(22, 12, 28, 8, N["blue0"]); c.line(23, 13, 29, 9, N["night1"])
    c.outline()
    return c


# ------------------------------------------------------------------ wall pieces with a door
def _wall(c, b):
    """A slab of facility wall: left face = front (the door side), right face dark, metal top."""
    b.paint(c, "right", lambda U, V: N["night3"] if not edge(U, V, 2 * b.b, b.h, 1.0) else N["night2"])
    b.paint(c, "top", lambda S, T: N["metal2"] if S < 0.8 else N["metal1"])


def vault_door(frame):
    c = Canvas(64, 64)
    b = Box(40, 63, 18, 3, 50)
    cu, cv, r = 18.0, 24.0, 14.5                     # door circle centre in face coordinates (U, V)

    def front(U, V):
        d = math.hypot(U - cu, V - cv)
        if edge(U, V, 36, 50, 1.0): return N["metal0"]
        if d <= r + 2.5:
            if d > r: return N["metal3"] if V > cv else N["metal1"]          # frame ring
            if frame == 1:                                                # open: dark vault inside
                if d > r - 1.5: return N["night0"]
                if 14 <= V < 18 and abs(U - cu) < 8: return N["warm3"] if int(U) % 3 else N["warm2"]   # gold bars
                return N["night1"] if V > cv - 6 else N["night2"]
            if d > r - 2: return N["metal2"] if U < cu else N["metal0"]
            if d < 3: return N["metal4"] if U < cu else N["metal2"]        # hub
            ang = math.atan2(V - cv, U - cu)
            if d < 9 and int((ang + math.pi) / (math.pi / 3) + 0.25) % 2 == 0 and abs((ang * 3 / math.pi) % 1 - 0.5) > 0.38:
                return N["metal3"]                                          # wheel spokes
            if abs(d - 9.5) < 0.8: return N["metal3"]
            return N["metal1"]
        if 40 <= V < 44 and 31 <= U < 34: return N["accent1"] if frame == 0 else N["night2"]   # lock lamp
        if 34 <= V < 38 and 31 <= U < 34: return N["green1"] if frame == 1 else N["night2"]
        if int(V) % 12 == 0: return N["night4"]
        return N["metal0"] if U > 30 else N["night4"]
    b.paint(c, "left", front)
    _wall(c, b)
    if frame == 1:                                   # the door swung open to the right, seen edge-on
        for y in range(10, 44):
            c.rect(44, y, 3, 1, N["metal2"]); c.px(46, y, N["night3"])
    c.outline()
    return c


def door_locked(frame):
    c = Canvas(64, 64)
    b = Box(40, 63, 18, 3, 50)

    def front(U, V):
        if edge(U, V, 36, 50, 1.0): return N["metal0"]
        if 6 <= U < 26 and V < 40:                       # door leaf (slid open in frame 1)
            if frame == 1:
                return N["night0"] if U < 8 or V > 38 else N["night1"]
            if U < 7 or U >= 25 or V >= 39: return N["metal3"] if U < 7 else N["night4"]
            if 15.5 <= U < 16.5: return N["night3"]          # split of the two leaves
            if 20 <= V < 23: return N["gang0"] if (int(U) + int(V)) % 4 < 2 else N["night2"]   # hazard band
            return N["metal1"]
        if 28 <= U < 33 and 20 <= V < 30:                  # card reader
            if 26 <= V < 28 and 29 <= U < 32: return N["accent1"] if frame == 0 else N["green1"]
            if 22 <= V < 24 and 29 <= U < 32: return N["night0"]
            return N["night3"]
        if V >= 40 and int(U) % 9 == 4: return N["night3"]
        return N["metal0"] if U > 6 else N["night4"]
    b.paint(c, "left", front)
    _wall(c, b)
    c.outline()
    return c


# ------------------------------------------------------------------ floor hatch (the exit)
def exit_hatch(frame):
    c = Canvas(64, 32)
    b = Box(32, 30, 12, 12, 3)

    def top(S, T):
        ds = math.hypot(S - 6, T - 6)
        if S < 1.2 or T < 1.2 or S >= 10.8 or T >= 10.8:   # hazard border
            return N["gang0"] if int(S + T) % 2 else N["night1"]
        if ds < 4.2:
            if frame == 1:
                return N["night0"] if ds < 3.4 else N["metal0"]
            if ds > 3.4: return N["metal3"]
            if abs(S - T) < 0.6: return N["metal1"]
            return N["metal2"]
        if 8.6 <= S < 9.6 and 8.6 <= T < 9.6: return N["accent1"] if frame == 0 else N["green1"]
        return N["night4"]
    b.paint(c, "top", top)
    b.paint(c, "left", lambda U, V: N["night3"])
    b.paint(c, "right", lambda U, V: N["night2"])
    if frame == 1:                                   # ladder rungs in the open shaft
        for y in (13, 16):
            c.rect(28, y, 8, 1, N["metal1"])
    c.outline()
    return c


# ------------------------------------------------------------------ keycard (2 frames: glint)
def keycard(frame):
    c = Canvas(16, 16)
    c.poly([(2, 10), (9, 6.5), (14, 9), (7, 12.5)], N["blue1"])         # the card lying flat
    c.poly([(2, 10), (7, 12.5), (7, 13.5), (2, 11)], N["blue0"])        # its thin edge
    c.line(5, 10, 9, 8, N["warm3"])                                     # gold chip stripe
    c.px(10, 9, N["metal3"]); c.px(11, 9, N["metal3"])
    if frame == 1:
        c.line(4, 11, 10, 8, N["metal4"])
        for (x, y) in ((12, 3), (12, 4), (12, 5), (11, 4), (13, 4)):
            c.px(x, y, N["metal4"])
    c.outline()
    return c


# ------------------------------------------------------------------ security camera (2 frames: lamp blinks)
def camera(frame):
    c = Canvas(32, 32)
    c.rect(22, 11, 5, 9, N["metal1"]); c.rect(22, 11, 1, 9, N["metal3"])   # wall plate
    c.rect(26, 11, 1, 9, N["night3"])
    c.line(22, 17, 17, 21, N["metal2"]); c.line(22, 18, 17, 22, N["night3"])   # arm
    b = Box(13, 30, 6, 3, 7)                                             # housing, lens to the SW

    def front(U, V):
        if U < 3.5:
            d = math.hypot(U - 1.8, V - 3.5)
            if d < 1.0: return N["accent1"] if frame == 0 else N["accent0"]   # recording lamp
            return N["night0"] if d < 2.8 else N["night2"]
        return N["metal2"] if V > 4.5 else N["metal1"]
    b.paint(c, "left", front)
    b.paint(c, "right", lambda U, V: N["night3"])
    b.paint(c, "top", lambda S, T: N["metal3"] if S < 0.8 else N["metal2"])
    c.rect(11, 18, 9, 1, N["metal3"])                                    # sun hood
    c.outline()
    return c


# ------------------------------------------------------------------ cache, desk, locker
def cache():
    c = Canvas(32, 32)
    b = Box(16, 31, 8, 6, 9)

    def left(U, V):
        if edge(U, V, 16, 9, 1.2): return N["metal2"]
        if 6 <= U < 10 and 3 <= V < 6: return N["warm3"] if V >= 4 else N["warm1"]    # hasp
        return N["gang0"] if int(U) % 5 else N["warm0"]
    b.paint(c, "left", left)
    b.paint(c, "right", lambda U, V: N["warm0"] if not edge(U, V, 12, 9, 1.2) else N["night3"])

    def top(S, T):
        if S < 0.8 or T < 0.8: return N["gang1"]
        if 3 <= S < 5 and 2 <= T < 4: return N["warm3"]                  # credit chip emblem
        return N["gang0"]
    b.paint(c, "top", top)
    rivet(c, 10, 25, N["metal3"], N["night3"])
    c.outline()
    return c


def desk():
    c = Canvas(64, 32)
    b = Box(38, 30, 13, 6, 9)

    def left(U, V):
        if V >= 7.5: return N["metal3"]                                  # desk top edge
        if 2 <= U < 10: return N["metal1"] if int(V) % 3 else N["night3"]   # drawers
        if U >= 22: return N["metal1"]
        return N["night1"]                                               # knee space
    b.paint(c, "left", left)
    b.paint(c, "right", lambda U, V: N["night3"] if V < 7.5 else N["metal1"])
    b.paint(c, "top", lambda S, T: N["metal3"] if (S < 0.8 or T < 0.8) else N["metal2"])
    mon = Box(36, 16, 4, 1, 8)                                           # monitor on the desk
    mon.paint(c, "left", lambda U, V: N["night1"] if edge(U, V, 8, 8, 1.0) else (N["blue1"] if int(V) % 3 else N["blue2"]))
    mon.paint(c, "right", lambda U, V: N["night3"])
    mon.paint(c, "top", lambda S, T: N["night4"])
    c.poly([(22, 18), (28, 15), (32, 17), (26, 20)], N["night3"])        # keyboard
    c.rect(41, 13, 3, 3, N["warm1"]); c.rect(41, 13, 3, 1, N["warm3"])   # coffee cup
    c.outline()
    return c


def locker():
    c = Canvas(32, 64)
    b = Box(18, 63, 8, 5, 46)

    def left(U, V):
        if edge(U, V, 16, 46, 1.2): return N["metal2"]
        if 7.5 <= U < 8.5: return N["night3"]                            # between the two doors
        x = U - (0 if U < 8 else 8)
        if 38 <= V < 44 and 2 <= x < 6 and int(V) % 2 == 0: return N["night2"]   # vents
        if 24 <= V < 28 and 5 <= x < 6.5: return N["metal3"]             # handle
        if 32 <= V < 35 and 2 <= x < 5: return N["blue1"]                # name tag
        return N["blue0"] if x < 1.5 else N["metal1"]
    b.paint(c, "left", left)
    b.paint(c, "right", lambda U, V: N["night3"] if U < 9 else N["night2"])
    b.paint(c, "top", lambda S, T: N["metal3"] if (S < 0.8 or T < 0.8) else N["metal2"])
    c.outline()
    return c


# ------------------------------------------------------------------ hostage (npc_hostage_s, 4 frames)
CX = 32
SHIFT = [0, 0, -1, 0]        # struggle: the upper body leans in frame 2
RISE = [0, 1, 0, 1]          # breathing


def hostage(frame):
    """Seated on a chair, hands tied behind the back, rope around chest and ankles, gagged.
    Feet end on row 57, the outline puts the lowest row on 58, centred on column 32."""
    c = Canvas(64, 64)
    sx, rise = SHIFT[frame], RISE[frame]
    # chair: back posts behind the torso, seat, legs
    for x in (CX - 9, CX + 7):
        c.rect(x, 31, 2, 16, N["metal1"]); c.px(x, 31, N["metal3"])
    c.rect(CX - 9, 32, 18, 2, N["metal2"])
    c.rect(CX - 10, 45, 20, 3, N["metal2"]); c.rect(CX - 10, 45, 20, 1, N["metal3"])
    for x in (CX - 10, CX + 8):
        c.rect(x, 48, 2, 10, N["metal0"])
    # legs: thighs toward the camera (short), shins down, shoes
    for x0 in (CX - 6, CX + 1):
        c.rect(x0, 43, 5, 4, N["night3"]); c.rect(x0, 43, 5, 1, N["night4"])
        c.rect(x0 + 1, 47, 4, 8, N["night2"]); c.rect(x0 + 1, 47, 1, 8, N["night3"])
        c.rect(x0, 55, 5, 3, N["night1"]); c.rect(x0, 55, 5, 1, N["metal0"])
    c.rect(CX - 6, 52, 12, 2, N["warm3"]); c.rect(CX - 6, 53, 12, 1, N["warm1"])   # ankle rope
    # torso (office shirt, grey), shoulders pulled back by the tied arms
    top = 34 - rise
    for y in range(top, 44):
        half = 7 if y < top + 4 else 6
        for x in range(CX - half + sx, CX + half + sx):
            col = N["metal3"] if x < CX - half + sx + 3 else N["metal1"] if x >= CX + half + sx - 3 else N["metal2"]
            c.px(x, y, col)
    for side in (-1, 1):                                  # upper arms going down and back
        ax = CX + sx + (-8 if side < 0 else 7)
        c.rect(ax, top + 1, 2, 7, N["metal2"] if side < 0 else N["metal1"])
    c.rect(CX - 1 + sx, top, 2, 6, N["night3"])           # open collar / tie
    for y in (37, 41):                                    # rope around chest and chair back
        c.rect(CX - 9, y - rise, 19, 2, N["warm3"]); c.rect(CX - 9, y + 1 - rise, 19, 1, N["warm1"])
    # head, bowed a little, gag over the mouth
    hy = top - 11 + (1 if frame == 2 else 0)
    hx = CX + sx
    for y in range(hy, hy + 10):
        w = 8 if y < hy + 7 else 6
        x0 = hx - w // 2
        for x in range(x0, x0 + w):
            c.px(x, y, N["warm3"] if x < x0 + 2 else N["warm1"] if x >= x0 + w - 1 else N["warm2"])
    c.rect(hx - 4, hy - 2, 8, 3, N["night1"]); c.rect(hx - 3, hy - 2, 4, 1, N["night2"])   # hair
    c.rect(hx - 4, hy + 1, 1, 3, N["night1"])
    look = 1 if frame == 3 else 0                          # glances to the side
    c.rect(hx - 3 + look, hy + 4, 2, 1, N["night0"]); c.rect(hx + 1 + look, hy + 4, 2, 1, N["night0"])
    c.rect(hx - 4, hy + 6, 8, 2, N["metal1"]); c.rect(hx - 4, hy + 6, 8, 1, N["metal2"])   # gag
    c.rect(hx - 1, hy + 10, 3, 1, N["warm1"])            # neck
    c.outline()
    return c


def build():
    out = {
        "prop_terminal": sheet.strip([terminal(k) for k in range(4)]),
        "prop_server_rack": sheet.strip([server_rack(k) for k in range(4)]),
        "prop_vault_door": sheet.strip([vault_door(0), vault_door(1)]),
        "prop_keycard": sheet.strip([keycard(0), keycard(1)]),
        "prop_door_locked": sheet.strip([door_locked(0), door_locked(1)]),
        "prop_exit_hatch": sheet.strip([exit_hatch(0), exit_hatch(1)]),
        "prop_camera": sheet.strip([camera(0), camera(1)]),
        "prop_cache": cache().a,
        "prop_desk": desk().a,
        "prop_locker": locker().a,
        "npc_hostage_s": sheet.strip([hostage(k) for k in range(4)]),
    }
    return out


def main():
    out = build()
    for name, img in out.items():
        sheet.save(GROUP, name, img, max_colors=16)
    rows = [[out[n] for n in ("prop_terminal", "prop_server_rack", "prop_locker")],
            [out[n] for n in ("prop_vault_door", "prop_door_locked")],
            [out[n] for n in ("prop_exit_hatch", "prop_desk", "prop_camera", "prop_cache", "prop_keycard")],
            [out["npc_hostage_s"]]]
    sheet.preview("prop_facility", rows, scale=3)
    return out


if __name__ == "__main__":
    main()
