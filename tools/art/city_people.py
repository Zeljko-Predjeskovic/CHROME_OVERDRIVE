"""B23 people of the open city "NEON ROW" (docs/CITY_SPEC.md C35, C38; docs/ASSETS.md "City (B23)").

    python3 -m tools.art.city_people     # assets/fix/prop/{npc,civ,car}_*, assets/fix/ui/portrait_* + docs/previews/city_people.png

- npc_rook_s, npc_glitch_s, npc_unit7_s, npc_han_s, npc_moth_s: idle 4 frames facing s.
- civ_<a..f>_walk_<s|se|e|ne|n> (6 frames) and civ_<a..f>_idle_s (4 frames): salaryman, punk girl,
  delivery rider, old man, tourist with a camera, worker. The engine mirrors sw/w/nw.
- car_<a..c>_<dir> (city_cars.py) and portrait_* (city_portraits.py).
Figures use the enemy rig (enemy_rig / enemy_body: one skeleton, 2-bone IK, the same shading,
inner lines and navy outline as the Chrome Jackals), dressed by a Look plus the city extras below
(hair, hoods, caps, aprons, backpacks, cloaks, props in hand). Feet on row 58, centre column 32."""
import math
import numpy as np
from tools.pixgen.palette import P
from tools.pixgen.draw import Canvas
from tools.pixgen import sheet
from tools.art.enemy_rig import Scene, Mat, v, norm
from tools.art.enemy_body import Body, Look, build as build_body, obox
from tools.art import enemy_anims as A
from tools.sprite_pack import spec

GROUP = "prop"
DIRS = spec.DIRS
T4 = 15

N = lambda i: P["night%d" % i]
M = lambda i: P["metal%d" % i]
K = lambda i: P["pink%d" % i]
W = lambda i: P["warm%d" % i]
B = lambda i: P["blue%d" % i]
GA = lambda i: P["gang%d" % i]
GR = lambda i: P["green%d" % i]
AC = lambda i: P["accent%d" % i]

SKIN = Mat(W(1), W(2), W(3), sel=W(0))
SKIN_PALE = Mat(W(2), W(3), W(4), sel=W(1))
DARK = Mat(N(1), N(2), N(3))


def look(**kw):
    base = dict(skin=SKIN, head=SKIN, neck=SKIN, hands=SKIN, upper_arm=DARK, fore_arm=DARK,
                pants=Mat(N(1), N(2), N(3)), boots=Mat(N(0), N(1), N(2)), torso=DARK,
                belt=Mat(N(1), N(1), N(2)), buckle=M(2), face="punk", mouth=W(0))
    base.update(kw)
    return Look(**base)


