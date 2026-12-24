"""Authors district 1 "NEON ROW" (docs/CITY_SPEC.md C5-C11, C38, C39): writes data/city/neon_row.json.

Deterministic (fixed seed): running it again gives the same bytes. The JSON is the source of truth
afterwards - the team edits it in the WORKSHOP (CITY tab); re-run this only to start over.

    python3 tools/city_author.py [out.json]

Layout (tiles, 16 E each; x to the right, y down the screen):
  - four streets across: the north street (y 28-31), the main avenue (y 68-73, 3-tile sidewalks),
    the south street (y 108-111) and the dock road (y 134-137); four streets down (x 22, 58, 98, 138);
    crosswalks where they meet, two more on the avenue to the plaza and the park;
  - between them city blocks of buildings with alleys; the hideout on the north street (spawn
    right outside), Rook's bar in the alley block, Dr. Mara's clinic on the avenue;
  - the plaza with the job board, VEX and Old Han's ramen stall; the park; the tower block
    (tower_lobby); the overpass (pillars, UNIT 7 at night); the scrapyard behind its fence;
  - the docks: quay, three warehouses (warehouse_dock), three piers, water;
  - two pockets reached only by warps: the metro platform (metro_stairs <-> metro_platform) and
    GLITCH's rooftop (roof_door, a hacked door <-> roof_glitch)."""
import os, random, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
sys.path.insert(0, ROOT)
from tools.mapgen import city  # noqa: E402

T, W, H = city.TILE, city.TW, city.TH
rng = random.Random(2312)
g = [[" "] * W for _ in range(H)]
blocks, ents, lanes = [], [], []


def c(t):
    """Tile -> E (tile centre)."""
    return t * T + T // 2


def paint(x0, y0, x1, y1, ch):
    for y in range(max(0, y0), min(H - 1, y1) + 1):
        for x in range(max(0, x0), min(W - 1, x1) + 1):
            g[y][x] = ch


# ------------------------------------------------------------------ ground

H_ROADS = [(28, 31, 2), (68, 73, 3), (108, 111, 2), (134, 137, 2)]   # (y0, y1, sidewalk width)
V_ROADS = [(22, 25), (58, 61), (98, 101), (138, 141)]
COLS = [(2, 19), (28, 55), (64, 95), (104, 135), (144, 157)]
ROWS = [(2, 25), (34, 64), (77, 105), (114, 131)]

paint(2, 2, 157, 137, ".")                                  # everything a sidewalk first
for x0, x1 in COLS:                                          # lot interiors: back alleys
    for y0, y1 in ROWS:
        paint(x0, y0, x1, y1, ",")
for y0, y1, _ in H_ROADS:
    paint(2, y0, 157, y1, "=")
for x0, x1 in V_ROADS:
    paint(x0, 2, x1, 137, "=")
for y0, y1, sw in H_ROADS:                                   # crosswalks next to every crossing
    for x0, x1 in V_ROADS:
        for y in (y0 - 2, y0 - 1, y1 + 1, y1 + 2):
            if y <= 137:
                for x in range(x0, x1 + 1):
                    g[y][x] = "#"
        for x in (x0 - 2, x0 - 1, x1 + 1, x1 + 2):
            for y in range(y0, y1 + 1):
                g[y][x] = "#"
for x in (79, 80, 119, 120):                                 # avenue: to the plaza, to the park
    for y in range(68, 74):
        g[y][x] = "#"
paint(2, 138, 157, 149, ":")                                 # the quay
paint(0, 150, W - 1, H - 1, "~")                             # the water
for px in (18, 70, 118):                                     # three piers
    paint(px, 150, px + 3, 155, ".")
paint(64, 77, 95, 96, ":")                                   # the plaza
paint(104, 77, 135, 105, '"')                                # the park, with a cross of paths
paint(119, 77, 120, 105, ".")
paint(104, 90, 135, 91, ".")
paint(2, 2, 19, 10, " ")                                     # metro pocket: void around ...
paint(2, 4, 17, 8, ":")                                      # ... the platform
paint(144, 2, 157, 11, " ")                                  # rooftop pocket
paint(146, 2, 157, 9, ":")


