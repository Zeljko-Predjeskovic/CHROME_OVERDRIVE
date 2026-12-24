/* Jobs (CITY_SPEC C17-C22) on a small test district and job table: one active job, entrances
 * (the active job's, place jobs with their card, plain default missions, NO JOB HERE), seeds, the
 * board (5 jobs by day, `if`, hours), rewards and losses, repeatable jobs, dropping in the journal;
 * then the generated jobs of C40 played through as a story. */
#include <string.h>
#include "test.h"
#include "game/game.h"
#include "gen/flags_gen.h"
#include "gen/jobs_gen.h"

static CityMap s_jm;
static Game s_jg;
static CityWorld *jw(void) { return &s_jg.run.meta.city; }

static const CityOp k_jop[] = { { CO_FLAG, FLG_TOWER_PASS, 0 } };
#define BJ(id, at) { id, "BOARD " id, "A board job.", JG_BOARD, NULL, JOB_RUN, 1, 0, 0, at, 5, 5, { 0, 0, 0, 1 }, -1, { 0, 0 }, 1, 0, 24 }
static const JobDef k_jjob[] = {
    { "alpha", "ALPHA", "The npc job.", JG_NPC, "x", JOB_RUN, 3, 0, 0, "gate_run", 50, 20, { -5, 0, 10, 0 }, FLG_DOCK_DONE, { 0, 0 }, 0, 0, 24 },
    { "beta", "BETA", "Repeatable board infil.", JG_BOARD, NULL, JOB_INFIL, 0, 1, 2, "dock", 30, 0, { 0, 0, 0, 0 }, -1, { 0, 0 }, 1, 0, 24 },
    { "gamma", "GAMMA", "Take it at the stand.", JG_PLACE, "stand", JOB_RUN, 1, 0, 0, "stand", 10, 0, { 0, 0, 0, 0 }, -1, { 0, 0 }, 0, 0, 24 },
    { "delta", "DELTA", "Needs the pass.", JG_BOARD, NULL, JOB_RUN, 2, 0, 0, "gate_run", 5, 5, { 0, 0, 0, 0 }, -1, { 0, 1 }, 1, 0, 24 },
    BJ("eps", "gate_run"), BJ("zeta", "gate_run"), BJ("eta", "gate_run"),
    { "theta", "THETA", "Night only.", JG_BOARD, NULL, JOB_RUN, 1, 0, 0, "gate_run", 5, 5, { 0, 0, 0, 0 }, -1, { 0, 0 }, 1, 20, 6 },
    BJ("iota", "gate_run"),
};
static const JobTable k_jjt = { k_jjob, 9, k_jop };
enum { J_ALPHA, J_BETA, J_GAMMA, J_DELTA, J_EPS, J_ZETA, J_ETA, J_THETA, J_IOTA };
enum { E_GATE, E_DOCK, E_STAND, E_HOME };

static void ent(int i, const char *id, int target, int a, int b) {
    CityEnt *e = &s_jm.ent[i];
    memset(e, 0, sizeof(*e));
    e->kind = CE_ENTRANCE; e->id = id; e->target = (uint8_t)target; e->a = (int16_t)a; e->b = (int16_t)b;
    e->hour_to = 24;
    e->x = (int16_t)(100 + 40 * i); e->y = 100;
}
static void jreset(void) {
    memset(&s_jm, 0, sizeof(s_jm));
    ent(E_GATE, "gate_run", CT_RUN, 2, 0);
    ent(E_DOCK, "dock", CT_INFIL, 1, 2);
    ent(E_STAND, "stand", CT_RUN, 1, 0);
    ent(E_HOME, "door_home", CT_HIDEOUT, 0, 0);
    s_jm.nents = 4;
    memset(&s_jg, 0, sizeof(s_jg));
    meta_fresh(&s_jg.run.meta);
    s_jg.city.map = &s_jm;
    jobs_use_table(&k_jjt);
    dlg_use_table(NULL);
}

