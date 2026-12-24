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
    .charge_max = 40, .charge_dmg = 38, .charge_poise = 48,   /* 4.1: grows smoothly over 40 frames */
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
/* Gunslinger (spec 11, V13): 30 frames of laser, then 3 shots 8 frames apart; slower bullets than the player's.
 * Damage, laser, burst and gap come from data/enemies.json (gunslinger.gun: 5, 30, 3, 8). */
/*                               st  rec dmg                          poise crit speed  range   rad  mag rld idle assist  weave knock */
const GunDef g_jackal_pistol = { 3,  24, ENEMY_GUNSLINGER_GUN_DAMAGE, 4,    0,   5.0f, 300.0f, 3.0f, 3,  60,  90, 180.0f, 0,    2.0f,
                                 ENEMY_GUNSLINGER_GUN_AIM_FRAMES, ENEMY_GUNSLINGER_GUN_BURST, ENEMY_GUNSLINGER_GUN_BURST_GAP, 1, 0 };
/*                               aim                              burst                       gap                    pellets spread */
/* guard drone (spec 11, V16): laser, one shot; the AI pulls the trigger every 90 frames (drone.fire_period).
 * Damage, laser, burst and gap from data/enemies.json (drone.gun: 6, 30, 1, 0); the swarm fires it too. */
/*                          st  rec dmg                     poise crit speed  range   rad  mag rld idle assist  weave knock */
const GunDef g_drone_gun = { 3,  20, ENEMY_DRONE_GUN_DAMAGE, 0,    0,   5.0f, 300.0f, 3.0f, 99, 60, 600, 180.0f, 0,    2.0f,
                             ENEMY_DRONE_GUN_AIM_FRAMES, ENEMY_DRONE_GUN_BURST, ENEMY_DRONE_GUN_BURST_GAP, 1, 0 };
/*                           aim                         burst                  gap                    pellets spread */
const GunDef g_pistol = { 3,     10, 6,  4,    10,  7.0f, 260.0f, 3.0f, 12, 45,    90,  15.0f, 24, 2.0f, 0, 1, 0, 1, 0 };

/* B12 mono hammer (V35-V37): slow and committing, but it does not flinch. Two-hit light chain,
 * super armor on both heavies, the heavy charges in 3 levels (20 / 40 / 60 frames) and at level 3
 * becomes a slam all around (64 E, 360 degrees).
 *                         startup active recovery damage poise hitstop step  range arc  flags          cancel knock */
const Moveset g_mono_hammer = {
    .act = {
        [ACT_LIGHT1]      = { 10, 4, 20, 18, 18, 5, 4,  38, 150, 0,             1,  8 },
        [ACT_LIGHT2]      = { 12, 4, 26, 22, 24, 6, 6,  40, 180, 0,             1,  14 },
        [ACT_HEAVY]       = { 22, 6, 30, 30, 45, 8, 4,  44, 140, AF_SUPERARMOR, 12, 20 },
        [ACT_HEAVY_COMBO] = { 16, 6, 30, 34, 50, 8, 6,  44, 160, AF_SUPERARMOR, 12, 20 },
        [ACT_DASH_ATTACK] = { 6,  5, 22, 16, 20, 6, 16, 36, 120, 0,             8,  12 },
        [ACT_DASH]        = DASH_DEF,
        [ACT_FINISHER]    = FINISHER_DEF,
    },
    .light_cancel = 8,
    .charge_max = 60, .charge_levels = 3, .charge_dmg = 60, .charge_poise = 90,
    .charge_range = 64.0f, .charge_arc = 360.0f,
};

/* B12 shotgun (V38, V39): 6 pellets over 30 degrees, short range, much poise up close.
 *                         st rec dmg poise crit speed range   rad   mag rld  idle assist weave knock aim burst gap pellets spread */
const GunDef g_shotgun = { 5, 24, 4,  7,    0,   8.0f, 110.0f, 2.0f, 4,  75,  120, 20.0f, 24,   1.0f, 0,  1,    0,  6,      30.0f };

/* B21 gang leader boss (COMBAT_SPEC 24, V69-V77). One moveset per phase; the AI picks from it.
 * Signals (spec 9): white (parryable) startups >= 14 frames, red (unparryable) >= 24, the red
 * area attacks (arc 360) >= 40. The boss has no dash. AF_LUNGE: the charge stands through its
 * wind-up and covers its 150 E in the active frames (V70).
 *                         startup active recovery damage poise hitstop step   range arc  flags                                   cancel knock */