# ------------------------------------------------------------------ buildings

SIGNS = ["neon_sign_a", "neon_sign_b", "neon_sign_c", "neon_sign_d", "neon_sign_e", "neon_sign_f"]


def building(x0, y0, x1, y1, height, style=None, roof=None, sign=None):
    b = {"x": x0, "y": y0, "w": x1 - x0 + 1, "h": y1 - y0 + 1, "height": height,
         "style": rng.randrange(8) if style is None else style, "roof": rng.randrange(4) if roof is None else roof}
    if sign:
        b["sign"] = sign
    blocks.append(b)
    return b


def fill(x0, y0, x1, y1, hmin, hmax, alley_p=0.25, maxside=17, street=True):
    """Buildings over a rectangle (BSP): splits the longer side while it is longer than maxside,
    sometimes leaving a 2-tile alley between the halves."""
    w, h = x1 - x0 + 1, y1 - y0 + 1
    if w <= maxside and h <= maxside or (w < 12 and h < 12):
        height = rng.randrange(hmin, hmax + 1, 8)
        sign = rng.choice(SIGNS) if street and rng.random() < 0.4 else None
        building(x0, y0, x1, y1, height, sign=sign)
        return
    gap = 2 if rng.random() < alley_p else 0
    if w >= h:
        cut = rng.randrange(x0 + 4, x1 - 4 - gap + 1)
        fill(x0, y0, cut, y1, hmin, hmax, alley_p, maxside, street)
        fill(cut + 1 + gap, y0, x1, y1, hmin, hmax, alley_p, maxside, street)
    else:
        cut = rng.randrange(y0 + 4, y1 - 4 - gap + 1)
        fill(x0, y0, x1, cut, hmin, hmax, alley_p, maxside, street)
        fill(x0, cut + 1 + gap, x1, y1, hmin, hmax, alley_p, maxside, street)


# row 0 (north of the north street)
fill(2, 11, 19, 25, 48, 104)                                                  # over the metro pocket
building(28, 15, 39, 25, 48, style=5, roof=1, sign="neon_sign_c")             # THE HIDEOUT
fill(28, 2, 39, 14, 56, 112)
building(40, 2, 41, 3, 32, style=2, roof=0)                                   # closes the back alley x 40-41
fill(42, 2, 55, 25, 64, 128)
fill(64, 2, 95, 25, 72, 144)
building(110, 8, 127, 25, 240, style=7, roof=3, sign="neon_sign_e")           # THE TOWER
fill(104, 2, 109, 25, 96, 160, street=False)
fill(110, 2, 127, 7, 96, 144, street=False)
building(128, 2, 129, 3, 32, style=2, roof=0)                                 # closes the tower alley
fill(130, 2, 135, 25, 96, 176)
fill(144, 12, 157, 25, 64, 128)                                               # under the rooftop pocket
# row 1 (between the north street and the avenue)
fill(2, 34, 19, 47, 56, 120)
fill(2, 50, 19, 64, 56, 120)                                                  # alley y 48-49 between
fill(28, 34, 40, 48, 48, 104)                                                 # the alley block: main alley x 41-42
building(28, 49, 29, 50, 32, style=2, roof=0)                                 # end of the side alley y 49-50
fill(28, 51, 40, 64, 48, 104)
building(43, 44, 52, 55, 40, style=6, roof=2, sign="neon_sign_b")             # ROOK'S BAR
fill(43, 34, 55, 43, 56, 112, alley_p=0)
fill(53, 44, 55, 55, 56, 96, alley_p=0)
fill(43, 56, 55, 64, 56, 112, alley_p=0)
fill(64, 34, 78, 64, 72, 160)                                                 # through-alley x 79-80
fill(81, 34, 95, 64, 72, 160)
fill(104, 34, 135, 48, 64, 152, alley_p=0.2)                                  # alley y 49-50
fill(104, 51, 135, 64, 64, 152, alley_p=0.2)
# row 2 (between the avenue and the south street)
fill(2, 77, 19, 105, 56, 120)
building(28, 77, 39, 86, 56, style=1, roof=1, sign="neon_sign_d")             # DR. MARA'S CLINIC
fill(40, 77, 55, 86, 56, 120)
fill(28, 89, 55, 105, 48, 104)                                                # alley y 87-88 between
fill(64, 97, 78, 105, 64, 128, alley_p=0)                                     # plaza south side
fill(81, 97, 95, 105, 64, 128, alley_p=0)
building(79, 105, 80, 105, 32, style=2, roof=0)                               # closes the plaza niche
# row 3 (between the south street and the dock road)
fill(2, 114, 19, 131, 40, 96)
fill(28, 114, 55, 131, 40, 96)
fill(64, 114, 95, 131, 40, 104)
fill(104, 114, 118, 131, 40, 96, alley_p=0)                                   # alley x 119-120
fill(121, 114, 135, 121, 40, 96, alley_p=0)
building(127, 122, 135, 123, 32, style=2, roof=0)                             # the niche y 122-123 ends here
fill(121, 124, 135, 131, 40, 96, alley_p=0)
# the overpass: concrete pillars on both sides of the deck
for y in (36, 44, 52, 60, 79, 87, 95, 103):
    for x in (147, 153):
        building(x, y, x + 1, y + 1, 96, style=3, roof=0)
