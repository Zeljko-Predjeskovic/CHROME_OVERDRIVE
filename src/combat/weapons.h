/* Weapon registry (B12): id -> definition and name, for loot, the merchant, the HUD and saves.
 * The definitions themselves are the Moveset / GunDef tables in movesets.c. Pure C. */
#ifndef COMBAT_WEAPONS_H
#define COMBAT_WEAPONS_H
#include "combat/combat.h"

typedef enum {
    WPN_NONE = -1,
    WPN_KATANA, WPN_MONO_HAMMER,              /* player melee */
    WPN_PISTOL, WPN_SHOTGUN,                  /* player guns */
    WPN_PUNK_KNIFE, WPN_JACKAL_PISTOL, WPN_DRONE_GUN,   /* enemy only */
    WPN_COUNT
} WeaponId;

typedef enum { WK_MELEE, WK_GUN } WeaponKind;

typedef struct {
    WeaponId id;
    WeaponKind kind;
    const char *name;          /* HUD text, upper case */
    const Moveset *melee;      /* WK_MELEE */
    const GunDef *gun;         /* WK_GUN */
    int player;                /* 1: can drop as loot / be sold to the player */
} WeaponDef;

const WeaponDef *weapon_get(WeaponId id);          /* NULL if out of range */
WeaponId weapon_of_melee(const Moveset *m);        /* WPN_NONE if not registered */
WeaponId weapon_of_gun(const GunDef *g);
const char *weapon_melee_name(const Moveset *m);   /* "-" for none or unknown */
const char *weapon_gun_name(const GunDef *g);
/* equips a registered weapon: melee into `slot` (0/1), guns ignore the slot; returns 1 on success */
int weapon_equip(Actor *a, WeaponId id, int slot);

#endif
