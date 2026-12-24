/* Sprite animation selection (B18): which animation of chrome.pak an actor shows, which frame of
 * it, and which of the 5 drawn screen directions (the other 3 are mirrored). Pure C, no PSP calls,
 * host-tested in tests/test_anim.c. Drawing is in draw_sprites.c.
 *
 * Data-driven: k_rows in anim.c maps (character set, action key) to candidate sprite names; the
 * first candidate that exists in the pak (for the direction or a near one) is used, so new art is
 * picked up without code changes, and anything missing falls back to the graybox. */
#ifndef GAME_ANIM_H
#define GAME_ANIM_H
#include <stdint.h>
#include "combat/combat.h"

typedef enum { ANIM_SET_PLAYER, ANIM_SET_PUNK, ANIM_SET_GUNSLINGER, ANIM_SET_DRONE, ANIM_SET_RAZOR,
               ANIM_SET_SHIELD, ANIM_SET_MINIBOSS, ANIM_SET_BOSS, ANIM_SET_COUNT } AnimSet;

typedef enum { AK_IDLE, AK_MOVE, AK_DASH, AK_LIGHT1, AK_LIGHT2, AK_LIGHT3, AK_HEAVY, AK_DASH_ATTACK,
               AK_GUARD, AK_PARRY, AK_SHOOT, AK_AIM, AK_HACK, AK_ARM_BLADE, AK_SWITCH, AK_HIT,
               AK_STAGGER, AK_FINISHER, AK_DEATH, AK_FLY_LOW, AK_OD,
               AK_PHASE,              /* B21: the boss's roar between two phases */
               AK_HEAVY_COMBO,        /* B24: the heavy from the combo (the Enforcer's slam); else as AK_HEAVY */
               AK_COUNT } AnimKey;

/* what the actor struct alone does not say (drawing state, AI) */
typedef struct {
    AnimSet set;
    int moving;           /* walking this frame */
    int parry_t;          /* > 0: frames left of the parry animation (Game.parry_t) */
    int dead_t;           /* -1 alive, else frames since death */
    int od_warn;          /* Razor announces its Overdrive (ai_od_warning) */
    uint32_t tick;        /* game frame counter, for looping animations */
    int phase;            /* B21 boss: 0..2 picks the art set boss_p1/p2/p3 (missing names: p1's) */
    int roar;             /* B21 boss: frames into the roar between phases (1-based), 0 = none */
} AnimCtx;

/* which animation and the action timing it is spread over (frames, 1-based like Actor.frame) */
typedef struct { AnimKey key; int frame, startup, active, total; } AnimTiming;

/* frame count of sprite `name` in direction dir (PAK_DIR_*), 0 = missing */
typedef int (*AnimFrames)(void *ctx, const char *name, int dir);

typedef struct {
    char name[32];
    int dir;              /* PAK_DIR_* that exists */
    int mirror;           /* draw flipped left-right (sw, w, nw) */
    int frame, n;         /* frame index and frame count */
    AnimKey key;
} AnimPick;

void anim_timing(const Actor *a, const AnimCtx *c, AnimTiming *t);
/* frame index 0..n-1 for action frame f: `windup` animation frames over the startup, `strike`
 * over the active frames, the rest over the recovery (wind-up lines up with startup, H1) */
int  anim_spread(int f, int startup, int active, int total, int n, int windup, int strike);
/* screen facing (x right, y down) -> PAK_DIR_S..N; *mirror = 1 for the left half (sw, w, nw) */
int  anim_dir(float sx, float sy, int *mirror);
/* k-th direction to try when `dir` is not drawn (k = 0 is dir itself); 0 when out of choices */
int  anim_dir_fallback(int dir, int k);
/* the whole choice; 1 = found (out filled), 0 = nothing in the pak: draw the graybox */
int  anim_pick(const Actor *a, const AnimCtx *c, float sx, float sy, AnimFrames frames, void *ctx, AnimPick *out);
const char *anim_set_prefix(AnimSet s);
struct Game;
/* the art set of actor i (was draw_sprites.c set_of; Z2 records it with the figure) */
AnimSet anim_set_of(const struct Game *g, int i);
#endif
