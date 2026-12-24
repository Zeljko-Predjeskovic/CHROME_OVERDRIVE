/* Infiltration mode in the game (docs/STEALTH_SPEC.md S1-S20): the glue between the simulation
 * (src/stealth/stealth.h) and the fight. game.c calls the hooks below in this order every frame:
 *   sf_pad (player intent: interact, takedown, camera hacks) -> ai_step -> sf_after_ai (st_step
 *   overwrites the intents of guards that are not ALERT) -> combat_step -> sf_events (hits, noise,
 *   hacks, reinforcements) -> sf_constrain (maze walls) -> sf_update (floors, screens).
 * Guards are combat actors with their AiKind; cameras are immobile combat actors (camera = 1,
 * 1 HP, hovering so the blade passes under them) that only lock-on, camera hacks and shots reach.
 * Pure C, no PSP calls: unit-tested on the PC. Drawing is in draw_stealth.c. */
#ifndef GAME_STEALTH_FLOW_H
#define GAME_STEALTH_FLOW_H
#include <stdint.h>
#include "combat/combat.h"
#include "stealth/stealth.h"

#define SF_NOISE_DASH      40.0f   /* S11: radius in E */
#define SF_NOISE_MELEE     60.0f
#define SF_NOISE_SHOT      170.0f
#define SF_INTERACT_R      24.0f   /* S17 */
#define SF_CAM_LOOP_FRAMES (20 * 60)   /* S15: CAM LOOP blinds a camera for 20 s */
#define SF_CAM_HP          1       /* one shot destroys a camera (S15) */
#define SF_DEAD_FRAMES     120     /* the player's death, then the report */
#define SF_SCREEN_MIN      45      /* a screen ignores X this long */
#define SF_HEAL_PCT        50      /* HP back between floors (like a cleared run area) */
#define SF_BONUS_GHOST     60      /* S18 */
#define SF_BONUS_SILENT    30

typedef enum { SF_PLAY, SF_FLOOR_DONE, SF_DEAD, SF_REPORT } SfPhase;
/* what happens after a floor ended (sf_after_floor) */
enum { SF_NEXT_FLOOR, SF_TO_REPORT };
/* noise sources of one frame (sf_noise) */
enum { SF_SRC_DASH = 1, SF_SRC_MELEE = 2, SF_SRC_SHOT = 4 };

typedef struct {
    Stealth st;
    SfPhase phase;
    int level;                     /* floor 0..ST_LEVELS-1 */
    uint32_t floor_gen;            /* +1 for every floor set up (drawing rebuilds its static maze) */
    uint32_t seed;                 /* of the mission */
    int32_t timer;                 /* frames on the current screen */
    int map_open;                  /* S20: Select shows the overview map (the fight stands) */
    int up_used;                   /* this hold of up works an objective: no hack on release */
    int up_obj;                    /* the objective up works this frame, -1 = none */
    int won;                       /* all floors done */
    int floors_done;
    int rating[ST_LEVELS];         /* StRating per floor, -1 = not played */
    int bonus[ST_LEVELS];          /* S18 bonus credits per floor */
    int cache[ST_LEVELS];          /* S5 credits found per floor */
    int credits;                   /* the mission's total */
    int kills, takedowns;
    unsigned ev_flags;             /* STE_* of the last frame (banners, drawing) */
    int last_obj;                  /* the objective of the last STE_OBJ */
    StNoise noise;                 /* noise made last frame, heard by this frame's st_step */
    ActionId prev_act;             /* the player's action last frame (dash start) */
    float ox[CB_MAX_ACTORS], oy[CB_MAX_ACTORS];   /* positions before combat_step */
    int start_level;               /* B23 (CITY_SPEC C3): a city job starts on this floor (0 = all three) */
} SfState;

struct Game;
/* S1: start an infiltration with this seed (mode GAME_MODE_STEALTH, floor 1) */
void sf_start(struct Game *g, uint32_t seed);
/* B23: an infiltration for a city job: starts on floor `level` (0..2) and its first floor has
 * `mission` (0 codes, 1 rescue, 2 data; -1 = what the seed gives): the seed is stepped with
 * run_next_seed until st_mission_of agrees (at most 64 steps) */
void sf_start_job(struct Game *g, uint32_t seed, int level, int mission);
uint32_t sf_floor_seed(uint32_t seed, int level);
/* called by game.c's new_run in stealth mode: player already reset, sets up floor 1 */
void sf_begin(struct Game *g);
int  sf_frozen(const struct Game *g);          /* screens and the map stop the fight */
void sf_toggle_map(struct Game *g);
void sf_pad(struct Game *g, Intent *pin, unsigned held, unsigned pressed);
void sf_after_ai(struct Game *g, Intent *in, int lx, int ly);
void sf_events(struct Game *g);
/* what st_step / st_interact reported: banners, sounds, reinforcement drones (S16) */
void sf_apply_events(struct Game *g, const StEvents *ev);
void sf_constrain(struct Game *g);
void sf_update(struct Game *g, unsigned pressed);
/* the hack slot k (0..2) of the hack choice while the lock is on `target` */
int  sf_hack_slot(const struct Game *g, int k);
int  sf_is_camera(const struct Game *g, int actor);
/* the objective within SF_INTERACT_R of (x, y) that is not done, -1 = none */
int  sf_obj_near(const Stealth *s, float x, float y);
/* S12: the guard actor the player can take down now, -1 = none */
int  sf_takedown_target(const Stealth *s, const Combat *c, int player);

/* ---- pure decisions (host-tested without a map) */
HackId sf_hack_choice(int sel, int target_is_camera);   /* camera: CAM LOOP, SHUTDOWN, none */
int    sf_cam_hack_frames(HackId h);                    /* st_cam_hack value; 0 = not a camera hack */
float  sf_noise_radius(unsigned sources);               /* the loudest of SF_SRC_* */
unsigned sf_noise_sources(const Combat *c, int player, int dash_started);
int    sf_floor_bonus(StRating r);
int    sf_after_floor(int level);                       /* SF_NEXT_FLOOR or SF_TO_REPORT */
float  sf_stick01(int lx, int ly);                      /* analog stick 0..1 (S8 sneaking) */
const char *sf_rating_name(int r);                      /* "GHOST", "SILENT", "LOUD", "-" */
/* S19: the objective line, e.g. "CODES 1/3", "RESCUE", "DOWNLOAD 40%", "EXIT" */
void   sf_objective_line(const Stealth *s, char *out, int n);
/* S18: line k of the report (floor lines, then the total), 0 = no more lines */
int    sf_report_line(const SfState *f, int k, char *out, int n);

/* title screen (S1): up/down picks RUN (0) or INFILTRATION (1); returns 1 when Start or X starts */
enum { TITLE_RUN, TITLE_INFILTRATION, TITLE_ITEMS };
int    title_menu(int *sel, unsigned pressed);

#endif
