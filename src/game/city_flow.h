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
    float ram_frac;                 /* C30 RAM refill */
} CityState;

struct Game;
void city_enter(struct Game *g);                        /* C1: from the title, or out of the hideout door */
void city_update(struct Game *g, unsigned held, unsigned pressed, int lx, int ly);
/* C3: a run / infiltration that started from the city ended; back at the entrance */
void city_on_mission_end(struct Game *g, int won);
/* the interactable entity in reach (respecting presence), -1 */
int  city_interactable(const struct Game *g);
/* the entity's prompt for the HUD ("TALK", "ENTER", "JOBS", "HACK" ...), NULL = none */
const char *city_prompt(const struct Game *g, int ent);

#endif