# ------------------------------------------------------------------ the cast (CITY_SPEC C38)
NPCS = {
    # Chrome Jackal lieutenant: chrome jaw (grey metal with a specular), black leather jacket with orange trim
    "rook": (look(torso=Mat(N(1), N(2), N(3), rim=GA(1)), upper_arm=Mat(N(1), N(2), N(3)),
                  fore_arm=Mat(N(1), N(2), N(3)), collar=Mat(GA(0), GA(0), GA(1)),
                  torso_decals=[((-2.6, 10.5, 2.7), GA(1)), ((2.6, 10.5, 2.7), GA(1)), ((0, 8.0, 2.9), M(3))],
                  back_patch=GA(1), armband=Mat(GA(0), GA(1), GA(1))),
             dict(hair=("slick", Mat(N(0), N(1), N(2))), jaw=Mat(M(1), M(2), M(3), sel=N(1))), 1.04),
    # netrunner: blue hoodie, goggles on the eyes, cables from the neck to a deck on the hip
    "glitch": (look(torso=Mat(B(0), B(1), B(2)), upper_arm=Mat(B(0), B(1), B(2)), fore_arm=Mat(B(0), B(1), B(2)),
                    pants=Mat(N(1), N(2), N(3)), boots=Mat(N(1), N(2), M(0)),
                    torso_decals=[((0, 6.5, 3.0), K(2)), ((-1, 6.5, 3.0), K(2)), ((1, 6.5, 3.0), K(2))]),
               dict(hair=("short", Mat(K(0), K(1), K(2), sel=N(1))), hood_down=Mat(B(0), B(1), B(1)),
                    goggles=(M(1), B(2)), cables=K(2), deck=Mat(N(1), N(2), M(1))), 0.97),
    # Machine Division defector: white armour, scratched logo, buzz cut
    "unit7": (look(torso=Mat(M(2), M(3), M(4)), upper_arm=Mat(N(2), N(3), M(0)), fore_arm=Mat(M(2), M(3), M(4)),
                   pants=Mat(N(2), N(3), M(0)), boots=Mat(M(1), M(2), M(3)), hands=Mat(N(1), N(2), N(3)),
                   shoulder_mat=Mat(M(2), M(3), M(4), sel=N(1)), shoulder_r=2.7, kneepad=Mat(M(2), M(3), M(4)),
                   belt=Mat(N(1), N(2), N(2)), buckle=AC(1),
                   torso_decals=[((0, 10.0, 3.0), AC(1)), ((-1, 10.0, 3.0), AC(1)), ((1, 9.0, 3.0), N(2)),
                                 ((0, 9.0, 3.0), AC(1)), ((-1, 8.0, 3.0), N(2)), ((0, 8.0, 3.0), AC(0))]),
              dict(hair=("buzz", Mat(M(0), M(1), M(2))), cheek=B(2)), 1.05),
    # Old Han: ramen cook, white apron, towel headband, grey hair and moustache, a little stooped
    "han": (look(skin=SKIN_PALE, head=SKIN_PALE, neck=SKIN_PALE, hands=SKIN_PALE,
                 torso=Mat(N(2), N(3), N(4)), upper_arm=Mat(N(2), N(3), N(4)), fore_arm=SKIN_PALE,
                 pants=Mat(N(1), N(2), N(3)), boots=Mat(W(0), W(0), W(1))),
            dict(hair=("short", Mat(M(1), M(2), M(3))), headband=M(4), apron=Mat(M(2), M(3), M(4)),
                 moustache=M(3), stoop=10.0), 0.93),
    # Moth: black-market dealer, hood, moth-wing cloak with eye spots
    "moth": (look(torso=Mat(N(1), N(2), N(3)), upper_arm=Mat(N(1), N(2), N(3)), fore_arm=Mat(N(1), N(2), N(3)),
                  pants=Mat(N(0), N(1), N(2)), boots=Mat(N(0), N(1), N(2)), skin=Mat(W(0), W(1), W(2)),
                  head=Mat(W(0), W(1), W(2)), face="none"),
             dict(hood=Mat(N(1), N(2), N(3), rim=K(1)), cloak=Mat(N(2), K(0), K(1), rim=K(2)),
                  eyes=K(3), wing_spots=(K(1), W(3))), 1.0),
}

