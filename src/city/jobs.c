/* Jobs (jobs.h; CITY_SPEC C17-C22): availability, the one active job, mission entrances, seeds,
 * the job board, the end of a mission, dropping in the journal. Pure C, no PSP calls.
 *
 * C18 entrances, in this order (jobs_entrance):
 *   1. the active job's `at` entrance starts the job's mission;
 *   2. a `place:<entity>` job that can be taken here shows its job card (accept with X, then enter
 *      again to start it);
 *   3. without an active job a plain run / infil entrance runs a default mission from the entity's
 *      a / b (run tier; infil level and mission) with the day's seed for that entrance;
 *   4. otherwise "NO JOB HERE".
 * C22 rewards: DATA goes into the meta save (data and data_total, on top of the normal DATA the hub
 * rules give), credits into the city wallet CityWorld.credits (C60: the next run starts with them),
 * reputation, the job's flag and its done bit. Every mission end adds 2 game hours (C14). */
#include <stdio.h>
#include <string.h>
#include "game/game.h"
#include "gen/jobs_gen.h"

#define MSG_FRAMES 90

static const JobTable *s_tab;

void jobs_use_table(const JobTable *t) { s_tab = t; }
const JobTable *jobs_table(void) { return s_tab ? s_tab : &g_job_table; }
const JobDef *jobs_def(int j) {
    const JobTable *t = jobs_table();
    return j >= 0 && j < t->njobs ? &t->job[j] : NULL;
}

int jobs_find(const char *id) {
    const JobTable *t = jobs_table();
    for (int j = 0; id && j < t->njobs; j++)
        if (strcmp(t->job[j].id, id) == 0) return j;
    return -1;
}

static CityWorld *world(Game *g) { return &g->run.meta.city; }
static void say(Game *g, const char *m) { g->city.msg = m; g->city.msg_frames = MSG_FRAMES; }

uint32_t jobs_seed(int day, const char *id) {
    uint32_t h = 2166136261u;
    for (const char *s = id; s && *s; s++) { h ^= (uint8_t)*s; h *= 16777619u; }
    h ^= (uint32_t)day * 0x9E3779B9u;
    h ^= h >> 16; h *= 0x85EBCA6Bu; h ^= h >> 13; h *= 0xC2B2AE35u; h ^= h >> 16;   /* fmix32 */
    return h ? h : 1;
}

static int in_hours(const JobDef *d, int hour) {
    int a = d->hour_from, b = d->hour_to;
    if (a == b || (a == 0 && b >= 24)) return 1;
    return a < b ? hour >= a && hour < b : hour >= a || hour < b;
}

int jobs_available(const Game *g, int j) {
    const JobDef *d = jobs_def(j);
    const CityWorld *w = &g->run.meta.city;
    if (!d || world_job_done(w, j) || !in_hours(d, world_hour(w))) return 0;
    return city_cond(g, &jobs_table()->op[d->cond.at], d->cond.n);
}

int jobs_accept(Game *g, int j) {
    CityWorld *w = world(g);
    if (!jobs_def(j)) return 0;
    if (w->job == j) return 1;
    if (w->job >= 0) { say(g, "ONE JOB AT A TIME"); return 0; }
    if (!jobs_available(g, j)) { say(g, "JOB NOT AVAILABLE"); return 0; }
    w->job = (int16_t)j;
    g->city.dlg.drop_armed = 0;
    g->run.meta_dirty = 1;
    say(g, "JOB ACCEPTED");
    return 1;
}

void jobs_drop(Game *g) {
    CityWorld *w = world(g);
    if (w->job < 0) return;
    w->job = -1;
    g->city.dlg.drop_armed = 0;
    g->run.meta_dirty = 1;
    say(g, "JOB DROPPED");
}

static int ent_find(const CityMap *m, const char *id) {
    for (int i = 0; m && id && i < m->nents; i++)
        if (m->ent[i].id && strcmp(m->ent[i].id, id) == 0) return i;
    return -1;
}

static void mission_of_job(const Game *g, int j, JobMission *out) {
    const JobDef *d = jobs_def(j);
    out->kind = d->kind;
    out->tier = d->tier;
    out->level = d->level;
    out->mission = d->mission;
    out->seed = jobs_seed(g->run.meta.city.day, d->id);
    out->job = j;
}

int jobs_entrance(Game *g, int ent, JobMission *out, const char **msg) {
    const CityMap *m = g->city.map;
    CityWorld *w = world(g);
    *msg = NULL;
    if (!m || ent < 0 || ent >= m->nents) { *msg = "NO JOB HERE"; return 0; }
    const CityEnt *e = &m->ent[ent];
    const JobDef *active = jobs_def(w->job);
    if (active && e->id && strcmp(active->at, e->id) == 0) {          /* 1 */
        mission_of_job(g, w->job, out);
        return 1;
    }
    const JobTable *t = jobs_table();
    for (int j = 0; j < t->njobs; j++) {                               /* 2 */
        const JobDef *d = &t->job[j];
        if (d->giver == JG_PLACE && e->id && d->giver_id && strcmp(d->giver_id, e->id) == 0 &&
            j != w->job && jobs_available(g, j)) {
            dlg_show_card(g, j, ent);
            return 0;
        }
    }
    int mission_door = e->kind == CE_ENTRANCE && (e->target == CT_RUN || e->target == CT_INFIL);
    if (mission_door && w->job < 0) {                                  /* 3 */
        out->kind = e->target == CT_RUN ? JOB_RUN : JOB_INFIL;
        out->tier = e->target == CT_RUN ? e->a : 0;
        out->level = e->target == CT_INFIL ? e->a : 0;
        out->mission = e->target == CT_INFIL ? e->b : 0;
        out->seed = jobs_seed(w->day, e->id);
        out->job = -1;
        return 1;
    }
    *msg = "NO JOB HERE";                                              /* 4 */
    return 0;
}