TEST(jobs_one_active_job_and_drop) {
    jreset();
    EXPECT_EQ(jobs_find("gamma"), J_GAMMA);
    EXPECT_EQ(jobs_find("nope"), -1);
    EXPECT(jobs_active_title(&s_jg) == NULL);
    EXPECT_EQ(jobs_active_target(&s_jg), -1);
    EXPECT(jobs_accept(&s_jg, J_ALPHA));
    EXPECT_EQ(jw()->job, J_ALPHA);
    EXPECT(strcmp(jobs_active_title(&s_jg), "ALPHA") == 0);
    EXPECT_EQ(jobs_active_target(&s_jg), E_GATE);
    EXPECT(s_jg.run.meta_dirty);
    EXPECT(jobs_accept(&s_jg, J_ALPHA));                 /* the same again: fine, nothing changes */
    EXPECT(!jobs_accept(&s_jg, J_BETA));                 /* C18: one at a time */
    EXPECT_EQ(jw()->job, J_ALPHA);
    EXPECT(s_jg.city.msg != NULL);
    EXPECT(!jobs_accept(&s_jg, 99));
    jobs_drop(&s_jg);
    EXPECT_EQ(jw()->job, -1);
    EXPECT(!jobs_accept(&s_jg, J_DELTA));                /* its `if` fails */
    world_flag_put(jw(), FLG_TOWER_PASS, 1);
    EXPECT(jobs_accept(&s_jg, J_DELTA));
}

TEST(jobs_the_active_jobs_entrance_starts_its_mission) {
    jreset();
    JobMission m;
    const char *msg = "x";
    jobs_accept(&s_jg, J_BETA);
    jw()->day = 3;
    EXPECT_EQ(jobs_entrance(&s_jg, E_DOCK, &m, &msg), 1);
    EXPECT_EQ(m.kind, JOB_INFIL);
    EXPECT_EQ(m.level, 1);
    EXPECT_EQ(m.mission, 2);
    EXPECT_EQ(m.job, J_BETA);
    EXPECT_EQ(m.seed, jobs_seed(3, "beta"));
    jobs_drop(&s_jg);
    jobs_accept(&s_jg, J_ALPHA);
    EXPECT_EQ(jobs_entrance(&s_jg, E_GATE, &m, &msg), 1);
    EXPECT_EQ(m.kind, JOB_RUN);
    EXPECT_EQ(m.tier, 3);                                /* the job's tier, not the entrance's */
    EXPECT_EQ(m.job, J_ALPHA);
}

TEST(jobs_other_entrances_say_no_job_here_while_a_job_is_active) {
    jreset();
    JobMission m;
    const char *msg = NULL;
    jobs_accept(&s_jg, J_ALPHA);
    EXPECT_EQ(jobs_entrance(&s_jg, E_DOCK, &m, &msg), 0);
    EXPECT(msg && strcmp(msg, "NO JOB HERE") == 0);
    msg = NULL;
    EXPECT_EQ(jobs_entrance(&s_jg, E_HOME, &m, &msg), 0);   /* not a mission entrance */
    EXPECT(msg != NULL);
    msg = NULL;
    EXPECT_EQ(jobs_entrance(&s_jg, 99, &m, &msg), 0);
    EXPECT(msg != NULL);
}

TEST(jobs_plain_entrance_without_a_job_runs_a_default_mission) {
    jreset();
    JobMission m;
    const char *msg = NULL;
    jw()->day = 5;
    EXPECT_EQ(jobs_entrance(&s_jg, E_GATE, &m, &msg), 1);
    EXPECT_EQ(m.kind, JOB_RUN);
    EXPECT_EQ(m.tier, 2);                                /* the entity's a */
    EXPECT_EQ(m.job, -1);
    EXPECT_EQ(m.seed, jobs_seed(5, "gate_run"));
    EXPECT_EQ(jobs_entrance(&s_jg, E_DOCK, &m, &msg), 1);
    EXPECT_EQ(m.kind, JOB_INFIL);
    EXPECT_EQ(m.level, 1);
    EXPECT_EQ(m.mission, 2);                             /* the entity's b */
}

