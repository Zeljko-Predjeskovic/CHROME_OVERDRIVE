/* Movesets: the data from docs/COMBAT_SPEC.md (4.1 katana, 11 enemies).
 * An action with active == 0 and recovery == 0 does not exist in that moveset. */
#include "combat/combat.h"

/*                         startup active recovery damage poise hitstop step  range arc  flags cancel knock */
#define DASH_DEF          { 0,     14,    6,       0,     0,    0,      64,  0,    0,   0,    0,     0 }
#define GUARD_DEF         { 0,     0,     0,       0,     0,    0,      0,   0,    0,   0 }
#define FINISHER_DEF      { 6,     0,     34,      0,     0,    15,     0,   32,   360, 0,    0,     0 }

const Moveset g_katana = {
    .act = {
        [ACT_LIGHT1]      = { 5,  3, 14, 10, 8,  3, 6,  34, 120, 0, 1,  4 },
        [ACT_LIGHT2]      = { 5,  3, 14, 10, 8,  3, 6,  34, 120, 0, 1,  4 },
        [ACT_LIGHT3]      = { 8,  4, 22, 16, 15, 5, 10, 38, 160, 0, 8,  10 },
        [ACT_HEAVY]       = { 16, 5, 24, 24, 30, 7, 14, 40, 140, 0, 10, 18 },   /* charge: up to 38 / 48 */
        [ACT_HEAVY_COMBO] = { 10, 5, 24, 28, 40, 7, 16, 40, 140, 0, 10, 18 },
        [ACT_DASH_ATTACK] = { 3,  4, 16, 12, 10, 5, 20, 30, 90,  0, 6,  10 },
        [ACT_DASH]        = DASH_DEF,
        [ACT_FINISHER]    = FINISHER_DEF,
    },
    .light_cancel = 4,
};

const Moveset g_punk_knife = {
    .act = {
        [ACT_LIGHT1]      = { 16, 3, 18, 8, 10, 3, 4, 28, 100, 0, 1,  4 },
        [ACT_LIGHT2]      = { 14, 3, 20, 8, 10, 3, 4, 28, 100, 0, 1,  4 },
        [ACT_DASH]        = DASH_DEF,
        [ACT_FINISHER]    = FINISHER_DEF,
    },
    .light_cancel = 6,
};

/* 4.4 pistol:     startup rec dmg poise crit speed range radius mag reload idle assist weave knock */
/* Gunslinger (spec 11, V13): 30 frames of laser, then 3 shots 8 frames apart; slower bullets than the player's */
/*                               st  rec dmg poise crit speed  range   rad  mag rld idle assist  weave knock aim burst gap */
const GunDef g_jackal_pistol = { 3,  24, 5,  4,    0,   5.0f, 300.0f, 3.0f, 3,  60,  90, 180.0f, 0,    2.0f, 30, 3,    8 };
/* guard drone (spec 11, V16): laser, one shot; the AI pulls the trigger every 90 frames */
/*                          st  rec dmg poise crit speed  range   rad  mag rld idle assist  weave knock aim burst gap */
const GunDef g_drone_gun = { 3,  20, 6,  0,    0,   5.0f, 300.0f, 3.0f, 99, 60, 600, 180.0f, 0,    2.0f, 30, 1,    0 };
const GunDef g_pistol = { 3,     10, 6,  4,    10,  7.0f, 260.0f, 3.0f, 12, 45,    90,  15.0f, 24, 2.0f, 0, 1, 0 };