paint(144, 34, 157, 64, ",")
paint(144, 77, 157, 105, ",")
# the scrapyard: fence (low walls), a gate gap at x 149-150, scrap heaps inside
building(144, 114, 148, 114, 24, style=2, roof=0)
building(151, 114, 157, 114, 24, style=2, roof=0)
building(144, 115, 144, 131, 24, style=2, roof=0)
building(145, 131, 157, 131, 24, style=2, roof=0)
for x0, y0, x1, y1, hh in ((147, 118, 149, 119, 32), (152, 121, 154, 123, 40), (146, 125, 148, 127, 24), (151, 126, 153, 127, 32)):
    building(x0, y0, x1, y1, hh, style=2, roof=0)
# the docks: three warehouses on the quay
building(28, 138, 49, 145, 72, style=2, roof=2, sign="neon_sign_f")           # warehouse_dock
building(80, 138, 95, 144, 56, style=2, roof=2)
building(124, 138, 141, 145, 64, style=2, roof=2)


# ------------------------------------------------------------------ entities

def ent(id_, kind, tx, ty, dir_=2, **kw):
    e = {"id": id_, "kind": kind, "x": c(tx), "y": c(ty), "dir": dir_}
    e.update(kw)
    ents.append(e)
    return e


# C39 places
ent("hideout_door", "entrance", 34, 26, 2, target="hideout")
ent("spawn", "spawn", 34, 27, 2)
ent("board_plaza", "jobboard", 80, 86, 2, sprite="prop_jobboard")
ent("alley_gate", "entrance", 41, 61, 2, target="run", a=1)
ent("scrapyard_gate", "entrance", 149, 113, 6, target="run", a=3)
ent("warehouse_dock", "entrance", 40, 146, 2, target="infil", a=0, b=0)
ent("tower_lobby", "entrance", 118, 26, 2, target="infil", a=2, b=2, flag="tower_pass")
ent("metro_stairs", "entrance", 90, 75, 2, target="warp:metro_platform")
ent("metro_platform", "entrance", 10, 7, 6, target="warp:metro_stairs")
ent("roof_door", "door", 30, 49, 0, target="warp:roof_glitch", a=4)
ent("roof_glitch", "entrance", 148, 8, 2, target="warp:roof_door")
# C38 cast
ent("vex", "npc", 82, 87, 4, sprite="npc_fixer_s", dialogue="vex", faction="fixers", hours=[0, 24])
ent("rook", "npc", 42, 47, 2, sprite="npc_rook_s", dialogue="rook", faction="jackals", hours=[14, 6])
ent("glitch", "npc", 152, 5, 2, sprite="npc_glitch_s", dialogue="glitch", faction="street", hours=[0, 24])
ent("unit7", "npc", 151, 56, 0, sprite="npc_unit7_s", dialogue="unit7", faction="machine", hours=[20, 6])
ent("han", "npc", 67, 82, 2, sprite="npc_han_s", dialogue="han", faction="street", hours=[10, 2])
ent("mara", "vendor", 34, 76, 6, sprite="npc_cyberdoc_s", dialogue="mara", target="vendor:clinic", hours=[8, 22])
ent("brick", "vendor", 60, 140, 2, sprite="npc_merchant_s", dialogue="brick", target="vendor:weapons", hours=[9, 21])
ent("moth", "vendor", 119, 152, 6, sprite="npc_moth_s", dialogue="moth", target="vendor:blackmarket", hours=[20, 6])
# terminals (a = RAM, b = credits), cameras
ent("term_alley", "terminal", 41, 37, 0, a=2, b=40, lore=12)
ent("term_plaza", "terminal", 93, 79, 4, a=3, b=60, lore=13)
ent("term_dock", "terminal", 100, 140, 2, a=3, b=80, lore=14)
ent("term_tower", "terminal", 106, 26, 2, a=5, b=150, lore=15)
ent("cam_plaza", "camera", 65, 78, 1)
ent("cam_avenue", "camera", 95, 66, 2)
ent("cam_dock", "camera", 52, 147, 7)
ent("cam_tower", "camera", 124, 27, 2)
ent("cam_park", "camera", 104, 78, 1)
# 12 shards in hidden corners (a = lore index)
for i, (tx, ty) in enumerate(((30, 50), (41, 4), (3, 4), (156, 3), (134, 104), (156, 40), (155, 129), (72, 155),
                              (128, 4), (80, 104), (2, 48), (126, 122))):
    ent(f"shard_{i + 1:02d}", "shard", tx, ty, 0, a=i)

