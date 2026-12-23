/* Jobs: offers, the job board, the active job and its mission (CITY_SPEC C17-C22). Owner: SYSTEMS.
 * Generated from data/jobs.json into src/gen/jobs_gen.c. Pure C, unit-tested. */
#ifndef CITY_JOBS_H
#define CITY_JOBS_H
#include <stdint.h>

enum { JOB_RUN, JOB_INFIL };

/* what the core needs to start a mission */
typedef struct {
    int kind;                       /* JOB_RUN | JOB_INFIL */
    int tier;                       /* run */
    int level, mission;             /* infil: level 0..2, mission 0 codes 1 rescue 2 data */
    uint32_t seed;                  /* C20 */
    int job;                        /* job index, -1 = a plain entrance without a job */
} JobMission;

struct Game;
/* C18: the player entered a mission entrance (city entity index). Fills *out and returns 1 when a
 * mission starts here (the active job's `at`, or a place job / plain run-infil entrance);
 * returns 0 and sets *msg (e.g. "NO JOB HERE") otherwise. */
int  jobs_entrance(struct Game *g, int ent, JobMission *out, const char **msg);
/* C22: the mission started from the city ended */
void jobs_on_mission_end(struct Game *g, const JobMission *m, int won);
/* C19: the job board screen */
void jobs_board_open(struct Game *g);
int  jobs_board_active(const struct Game *g);
void jobs_board_update(struct Game *g, unsigned pressed);
/* HUD: the active job's title and its target entity (-1 = none) */
const char *jobs_active_title(const struct Game *g);
int  jobs_active_target(const struct Game *g);

#endif