CIVS = {
    # a salaryman: grey suit, white shirt, red tie, black hair, briefcase
    "a": (look(torso=Mat(N(3), N(4), M(0)), upper_arm=Mat(N(3), N(4), M(0)), fore_arm=Mat(N(3), N(4), M(0)),
               pants=Mat(N(2), N(3), N(4)), boots=Mat(N(0), N(1), N(2)), collar=Mat(M(2), M(3), M(4)),
               torso_decals=[((0, 12.0, 3.0), AC(1)), ((0, 11.0, 3.0), AC(1)), ((0, 10.0, 3.0), AC(1)),
                             ((0, 9.0, 3.0), AC(0))]),
          dict(hair=("short", Mat(N(0), N(1), N(2))), case=Mat(W(0), W(1), W(1))), 1.0),
    # b punk girl: pink bob, black leather, pink-ripped tights, big boots
    "b": (look(torso=Mat(N(1), N(2), N(3), rim=K(2)), upper_arm=SKIN, fore_arm=SKIN,
               pants=Mat(N(1), N(2), N(3)), boots=Mat(N(0), N(1), M(0)), belt=Mat(K(1), K(1), K(2)),
               torso_decals=[((-2.0, 9.5, 2.9), M(3)), ((2.0, 9.5, 2.9), M(3))]),
          dict(hair=("bob", Mat(K(1), K(2), K(3), sel=K(0))), rips=K(2), slim=True), 0.95),
    # c delivery rider: orange jacket, helmet with a dark visor, insulated box backpack
    "c": (look(torso=Mat(GA(0), GA(1), W(3)), upper_arm=Mat(GA(0), GA(1), W(3)), fore_arm=Mat(N(1), N(2), N(3)),
               pants=Mat(N(1), N(2), N(3)), boots=Mat(N(0), N(1), N(2)), hands=Mat(N(1), N(2), N(3))),
          dict(helmet=Mat(M(2), M(3), M(4)), visor=N(0), backpack=Mat(GA(0), GA(1), W(3))), 1.0),
    # d old man: brown coat, bald with a grey fringe, cane, stooped
    "d": (look(skin=SKIN_PALE, head=SKIN_PALE, neck=SKIN_PALE, hands=SKIN_PALE,
               torso=Mat(W(0), W(1), W(2)), upper_arm=Mat(W(0), W(1), W(2)), fore_arm=Mat(W(0), W(1), W(2)),
               coat=Mat(W(0), W(1), W(2)), pants=Mat(N(2), N(3), N(4)), boots=Mat(N(0), N(1), N(2))),
          dict(hair=("fringe", Mat(M(2), M(3), M(4))), cane=Mat(N(1), W(0), W(1)), stoop=14.0), 0.92),
    # e tourist: loud blue shirt, khaki shorts, cap, camera on the chest
    "e": (look(skin=SKIN_PALE, head=SKIN_PALE, neck=SKIN_PALE, hands=SKIN_PALE,
               torso=Mat(B(1), B(2), M(4)), upper_arm=Mat(B(1), B(2), M(4)), fore_arm=SKIN_PALE,
               pants=Mat(W(1), W(2), W(3)), boots=Mat(M(1), M(3), M(4)),
               torso_decals=[((-2.5, 10.0, 2.9), GR(1)), ((2.0, 7.0, 3.0), GR(1)), ((-1.0, 5.0, 3.0), GR(1)),
                             ((3.0, 11.0, 2.8), GR(1))]),
          dict(cap=Mat(GR(0), GR(1), GR(1)), camera=Mat(N(0), N(1), N(2)), shorts=True), 1.0),
    # f worker: blue overalls, hi-vis orange vest stripes, hard hat
    "f": (look(torso=Mat(B(0), B(1), B(2)), upper_arm=Mat(B(0), B(1), B(2)), fore_arm=Mat(B(0), B(1), B(2)),
               pants=Mat(B(0), B(1), B(2)), boots=Mat(W(0), W(1), W(2)), hands=Mat(W(0), W(1), W(2)),
               torso_decals=[((x, y, 3.0), GA(1)) for x in (-3.0, -2.0, 2.0, 3.0) for y in (5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0)]
                            + [((x, 8.0, 3.0), M(4)) for x in (-3.0, -2.0, 2.0, 3.0)]),
          dict(hardhat=Mat(GA(0), GA(1), W(3)), stubble=True), 1.03),
}


# ------------------------------------------------------------------ poses
def idle_poses(extra):
    out = []
    stoop = extra.get("stoop", 0.0)
    for i, dy in enumerate((0.0, -0.5, -0.9, -0.5)):
        q = A.pose(lean=3.0 + stoop + (0.0, 0.6, 1.2, 0.6)[i], pelvis=(0, -0.8 + dy, 0),
                   hl=(-7.4, 17.2 + dy * 0.8, 1.4), hr=(7.8, 16.9 + dy * 0.8, 1.4), wr=(0, -1, 0.2),
                   fl=(-3.2, 1.5, 0.6), fr=(3.2, 1.5, -0.4), head=(stoop * 0.6, 0.0))
        out.append(item_hands(q, extra))
    return out


def walk_poses(extra):
    out = []
    stoop = extra.get("stoop", 0.0)
    for i in range(6):
        t = 2 * math.pi * i / 6
        s, c = math.sin(t), math.cos(t)
        q = A.pose(lean=5.0 + stoop, pelvis=(0, -0.9 + 0.5 * abs(c), 0.4),
                   fl=(-3.0, 1.5 + max(0.0, c) * 1.8, 0.6 + 3.6 * s),
                   fr=(3.0, 1.5 + max(0.0, -c) * 1.8, 0.6 - 3.6 * s),
                   twist=4.0 * s, head=(stoop * 0.6, -2.0 * s),
                   hl=(-7.2, 17.6, 1.4 - 3.0 * s), hr=(7.6, 17.4, 1.4 + 3.0 * s), wr=(0, -1, 0.2),
                   flare=0.6 + 0.4 * c)
        out.append(item_hands(q, extra))
    return out


