/* Weapon registry (weapons.h). One row per weapon; new weapons are a Moveset / GunDef in
 * movesets.c plus one line here. */
#include "combat/weapons.h"

static const WeaponDef k_weapons[WPN_COUNT] = {
    [WPN_KATANA]        = { WPN_KATANA,        WK_MELEE, "KATANA",      &g_katana,      0,                 1 },
    [WPN_MONO_HAMMER]   = { WPN_MONO_HAMMER,   WK_MELEE, "MONO HAMMER", &g_mono_hammer, 0,                 1 },
    [WPN_PISTOL]        = { WPN_PISTOL,        WK_GUN,   "PISTOL",      0,              &g_pistol,         1 },
    [WPN_SHOTGUN]       = { WPN_SHOTGUN,       WK_GUN,   "SHOTGUN",     0,              &g_shotgun,        1 },
    [WPN_PUNK_KNIFE]    = { WPN_PUNK_KNIFE,    WK_MELEE, "KNIFE",       &g_punk_knife,  0,                 0 },
    [WPN_JACKAL_PISTOL] = { WPN_JACKAL_PISTOL, WK_GUN,   "JACKAL",      0,              &g_jackal_pistol,  0 },
    [WPN_DRONE_GUN]     = { WPN_DRONE_GUN,     WK_GUN,   "DRONE GUN",   0,              &g_drone_gun,      0 },
};

const WeaponDef *weapon_get(WeaponId id) {
    return id >= 0 && id < WPN_COUNT ? &k_weapons[id] : 0;
}

WeaponId weapon_of_melee(const Moveset *m) {
    for (int i = 0; i < WPN_COUNT; i++) if (m && k_weapons[i].melee == m) return (WeaponId)i;
    return WPN_NONE;
}
WeaponId weapon_of_gun(const GunDef *g) {
    for (int i = 0; i < WPN_COUNT; i++) if (g && k_weapons[i].gun == g) return (WeaponId)i;
    return WPN_NONE;
}
const char *weapon_melee_name(const Moveset *m) {
    const WeaponDef *w = weapon_get(weapon_of_melee(m));
    return w ? w->name : "-";
}
const char *weapon_gun_name(const GunDef *g) {
    const WeaponDef *w = weapon_get(weapon_of_gun(g));
    return w ? w->name : "-";
}

int weapon_equip(Actor *a, WeaponId id, int slot) {
    const WeaponDef *w = weapon_get(id);
    if (!w) return 0;
    if (w->kind == WK_GUN) { combat_equip_gun(a, w->gun); return 1; }
    if (slot < 0 || slot > 1) return 0;
    combat_equip_melee(a, slot, w->melee);
    return 1;
}
