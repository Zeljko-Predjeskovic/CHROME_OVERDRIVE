"""Shop NPCs (docs/ASSETS.md 5.5): merchant, cyberdoc, fixer; idle 4 frames facing S.
A small parametric body: every frame is drawn from the same joint table, only the breathing
offset (shoulders/head) and the hand sway change, so proportions never drift between frames.
Feet end on row 57, the outline puts the lowest opaque row on 58; body centred on column 32."""
from tools.pixgen.draw import Canvas
from tools.pixgen.palette import P as N

CX = 32
BREATH = [0, 0, 1, 1]       # px the upper body rises
SWAY = [0, 1, 1, 0]         # px the hands drop/shift

LOOKS = {
    "merchant": dict(coat=("warm0", "warm1", "warm2"), pants=("night2", "night3"), boots=("night1", "night3"),
                     hair=("night1", "night2"), skin=("warm1", "warm2", "warm3"), long=False),
    "cyberdoc": dict(coat=("blue0", "blue1", "blue2"), pants=("night2", "night3"), boots=("night1", "night3"),
                     hair=("metal1", "metal3"), skin=("warm1", "warm2", "warm3"), long=True),
    "fixer":    dict(coat=("night2", "night3", "night4"), pants=("night1", "night2"), boots=("night0", "metal0"),
                     hair=("night1", "night2"), skin=("warm1", "warm2", "warm3"), long=True),
}


def _c(names):
    return [N[n] for n in names]


def _torso(c, top, coat, long):
    """Trapezoid torso, lit from the left: shoulders 16 px, waist 12 px at row 41."""
    for y in range(top, 42):
        k = (y - top) / max(1.0, 41 - top)
        half = 8 - int(round(2 * k))
        x0, x1 = CX - half, CX + half
        for x in range(x0, x1):
            col = coat[2] if x < x0 + 3 else coat[0] if x >= x1 - 3 else coat[1]
            c.px(x, y, col)
    if long:                                 # coat tails, flared, open in the middle
        for y in range(42, 51):
            f = (y - 42) // 3
            for x in range(CX - 7 - f, CX - 1):
                c.px(x, y, coat[2] if x < CX - 5 - f else coat[1])
            for x in range(CX + 1, CX + 7 + f):
                c.px(x, y, coat[0])
            c.px(CX - 1, y, coat[0])


def _legs(c, pants, boots):
    for x0 in (CX - 5, CX + 1):
        for y in range(41, 55):
            c.px(x0, y, pants[1]); c.px(x0 + 1, y, pants[1]); c.px(x0 + 2, y, pants[1]); c.px(x0 + 3, y, pants[0])
        c.rect(x0 - (1 if x0 < CX else 0), 55, 5, 3, boots[0])
        c.rect(x0 - (1 if x0 < CX else 0), 55, 5, 1, boots[1])
    c.rect(CX - 1, 41, 2, 14, (0, 0, 0, 0))  # gap between the legs


def _arm(c, side, top, sw, coat, skin):
    """Hanging arm: upper arm, elbow, forearm, hand. side -1 = screen left (lit)."""
    sx = CX - 10 if side < 0 else CX + 7
    light = coat[2] if side < 0 else coat[1]
    dark = coat[1] if side < 0 else coat[0]
    for y in range(top + 1, top + 16 + sw):
        dx = 0 if y < top + 8 else (-1 if side < 0 else 1) * (1 if y < top + 12 else 0)
        c.px(sx + dx, y, light); c.px(sx + dx + 1, y, light); c.px(sx + dx + 2, y, dark)
    hx = sx + (0 if side < 0 else 0)
    c.rect(hx, top + 16 + sw, 3, 3, skin[1]); c.px(hx + 2, top + 18 + sw, skin[0])
    c.px(sx + (2 if side < 0 else 0), top + 2, dark)      # armpit crease


def _head(c, hy, skin, hair):
    # face shape: 8 wide, rounded corners, jaw narrower
    for y in range(hy, hy + 10):
        w = 8 if y < hy + 7 else (6 if y < hy + 9 else 4)
        x0 = CX - w // 2
        for x in range(x0, x0 + w):
            c.px(x, y, skin[2] if x < x0 + 2 else skin[0] if x >= x0 + w - 1 else skin[1])
    c.px(CX - 5, hy + 4, skin[1]); c.px(CX - 5, hy + 5, skin[1])          # ears
    c.px(CX + 4, hy + 4, skin[0]); c.px(CX + 4, hy + 5, skin[0])
    c.rect(CX - 3, hy + 4, 2, 1, N["night0"]); c.rect(CX + 1, hy + 4, 2, 1, N["night0"])   # eyes
    c.rect(CX - 3, hy + 3, 2, 1, hair[0]); c.rect(CX + 1, hy + 3, 2, 1, hair[0])           # brows
    c.px(CX, hy + 6, skin[0])                                                               # nose shadow
    c.rect(CX - 1, hy + 8, 2, 1, skin[0])                                                   # mouth
    c.rect(CX - 2, hy + 10, 4, 2, skin[0])                                                  # neck