#define BOSS_RED  (AF_UNPARRYABLE | AF_SUPERARMOR)
const Moveset g_boss_p1 = {   /* phase 1, the coat: cleaver chain of 3, shoulder charge */
    .act = {
        [ACT_LIGHT1]      = { 18, 4,  22, 12, 18, 4, 8,    42, 120, 0,                  0, 6  },
        [ACT_LIGHT2]      = { 16, 4,  24, 12, 18, 4, 8,    42, 120, 0,                  0, 6  },
        [ACT_LIGHT3]      = { 22, 5,  32, 18, 30, 6, 12,   46, 150, 0,                  0, 14 },
        [ACT_HEAVY]       = { 30, 14, 40, 22, 40, 6, 150,  30, 100, BOSS_RED | AF_LUNGE, 0, 30 },
        [ACT_FINISHER]    = FINISHER_DEF,
    },
    .light_cancel = 6,
};
const Moveset g_boss_p2 = {   /* phase 2, coat off: chain of 2, jump slam with a shock ring all around */
    .act = {
        [ACT_LIGHT1]      = { 16, 4,  22, 13, 20, 4, 8,    42, 120, 0,                  0, 6  },
        [ACT_LIGHT2]      = { 14, 4,  24, 13, 20, 4, 8,    42, 120, 0,                  0, 6  },
        [ACT_HEAVY]       = { 40, 6,  44, 24, 40, 7, 0,    72, 360, BOSS_RED,           0, 26 },
        [ACT_FINISHER]    = FINISHER_DEF,
    },
    .light_cancel = 5,
};
const Moveset g_boss_p3 = {   /* phase 3, overdrive: chain of 3 with short recovery, charge, spin slam from the chain */
    .act = {
        [ACT_LIGHT1]      = { 14, 4,  16, 14, 20, 4, 10,   44, 130, 0,                  0, 6  },
        [ACT_LIGHT2]      = { 14, 4,  16, 14, 20, 4, 10,   44, 130, 0,                  0, 6  },
        [ACT_LIGHT3]      = { 16, 5,  24, 20, 32, 6, 14,   48, 160, 0,                  0, 14 },
        [ACT_HEAVY]       = { 24, 12, 30, 22, 40, 6, 150,  30, 100, BOSS_RED | AF_LUNGE, 0, 30 },
        [ACT_HEAVY_COMBO] = { 40, 8,  36, 26, 45, 8, 0,    64, 360, BOSS_RED,           0, 26 },
        [ACT_FINISHER]    = FINISHER_DEF,
    },
    .light_cancel = 4,
};
/* the arm cannon (V73): 36 frames of laser, then 3 shots 10 frames apart, each a fan of 3 over 20 degrees.
 * Damage, laser, burst and gap from data/enemies.json (boss.gun: 7, 36, 3, 10).
 *                             st  rec dmg                    poise crit speed  range   rad  mag rld idle assist  weave knock */
const GunDef g_boss_cannon = { 3,  30, ENEMY_BOSS_GUN_DAMAGE, 6,    0,   5.0f, 320.0f, 3.0f, 99, 60, 600, 180.0f, 0,    3.0f,
                               ENEMY_BOSS_GUN_AIM_FRAMES, ENEMY_BOSS_GUN_BURST, ENEMY_BOSS_GUN_BURST_GAP, 3, 20.0f };
/*                             aim                        burst                 gap                       pellets spread */

/* B24 miniboss "Enforcer" (COMBAT_SPEC 25, V79): a heavy Chrome Jackals bruiser with a chrome arm.
 * White 2-hit combo (overhead hammer fist, backhand), red shoulder charge (AF_LUNGE like the boss's,
 * V70), and from the end of the combo a red ground slam with a shock ring all around. No dash.
 *                         startup active recovery damage poise hitstop step   range arc  flags                                   cancel knock */
const Moveset g_enforcer = {
    .act = {
        [ACT_LIGHT1]      = { 18, 4,  24, 12, 18, 4, 6,    40, 120, 0,                  0, 6  },
        [ACT_LIGHT2]      = { 16, 4,  30, 14, 22, 5, 8,    40, 140, 0,                  0, 12 },
        [ACT_HEAVY]       = { 30, 14, 44, 20, 40, 6, 140,  30, 100, BOSS_RED | AF_LUNGE, 0, 30 },
        [ACT_HEAVY_COMBO] = { 42, 6,  46, 22, 40, 7, 0,    64, 360, BOSS_RED,           0, 26 },
        [ACT_FINISHER]    = FINISHER_DEF,
    },
    .light_cancel = 6,
};
