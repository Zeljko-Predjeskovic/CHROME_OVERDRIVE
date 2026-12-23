/* Enemy AI (COMBAT_SPEC 10, 11). The AI only writes Intents, exactly like the player's pad:
 * same actions, same frame data, same costs. Pure C, unit-tested on the PC. */
#ifndef AI_H
#define AI_H
#include <stdint.h>
#include "combat/combat.h"

#define AI_HISTORY     32          /* frames of the player's past the AI can look back */
#define AI_MELEE_TOKENS 2          /* spec default (10); the live value is g_tune.melee_tokens */
#define AI_THINK       10          /* new decision every 10 frames */

/* AI_SWARM (B20, V65-V67): appended after AI_RAZOR so saved / tabled kinds keep their numbers;
 * AI_BOSS (B21, V69-V77): the gang leader, appended after AI_SWARM */
typedef enum { AI_NONE, AI_STREET_PUNK, AI_GUNSLINGER, AI_DRONE, AI_RAZOR, AI_SWARM, AI_BOSS } AiKind;
#define AI_KIND_COUNT (AI_BOSS + 1)   /* size of every table indexed by AiKind */
#define AI_BOSS_STAGES 3               /* phases of the boss's decision table (V72) */
#define AI_GUN_TOKENS 2           /* spec 10: at most 2 shoot at the same time */

typedef struct {
    AiKind kind;
    int react;                     /* frames before it sees what the player does */
    int32_t think;                 /* own time until the next decision, fixed point */
    int token;                     /* holds a melee token */
    int gun_token;                 /* holds one of the AI_GUN_TOKENS (Gunslinger) */
    int32_t dash_cd;               /* own time before the next evasive dash (Gunslinger) */
    /* Razor (V20-V22) */
    int plan;                      /* lights in this chain, or -1 for a heavy */
    int hits_row;                  /* player hits taken without a 60-frame gap */
    int32_t quiet;                 /* own time since the last of them */
    int32_t guard_left;            /* own time it keeps holding a parry guard */
    int32_t od_warn, od_left, od_cd;
    int32_t hack_cd;               /* own time before it may hack again (Gunslinger, V31) */
    ActionId seen_act;             /* the player's action at the last look, to notice a new one */
    int seen_frame;
    int32_t cooldown;              /* own time before it may ask for a token again */
    int phase;                     /* 0 positioning, 1 attack pressed, 2 attack running */
    int circle;                    /* +1 / -1: which way it circles while waiting */
    float mx, my;                  /* stick held between decisions */
    uint32_t rng;
    /* boss (V72): its phase 0..2 (set by the game), chain ends in a heavy, own time to the next charge / barrage */
    int stage, combo_heavy;
    int32_t charge_cd, shoot_cd;
} AiBrain;

typedef struct {
    AiBrain b[CB_MAX_ACTORS];
    int player;
    float bound;                   /* arena half size for fleeing (0 = open field) */
    float hx[AI_HISTORY], hy[AI_HISTORY];
    uint32_t frames;               /* frames recorded */
    uint32_t hack_press;           /* frame + 1 of the last hack press: one enemy hack at a time (V31) */
} Ai;

void ai_init(Ai *ai, int player);
void ai_add(Ai *ai, int actor, AiKind kind, uint32_t seed);
/* call once per frame before combat_step; writes out[] only for actors with a brain */
void ai_step(Ai *ai, const Combat *c, Intent *out);
int  ai_tokens_in_use(const Ai *ai);
int  ai_gun_tokens_in_use(const Ai *ai);
int  ai_razor_reading(const Ai *ai, int actor);   /* Razor's blade glows: it may parry lights (V21) */
int  ai_od_warning(const Ai *ai, int actor);      /* cyan glitch: overdrive in under 30 frames (spec 9) */
void ai_boss_stage(Ai *ai, int actor, int stage); /* the boss enters phase `stage` (0..AI_BOSS_STAGES-1) */

#endif
