/* HUD art names (B19): the ui sprites of chrome.pak (docs/ASSETS.md 5.7). */
#include <stddef.h>
#include "game/hud_names.h"

const char *hud_icon_melee(const Moveset *m) {
    if (m == &g_katana) return "icon_weapon_katana";
    if (m == &g_mono_hammer) return "icon_weapon_hammer";
    return NULL;
}

const char *hud_icon_gun(const GunDef *g) {
    if (g == &g_pistol) return "icon_weapon_pistol";
    if (g == &g_shotgun) return "icon_weapon_shotgun";
    return NULL;
}

const char *hud_icon_hack(HackId h) {
    switch (h) {
    case HACK_WEAPON_BLOCK: return "icon_hack_block";
    case HACK_SHORT_CIRCUIT: return "icon_hack_short";
    case HACK_OD_BREAK: return "icon_hack_odbreak";
    case HACK_OPTICS: return "icon_status_jammed";   /* enemy-only hack: its status picture */
    case HACK_CAM_LOOP:
    case HACK_SHUTDOWN: return "icon_camera_off";    /* B20, S15: Infiltration; the slot frame until it is in the pak */
    default: return NULL;
    }
}

const char *hud_icon_status(StatusId s) {
    switch (s) {
    case ST_BURN: return "icon_status_burn";
    case ST_SLOW: return "icon_status_slow";
    case ST_WEAPON_BLOCKED: return "icon_status_blocked";
    case ST_OPTICS_JAMMED: return "icon_status_jammed";
    case ST_STUN: return "icon_status_stun";
    case ST_OD_BLOCKED: return "icon_status_odblocked";
    default: return NULL;
    }
}

void hud_ram_pip(int k, int rmax, int *x, int *w) {
    if (rmax < 1) rmax = 1;
    /* pip edges at round(i * (W + 1) / rmax): whole pixels, 1 px gap, the last ends at W */
    int a = (k * (HUD_RAM_W + 1)) / rmax, b = ((k + 1) * (HUD_RAM_W + 1)) / rmax;
    *x = a;
    *w = b - a - 1;
}

int hud_minimap_icon(int t) {
    if (t >= ROOM_START && t <= ROOM_EXIT) return t;
    if (t == ROOM_CLINIC || t == ROOM_WEAPONS || t == ROOM_BLACKMARKET) return ROOM_SHOP;
    return ROOM_COMBAT;
}

char hud_minimap_letter(int t) {
    return t == ROOM_CLINIC ? '+' : t == ROOM_WEAPONS ? 'W' : t == ROOM_BLACKMARKET ? '?' : 0;
}