TEST(jobs_place_job_offers_its_card_and_starts_after_accepting) {
    jreset();
    JobMission m;
    const char *msg = "x";
    EXPECT_EQ(jobs_entrance(&s_jg, E_STAND, &m, &msg), 0);
    EXPECT(msg == NULL);
    EXPECT_EQ(s_jg.city.dlg.card, J_GAMMA + 1);
    EXPECT_EQ(s_jg.city.dlg.card_ent, E_STAND);
    EXPECT(dlg_active(&s_jg));
    dlg_update(&s_jg, PAD_CROSS);
    EXPECT_EQ(jw()->job, J_GAMMA);
    EXPECT(!dlg_active(&s_jg));
    EXPECT_EQ(jobs_entrance(&s_jg, E_STAND, &m, &msg), 1);
    EXPECT_EQ(m.job, J_GAMMA);
    EXPECT_EQ(m.tier, 1);
    jobs_on_mission_end(&s_jg, &m, 1);                   /* done, not repeatable: a plain entrance now */
    EXPECT_EQ(jobs_entrance(&s_jg, E_STAND, &m, &msg), 1);
    EXPECT_EQ(m.job, -1);
    EXPECT_EQ(s_jg.city.dlg.card, 0);
}

TEST(jobs_seeds_follow_day_and_id) {
    EXPECT_EQ(jobs_seed(4, "alpha"), jobs_seed(4, "alpha"));
    EXPECT(jobs_seed(4, "alpha") != jobs_seed(5, "alpha"));
    EXPECT(jobs_seed(4, "alpha") != jobs_seed(4, "beta"));
    EXPECT(jobs_seed(0, "alpha") != 0);
}

TEST(jobs_board_lists_five_available_board_jobs_by_day) {
    jreset();
    int a[JOBS_BOARD_MAX], b[JOBS_BOARD_MAX];
    int n = jobs_board_list(&s_jg, a, JOBS_BOARD_MAX);
    EXPECT_EQ(n, 5);                                     /* 7 board jobs, delta needs the pass, theta is night */
    for (int i = 0; i < n; i++) {
        EXPECT_EQ(k_jjob[a[i]].giver, JG_BOARD);
        EXPECT(a[i] != J_DELTA && a[i] != J_THETA);
        for (int k = 0; k < i; k++) EXPECT(a[k] != a[i]);
    }
    EXPECT_EQ(jobs_board_list(&s_jg, b, JOBS_BOARD_MAX), n);   /* the same day: the same list */
    EXPECT(memcmp(a, b, sizeof(int) * (size_t)n) == 0);
    int differs = 0;
    for (int d = 1; d < 10; d++) {
        jw()->day = (uint16_t)d;
        jobs_board_list(&s_jg, b, JOBS_BOARD_MAX);
        differs += memcmp(a, b, sizeof(a)) != 0;
    }
    EXPECT(differs > 0);
    jw()->day = 0;
    jw()->minute = 22 * 60;
    world_flag_put(jw(), FLG_TOWER_PASS, 1);
    int seen_theta = 0, seen_delta = 0;
    for (int d = 0; d < 20; d++) {
        jw()->day = (uint16_t)d;
        n = jobs_board_list(&s_jg, b, JOBS_BOARD_MAX);
        EXPECT_EQ(n, 5);
        for (int i = 0; i < n; i++) seen_theta |= b[i] == J_THETA, seen_delta |= b[i] == J_DELTA;
    }
    EXPECT(seen_theta && seen_delta);
    EXPECT_EQ(jobs_board_list(&s_jg, b, 2), 2);
}

TEST(jobs_hours_wrap_midnight) {
    jreset();
    jw()->minute = 22 * 60;
    EXPECT(jobs_available(&s_jg, J_THETA));
    jw()->minute = 3 * 60;
    EXPECT(jobs_available(&s_jg, J_THETA));
    jw()->minute = 12 * 60;
    EXPECT(!jobs_available(&s_jg, J_THETA));
    EXPECT(jobs_available(&s_jg, J_EPS));
}