def npc(kind, frame):
    lk = LOOKS[kind]
    coat, pants, boots, hair, skin = (_c(lk[k]) for k in ("coat", "pants", "boots", "hair", "skin"))
    br, sw = BREATH[frame], SWAY[frame]
    c = Canvas(64, 64)
    top = 25 - br
    hy = top - 12
    _legs(c, pants, boots)
    _torso(c, top, coat, lk["long"])
    _arm(c, -1, top, sw, coat, skin)
    _arm(c, 1, top, sw, coat, skin)
    _head(c, hy, skin, hair)
    c.rect(CX - 6, 40, 12, 1, N["night1"])                # belt
    c.px(CX + 1, 40, N["metal2"])                         # buckle (2 px with outline-free neighbour)
    c.px(CX + 2, 40, N["metal2"])
    if kind == "merchant":
        # beanie, orange scarf, pouch belt, fingerless gloves
        c.rect(CX - 5, hy - 3, 10, 4, N["warm0"]); c.rect(CX - 5, hy - 3, 4, 1, N["warm1"])
        c.rect(CX - 5, hy + 1, 10, 1, N["gang0"])
        c.rect(CX - 4, top - 1, 8, 3, N["gang1"]); c.rect(CX - 4, top + 1, 8, 1, N["gang0"])
        c.rect(CX + 2, top + 2, 2, 6, N["gang1"]); c.px(CX + 3, top + 8, N["gang0"])
        c.rect(CX - 6, top + 5, 3, 4, N["warm0"]); c.rect(CX - 6, top + 5, 3, 1, N["warm2"])
        c.rect(CX + 3, 37, 3, 3, N["warm0"])
        c.rect(CX - 1, top + 2, 1, 14, N["warm0"])        # zip
    elif kind == "cyberdoc":
        # slicked grey hair, blue visor, white-ish collar, gloves, cyber eye, pen
        c.rect(CX - 5, hy - 2, 10, 3, hair[0]); c.rect(CX - 4, hy - 3, 7, 1, hair[1]); c.rect(CX - 4, hy - 2, 4, 1, hair[1])
        c.rect(CX - 5, hy + 1, 1, 3, hair[0])
        c.rect(CX - 4, hy + 3, 8, 2, N["metal1"]); c.rect(CX - 3, hy + 3, 6, 1, N["blue2"])
        c.rect(CX - 3, top, 2, 6, N["metal4"]); c.rect(CX + 1, top, 2, 6, N["metal4"])
        c.rect(CX - 1, top + 1, 2, 12, N["night3"])       # dark shirt between lapels
        c.rect(CX - 10, top + 16 + sw, 3, 3, N["metal3"]); c.rect(CX + 7, top + 16 + sw, 3, 3, N["metal3"])
        c.rect(CX + 3, top + 4, 2, 3, N["metal3"]); c.px(CX + 3, top + 4, N["pink2"]); c.px(CX + 4, top + 4, N["pink2"])
        c.rect(CX - 6, top + 10, 3, 2, N["blue2"])        # badge
    else:
        # black slick hair with a pink streak, shades with pink glint, tie, chrome hand, rim light
        c.rect(CX - 5, hy - 3, 10, 4, hair[0]); c.rect(CX - 4, hy - 3, 6, 1, hair[1])
        c.rect(CX + 1, hy - 3, 2, 3, N["pink1"])
        c.rect(CX - 5, hy + 1, 1, 4, hair[0]); c.rect(CX + 4, hy + 1, 1, 3, hair[0])
        c.rect(CX - 4, hy + 3, 8, 2, N["night0"]); c.rect(CX + 1, hy + 3, 2, 1, N["pink2"])
        c.rect(CX - 2, top, 4, 2, N["metal3"])            # shirt
        c.rect(CX - 1, top + 1, 2, 9, N["pink1"]); c.rect(CX - 1, top + 1, 2, 1, N["pink2"])   # tie
        c.rect(CX + 7, top + 16 + sw, 3, 3, N["metal3"]); c.rect(CX + 7, top + 16 + sw, 1, 3, N["metal4"])
        for y in range(top, top + 14):                    # neon rim light on the left edge
            c.px(CX - 8 if y < top + 6 else CX - 10, y, N["pink1"]) if y < top + 3 else None
        c.rect(CX - 10, top + 1, 1, 12, N["pink1"])
    c.outline()
    return c