def item_hands(q, extra):
    """Hands that carry something keep their item steady."""
    if extra.get("cane"):
        q["hr"] = (7.0, 16.0, 4.0)
    if extra.get("camera"):
        q["hl"] = (-4.0, 21.5, 4.6); q["hr"] = (4.0, 21.5, 4.6)
    if extra.get("deck"):
        q["hl"] = (-5.0, 19.0, 4.8); q["hr"] = (5.0, 19.0, 4.8)
    return q


# ------------------------------------------------------------------ city extras on the skeleton
def extras(sc, body, pose, G, X, J):
    HR = J["head_rot"]; hc = J["head_c"]; U = J["U"]
    R = body.head_r
    hfw = HR((0, 0, 1)) - hc
    hair = X.get("hair")
    if hair:
        kind, mat = hair
        if kind in ("short", "slick", "buzz", "bob", "fringe"):
            r = {"short": 4.9, "slick": 4.9, "buzz": 4.75, "bob": 5.3, "fringe": 4.85}[kind]
            up = {"short": 1.0, "slick": 0.9, "buzz": 0.6, "bob": 0.9, "fringe": -0.2}[kind]
            back = {"short": -1.1, "slick": -1.4, "buzz": -0.9, "bob": -1.0, "fringe": -1.4}[kind]
            sc.sphere(HR((0, up, back)), r, mat, "hair", bias=0.05, ry=r * (0.98 if kind != "bob" else 1.05))
            if kind == "bob":                                    # fringe over the forehead, side locks
                sc.sphere(HR((0, 3.0, 2.2)), 3.6, mat, "hair", bias=0.7, ry=1.6)
                for sx in (-1, 1):
                    sc.capsule(HR((sx * 3.9, 1.5, 0.8)), HR((sx * 4.2, -3.2, 0.5)), 1.6, mat, "hair", bias=0.66, r2=1.2)
            if kind == "slick":
                sc.sphere(HR((0, 3.2, 0.4)), 3.8, mat, "hair", bias=0.68, ry=1.7)
            if kind == "short":
                sc.sphere(HR((0, 3.3, 1.2)), 3.4, mat, "hair", bias=0.68, ry=1.5)
            if kind == "fringe":                                 # bald crown: the fringe is behind the head
                pass
    if X.get("jaw") is not None:                                 # chrome jaw plate
        sc.sphere(HR((0, -2.3, 1.5)), R * 0.76, X["jaw"], "jaw", bias=0.64, ry=R * 0.55)
        sc.decal(HR((-1.2, -1.6, 4.0)), hfw, M(4), "jaw")        # specular glint, top left
        sc.decal(HR((-2.2, -1.9, 3.6)), hfw, M(4), "jaw")
        sc.decal(HR((0.0, -3.0, 4.1)), hfw, N(1), "jaw")         # vent slits
        sc.decal(HR((1.4, -2.9, 3.9)), hfw, N(1), "jaw")
    if X.get("goggles"):
        frame, lens = X["goggles"]
        for sx in (-1, 1):
            sc.decal(HR((sx * 1.7, 0.4, 4.4)), hfw, lens, "head", size=2, dx=-0.5)
        for x in (-3.6, 3.6):
            sc.decal(HR((x, 0.6, 2.8)), HR((x, 0, 0)) - hc, frame, "head", min_face=0.2)
        sc.decal(HR((0, 0.6, 4.6)), hfw, frame, "head")
    if X.get("hood_down") is not None:                           # hood bunched around the neck
        sc.sphere(U((0, body.shoulder_y + 0.4, -2.4)), 4.2, X["hood_down"], "hood", bias=-0.2, ry=2.6)
    if X.get("cables"):
        n0 = U((-2.0, body.shoulder_y + 0.5, -2.0)); hip = U((-4.6, 1.5, 1.2))
        sc.line(n0, hip, X["cables"], "torso")
    if X.get("deck") is not None:                                # cyberdeck held at the belly
        obox(sc, U((0, 3.0, 5.2)), (0, 0.35, 1), (1.0, 2.2, 4.0), X["deck"], "deck", bias=1.2)
        sc.decal(U((0, 4.2, 5.6)), v(0, 1, 0.3), K(3), "deck", min_face=-1)
    if X.get("cheek"):
        sc.decal(HR((2.3, -1.0, 3.8)), hfw, X["cheek"], "head")
        sc.decal(HR((2.3, -1.9, 3.7)), hfw, X["cheek"], "head")
    if X.get("headband"):
        for x in (-3.2, -2.1, -1.0, 0.0, 1.0, 2.1, 3.2):
            sc.decal(HR((x, 2.4, 4.3 - abs(x) * 0.35)), hfw, X["headband"], None, min_face=-0.2)
        sc.decal(HR((0, 2.4, 4.4)), hfw, AC(1), None, min_face=-0.2)
    if X.get("moustache"):
        for x in (-1.4, -0.5, 0.5, 1.4):
            sc.decal(HR((x, -1.7, 4.3)), hfw, X["moustache"], "head")
    if X.get("apron") is not None:                               # apron panel over chest and thighs
        pts = [U((-3.6, 9.5, 3.15)), U((3.6, 9.5, 3.15)), U((4.4, 1.0, 3.3)), U((-4.4, 1.0, 3.3))]
        lo = [v(J["pelvis"][0] - 4.6, 7.4, J["pelvis"][2] + 3.8), v(J["pelvis"][0] + 4.6, 7.4, J["pelvis"][2] + 3.8)]
        sc.hull(pts + lo + [p + v(0, 0, -0.4) for p in pts], X["apron"], "apron", bias=0.3)
    if X.get("hood") is not None:                                # moth: a full hood around the face
        sc.sphere(HR((0, 0.8, -0.9)), R * 1.28, X["hood"], "hood", bias=0.0, ry=R * 1.3)
        sc.sphere(HR((0, 3.0, 1.0)), R * 1.05, X["hood"], "hood", bias=0.75, ry=R * 0.6)
        for sx in (-1, 1):
            sc.capsule(HR((sx * 4.0, 2.0, 2.0)), HR((sx * 4.2, -3.6, 2.2)), 1.5, X["hood"], "hood", bias=0.7)
    if X.get("eyes"):
        for sx in (-1, 1):
            sc.decal(HR((sx * 1.6, 0.0, 4.4)), hfw, X["eyes"], "head")
    if X.get("cloak") is not None:                               # moth-wing cloak: two wings spread
        mat = X["cloak"]                                         # from the shoulders, scalloped hem
        spot, ring = X["wing_spots"]
        sy = body.shoulder_y
        for side in (-1, 1):
            g = "cloak_" + ("l" if side < 0 else "r")
            pts = [U((side * 5.0, sy + 0.4, -1.0)), U((side * 2.0, sy + 0.6, -2.8)), U((side * 1.0, -2.0, -3.4)),
                   U((side * 11.0, sy + 3.6, -2.2)), U((side * 14.6, sy - 2.0, -2.0)),
                   U((side * 14.0, 1.0, -1.6)), U((side * 9.0, -6.0, -1.2)), U((side * 3.0, -7.0, -1.4))]
            sc.hull(pts, mat, g, bias=-0.9)
            for (a, b_) in (((5.0, sy + 0.5), (13.6, sy - 1.5)), ((4.5, sy - 2.0), (13.4, 1.2)),
                            ((4.0, sy - 4.0), (8.6, -5.4))):                 # wing veins
                sc.line(U((side * a[0], a[1], -1.6)), U((side * b_[0], b_[1], -1.6)), K(0), g)
            for (cx, cy) in ((11.8, sy - 4.4),):                             # eye spot: ring + centre
                for dx_, dy_ in ((-1, 0), (1, 0), (0, -1), (0, 1), (-1, -1), (1, 1), (-1, 1), (1, -1)):
                    sc.decal(U((side * cx + dx_, cy + dy_, -1.8)), v(0, 0, 1), ring, g, min_face=-1)
                sc.decal(U((side * cx, cy, -1.8)), v(0, 0, 1), spot, g, min_face=-1)
            for (cx, cy) in ((13.2, 1.6), (9.6, -4.4), (14.0, sy - 2.2)):     # scallop dots on the hem
                sc.decal(U((side * cx, cy, -1.6)), v(0, 0, 1), ring, g, min_face=-1)
    if X.get("case") is not None:                                # briefcase in the right hand
        hand = J["hand_r"]
        obox(sc, hand + v(0.6, -3.0, 0), (0, 0, 1), (3.2, 2.4, 0.9), X["case"], "case", bias=0.8)
    if X.get("rips"):
        for key in ("l", "r"):
            k = J["knee_" + key]
            sc.decal(k + v(0, 1.0, 2.0), v(0, 0, 1), X["rips"], "leg_" + key, min_face=0.0)
            sc.decal(k + v(0.6, -2.5, 1.8), v(0, 0, 1), X["rips"], "leg_" + key, min_face=0.0)
    if X.get("helmet") is not None:
        sc.sphere(HR((0, 0.9, -0.3)), R * 1.12, X["helmet"], "helmet", bias=1.5, ry=R * 1.0)
        for x in (-2.6, -1.3, 0, 1.3, 2.6):
            sc.decal(HR((x, 0.2, R * 0.98 - abs(x) * 0.3)), hfw, X["visor"], "helmet")
            sc.decal(HR((x, -0.8, R * 0.95 - abs(x) * 0.3)), hfw, X["visor"], "helmet")
        sc.decal(HR((-1.3, 0.2, R * 1.02)), hfw, M(4), "helmet")
        sc.decal(HR((0, 4.0, 1.0)), hfw, GA(1), "helmet", min_face=-0.5)
    if X.get("backpack") is not None:                            # insulated delivery box
        obox(sc, U((0, 9.5, -5.6)), (0, 0, 1), (2.8, 4.6, 4.6), X["backpack"], "pack", bias=-0.4)
        sc.decal(U((0, 10.5, -8.5)), v(0, 0, -1), M(4), "pack")
        sc.decal(U((1, 10.5, -8.5)), v(0, 0, -1), M(4), "pack")
    if X.get("cane") is not None:
        hand = J["hand_r"]
        sc.capsule(hand + v(0, 0.5, 0), v(hand[0] + 0.5, 0.4, hand[2] + 1.2), 0.7, X["cane"], "cane", bias=0.6)
    if X.get("cap") is not None:                                 # baseball cap with a forward brim
        sc.sphere(HR((0, 2.8, -0.2)), R * 1.04, X["cap"], "cap", bias=0.9, ry=R * 0.55)
        sc.capsule(HR((-2.0, 2.0, 3.8)), HR((2.0, 2.0, 3.8)), 1.3, X["cap"], "cap", bias=1.0)
    if X.get("camera") is not None:
        obox(sc, U((0, 7.0, 4.4)), (0, 0, 1), (1.4, 1.8, 3.0), X["camera"], "cam", bias=1.4)
        sc.decal(U((0, 7.0, 5.9)), v(0, 0, 1), B(2), "cam")
        sc.decal(U((-1.0, 7.0, 5.9)), v(0, 0, 1), M(4), "cam")
        sc.line(U((-2.6, 13.4, 1.5)), U((-1.4, 7.8, 4.0)), N(0), "torso")
    if X.get("hardhat") is not None:
        sc.sphere(HR((0, 2.4, -0.2)), R * 1.12, X["hardhat"], "hat", bias=1.5, ry=R * 0.72)
        sc.capsule(HR((-4.6, 1.6, 0.4)), HR((4.6, 1.6, 0.4)), 0.9, X["hardhat"], "hat", bias=1.55)
    if X.get("stubble"):
        for x in (-1.0, 0.0, 1.0):
            sc.decal(HR((x, -3.0, 3.8)), hfw, W(1), "head")
    if X.get("shorts"):
        for key in ("l", "r"):
            sc.capsule(J["knee_" + key] + v(0, -0.6, 0), J["foot_" + key] + v(0, 2.6, 0), 2.1, G.skin, "leg_" + key, bias=0.06, r2=1.8)