TEST(jobs_board_screen_moves_accepts_and_closes) {
    jreset();
    jobs_board_open(&s_jg);
    EXPECT(jobs_board_active(&s_jg));
    EXPECT_EQ(s_jg.city.board_n, 5);
    EXPECT_EQ(s_jg.city.board_sel, 0);
    jobs_board_update(&s_jg, PAD_DOWN);
    EXPECT_EQ(s_jg.city.board_sel, 1);
    jobs_board_update(&s_jg, PAD_UP);
    jobs_board_update(&s_jg, PAD_UP);
    EXPECT_EQ(s_jg.city.board_sel, 4);
    int want = s_jg.city.board_jobs[4];
    jobs_board_update(&s_jg, PAD_CROSS);
    EXPECT_EQ(jw()->job, want);
    EXPECT(!jobs_board_active(&s_jg));
    jobs_board_open(&s_jg);                              /* with a job: X says so and keeps it */
    jobs_board_update(&s_jg, PAD_CROSS);
    EXPECT_EQ(jw()->job, want);
    jobs_board_update(&s_jg, PAD_CIRCLE);
    EXPECT(!jobs_board_active(&s_jg));
    char s[64];
    jobs_reward_text(J_ALPHA, s, sizeof(s));
    EXPECT(strstr(s, "50") != NULL);
    jobs_kind_text(J_BETA, s, sizeof(s));
    EXPECT(strstr(s, "INFIL") != NULL);
    EXPECT(strstr(s, "LEVEL 2") != NULL && strstr(s, "DATA") != NULL);   /* level 1 is the second floor: shown 1-based like FLOOR n */
    jobs_kind_text(J_ALPHA, s, sizeof(s));
    EXPECT(strstr(s, "RUN") != NULL && strstr(s, "3") != NULL);
}

TEST(jobs_won_mission_pays_the_reward_and_records_it) {
    jreset();
    s_jg.run.meta.data = 7;
    jw()->minute = 10 * 60;
    jobs_accept(&s_jg, J_ALPHA);
    JobMission m;
    const char *msg;
    jobs_entrance(&s_jg, E_GATE, &m, &msg);
    s_jg.run.meta_dirty = 0;
    jobs_on_mission_end(&s_jg, &m, 1);
    EXPECT_EQ(s_jg.run.meta.data, 57);
    EXPECT_EQ(s_jg.run.meta.data_total, 50);
    EXPECT_EQ(jw()->credits, 20);
    EXPECT_EQ(jw()->rep[FAC_FIXERS], 10);
    EXPECT_EQ(jw()->rep[FAC_JACKALS], -5);
    EXPECT(world_flag_get(jw(), FLG_DOCK_DONE));
    EXPECT(world_job_done(jw(), J_ALPHA));
    EXPECT_EQ(jw()->job, -1);
    EXPECT_EQ(jw()->minute, 12 * 60);                    /* C14: a mission adds 2 hours */
    EXPECT(s_jg.run.meta_dirty);
    EXPECT(!jobs_available(&s_jg, J_ALPHA));             /* C21: not repeatable */
    EXPECT(!jobs_accept(&s_jg, J_ALPHA));
}

TEST(jobs_lost_mission_pays_nothing_and_drops_the_job) {
    jreset();
    jobs_accept(&s_jg, J_ALPHA);
    JobMission m;
    const char *msg;
    jobs_entrance(&s_jg, E_GATE, &m, &msg);
    jobs_on_mission_end(&s_jg, &m, 0);
    EXPECT_EQ(s_jg.run.meta.data, 0);
    EXPECT_EQ(jw()->credits, 0);
    EXPECT_EQ(jw()->rep[FAC_FIXERS], 0);
    EXPECT(!world_job_done(jw(), J_ALPHA));
    EXPECT_EQ(jw()->job, -1);
    EXPECT(jobs_available(&s_jg, J_ALPHA));              /* can be taken again */
    JobMission plain = { JOB_RUN, 1, 0, 0, 1, -1 };      /* a plain mission: only the clock */
    jobs_on_mission_end(&s_jg, &plain, 1);
    EXPECT_EQ(jw()->minute, 8 * 60 + 240);
    EXPECT_EQ(jw()->credits, 0);
}

