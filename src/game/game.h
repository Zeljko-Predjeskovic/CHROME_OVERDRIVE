/* Graybox arena (prototype 1a): waves of Street Punks, restart on death, camera, and the
 * feedback of COMBAT_SPEC 12 (shake, flashes, banners). Pure C, no PSP calls: unit-tested
 * on the PC. Drawing is in draw.c. */
#ifndef GAME_H
#define GAME_H
#include <stdint.h>
#include "combat/combat.h"
#include "combat/ai.h"
#include "game/stats.h"
#include "input.h"
#include "game/run_flow.h"
#include "game/progress_flow.h"
#include "game/stealth_flow.h"
#include "game/hub.h"
#include "game/boss.h"
#include "game/city_flow.h"
#include "time/room_state.h"

#define ARENA_HALF      230.0f     /* fighting area: -230..230 E on both axes */
#define WAVE_FIRST      3          /* punks in wave 1, one more each wave, at most WAVE_MAX */
#define WAVE_MAX        6
#define WAVE_GUNS_MAX   2          /* Gunslingers per wave from wave 3 on (V15) */
#define WAVE_DRONES_MAX 1          /* guard drones per wave from wave 4 on (V19; R73, B20: 1 instead of 2) */
#define WAVE_PAUSE      90         /* frames between a cleared wave and the next */
#define RESTART_FRAMES  150        /* frames after the player's death */
#define SPAWN_RING      170.0f
#define TRAIL_LEN       6          /* afterimages (8.3) */
#define CAM_YAW_DEG     45.0f
#define GAME_PARRY_ANIM 15         /* B18: frames of the parry animation (anim.c) */

typedef enum { GS_FIGHT, GS_WAVE_CLEAR, GS_DEAD } GameState;

#define GAME_SFX_MAX 16
typedef struct { float x, y; int age; } Ghost;

/* debug tools (ROADMAP 1a): Select opens the menu and freezes the fight; D-pad picks and changes
 * values, R steps one frame, X on RESET restores the spec values */
enum { DBG_HITBOXES, DBG_INFO, DBG_SPEED, DBG_PERFECT_PARRY, DBG_PARRY, DBG_DASH_FROM, DBG_DASH_TO,
       DBG_PERFECT_DODGE, DBG_HITSTOP, DBG_WALK, DBG_OD_DRAIN, DBG_REACT, DBG_TOKENS, DBG_SPAWN, DBG_MELEE2, DBG_GUN, DBG_STATUS, DBG_MODE, DBG_RULES, DBG_TIMEROOM, DBG_FUTUREROOM, DBG_TIMETEST, DBG_RESET, DBG_COUNT };
enum { DBG_TT_NONE, DBG_TT_ASKED, DBG_TT_OK, DBG_TT_FAIL };
typedef struct {
    int open, sel;
    int hitboxes, info;
    int spawn;                     /* enemy kind the SPAWN item puts in front of the player */
    int melee2, gun, status;       /* B12: 2nd melee (0 none, 1 hammer), gun (0 pistol, 1 shotgun), status to apply */
    int rules;                     /* B16: upgrade rules on the player, 0 off, 1-6 one AMF_* rule, 7 all */
    int slow;                      /* 0..3: the fight runs every 1, 2, 4 or 8 frames */
    int slow_tick;
    unsigned acc_pressed;          /* presses during skipped frames are kept for the next step */
    int timetest;                  /* Z1 TIME SELFTEST: DBG_TT_* (main.c runs it between two frames) */
} DebugState;

enum { GAME_MODE_WAVES, GAME_MODE_RUN, GAME_MODE_STEALTH, GAME_MODE_HUB, GAME_MODE_CITY };   /* B23: CITY = the open city (city_flow.h, CITY_SPEC C1) */   /* debug menu MODE (B14); STEALTH from the hub (S1); B21: HUB = the hideout (hub.h) */

typedef struct Game {
    Combat cb;
    Ai ai;
    InputState in;
    int player;
    GameState state;
    int wave, kills;
    int32_t timer;                 /* frames left in WAVE_CLEAR / DEAD */
    int paused;
    uint32_t frame;
    float cam_x, cam_y;
    /* feedback (COMBAT_SPEC 12): only drawing reads these */
    int shake_frames;
    float shake_px;
    int flash[CB_MAX_ACTORS];      /* frames the body is drawn white */
    int parry_t[CB_MAX_ACTORS];    /* B18: frames left of the parry animation of this actor */
    int red_edge;                  /* frames of the red screen edge (player hit) */
    const char *banner;
    int banner_frames;
    Ghost trail[CB_MAX_ACTORS][TRAIL_LEN];
    DebugState dbg;
    /* sounds of the last game_update (COMBAT_SPEC 12), each id at most once; main.c plays them */
    int sfx[GAME_SFX_MAX], nsfx;
    int sfx_pitch;                     /* 100, or 50 while the player's Overdrive runs */
    int music;                         /* B21: MusicTrack the game wants now (audio/music.h); main.c hands it to the audio side */
    ActionId last_act[CB_MAX_ACTORS];  /* to hear the start of an unparryable attack */
    /* playtest (ROADMAP 1a gate): Select in the pause screen ends this tester and starts the next */
    PlayStats stats, stats_prev;
    int tester_done;                   /* set when stats_prev was just filled; cleared by the reader */
    /* run mode (B14, run_flow.h) */
    int mode;                          /* GAME_MODE_WAVES (game_init) or GAME_MODE_RUN */
    RunState run;
    ProgFlow pf;                       /* B15: XP, offers, loot, shop, cyberware (run mode only) */
    SfState sf;                        /* Infiltration (stealth_flow.h) */
    BossState boss;                    /* B21: the gang leader of the exit room (boss.h) */
    int to_title;                      /* set when the game wants the title screen; main.c clears it */
    HubState hub;                      /* B21: the hideout (hub.h); kept across runs */
    CityState city;                    /* B23: the open city (city_flow.h) */
    TimeRoom tr;                       /* Z2: the time room (time/room.h), TR_OFF = none */
} Game;

void game_init(Game *g);
/* one frame: buttons held / newly pressed, analog stick 0..255 */
void game_update(Game *g, unsigned held, unsigned pressed, int lx, int ly);
/* feedback for one combat event (called by game_update; public for the tests) */
void game_feedback(Game *g, const CombatEvent *e);
int  game_enemies_alive(const Game *g);
/* debug: an enemy of this kind 100 E in front of the player; returns its actor or -1 */
int  game_debug_spawn(Game *g, AiKind kind);
/* one menu line as text ("PERFECT PARRY      4"), for drawing */
void game_menu_line(int i, const Game *g, char *out, int n);
/* run mode (run_flow.c) uses these */
int  game_spawn(Game *g, AiKind kind, float x, float y, uint32_t seed);
/* the HackId of slot k (0..2) of the hack choice now (camera hacks while locked on a camera) */
int  game_hack_choice(const Game *g, int k);
void game_new_run(Game *g);        /* fresh player and fight in the current mode */

#endif