# props
n = [0]


def prop(sprite, tx, ty, dir_=2, **kw):
    n[0] += 1
    return ent(f"p{n[0]:03d}_{sprite.replace('prop_', '')}", "prop", tx, ty, dir_, sprite=sprite, **kw)


for x in (8, 27, 46, 65, 84, 103, 122, 144):                # avenue lamps, both sides
    prop("prop_streetlamp", x, 65)
    prop("prop_streetlamp", x + 9, 76)
for x in range(12, 157, 26):                                 # side streets: one side each
    prop("prop_streetlamp", x, 33)
    prop("prop_streetlamp", x + 6, 107)
for x in (14, 54, 66, 106, 146):                             # the quay
    prop("prop_streetlamp", x, 148)
for tx, ty in ((66, 95), (93, 95), (93, 77), (108, 92), (131, 89), (120, 100)):   # plaza, park
    prop("prop_streetlamp", tx, ty)
for x0, x1 in V_ROADS:                                       # traffic lights on the avenue crossings
    prop("prop_traffic_light", x0 - 1, 67, 2)
    prop("prop_traffic_light", x1 + 1, 74, 6)
for tx, ty in ((18, 66), (47, 75), (86, 66), (126, 75), (12, 32), (90, 113)):
    prop("prop_hydrant", tx, ty)
for tx, ty in ((70, 92), (75, 92), (85, 92), (90, 92), (112, 89), (126, 92), (116, 98), (123, 82)):
    prop("prop_bench", tx, ty)
for tx, ty in ((44, 66), (110, 75), (150, 66)):
    prop("prop_busstop", tx, ty)
prop("prop_billboard", 62, 84, 0, hack=True)                 # hackable billboards (C30)
prop("prop_billboard_b", 97, 120, 0, hack=True)
prop("prop_billboard", 143, 50, 4)
prop("prop_billboard_b", 150, 6, 2)
prop("prop_billboard", 27, 120, 0)
for tx, ty in ((41, 44), (42, 55), (35, 49), (79, 40), (80, 58), (119, 117), (120, 128), (41, 20), (2, 49)):
    prop("prop_trashbags", tx, ty)