def render(lk, X, scale, pose, d, dy=0):
    body = Body(scale)
    sc = Scene(d, scale=scale)
    J = build_body(sc, body, pose, lk)
    extras(sc, body, pose, lk, X, J)
    c = Canvas(64, 64)
    c.a = sc.render()
    c.outline()
    a = c.a
    if dy:
        out = np.zeros_like(a)
        if dy > 0:
            out[dy:] = a[:-dy]
        else:
            out[:dy] = a[-dy:]
        a = out
    return a


def lowest(a):
    return int(np.nonzero(a[..., 3].any(1))[0].max())


def centre_x(a):
    low = lowest(a)
    cols = np.nonzero(a[low - 2:low + 1, :, 3].any(0))[0]
    return (cols.min() + cols.max() + 1) / 2.0


def figure_set(lk, X, scale, walk=True):
    """{dir: [frames]} walk (6) in 5 directions and {s: idle (4)}; feet on row 58 per direction."""
    idle = idle_poses(X)
    anc = {d: 58 - lowest(render(lk, X, scale, idle[0], d)) for d in DIRS}
    out = {"idle": [render(lk, X, scale, p, "s", anc["s"]) for p in idle]}
    # every idle frame stands on row 58 (breathing moves the body, not the feet)
    out["idle"] = [shift_to(a, 58) for a in out["idle"]]
    if walk:
        for d in DIRS:
            fr = [render(lk, X, scale, p, d, anc[d]) for p in walk_poses(X)]
            off = 58 - max(lowest(a) for a in fr)
            out[d] = [shift(a, off) for a in fr]
    return out


