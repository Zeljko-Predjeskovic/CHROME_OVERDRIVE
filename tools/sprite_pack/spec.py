"""What every file name means: cell size, frame count, texture format, anchor (docs/ASSETS.md
section 5, A1/A2/A13). Unknown names still pack: square cells (or one frame) with a default anchor."""
from collections import namedtuple

DIRS = ("s", "se", "e", "ne", "n")
DIR_ID = {None: 0, "s": 1, "se": 2, "e": 3, "ne": 4, "n": 5}

# groups whose files end in a screen direction (A2); everything else is one image or one strip
DIRECTIONAL = ("player_", "punk_", "gunslinger_", "drone_", "shield_", "razor_", "miniboss_", "boss_",
               "npc_", "weapon_", "civ_", "car_")

# kind: sprite (billboard / 2D, packed into atlases), texture (tiles: own page), ref (not packed),
# xmb (EBOOT images, copied to assets/build/xmb). fmt 4 = T4 (16-colour CLUT), 8 = T8 (master CLUT).
Spec = namedtuple("Spec", "kind cell frames fmt anchor fx")

# frame counts of docs/ASSETS.md section 5 (name without direction)
FRAMES = {
    "player_idle": 4, "player_run": 6, "player_dash": 3,
    "player_katana_light1": 4, "player_katana_light2": 4, "player_katana_light3": 5, "player_katana_heavy": 6,
    "player_hammer_light1": 5, "player_hammer_light2": 5, "player_hammer_heavy": 7,
    "player_guard": 2, "player_parry": 3, "player_shoot": 3, "player_hack": 3, "player_armblade": 4,
    "player_switch": 2, "player_hit": 2, "player_stagger": 4, "player_finisher_katana": 8, "player_death": 6,
    "weapon_pistol": 2, "weapon_shotgun": 2, "portrait_player": 1,
    "punk_idle": 4, "punk_run": 6, "punk_attack": 5, "punk_hit": 2, "punk_stagger": 4, "punk_death": 6,
    "shield_idle": 4, "shield_run": 6, "shield_attack": 5, "shield_hit": 2, "shield_stagger": 4,
    "shield_death": 6, "shield_block": 2,
    "gunslinger_idle": 4, "gunslinger_run": 6, "gunslinger_aim": 2, "gunslinger_shoot": 3,
    "gunslinger_hack": 3, "gunslinger_hit": 2, "gunslinger_stagger": 4, "gunslinger_death": 6,
    "drone_fly": 4, "drone_shoot": 3, "drone_low": 2, "drone_hit": 2, "drone_death": 5,
    "razor_idle": 4, "razor_run": 6, "razor_dash": 3, "razor_katana_light1": 4, "razor_katana_light2": 4,
    "razor_katana_light3": 5, "razor_katana_heavy": 6, "razor_guard": 2, "razor_parry": 3, "razor_hit": 2,
    "razor_stagger": 4, "razor_death": 6, "razor_od": 2,
    "miniboss_idle": 4, "miniboss_walk": 6, "miniboss_attack1": 6, "miniboss_attack2": 6,
    "miniboss_attack3": 6, "miniboss_hit": 2, "miniboss_stagger": 4, "miniboss_death": 8,
    "npc_merchant_idle": 4, "npc_cyberdoc_idle": 4, "npc_fixer_idle": 4,
    "npc_merchant": 4, "npc_cyberdoc": 4, "npc_fixer": 4,
    "fx_slash_light": 4, "fx_slash_heavy": 5, "fx_slam_ring": 6, "fx_hit_spark": 4, "fx_parry_flash": 4,
    "fx_muzzle": 2, "fx_bullet": 1, "fx_shock_trail": 4, "fx_hack_glyphs": 6, "fx_od_glitch": 4,
    "fx_dust": 4, "fx_explosion_small": 6, "fx_oil_splat": 3, "fx_blood_splat": 3, "fx_puddle_ripple": 4,
    "icon_pickup_credits": 2, "icon_pickup_ram": 2, "icon_pickup_hp": 2, "icon_pickup_item": 2,
    "prop_lantern": 2, "minimap_icons": 6,
    # B20 (A29, A30): stealth facility props (state props: frame 0 shut, 1 open), hostage, mini drone
    "prop_terminal": 4, "prop_server_rack": 4, "prop_vault_door": 2, "prop_keycard": 2,
    "prop_door_locked": 2, "prop_exit_hatch": 2, "prop_camera": 2, "npc_hostage": 4,
    "drone_mini_fly": 4, "drone_mini_shoot": 3, "drone_mini_low": 2, "drone_mini_hit": 2, "drone_mini_death": 5,
    # B21 (HUB_SPEC H24): the hideout's records wall (screen flicker)
    "prop_hub_records": 2,
}

