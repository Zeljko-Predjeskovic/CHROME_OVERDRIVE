/* The gang leader boss (B21; COMBAT_SPEC 24, V69-V77; RUN_SPEC 14, R76-R80). One Actor with
 * three phases by HP. Each phase is a row of g_boss_phase: moveset, gun, walk speed, adds. The
 * AI (ai.c, AI_BOSS) reads only its phase; this module does the rest once per frame: the phase
 * floor, the roar between phases (invulnerable), banner and sounds, the adds, and the end of the
 * fight. Pure C, no PSP calls: unit-tested in tests/test_boss.c. */
#ifndef GAME_BOSS_H
#define GAME_BOSS_H
#include <stdint.h>
#include "combat/combat.h"

#define BOSS_NAME        "JACKAL KING"
#define BOSS_PHASES      3
/* its numbers are boss.body / boss.boss / boss.phases in data/enemies.json (g_enemy, EDITOR_SPEC D17) */
#define BOSS_HP          (g_enemy[AI_BOSS].body.hp)             /* V69: 1500, 500 per phase (x3 at the exit, R77) */
#define BOSS_POISE       (g_enemy[AI_BOSS].body.poise)          /* 180 */
#define BOSS_STAGGER     (g_enemy[AI_BOSS].boss.stagger_frames) /* frames staggered: 60 (5.2: enemies 60) */
#define BOSS_HURT        (g_enemy[AI_BOSS].boss.hurt)           /* E added to every reach against it: 8, a big body (V61 rule) */
#define BOSS_HACK_RESIST (g_enemy[AI_BOSS].boss.hack_resist)    /* V75: 50, every quickhack does half */
#define BOSS_FINISHER    (g_enemy[AI_BOSS].boss.finisher_pct)   /* V71: a finisher takes 3 % of its HP (not the elite's 20 %) */
#define BOSS_ROAR        (g_enemy[AI_BOSS].boss.roar_frames)    /* V74: frames of the invulnerable roar between two phases: 60 */
#define BOSS_ADDS_MAX    4          /* adds alive at once at most */

/* B24: the miniboss "Enforcer" (COMBAT_SPEC 25, V78-V84; RUN_SPEC 17, R101-R105). One phase, no
 * gang, no roar: it shares the boss's body rules and AI (step_boss), its numbers are enforcer.* in
 * data/enemies.json */
#define ENFORCER_NAME        "ENFORCER"
#define ENFORCER_HP          (g_enemy[AI_ENFORCER].body.hp)               /* V78: 400 (x2.0-2.5 in the elite room, R102) */
#define ENFORCER_POISE       (g_enemy[AI_ENFORCER].body.poise)            /* V81: 120 */
#define ENFORCER_STAGGER     (g_enemy[AI_ENFORCER].boss.stagger_frames)   /* V81: 60 */
#define ENFORCER_HURT        (g_enemy[AI_ENFORCER].boss.hurt)             /* V78: +6 E, a big body */
#define ENFORCER_HACK_RESIST (g_enemy[AI_ENFORCER].boss.hack_resist)      /* V82: 50, like the boss */
#define ENFORCER_FINISHER    (g_enemy[AI_ENFORCER].boss.finisher_pct)     /* V81: 10 % of its HP */
#define BOSS_INTRO       90         /* frames of the name banner when it appears */

/* a row per phase; the numbers come from boss.phases in data/enemies.json (ENEMY_BOSS_PHASE<k>_*) */
typedef struct {
    int hp_pct;                     /* the phase runs from the previous row's hp_pct down to this (0 = to death) */
    const Moveset *moves;
    const GunDef *gun;              /* NULL: no gun in this phase */
    int16_t move_pct;               /* walk speed, percent added (V44 mods) */
    int adds;                       /* Street Punks it calls when the phase starts (after the roar) */
    int add_guns;                   /* ... and Gunslingers */
    int refill_below;               /* V76: fewer adds than this alive: after refill_every frames it calls refill_n more */
    int refill_every, refill_n;
    int gang;                       /* V76: adds it may call in this phase in all (then it fights alone) */
    const char *banner;
} BossPhaseDef;
extern const BossPhaseDef g_boss_phase[BOSS_PHASES];

typedef struct {
    int actor;                      /* the boss's actor, -1 = no boss */
    int phase;                      /* 0..BOSS_PHASES-1 */
    int32_t roar;                   /* frames left of the roar, 0 = none */
    int intro;                      /* frames left of the name banner */
    int defeated;                   /* the boss of this fight died (the exit is won) */
    int adds[BOSS_ADDS_MAX];        /* its adds' actors, -1 = none */
    int32_t refill;                 /* frames until it calls more adds, 0 = not counting */
    int called;                     /* adds called in this phase */
    int hp_pct;                     /* adds' HP in percent (the room's tier, R63), 0 = 100 */
    int mini;                       /* B24: the Enforcer's actor, -1 = none */
    int mini_down;                  /* B24: Enforcers that fell in this room */
} BossState;

struct Game;
void boss_reset(BossState *b);
/* the HP at which phase `phase` ends: its floor (0 for the last) */
int  boss_phase_floor(int phase, int hp_max);
/* called by game.c when an AI_BOSS actor is spawned: stats, phase 1 */
void boss_setup(struct Game *g, int actor);
/* B21, R77: the boss and its adds get the room's tier HP (percent of the spec value) */
void boss_scale(struct Game *g, int hp_pct);
/* once per frame after the combat step (not in Infiltration): phases, roar, adds, the end */
void boss_update(struct Game *g);
/* the boss's actor while it lives, else -1 (HUD bar, music, bot) */
int  boss_active(const struct Game *g);
int  boss_phase(const struct Game *g);
int  boss_roaring(const struct Game *g);
/* frames into the roar (1-based) for the phase animation, 0 = none */
int  boss_roar_frame(const struct Game *g);
/* B24: called by game.c when an AI_ENFORCER actor is spawned: stats, banner, roar sound */
void miniboss_setup(struct Game *g, int actor);
/* the Enforcer's actor while it lives, else -1 (HUD bar, bot, tests) */
int  miniboss_active(const struct Game *g);
/* what the HUD bar shows (hud_art.c, draw.c): the boss, else the Enforcer (B24); 0 = no bar */
typedef struct {
    const char *name;
    float hp;                       /* 0..1 of hp_max */
    int phase, roar;
    int nphases;                    /* phase pips to draw: the boss's 3, the Enforcer none (B24) */
    int nticks;
    float tick[BOSS_PHASES - 1];    /* where the phases end, 0..1 */
} BossHud;
int  boss_hud(const struct Game *g, BossHud *h);

#endif