def shift(a, dy):
    if not dy:
        return a
    out = np.zeros_like(a)
    if dy > 0:
        out[dy:] = a[:-dy]
    else:
        out[:dy] = a[-dy:]
    return out


def shift_to(a, row):
    return shift(a, row - lowest(a))


def colours(arrs):
    s = set()
    for a in arrs:
        s |= {tuple(int(x) for x in c) for c in a[a[..., 3] > 0][:, :3]}
    return s


def limit(arrs, n=T4):
    """Keep a strip within n colours: the rarest colours go to their nearest kept colour (only as a
    guard; the looks are chosen to stay inside the limit)."""
    cols = {}
    for a in arrs:
        for c in a[a[..., 3] > 0][:, :3]:
            t = tuple(int(x) for x in c); cols[t] = cols.get(t, 0) + 1
    if len(cols) <= n:
        return arrs
    keep = [c for c, _ in sorted(cols.items(), key=lambda kv: -kv[1])[:n]]
    K_ = np.array(keep, dtype=np.int32)
    out = []
    for a in arrs:
        b = a.copy()
        on = b[..., 3] > 0
        px = b[on][:, :3].astype(np.int32)
        d = ((px[:, None, :] - K_[None]) ** 2).sum(-1)
        b[on, :3] = K_[d.argmin(1)].astype(np.uint8)
        out.append(b)
    return out