# cells that are not square or not the group default
CELLS = {
    "fx_slash_heavy": (128, 64), "fx_slam_ring": (128, 64), "fx_shock_trail": (32, 16), "fx_dust": (32, 16),
    "fx_puddle_ripple": (16, 8), "fx_muzzle": (16, 16), "fx_bullet": (8, 8), "fx_hit_spark": (32, 32),
    "fx_hack_glyphs": (32, 32), "fx_oil_splat": (32, 32), "fx_blood_splat": (32, 32),
    "prop_lantern": (16, 32), "prop_streetlamp": (16, 64), "prop_dumpster": (64, 32), "prop_vending": (32, 64),
    "prop_ramen_stall": (128, 64), "prop_pillar": (32, 64), "prop_blackmarket_crate": (64, 32),
    "prop_merchant_stand": (64, 64), "prop_cyberdoc_chair": (64, 64), "prop_weapon_rack": (64, 64),   # B21 (PROGRESSION_SPEC R94)
    "tex_roof_edge": (64, 32), "tex_railing": (64, 32), "tex_pipe_cable": (64, 32), "tex_skyline_far": (256, 128),
    "hud_frame_top_left": (128, 64), "hud_frame_slot": (32, 32), "card_frame": (128, 128),
    "shop_frame": (256, 256), "minimap_icons": (8, 8), "font_main": (128, 64), "logo_title": (256, 64),
    "title_background": (480, 272), "portrait_player": (64, 64),
    # B20 (A29-A31)
    "prop_terminal": (32, 64), "prop_server_rack": (32, 64), "prop_vault_door": (64, 64), "prop_keycard": (16, 16),
    "prop_door_locked": (64, 64), "prop_exit_hatch": (64, 32), "prop_camera": (32, 32), "prop_desk": (64, 32),
    "prop_locker": (32, 64), "tex_wall_facility_a": (64, 128), "hud_obj_panel": (128, 40),
    "hud_frame_bottom_right": (160, 32), "icon_alert_suspicious": (16, 16), "icon_alert_spotted": (16, 16),
    "ICON0": (144, 80), "PIC1": (480, 272), "PIC0": (310, 180),
    # B21 (HUB_SPEC H24): hideout props
    "prop_hub_couch": (64, 32), "prop_hub_records": (32, 64),
}

# T8 with the shared master CLUT: world and big UI images (up to the whole palette)
T8_PREFIX = ("tex_", "prop_", "neon_sign_", "hud_", "card_frame", "shop_frame", "logo_title", "title_background")


def parse(stem):
    """File stem -> (name, dir). Only character groups carry a direction suffix."""
    if stem.startswith(DIRECTIONAL):
        head, _, tail = stem.rpartition("_")
        if tail in DIRS and head:
            return head, tail
    return stem, None


