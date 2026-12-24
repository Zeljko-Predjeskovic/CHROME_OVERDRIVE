/* The open city as a game mode (CITY_SPEC C1-C4, C18, C22). Owner: CORE. g->mode == GAME_MODE_CITY.
 * The city world state (clock, reputation, flags ...) is g->run.meta.city (world.h, saved).
 * Pure C, no PSP calls: unit-tested. Drawing: draw_city.c (RENDER). */
#ifndef GAME_CITY_FLOW_H
#define GAME_CITY_FLOW_H
#include <stdint.h>
#include "city/city.h"
#include "city/world.h"
#include "city/dialogue.h"
#include "city/jobs.h"
#include "city/life.h"

typedef enum { CITY_SCR_NONE, CITY_SCR_SUMMARY, CITY_SCR_PAUSE } CityScreen;

typedef struct {
    const CityMap *map;
    int near;                       /* entity in interact reach, -1 */
    int screen;                     /* CityScreen; dialogue and job board have their own state */
    int timer;
    const char *msg;                /* short centre message ("NO JOB HERE"), msg_frames left */
    int msg_frames;
    JobMission mission;             /* the mission started from the city (C3) */
    int from_city;                  /* 1 while a run / infiltration started from the city runs */
    int return_ent;                 /* entrance to come back to */
    int jobboard;                   /* job board open (jobs.c owns its own fields below) */
    int board_sel, board_n, board_jobs[5];
    DlgState dlg;                   /* SYSTEMS */
    LifeState life;                 /* LIFE */
    float ram_frac;                 /* C30 RAM refill (unused: combat_step's own regen is the C30 rate) */
    /* CORE (B23): after this line */
    int enter_ent;                  /* city_begin puts the player in front of it (-1 = the spawn) */
    int pause_tab;                  /* CITY_SCR_PAUSE: CityPauseTab (L / R) */
    int title_armed;                /* pause: the first triangle asks, the second goes to the title */
    int used_ent, used_kind, uses;  /* the last interaction (kind CityEntKind, -1 = none) and a count */
    int credits;                    /* C41: the city's credits while g->pf belongs to a run */
    int pf_ready;                   /* g->pf holds the city's Progress (vendors) */
    int stock_day;                  /* day + 1 the vendor stock was seeded for, 0 = never */
    int save_hour;                  /* C23: game hour of the last save (every 2 game hours) */
    int warps;                      /* warps taken (tests, log) */
    int up_frames;                  /* up held this long; a release before CITY_UP_TAP is a tap = use */
} CityState;

typedef enum { CITY_PAUSE_MAP, CITY_PAUSE_JOURNAL, CITY_PAUSE_CONTROLS, CITY_PAUSE_TABS } CityPauseTab;
#define CITY_MSG_FRAMES   90
#define CITY_RAM_FRAMES   120       /* C30: +1 RAM per 2 s */
#define CITY_FRONT        20.0f     /* E: a warp or a door puts the player this far in front */
#define CITY_MISSION_MIN  120       /* C14: a mission takes 2 hours */
#define CITY_UP_TAP       12        /* C4/C30: up released before this = use; held this long = LIFE's hack */

struct Game;
void city_enter(struct Game *g);                        /* C1: from the title, or out of the hideout door */
void city_update(struct Game *g, unsigned held, unsigned pressed, int lx, int ly);
/* C3: a run / infiltration that started from the city ended; back at the entrance */
void city_on_mission_end(struct Game *g, int won);
/* the interactable entity in reach (respecting presence), -1 */
int  city_interactable(const struct Game *g);
/* the entity's prompt for the HUD ("TALK", "ENTER", "JOBS", "HACK" ...), NULL = none */
const char *city_prompt(const struct Game *g, int ent);

/* ---- CORE additions (B23) */
void city_begin(struct Game *g);                        /* game.c new_run in city mode: places the player */
void city_enter_at(struct Game *g, int ent);            /* C2: into the city in front of entity ent (-1 = spawn) */
void city_from_title(struct Game *g, uint32_t seed);    /* C1: the title's start (seed: hub missions, life) */
void city_use(struct Game *g, int ent);                 /* the interaction with ent (x / up-tap), C4 */
/* C3: starts the mission m from entrance ent (run / infiltration), back here when it ends */
void city_start_mission(struct Game *g, int ent, const JobMission *m);
/* the vendor screen of type "clinic" | "weapons" | "blackmarket" | "shop" (dialogue `open:vendor:`); 0 = unknown */
int  city_open_vendor(struct Game *g, const char *type);
int  city_door_open(const struct Game *g, int ent);     /* a door entity is open (world doors bit) */
int  city_ent_here(const struct Game *g, int ent);      /* present now (hours, flag) */
void city_say(struct Game *g, const char *msg);         /* the short centre message */

#endif