def build_people():
    out = {}
    for name, (lk, X, sc_) in NPCS.items():
        fs = figure_set(lk, X, sc_, walk=False)
        out["npc_%s_s" % name] = limit(fs["idle"])
    for key, (lk, X, sc_) in CIVS.items():
        fs = figure_set(lk, X, sc_)
        strips = {"civ_%s_idle_s" % key: fs["idle"]}
        for d in DIRS:
            strips["civ_%s_walk_%s" % (key, d)] = fs[d]
        for n, fr in strips.items():
            out[n] = limit(fr)
    return out


def main():
    from tools.art import city_cars, city_portraits
    people = build_people()
    for name, frames in people.items():
        sheet.save(GROUP, name, sheet.strip(frames), cell=(64, 64), max_colors=T4)
    cars = city_cars.build()
    for name, img in cars.items():
        sheet.save(GROUP, name, img, cell=(96, 64), max_colors=T4)
    portraits = city_portraits.build()
    for name, img in portraits.items():
        sheet.save("ui", name, img, cell=(64, 64), max_colors=T4)
    rows = [[sheet.strip(people["npc_%s_s" % n]) for n in spec.CITY_NPCS[:3]],
            [sheet.strip(people["npc_%s_s" % n]) for n in spec.CITY_NPCS[3:]]]
    for c in spec.CITY_CIVS:
        rows.append([people["civ_%s_idle_s" % c][0]] + [people["civ_%s_walk_%s" % (c, d)][k]
                                                         for d in DIRS for k in (0, 3)])
    rows.append([cars["car_%s_%s" % (c, d)] for c in spec.CITY_CARS[:2] for d in DIRS])
    rows.append([cars["car_c_%s" % d] for d in DIRS])
    rows.append([portraits["portrait_" + n] for n in spec.CITY_PORTRAITS])
    sheet.preview("city_people", rows, scale=2)
    return people, cars, portraits


if __name__ == "__main__":
    main()