def _default_cell(name):
    if name.startswith("drone_mini_"):
        return (24, 24)                         # B20 (A30): the swarm's mini drone, half size
    if name.startswith("drone_"):
        return (48, 48)
    if name.startswith(("miniboss_", "boss_")):
        return (128, 128)
    if name.startswith("weapon_"):
        return (32, 16)
    if name.startswith(("player_", "punk_", "gunslinger_", "shield_", "razor_", "npc_", "civ_", "portrait_")):
        return (64, 64)
    if name.startswith("car_"):
        return (96, 64)                         # B23 (CITY_SPEC C35): cars, 1 frame per direction
    if name.startswith(("tex_wall_brick", "tex_wall_concrete")):
        return (64, 128)
    if name.startswith(("tex_", "neon_sign_")):
        return (64, 64)
    if name.startswith(("icon_status_", "icon_pickup_")):
        return (16, 16)
    if name.startswith("icon_"):
        return (32, 32)
    if name.startswith("fx_"):
        return (64, 64)
    if name.startswith("prop_"):
        return (32, 32)
    return None


def _anchor(name, cell):
    w, h = cell
    if name.startswith("drone_mini_"):
        return (12, 20)                         # B20: half of the drone's (24, 40)
    if name.startswith("drone_"):
        return (24, 40)                         # the drone's centre (art_rules 2)
    if name.startswith(("miniboss_", "boss_")):
        return (64, 116)
    if name.startswith(("player_", "punk_", "gunslinger_", "shield_", "razor_", "npc_", "civ_")) and cell == (64, 64):
        return (32, 58)                         # feet row 58, centre column 32 (art_rules 2)
    if name.startswith("car_"):
        return (w // 2, 58)                     # B23: wheels on row 58, the car's centre column
    if name.startswith("weapon_"):
        return (16, 8)                          # weapon_grip of the art (player_anchors.json)
    if name.startswith(("prop_", "neon_sign_")):
        return (w // 2, h - 1)                  # bottom centre on the ground
    if name.startswith("fx_"):
        return (w // 2, h // 2)
    return (0, 0)                               # UI: top left


def anchor_for(name, cell):
    """Anchor for the cell size a file really has (signs and UI images come in several sizes)."""
    return _anchor(name, cell)



# ---------------------------------------------------------------------------------------------
# B23 open city "NEON ROW" (docs/CITY_SPEC.md C33-C38, docs/ASSETS.md "City (B23)").
# CITY: every city file stem -> (group folder under assets/fix, cell (w, h), frames). The art
# (tools/art/city_*.py) writes exactly these files; tools/art/test_city_pack.py checks that each
# exists and packs with this cell, frame count and anchor.
CITY_GROUND = ("road", "road_line", "sidewalk", "crosswalk", "plaza", "alley", "park", "water")
CITY_FACADE_STYLES = ("concrete", "glass", "brick", "warehouse", "shopfront", "megatower", "shanty", "corp")
CITY_ROOFS = ("tar", "gravel", "solar", "helipad")
CITY_CIVS = "abcdef"
CITY_CARS = "abc"
CITY_NPCS = ("rook", "glitch", "unit7", "han", "moth")
CITY_PORTRAITS = ("vex", "rook", "glitch", "unit7", "han", "mara", "brick", "moth")
# props: name -> (cell, frames); frame meaning in docs/ASSETS.md "City (B23)"
CITY_PROPS = {
    "prop_hydrant": ((16, 32), 1), "prop_bench": ((64, 32), 1), "prop_busstop": ((64, 64), 1),
    "prop_billboard": ((64, 64), 1), "prop_billboard_b": ((64, 64), 1), "prop_trashbags": ((32, 32), 1),
    "prop_streetsign": ((16, 64), 1), "prop_traffic_light": ((32, 64), 2), "prop_manhole": ((32, 16), 1),
    "prop_jobboard": ((32, 64), 2), "prop_city_terminal": ((32, 64), 2), "prop_door_city": ((32, 64), 2),
    "prop_entrance_marker": ((32, 16), 2), "prop_shard": ((16, 32), 4), "prop_street_cam": ((32, 64), 2),
    "prop_lamp_glow": ((64, 32), 1),
}
CITY_UI = {
    "ui_dialogue_frame": ((32, 32), 1), "ui_job_card": ((192, 96), 1),
    "hud_clock_sun": ((16, 16), 1), "hud_clock_moon": ((16, 16), 1), "hud_job_arrow": ((16, 16), 8),
    "icon_talk": ((16, 16), 1), "icon_enter": ((16, 16), 1), "icon_jobs": ((16, 16), 1), "icon_hack": ((16, 16), 1),
}
CITY_UI_SLICE = 10          # ui_dialogue_frame: 9-slice source, corners 10 x 10 px (docs/ASSETS.md)


def _city_manifest():
    m = {}
    for g in CITY_GROUND:
        m["tex_city_" + g] = ("world", (32, 32), 1)
    for k in range(len(CITY_FACADE_STYLES)):
        for t in ("day", "night"):
            m["tex_facade_%d_%s" % (k, t)] = ("world", (64, 64), 1)
    for k in range(len(CITY_ROOFS)):
        m["tex_roof_%d" % k] = ("world", (32, 32), 1)
    for n, (cell, fr) in CITY_PROPS.items():
        m[n] = ("prop", cell, fr)
    for n in CITY_NPCS:
        m["npc_%s_s" % n] = ("prop", (64, 64), 4)
    for c in CITY_CIVS:
        for d in DIRS:
            m["civ_%s_walk_%s" % (c, d)] = ("prop", (64, 64), 6)
        m["civ_%s_idle_s" % c] = ("prop", (64, 64), 4)
    for c in CITY_CARS:
        for d in DIRS:
            m["car_%s_%s" % (c, d)] = ("prop", (96, 64), 1)
    for n in CITY_PORTRAITS:
        m["portrait_" + n] = ("ui", (64, 64), 1)
    for n, (cell, fr) in CITY_UI.items():
        m[n] = ("ui", cell, fr)
    return m


CITY = _city_manifest()
CITY_NAMES = frozenset(parse(stem)[0] for stem in CITY)
# pak order inside the city block (after everything the run needs, so a page limit never drops run art;
# CITY_SPEC C80). With today's GFX_PAGES_MAX 96 only the first 16 city pages load, so the order is
# "what the city cannot do without": ground, the dialogue / job UI, the five contacts and their portraits,
# props, the day facades (run walls can stand in), then civilians, cars, roofs and the night facades.
CITY_ORDER = ("tex_city_", "ui_", "hud_", "icon_", "npc_", "portrait_", "prop_",
              "tex_facade_0_day", "tex_facade_1_day", "tex_facade_2_day", "tex_facade_3_day",
              "tex_facade_4_day", "tex_facade_5_day", "tex_facade_6_day", "tex_facade_7_day",
              "civ_", "car_", "tex_roof_", "tex_facade_")


def is_city(name):
    """True for the B23 city art (packed after the run's pages)."""
    return name in CITY_NAMES


def city_rank(name):
    for i, p in enumerate(CITY_ORDER):
        if name.startswith(p):
            return i
    return len(CITY_ORDER)


for _stem, (_g, _cell, _fr) in CITY.items():
    _n = parse(_stem)[0]
    CELLS.setdefault(_n, _cell)
    if _fr > 1:
        FRAMES.setdefault(_n, _fr)

def info(name):
    if name.endswith("_ref"):
        return Spec("ref", None, 1, 0, (0, 0), False)
    if name.upper() in ("ICON0", "PIC0", "PIC1"):
        return Spec("xmb", CELLS[name.upper()], 1, 0, (0, 0), False)
    cell = CELLS.get(name) or _default_cell(name)
    frames = FRAMES.get(name)
    if name.startswith("tex_"):
        return Spec("texture", cell, frames, 8, (0, 0), False)   # own page each: tiles with GU_REPEAT
    fmt = 8 if name.startswith(T8_PREFIX) else 4
    anchor = _anchor(name, cell) if cell else None
    return Spec("sprite", cell, frames, fmt, anchor, name.startswith("fx_"))
