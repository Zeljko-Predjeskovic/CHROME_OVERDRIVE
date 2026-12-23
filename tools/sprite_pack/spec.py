"""What every file name means: cell size, frame count, texture format, anchor (docs/ASSETS.md
section 5, A1/A2/A13). Unknown names still pack: square cells (or one frame) with a default anchor."""
from collections import namedtuple

DIRS = ("s", "se", "e", "ne", "n")
DIR_ID = {None: 0, "s": 1, "se": 2, "e": 3, "ne": 4, "n": 5}

# groups whose files end in a screen direction (A2); everything else is one image or one strip
DIRECTIONAL = ("player_", "punk_", "gunslinger_", "drone_", "shield_", "razor_", "miniboss_", "boss_",
               "npc_", "weapon_")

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
    if name.startswith(("player_", "punk_", "gunslinger_", "shield_", "razor_", "npc_")):
        return (64, 64)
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
    if name.startswith(("player_", "punk_", "gunslinger_", "shield_", "razor_", "npc_")) and cell == (64, 64):
        return (32, 58)                         # feet row 58, centre column 32 (art_rules 2)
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
