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

#endif