TEST(jobs_repeatable_job_comes_back_the_next_day) {
    jreset();
    jobs_accept(&s_jg, J_BETA);
    JobMission m;
    const char *msg;
    jobs_entrance(&s_jg, E_DOCK, &m, &msg);
    jobs_on_mission_end(&s_jg, &m, 1);
    EXPECT(world_job_done(jw(), J_BETA));
    EXPECT(!jobs_available(&s_jg, J_BETA));
    int b[JOBS_BOARD_MAX], n = jobs_board_list(&s_jg, b, JOBS_BOARD_MAX);
    for (int i = 0; i < n; i++) EXPECT(b[i] != J_BETA);
    world_sleep(jw());
    EXPECT(jobs_available(&s_jg, J_BETA));
}

TEST(jobs_journal_drops_the_job_on_the_second_x) {
    jreset();
    EXPECT_EQ(jobs_journal_input(&s_jg, PAD_CROSS), 0);  /* no job: nothing to drop */
    jobs_accept(&s_jg, J_ALPHA);
    EXPECT_EQ(jobs_journal_input(&s_jg, PAD_CROSS), 1);
    EXPECT_EQ(jw()->job, J_ALPHA);
    EXPECT(s_jg.city.dlg.drop_armed);
    jobs_journal_input(&s_jg, PAD_DOWN);                 /* anything else disarms */
    EXPECT(!s_jg.city.dlg.drop_armed);
    jobs_journal_input(&s_jg, PAD_CROSS);
    EXPECT_EQ(jobs_journal_input(&s_jg, PAD_CROSS), 1);
    EXPECT_EQ(jw()->job, -1);
    EXPECT(!s_jg.city.dlg.drop_armed);
}

/* ------------------------------------------------------------------ the jobs of C40 */

TEST(jobs_c40_givers_places_and_the_story_can_be_finished) {
    jreset();
    jobs_use_table(NULL);
    const JobTable *t = jobs_table();
    EXPECT_EQ(t->njobs, 10);
    int vex = 0, rook = 0, glitch = 0, board = 0;
    const char *places[] = { "alley_gate", "scrapyard_gate", "warehouse_dock", "tower_lobby" };
    for (int j = 0; j < t->njobs; j++) {
        const JobDef *d = &t->job[j];
        if (d->giver == JG_BOARD) board++;
        if (d->giver == JG_NPC && strcmp(d->giver_id, "vex") == 0) vex++;
        if (d->giver == JG_NPC && strcmp(d->giver_id, "rook") == 0) rook++;
        if (d->giver == JG_NPC && strcmp(d->giver_id, "glitch") == 0) glitch++;
        int ok = 0;
        for (int p = 0; p < 4; p++) ok |= strcmp(d->at, places[p]) == 0;
        EXPECT(ok);
        if (d->kind == JOB_INFIL && strcmp(d->at, "tower_lobby") == 0) EXPECT(d->cond.n > 0);
    }
    EXPECT(vex >= 3 && rook >= 2 && glitch >= 2 && board >= 3);
    EXPECT(!jobs_available(&s_jg, JB_GHOST_PING));       /* Glitch's jobs wait for the roof */
    EXPECT(!jobs_available(&s_jg, JB_HALCYON));
    world_flag_put(jw(), FLG_MET_GLITCH, 1);
    int story[] = { JB_DOCK_CODES, JB_ALLEY_SWEEP, JB_SCRAP_LEDGER, JB_JACKAL_EXODUS, JB_GHOST_PING, JB_RECALL_RESCUE, JB_HALCYON };
    for (int round = 0; round < 10; round++)
        for (int k = 0; k < 7; k++) {
            int j = story[k];
            if (world_job_done(jw(), j) || !jobs_available(&s_jg, j)) continue;
            EXPECT(jobs_accept(&s_jg, j));
            JobMission m = { t->job[j].kind, t->job[j].tier, t->job[j].level, t->job[j].mission, jobs_seed(jw()->day, t->job[j].id), j };
            jobs_on_mission_end(&s_jg, &m, 1);
        }
    for (int k = 0; k < 7; k++) EXPECT(world_job_done(jw(), story[k]));
    EXPECT(world_flag_get(jw(), FLG_TOWER_PASS));
    EXPECT(world_flag_get(jw(), FLG_HALCYON_DOWN));
    EXPECT(jw()->rep[FAC_JACKALS] >= 10);
    EXPECT(s_jg.run.meta.data >= 600);
}
