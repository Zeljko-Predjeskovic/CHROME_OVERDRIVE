/* Run mode (ROADMAP Phase 2, R21-R40 in docs/RUN_SPEC.md): the player walks through the rooms of
 * a RunMap. A room's doors open once all its waves are cleared; walking into an open door fades
 * to the next room, the player keeps HP, RAM, Overdrive and ammo; cleared rooms stay cleared.
 * Clearing the exit room wins the run; death shows a screen, then a new run with a new seed.
 * The endless waves of 1a stay as the other mode (debug menu "MODE"). Pure C: unit-tested. */
#ifndef GAME_RUN_FLOW_H
#define GAME_RUN_FLOW_H
#include <stdint.h>
#include "run/runmap.h"
#include "run/meta.h"

#define RUN_FADE         15         /* frames of the fade out, and again of the fade in (R31) */
#define RUN_CLEAR_HEAL_PCT 50       /* B17, R64: HP (percent of max) for clearing an area */
#define RUN_WAVE_PAUSE   90         /* frames between two waves of one room (B17, R65; was 45) */
#define RUN_DEAD_FRAMES  150        /* death screen, then the new run (same as RESTART_FRAMES) */
#define RUN_WON_MIN      60         /* the results screen ignores X for this long */
#define RUN_DOOR_ZONE    6          /* E from the wall: inside it, an open door takes the player */
#define RUN_ENTRY_IN     40         /* E inside the wall where the player appears */

typedef enum { RP_FIGHT, RP_OPEN, RP_FADE_OUT, RP_FADE_IN, RP_DEAD, RP_WON } RunPhase;

typedef struct {
    RunMap map;
    int room;                      /* current room */
    int next_room, next_door;      /* during RP_FADE_OUT */
    int wave;                      /* waves of this room already spawned */
    uint8_t cleared[RUN_ROOMS_MAX];
    uint8_t visited[RUN_ROOMS_MAX];
    RunPhase phase;
    int32_t timer;
    uint32_t seed;                 /* of this run */
    uint32_t frames;               /* run time */
    int depth_max;
    int shop_visits;               /* run_on_enter_shop calls this run (for the shop module) */
    MetaState meta;                /* survives runs; main.c loads and saves it */
    int meta_dirty;                /* set when meta changed; main.c saves and clears it */
    uint32_t new_unlocks;          /* unlocks earned by the run that just ended (screens) */
    int tier_bonus;                /* B23 (CITY_SPEC C3): a city job's tier raises every room's tier (HP) */
} RunState;

struct Game;
/* switches to run mode and starts a run with this seed in the start room */
void run_start(struct Game *g, uint32_t seed);
/* B23: a run for a city job of this tier (1 = normal; tier t adds t - 1 to every room's tier) */
void run_start_tier(struct Game *g, uint32_t seed, int tier);
/* called by game.c: sets up room 0 of a fresh run (player already reset) */
void run_begin(struct Game *g);
/* called by game.c every frame in run mode; returns 1 while the fight is frozen (fade, screens) */
int  run_frozen(const struct Game *g);
void run_update(struct Game *g, unsigned pressed);
/* after the per-frame arena clamp: room walls and pillars */
void run_constrain(struct Game *g);
/* hook for the shop module: the player just entered the shop room */
void run_on_enter_shop(struct Game *g, int room);
int  run_doors_open(const struct Game *g);
uint32_t run_next_seed(uint32_t seed);
/* debug and picture tests (B19): jump straight into room `to` as if entering the run there */
void run_debug_enter(struct Game *g, int to);
/* first room of this type in the current map, -1 if none */
int  run_find_room(const struct Game *g, int type, int need_pillars);

#endif