for tx, ty in ((42, 52), (80, 50), (128, 15), (145, 40), (146, 100)):
    prop("prop_dumpster", tx, ty)
for tx, ty in ((27, 66), (63, 74), (103, 33), (137, 107)):
    prop("prop_streetsign", tx, ty)
for tx, ty in ((40, 70), (110, 70), (60, 120), (140, 50)):
    prop("prop_manhole", tx, ty)
for tx, ty in ((56, 80), (95, 75), (15, 7), (37, 27)):
    prop("prop_vending", tx, ty)
for tx, ty in ((26, 147), (52, 141), (58, 146), (100, 146), (120, 140), (150, 122), (155, 117), (70, 150)):
    prop(rng.choice(("prop_crate_a", "prop_crate_b")), tx, ty)
for tx, ty in ((149, 3), (155, 7), (147, 5), (156, 9)):
    prop("prop_ac_unit", tx, ty)
prop("prop_ramen_stall", 66, 80)
for i, (tx, ty) in enumerate(((75, 66), (69, 75), (13, 75), (130, 66))):
    prop("prop_streetlamp" if i % 2 else "prop_bench", tx, ty)


# ------------------------------------------------------------------ lanes (C9)

for y0, y1, _ in H_ROADS:                                    # two one-way lanes per street
    lanes.append({"kind": "drive", "loop": False, "points": [[c(157), c(y0 + 1)], [c(2), c(y0 + 1)]]})
    lanes.append({"kind": "drive", "loop": False, "points": [[c(2), c(y1 - 1)], [c(157), c(y1 - 1)]]})
for x0, x1 in V_ROADS:
    lanes.append({"kind": "drive", "loop": False, "points": [[c(x0 + 1), c(2)], [c(x0 + 1), c(137)]]})
    lanes.append({"kind": "drive", "loop": False, "points": [[c(x1 - 1), c(137)], [c(x1 - 1), c(2)]]})
for (x0, x1) in COLS[1:4]:                                   # around the blocks on the sidewalks
    for (y0, y1) in ROWS[1:4]:
        lanes.append({"kind": "walk", "loop": True,
                      "points": [[c(x0 - 1), c(y0 - 1)], [c(x1 + 1), c(y0 - 1)], [c(x1 + 1), c(y1 + 1)], [c(x0 - 1), c(y1 + 1)]]})
for y in (66, 75):                                           # the length of the avenue
    lanes.append({"kind": "walk", "loop": False, "points": [[c(3), c(y)], [c(156), c(y)]]})
lanes.append({"kind": "walk", "loop": False, "points": [[c(3), c(27)], [c(156), c(27)]]})
lanes.append({"kind": "walk", "loop": False, "points": [[c(156), c(146)], [c(3), c(146)]]})   # the quay
lanes.append({"kind": "walk", "loop": True, "points": [[c(66), c(79)], [c(93), c(79)], [c(93), c(94)], [c(66), c(94)]]})   # plaza
lanes.append({"kind": "walk", "loop": False, "points": [[c(119), c(77)], [c(119), c(105)]]})  # park paths
lanes.append({"kind": "walk", "loop": False, "points": [[c(104), c(90)], [c(135), c(90)]]})
lanes.append({"kind": "walk", "loop": False, "points": [[c(41), c(34)], [c(42), c(64)]]})    # Rook's alley
lanes.append({"kind": "walk", "loop": False, "points": [[c(150), c(34)], [c(150), c(105)]]})  # under the overpass


doc = {
    "format": 1, "name": "neon_row", "title": "NEON ROW",
    "note": "District 1 (CITY_SPEC C38, C39). Authored by tools/city_author.py, then edited in the WORKSHOP.",
    "ground": ["".join(r) for r in g],
    "buildings": blocks,
    "entities": ents,
    "lanes": lanes,
}

if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(city.CITY_DIR, "neon_row.json")
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(out, "w") as f:
        f.write(city.dumps(doc))
