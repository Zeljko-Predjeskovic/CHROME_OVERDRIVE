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

/* ---- SYSTEMS additions (append-only) */
#include "city/citydata.h"
#define JOBS_BOARD_MAX 5
/* the table jobs come from: the generated one (NULL) or a test table */
void jobs_use_table(const JobTable *t);
const JobTable *jobs_table(void);
const JobDef *jobs_def(int job);                         /* NULL if out of range */
int  jobs_find(const char *id);                          /* -1 */
/* C17/C19/C21: the job can be offered now (its `if`, its hours, not done unless repeatable) */
int  jobs_available(const struct Game *g, int job);
/* C18: makes the job active; 0 (and a message) when another job is active or it is not available */
int  jobs_accept(struct Game *g, int job);
void jobs_drop(struct Game *g);                          /* C18: the pause journal */
/* C20: the mission seed of a job (or an entrance id) on a day */
uint32_t jobs_seed(int day, const char *id);
/* C19: fills up to max job indices for the board of the current day; returns the count */
int  jobs_board_list(const struct Game *g, int *out, int max);
/* "DATA 60  CR 0  FIXERS +10" */
void jobs_reward_text(int job, char *out, int n);
/* "INFIL  LEVEL 1  DATA" (level 0 shown as 1, like FLOOR n) / "RUN  TIER 3" */
void jobs_kind_text(int job, char *out, int n);
/* the pause journal (C4, C18): X twice drops the active job; returns 1 when it used the press */
int  jobs_journal_input(struct Game *g, unsigned pressed);

#endif
