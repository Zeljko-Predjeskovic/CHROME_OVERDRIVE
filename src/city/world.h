/* City world state: clock, factions, flags, jobs done, shards, doors (CITY_SPEC C12-C14, C21-C23).
 * Owner: SYSTEMS. Lives in the meta save (version 3). Pure C, unit-tested. */
#ifndef CITY_WORLD_H
#define CITY_WORLD_H
#include <stdint.h>

typedef enum { FAC_JACKALS, FAC_MACHINE, FAC_FIXERS, FAC_STREET, FAC_COUNT } Faction;
#define WORLD_FLAGS_MAX   256
#define WORLD_JOBS_MAX    64
#define WORLD_SHARDS_MAX  32
#define WORLD_DOORS_MAX   32
#define WORLD_HOUR_FRAMES 1800      /* C14: one game hour = 30 s at 60 fps */
#define WORLD_NIGHT_FROM  20
#define WORLD_NIGHT_TO    6

typedef struct {
    uint16_t minute;                /* 0..1439 */
    uint16_t day;                   /* 0 = the first day */
    uint16_t frac;                  /* frames into the current game minute */
    int8_t   rep[FAC_COUNT];        /* -100..100 */
    uint8_t  flags[WORLD_FLAGS_MAX / 8];
    uint8_t  jobs_done[WORLD_JOBS_MAX / 8];
    uint8_t  shards[WORLD_SHARDS_MAX / 8];
    uint8_t  doors[WORLD_DOORS_MAX / 8];    /* opened doors, by door order in the map */
    int16_t  job;                   /* active job index, -1 = none */
    uint8_t  heat;                  /* 0..100 (C31) */
    uint8_t  pad;
    /* SYSTEMS / LIFE additions (append-only; all saved in meta v3) */
    uint16_t term_day;              /* LIFE C75: the day term_drained belongs to */
    int32_t  credits;               /* C74: the city purse (terminals, C15 credits:, job rewards);
                                     * world_take_credits moves it into the next run's purse (C60) */
    uint32_t term_drained;          /* LIFE C75: terminals hacked for credits today, by terminal order */
    uint8_t  billboard_rep_given;   /* LIFE C75: the billboard's street +1 was given */
    uint8_t  pad2[3];
} CityWorld;

void world_fresh(CityWorld *w);
void world_tick(CityWorld *w, int frames);              /* clock (only called in the city) */
void world_add_minutes(CityWorld *w, int minutes);
int  world_hour(const CityWorld *w);
int  world_is_night(const CityWorld *w);
int  world_flag_id(const char *name);                    /* -1 = unknown (generated table) */
int  world_flag(const CityWorld *w, const char *name);   /* "!x" negates; unknown = 0 */
void world_set_flag(CityWorld *w, const char *name, int on);
void world_rep_add(CityWorld *w, int faction, int delta); /* clamped */
int  world_faction_id(const char *name);                 /* -1 */
const char *world_faction_name(int faction);
/* ---- SYSTEMS additions (append-only) */
#define WORLD_REP_MIN   (-100)
#define WORLD_REP_MAX   100
#define WORLD_MISSION_MINUTES 120   /* C14: a mission adds 2 hours (jobs_on_mission_end does it) */
#define WORLD_WAKE_MINUTE (8 * 60)  /* C14: sleeping jumps to 08:00 */
void world_sleep(CityWorld *w);                          /* to the next 08:00 */
int  world_flag_get(const CityWorld *w, int id);         /* by generated id; out of range = 0 */
void world_flag_put(CityWorld *w, int id, int on);
int  world_job_done(const CityWorld *w, int job);
void world_set_job_done(CityWorld *w, int job, int on);
int  world_shard(const CityWorld *w, int i);
void world_set_shard(CityWorld *w, int i);
int  world_shards_found(const CityWorld *w);
int  world_door_open(const CityWorld *w, int i);
void world_set_door(CityWorld *w, int i);
/* C21: the day changed: repeatable jobs come back (called by the clock; public for the tests) */
void world_new_day(CityWorld *w);
/* "HH:MM DAY n" for the HUD / journal */
void world_clock_text(const CityWorld *w, char *out, int n);
#define WORLD_CREDITS_MAX 9999999
void world_add_credits(CityWorld *w, int delta);         /* clamped 0..WORLD_CREDITS_MAX */
/* C60/C74: empties the city purse and returns it; the run start adds it to the run's credits
 * (g->pf.p.credits after pf_run_start: CORE's city mission start, or hub_apply_run_start) */
int  world_take_credits(CityWorld *w);
/* C32: the text of data shard i from data/lore.json (src/gen/lore_gen.c), NULL if out of range.
 * The strong definition of LIFE's weak lore_text (life.h). */
const char *lore_text(int i);

#endif