void jobs_on_mission_end(Game *g, const JobMission *m, int won) {
    CityWorld *w = world(g);
    MetaState *meta = &g->run.meta;
    world_add_minutes(w, WORLD_MISSION_MINUTES);
    g->run.meta_dirty = 1;
    const JobDef *d = m ? jobs_def(m->job) : NULL;
    if (!d) return;
    if (won) {
        meta->data += (uint32_t)d->data;
        meta->data_total += (uint32_t)d->data;
        world_add_credits(w, d->credits);
        for (int f = 0; f < FAC_COUNT; f++) world_rep_add(w, f, d->rep[f]);
        if (d->flag >= 0) world_flag_put(w, d->flag, 1);
        world_set_job_done(w, m->job, 1);
        say(g, "JOB DONE");
    } else {
        say(g, "JOB FAILED");
    }
    if (w->job == m->job) w->job = -1;
    g->city.dlg.drop_armed = 0;
}

/* ------------------------------------------------------------------ the board (C19) */

int jobs_board_list(const Game *g, int *out, int max) {
    const JobTable *t = jobs_table();
    const CityWorld *w = &g->run.meta.city;
    int cand[WORLD_JOBS_MAX], n = 0;
    uint32_t key[WORLD_JOBS_MAX];
    for (int j = 0; j < t->njobs && n < WORLD_JOBS_MAX; j++)
        if (t->job[j].giver == JG_BOARD && j != w->job && jobs_available(g, j)) {
            uint32_t k = jobs_seed(w->day, t->job[j].id);
            int i = n++;
            while (i > 0 && key[i - 1] > k) { key[i] = key[i - 1]; cand[i] = cand[i - 1]; i--; }   /* by the day's hash */
            key[i] = k;
            cand[i] = j;
        }
    if (max > JOBS_BOARD_MAX) max = JOBS_BOARD_MAX;
    if (n > max) n = max;
    for (int i = 0; i < n; i++) out[i] = cand[i];
    return n;
}

void jobs_board_open(Game *g) {
    CityState *c = &g->city;
    c->board_n = jobs_board_list(g, c->board_jobs, JOBS_BOARD_MAX);
    c->board_sel = 0;
    c->jobboard = 1;
}

int jobs_board_active(const Game *g) { return g->city.jobboard; }

void jobs_board_update(Game *g, unsigned pressed) {
    CityState *c = &g->city;
    if (!c->jobboard) return;
    if (pressed & PAD_CIRCLE) { c->jobboard = 0; return; }
    if (c->board_n <= 0) { if (pressed & PAD_CROSS) c->jobboard = 0; return; }
    if (pressed & PAD_UP) c->board_sel = (c->board_sel + c->board_n - 1) % c->board_n;
    if (pressed & PAD_DOWN) c->board_sel = (c->board_sel + 1) % c->board_n;
    if ((pressed & PAD_CROSS) && jobs_accept(g, c->board_jobs[c->board_sel])) c->jobboard = 0;
}

const char *jobs_active_title(const Game *g) {
    const JobDef *d = jobs_def(g->run.meta.city.job);
    return d ? d->title : NULL;
}

int jobs_active_target(const Game *g) {
    const JobDef *d = jobs_def(g->run.meta.city.job);
    return d ? ent_find(g->city.map, d->at) : -1;
}

void jobs_reward_text(int j, char *out, int n) {
    static const char *const fac[FAC_COUNT] = { "JACK", "MACH", "FIX", "STR" };
    const JobDef *d = jobs_def(j);
    if (n <= 0) return;
    out[0] = 0;
    if (!d) return;
    int k = snprintf(out, (size_t)n, "%d DATA", d->data);
    if (d->credits && k < n) k += snprintf(out + k, (size_t)(n - k), "  %d CR", d->credits);
    for (int f = 0; f < FAC_COUNT; f++)
        if (d->rep[f] && k < n) k += snprintf(out + k, (size_t)(n - k), "  %s%+d", fac[f], d->rep[f]);
}

void jobs_kind_text(int j, char *out, int n) {
    static const char *const mis[3] = { "CODES", "RESCUE", "DATA" };
    const JobDef *d = jobs_def(j);
    if (n <= 0) return;
    if (!d) { out[0] = 0; return; }
    if (d->kind == JOB_RUN) snprintf(out, (size_t)n, "RUN  TIER %d", d->tier);
    else snprintf(out, (size_t)n, "INFIL  LEVEL %d  %s", d->level + 1, mis[d->mission < 3 ? d->mission : 0]);
}

int jobs_journal_input(Game *g, unsigned pressed) {
    DlgState *st = &g->city.dlg;
    if (world(g)->job < 0) { st->drop_armed = 0; return 0; }
    if (pressed & PAD_CROSS) {
        if (st->drop_armed) { jobs_drop(g); return 1; }
        st->drop_armed = 1;
        say(g, "X AGAIN: DROP THE JOB");
        return 1;
    }
    if (pressed) st->drop_armed = 0;
    return 0;
}
