/* Enemy AI (COMBAT_SPEC 10, 11). The AI only writes Intents, exactly like the player's pad:
 * same actions, same frame data, same costs. Pure C, unit-tested on the PC. */
#ifndef AI_H
#define AI_H
#include <stdint.h>
#include "combat/combat.h"

#define AI_HISTORY     32          /* frames of the player's past the AI can look back */
#define AI_MELEE_TOKENS 2          /* at most 2 enemies attack the player in melee at once (10) */
#define AI_THINK       10          /* new decision every 10 frames */

typedef enum { AI_NONE, AI_STREET_PUNK } AiKind;

typedef struct {
    AiKind kind;
    int react;                     /* frames before it sees what the player does */
    int32_t think;                 /* own time until the next decision, fixed point */
    int token;                     /* holds a melee token */
    int32_t cooldown;              /* own time before it may ask for a token again */
    int phase;                     /* 0 positioning, 1 attack pressed, 2 attack running */
    int circle;                    /* +1 / -1: which way it circles while waiting */
    float mx, my;                  /* stick held between decisions */
    uint32_t rng;
} AiBrain;

typedef struct {
    AiBrain b[CB_MAX_ACTORS];
    int player;
    float hx[AI_HISTORY], hy[AI_HISTORY];
    uint32_t frames;               /* frames recorded */
} Ai;

void ai_init(Ai *ai, int player);
void ai_add(Ai *ai, int actor, AiKind kind, uint32_t seed);
/* call once per frame before combat_step; writes out[] only for actors with a brain */
void ai_step(Ai *ai, const Combat *c, Intent *out);
int  ai_tokens_in_use(const Ai *ai);

#endif
