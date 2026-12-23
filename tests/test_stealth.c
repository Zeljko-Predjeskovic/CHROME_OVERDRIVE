/* Infiltration simulation (docs/STEALTH_SPEC.md S7-S18): detection meter, guard states, shouting,
 * noise, bodies, takedowns, cameras, alarm, objectives, win/lose, rating, fog. */
#define _POSIX_C_SOURCE 199309L
#include <stdlib.h>
#include <time.h>
#include "test.h"
#include "stealth_util.h"

static Sim S;
#define G0 (S.s.g[0])
#define A(i) (S.c.a[S.s.g[i].actor])

/* open floor, guards standing at the given points (facing +x), player far away at (700,560) */
static void open_with_guards(int n, const float *xy) {
    memset(&S, 0, sizeof(S));
    su_open_map(&S.s.map);
    for (int i = 0; i < n; i++) su_guard(&S.s.map, xy[2 * i], xy[2 * i + 1]);
    su_setup(&S, 1);
    for (int i = 0; i < n; i++) S.s.g[i].face = 0;
    su_place(&S, 700, 560);
}

static const float ONE[2] = {200, 200};

static float angdiff(float a, float b) {
    float d = fmodf(fabsf(a - b), 2 * 3.14159265f);
    return d > 3.14159265f ? 2 * 3.14159265f - d : d;
}

/* ---------------- S8 detection meter */

TEST(stealth_meter_rises_at_spec_rate) {
    open_with_guards(1, ONE);
    su_place(&S, 300, 200);                                /* 100 E straight ahead */
    su_frame(&S, 1.0f, 0);
    float want = (1.0f / 45) * (1.5f - 100.0f / 130);
    EXPECT(fabsf(G0.meter - want) < 1e-5f);
    EXPECT_EQ(G0.st, GS_PATROL);
}

TEST(stealth_meter_sneaking_is_half_as_fast) {
    open_with_guards(1, ONE);
    su_place(&S, 300, 200);
    su_frame(&S, 0.5f, 0);                                 /* < 0.55: sneaking */
    float want = 0.5f * (1.0f / 45) * (1.5f - 100.0f / 130);
    EXPECT(fabsf(G0.meter - want) < 1e-5f);
    open_with_guards(1, ONE);
    su_place(&S, 300, 200);
    su_frame(&S, 0.55f, 0);                                /* 0.55 is walking */
    EXPECT(fabsf(G0.meter - 2 * want) < 1e-5f);
}

TEST(stealth_meter_dark_tiles_halve_the_range) {
    open_with_guards(1, ONE);
    S.s.map.t[12][18] |= ST_DARK;                          /* (296,200) lies in tile 18,12 */
    su_place(&S, 296, 200);                                /* 96 E: seen in light, not in the dark */
    su_frame(&S, 1.0f, 0);
    EXPECT(G0.meter == 0);
    open_with_guards(1, ONE);
    S.s.map.t[12][15] |= ST_DARK;
    su_place(&S, 250, 200);                                /* 50 E in the dark: range 65 */
    su_frame(&S, 1.0f, 0);
    float want = (1.0f / 45) * (1.5f - 50.0f / 65);
    EXPECT(fabsf(G0.meter - want) < 1e-5f);
}

TEST(stealth_meter_decays_when_not_seen) {
    open_with_guards(1, ONE);
    G0.meter = 0.3f;
    su_place(&S, 100, 200);                                /* behind it */
    su_frame(&S, 1.0f, 0);
    EXPECT(fabsf(G0.meter - (0.3f - 1.0f / 240)) < 1e-5f);
    for (int i = 0; i < 100; i++) su_frame(&S, 1.0f, 0);
    EXPECT(G0.meter == 0);                                 /* never below 0 */
}

/* ---------------- S9 states */

TEST(stealth_patrol_suspicious_alert_in_order) {
    open_with_guards(1, ONE);
    su_place(&S, 300, 200);
    int f_susp = -1, f_alert = -1;
    for (int f = 0; f < 200 && f_alert < 0; f++) {
        su_frame(&S, 1.0f, 0);
        if (G0.st == GS_SUSPICIOUS && f_susp < 0) { f_susp = f; EXPECT(S.ev.flags & STE_SUSPICIOUS); EXPECT(G0.meter >= 0.35f); }
        if (G0.st == GS_ALERT) { f_alert = f; EXPECT(S.ev.flags & STE_SPOTTED); }
    }
    EXPECT(f_susp > 5 && f_alert > f_susp);
    EXPECT(st_aggressive(&S.s, G0.actor));
    EXPECT(S.s.seen_ever);
    EXPECT(!S.s.alarm_ever);                               /* being spotted is no alarm (S16, S18) */
}

TEST(stealth_alert_loses_sight_searches_then_patrols) {
    open_with_guards(1, ONE);
    st_on_hit(&S.s, G0.actor);
    EXPECT_EQ(G0.st, GS_ALERT);
    su_place(&S, 740, 620);                                /* far out of sight */
    su_frames(&S, 299, 1.0f);
    EXPECT_EQ(G0.st, GS_ALERT);
    su_frames(&S, 1, 1.0f);
    EXPECT_EQ(G0.st, GS_SEARCH);                           /* 5 s lost */
    EXPECT(!st_aggressive(&S.s, G0.actor));
    su_frames(&S, 479, 1.0f);
    EXPECT_EQ(G0.st, GS_SEARCH);
    su_frames(&S, 1, 1.0f);
    EXPECT_EQ(G0.st, GS_PATROL);                           /* 8 s search */
}

TEST(stealth_alert_guard_seeing_keeps_alert) {
    open_with_guards(1, ONE);
    st_on_hit(&S.s, G0.actor);
    G0.lost = 250;                                         /* nearly lost: seeing again resets it */
    su_place(&S, 380, 200);
    su_frames(&S, 600, 1.0f);
    EXPECT_EQ(G0.st, GS_ALERT);
    EXPECT_EQ(G0.lost, 0);
}

TEST(stealth_search_spots_again_goes_alert) {
    open_with_guards(1, ONE);
    G0.st = GS_SEARCH; G0.timer = 480; G0.meter = 0.97f; G0.lx = 200; G0.ly = 200;
    su_place(&S, 260, 200);
    su_frames(&S, 10, 1.0f);
    EXPECT_EQ(G0.st, GS_ALERT);
}

TEST(stealth_suspicious_walks_to_the_spot_looks_around_then_patrols) {
    open_with_guards(1, ONE);
    G0.face = 3.14159265f;                                 /* looking away */
    StNoise n = {170, 320, 200};
    su_frame(&S, 1.0f, &n);
    EXPECT_EQ(G0.st, GS_SUSPICIOUS);
    float best = 1e9f;
    int arrived_at = -1;
    for (int f = 0; f < 400 && G0.st == GS_SUSPICIOUS; f++) {
        su_frame(&S, 1.0f, 0);
        float d = su_d(A(0).x, A(0).y, 320, 200);
        if (d < best) best = d;
        if (G0.arrived && arrived_at < 0) arrived_at = f;
    }
    EXPECT(best < 12);
    EXPECT(arrived_at > 100);                              /* 120 E at 0.45 x 1.8 E per frame */
    EXPECT_EQ(G0.st, GS_PATROL);
}

TEST(stealth_patrol_walks_the_waypoints_slowly_without_attacks) {
    memset(&S, 0, sizeof(S));
    su_open_map(&S.s.map);
    su_guard(&S.s.map, 100, 300);
    StGuardSpawn *g = &S.s.map.g[0];
    g->nwp = 2; g->wx[1] = 300; g->wy[1] = 300;
    su_setup(&S, 1);
    su_place(&S, 700, 560);
    int reached = 0, back = 0, bad = 0;
    for (int f = 0; f < 600; f++) {
        su_frame(&S, 1.0f, 0);
        const Intent *in = &S.in[G0.actor];
        float m = sqrtf(in->mx * in->mx + in->my * in->my);
        if (m > 0.46f || in->pressed || in->held) bad++;
        if (A(0).x > 290) reached = 1;
        if (reached && A(0).x < 110) back = 1;
        if (m > 0.1f && angdiff(G0.face, atan2f(in->my, in->mx)) > 0.6f) bad++;   /* faces where it walks */
    }
    EXPECT_EQ(bad, 0);
    EXPECT(reached && back);
}

TEST(stealth_alert_guard_keeps_the_ai_intent_while_it_sees) {
    open_with_guards(1, ONE);
    st_on_hit(&S.s, G0.actor);
    su_place(&S, 300, 200);
    Intent in[CB_MAX_ACTORS];
    memset(in, 0, sizeof(in));
    in[G0.actor].pressed = IN_LIGHT; in[G0.actor].mx = 0.3f; in[G0.actor].my = -0.2f;
    StEvents ev;
    st_step(&S.s, &S.c, S.player, 1.0f, 0, in, &ev);
    EXPECT_EQ(in[G0.actor].pressed, IN_LIGHT);
    EXPECT(in[G0.actor].mx == 0.3f && in[G0.actor].my == -0.2f);
}

TEST(stealth_alert_guard_without_sight_walks_around_the_wall_and_holds_fire) {
    open_with_guards(1, ONE);
    su_wall_rect(&S.s.map, 20, 1, 20, 30, ST_WALL);         /* between guard and player, gap below */
    st_on_hit(&S.s, G0.actor);
    G0.lx = 360; G0.ly = 200;
    su_place(&S, 360, 200);
    Intent in[CB_MAX_ACTORS];
    memset(in, 0, sizeof(in));
    in[G0.actor].pressed = IN_SHOOT; in[G0.actor].held = IN_SHOOT; in[G0.actor].mx = 1;
    StEvents ev;
    st_step(&S.s, &S.c, S.player, 1.0f, 0, in, &ev);
    EXPECT(!(in[G0.actor].pressed & IN_SHOOT) && !(in[G0.actor].held & IN_SHOOT));
    EXPECT(in[G0.actor].my > 0.5f);                        /* toward the gap */
}

/* ---------------- S10 shouting */

TEST(stealth_alert_shouts_to_guards_near_with_sight_others_get_suspicious) {
    static const float P[8] = {200, 200, 300, 200, 220, 306, 600, 200};
    open_with_guards(4, P);
    su_wall_rect(&S.s.map, 1, 18, 46, 18, ST_WALL);        /* y 288..304 between 0 and 2 */
    st_on_hit(&S.s, S.s.g[0].actor);
    EXPECT_EQ(S.s.g[0].st, GS_ALERT);
    EXPECT_EQ(S.s.g[1].st, GS_ALERT);                      /* 100 E, sight */
    EXPECT_EQ(S.s.g[2].st, GS_SUSPICIOUS);                 /* 108 E behind a wall */
    EXPECT_EQ(S.s.g[3].st, GS_PATROL);                     /* 300 E from the nearest shouter */
}

TEST(stealth_shout_reaches_only_200) {
    static const float P[6] = {200, 200, 390, 200, 420, 200};
    open_with_guards(3, P);
    st_on_hit(&S.s, S.s.g[0].actor);
    EXPECT_EQ(S.s.g[1].st, GS_SUSPICIOUS);                 /* 190 E */
    EXPECT_EQ(S.s.g[2].st, GS_PATROL);                     /* 220 E */
    su_frame(&S, 1.0f, 0);
    EXPECT(S.ev.flags & STE_SPOTTED);                      /* st_on_hit's events come with the next step */
    EXPECT(S.ev.flags & STE_SUSPICIOUS);
}

/* ---------------- S11 noise */

TEST(stealth_noise_shot_dash_and_walls) {
    static const float P[10] = {200, 200, 200, 330, 200, 380, 350, 280, 380, 280};
    open_with_guards(5, P);
    su_wall_rect(&S.s.map, 1, 19, 46, 19, ST_WALL);        /* y 304..320, between 0 and 1/2 */
    for (int i = 0; i < 5; i++) S.s.g[i].face = 3.14159265f;
    S.s.g[3].face = S.s.g[4].face = 0;                     /* looking away from the shot */
    StNoise shot = {170, 200, 280};
    su_place(&S, 200, 280);
    su_frame(&S, 1.0f, &shot);
    EXPECT_EQ(S.s.g[0].st, GS_SUSPICIOUS);                 /* 80 E, sight */
    EXPECT_EQ(S.s.g[1].st, GS_SUSPICIOUS);                 /* 50 E through the wall: <= 85 */
    EXPECT_EQ(S.s.g[2].st, GS_PATROL);                     /* 100 E through the wall: > 85 */
    EXPECT_EQ(S.s.g[3].st, GS_SUSPICIOUS);                 /* 150 E, sight */
    EXPECT_EQ(S.s.g[4].st, GS_PATROL);                     /* 180 E */
    EXPECT(S.ev.flags & STE_SUSPICIOUS);
}

TEST(stealth_noise_dash_is_short) {
    static const float P[4] = {200, 200, 200, 260};
    open_with_guards(2, P);
    for (int i = 0; i < 2; i++) S.s.g[i].face = 3.14159265f;
    StNoise dash = {40, 235, 200};
    su_place(&S, 235, 200);
    su_frame(&S, 1.0f, &dash);
    EXPECT_EQ(S.s.g[0].st, GS_SUSPICIOUS);                 /* 35 E */
    EXPECT_EQ(S.s.g[1].st, GS_PATROL);                     /* 69 E */
    EXPECT(fabsf(S.s.g[0].lx - 235) < 0.01f);              /* goes to the source */
}

/* ---------------- S12 takedown, S13 bodies */

TEST(stealth_takedown_only_from_behind_and_close) {
    open_with_guards(1, ONE);
    int t = G0.actor;
    su_place(&S, 180, 200); EXPECT(st_takedown_ok(&S.s, &S.c, S.player, t));     /* 180 deg, 20 E */
    su_place(&S, 183, 190); EXPECT(st_takedown_ok(&S.s, &S.c, S.player, t));     /* 150 deg */
    su_place(&S, 220, 200); EXPECT(!st_takedown_ok(&S.s, &S.c, S.player, t));    /* in front */
    su_place(&S, 200, 180); EXPECT(!st_takedown_ok(&S.s, &S.c, S.player, t));    /* 90 deg */
    su_place(&S, 192, 185); EXPECT(st_takedown_ok(&S.s, &S.c, S.player, t));     /* 118 deg */
    su_place(&S, 196.5f, 219.7f); EXPECT(!st_takedown_ok(&S.s, &S.c, S.player, t)); /* 100 deg */
    su_place(&S, 171, 200); EXPECT(!st_takedown_ok(&S.s, &S.c, S.player, t));    /* 29 E */
    su_place(&S, 172, 200); EXPECT(st_takedown_ok(&S.s, &S.c, S.player, t));     /* 28 E */
    EXPECT(!st_takedown_ok(&S.s, &S.c, S.player, S.player));                     /* not a guard */
    G0.st = GS_ALERT;
    EXPECT(!st_takedown_ok(&S.s, &S.c, S.player, t));
    G0.st = GS_SUSPICIOUS;
    EXPECT(st_takedown_ok(&S.s, &S.c, S.player, t));
}

TEST(stealth_takedown_is_silent_and_no_kill) {
    open_with_guards(1, ONE);
    su_place(&S, 180, 200);
    st_on_takedown(&S.s, 0);
    EXPECT_EQ(G0.st, GS_DOWN);
    EXPECT_EQ(S.s.takedowns, 1);
    A(0).alive = 0;                                        /* the game removes the actor */
    su_frames(&S, 5, 1.0f);
    EXPECT_EQ(S.s.kills, 0);
    EXPECT(!st_takedown_ok(&S.s, &S.c, S.player, G0.actor));
    EXPECT(!st_aggressive(&S.s, G0.actor));
    EXPECT_EQ(st_rating(&S.s), RATE_GHOST);
}

TEST(stealth_killed_guard_counts_as_kill) {
    open_with_guards(1, ONE);
    A(0).alive = 0;
    su_frame(&S, 1.0f, 0);
    EXPECT_EQ(G0.st, GS_DOWN);
    EXPECT_EQ(S.s.kills, 1);
    su_frame(&S, 1.0f, 0);
    EXPECT_EQ(S.s.kills, 1);                               /* once */
    EXPECT_EQ(st_rating(&S.s), RATE_SILENT);
}

TEST(stealth_body_seen_guard_walks_there_and_raises_the_alarm) {
    static const float P[4] = {300, 200, 200, 200};
    open_with_guards(2, P);
    st_on_takedown(&S.s, 0);
    A(0).alive = 0;
    su_frame(&S, 1.0f, 0);
    EXPECT_EQ(S.s.g[1].st, GS_SUSPICIOUS);
    EXPECT_EQ(S.s.g[1].body, 0);
    EXPECT_EQ(S.s.alarm, 0);
    int f;
    for (f = 0; f < 400 && !S.s.alarm; f++) su_frame(&S, 1.0f, 0);
    EXPECT(S.s.alarm > 0);
    EXPECT(S.all & STE_ALARM);
    EXPECT(su_d(A(1).x, A(1).y, 300, 200) <= 26);
    EXPECT(S.s.g[0].found);
    EXPECT_EQ(st_rating(&S.s), RATE_LOUD);
}

TEST(stealth_hit_guard_is_alert_at_once) {
    open_with_guards(1, ONE);
    G0.face = 3.14159265f;
    st_on_hit(&S.s, G0.actor);
    EXPECT_EQ(G0.st, GS_ALERT);
    EXPECT(G0.meter >= 1.0f);
    st_on_hit(&S.s, S.player);                             /* not a guard: nothing */
    G0.st = GS_DOWN;
    st_on_hit(&S.s, G0.actor);
    EXPECT_EQ(G0.st, GS_DOWN);                             /* bodies stay down */
}

/* ---------------- S14-S16 cameras and alarm */

static void open_with_cam(void) {
    memset(&S, 0, sizeof(S));
    su_open_map(&S.s.map);
    su_cam(&S.s.map, 100, 300, 0);
    su_setup(&S, 1);
    su_place(&S, 700, 560);
}

TEST(stealth_camera_sweeps_40_degrees_with_period_4s) {
    open_with_cam();
    float lo = 1, hi = -1, first = 0;
    for (int f = 0; f < 240; f++) {
        su_frame(&S, 1.0f, 0);
        float a = S.s.cam[0].face;
        if (f == 0) first = a;
        if (a < lo) lo = a;
        if (a > hi) hi = a;
    }
    EXPECT(fabsf(hi - 40 * SU_DEG) < 0.01f && fabsf(lo + 40 * SU_DEG) < 0.01f);
    su_frame(&S, 1.0f, 0);
    EXPECT(fabsf(S.s.cam[0].face - first) < 0.001f);       /* period 240 frames */
}

TEST(stealth_camera_meter_twice_as_fast_then_alarm) {
    open_with_cam();
    su_place(&S, 200, 300);
    su_frame(&S, 1.0f, 0);
    float want = (2.0f / 45) * (1.5f - 100.0f / 150);
    EXPECT(fabsf(S.s.cam[0].meter - want) < 1e-4f);
    int f;
    for (f = 0; f < 120 && !S.s.alarm; f++) su_frame(&S, 1.0f, 0);
    EXPECT(S.s.alarm > 0);
    EXPECT(S.all & STE_ALARM);
    EXPECT(S.s.alarm_ever);
    EXPECT_EQ(st_rating(&S.s), RATE_LOUD);
}

TEST(stealth_camera_loop_hack_blinds_it_for_a_while) {
    open_with_cam();
    su_place(&S, 200, 300);
    EXPECT_EQ(st_cam_of(&S.s, S.s.cam[0].actor), 0);
    EXPECT_EQ(st_cam_of(&S.s, S.player), -1);
    st_cam_hack(&S.s, 0, 600);
    su_frame(&S, 1.0f, 0);
    EXPECT(S.ev.flags & STE_CAM_OFF);
    su_frames(&S, 598, 1.0f);
    EXPECT(S.s.cam[0].meter == 0);
    EXPECT_EQ(S.s.alarm, 0);
    su_frames(&S, 120, 1.0f);
    EXPECT(S.s.cam[0].meter > 0 || S.s.alarm > 0);         /* back on */
}

TEST(stealth_camera_shutdown_and_destroyed_stay_off) {
    open_with_cam();
    su_place(&S, 200, 300);
    st_cam_hack(&S.s, 0, -1);
    su_frames(&S, 3000, 1.0f);
    EXPECT_EQ(S.s.cam[0].off, -1);
    EXPECT_EQ(S.s.alarm, 0);
    open_with_cam();
    su_place(&S, 200, 300);
    S.c.a[S.s.cam[0].actor].alive = 0;                     /* shot */
    su_frame(&S, 1.0f, 0);
    EXPECT_EQ(S.s.cam[0].off, -1);
    EXPECT(S.ev.flags & STE_CAM_OFF);
    su_frames(&S, 600, 1.0f);
    EXPECT_EQ(S.s.alarm, 0);
}

static int raise_alarm_with_cam(void) {
    int f;
    for (f = 0; f < 200 && !(S.ev.flags & STE_ALARM); f++) su_frame(&S, 1.0f, 0);
    return f;
}

TEST(stealth_alarm_30s_after_last_sight_and_reinforcement_after_10s) {
    open_with_cam();
    su_place(&S, 200, 300);
    raise_alarm_with_cam();
    EXPECT(S.s.alarm > 0);
    su_place(&S, 700, 100);                                /* out of every sight */
    int reinf = -1, end = -1;
    for (int f = 1; f <= 2000 && end < 0; f++) {
        su_frame(&S, 1.0f, 0);
        if (S.ev.flags & STE_REINFORCE) {
            EXPECT_EQ(reinf, -1);
            reinf = f;
            EXPECT(!st_blocked(&S.s.map, S.ev.rx, S.ev.ry));
            EXPECT(su_d(S.ev.rx, S.ev.ry, 700, 100) >= 150 || !st_los(&S.s.map, S.ev.rx, S.ev.ry, 700, 100));
        }
        if (S.ev.flags & STE_ALARM_END) end = f;
    }
    EXPECT_EQ(reinf, 600);
    EXPECT_EQ(end, 1800);
    EXPECT_EQ(S.s.alarm, 0);
    EXPECT_EQ(S.s.reinforcements, 1);
}

TEST(stealth_alarm_guards_go_to_the_spot) {
    memset(&S, 0, sizeof(S));
    su_open_map(&S.s.map);
    su_cam(&S.s.map, 100, 300, 0);
    su_guard(&S.s.map, 600, 500);
    su_setup(&S, 1);
    S.s.g[0].face = 0;
    su_place(&S, 200, 300);
    raise_alarm_with_cam();
    EXPECT_EQ(S.s.g[0].st, GS_SUSPICIOUS);
    EXPECT(su_d(S.s.g[0].lx, S.s.g[0].ly, 200, 300) < 1);
}

TEST(stealth_at_most_two_reinforcements_per_floor) {
    open_with_cam();
    int n = 0;
    for (int k = 0; k < 4; k++) {
        su_place(&S, 200, 300);
        S.s.cam[0].meter = 0;
        raise_alarm_with_cam();
        su_place(&S, 700, 100);
        for (int f = 0; f < 1900; f++) { su_frame(&S, 1.0f, 0); n += (S.ev.flags & STE_REINFORCE) != 0; }
        EXPECT_EQ(S.s.alarm, 0);
    }
    EXPECT_EQ(n, 2);
    EXPECT_EQ(S.s.reinforcements, 2);
}

TEST(stealth_alarm_refreshed_while_seen) {
    open_with_cam();
    su_place(&S, 200, 300);
    raise_alarm_with_cam();
    for (int f = 0; f < 2400; f++) su_frame(&S, 1.0f, 0);  /* still in the sweep now and then */
    EXPECT(S.s.alarm > 0);
}

/* ---------------- S4, S5, S6, S17 objectives */

static void open_with_objs(StMission m) {
    memset(&S, 0, sizeof(S));
    su_open_map(&S.s.map);
    S.s.map.mission = m;
}

TEST(stealth_codes_three_terminals_then_vault_then_exit) {
    open_with_objs(MIS_CODES);
    int t[3];
    for (int i = 0; i < 3; i++) t[i] = su_obj(&S.s.map, OBJ_TERMINAL, 100 + 100.0f * (float)i, 100);
    int v = su_obj(&S.s.map, OBJ_VAULT, 400, 100);
    su_setup(&S, 1);
    EXPECT_EQ(S.s.codes_need, 3);
    StEvents ev;
    memset(&ev, 0, sizeof(ev));
    EXPECT_EQ(st_interact(&S.s, 400, 110, 1, &ev), v);     /* locked: no codes */
    EXPECT(!S.s.obj[v].done);
    EXPECT_EQ(st_interact(&S.s, 100, 140, 1, &ev), -1);    /* 40 E: out of reach */
    for (int k = 0; k < 30; k++) st_interact(&S.s, 100, 110, 1, &ev);
    st_interact(&S.s, 100, 110, 0, &ev);                   /* let go: starts over */
    for (int k = 0; k < 59; k++) { memset(&ev, 0, sizeof(ev)); EXPECT_EQ(st_interact(&S.s, 100, 110, 1, &ev), t[0]); }
    EXPECT(!S.s.obj[t[0]].done);
    memset(&ev, 0, sizeof(ev));
    st_interact(&S.s, 100, 110, 1, &ev);
    EXPECT(S.s.obj[t[0]].done);
    EXPECT(ev.flags & STE_OBJ);
    EXPECT_EQ(ev.obj, t[0]);
    EXPECT_EQ(S.s.codes, 1);
    EXPECT_EQ(st_interact(&S.s, 100, 110, 1, &ev), -1);    /* done objectives are no targets */
    for (int i = 1; i < 3; i++)
        for (int k = 0; k < 60; k++) st_interact(&S.s, S.s.map.obj[t[i]].x, 110, 1, &ev);
    EXPECT_EQ(S.s.codes, 3);
    EXPECT(!S.s.exit_open);
    memset(&ev, 0, sizeof(ev));
    st_interact(&S.s, 400, 110, 1, &ev);
    EXPECT(S.s.obj[v].done);
    EXPECT(S.s.exit_open);
    EXPECT(ev.flags & STE_EXIT_OPEN);
    su_place(&S, S.s.map.exit_x, S.s.map.exit_y);
    su_frame(&S, 1.0f, 0);
    EXPECT_EQ(S.s.phase, ST_WON);
    EXPECT(S.ev.flags & STE_WON);
}

TEST(stealth_exit_closed_until_the_goal_is_done) {
    open_with_objs(MIS_DATA);
    su_obj(&S.s.map, OBJ_SERVER, 300, 300);
    su_setup(&S, 1);
    su_place(&S, S.s.map.exit_x, S.s.map.exit_y);
    su_frames(&S, 10, 1.0f);
    EXPECT_EQ(S.s.phase, ST_PLAYING);
}

TEST(stealth_data_download_5s_pauses_never_rewinds) {
    open_with_objs(MIS_DATA);
    int sv = su_obj(&S.s.map, OBJ_SERVER, 300, 300);
    su_setup(&S, 1);
    StEvents ev;
    memset(&ev, 0, sizeof(ev));
    EXPECT_EQ(st_obj_need(OBJ_SERVER), 300);
    for (int k = 0; k < 100; k++) st_interact(&S.s, 310, 300, 1, &ev);
    EXPECT_EQ(S.s.obj[sv].progress, 100);
    for (int k = 0; k < 50; k++) st_interact(&S.s, 310, 300, 0, &ev);
    EXPECT_EQ(S.s.obj[sv].progress, 100);
    for (int k = 0; k < 199; k++) st_interact(&S.s, 310, 300, 1, &ev);
    EXPECT(!S.s.obj[sv].done);
    st_interact(&S.s, 310, 300, 1, &ev);
    EXPECT(S.s.obj[sv].done);
    EXPECT(S.s.exit_open);
}

TEST(stealth_rescue_hostage_follows_to_the_exit) {
    open_with_objs(MIS_RESCUE);
    int h = su_obj(&S.s.map, OBJ_HOSTAGE, 200, 200);
    su_setup(&S, 1);
    EXPECT(fabsf(S.s.hx - 200) < 0.01f && fabsf(S.s.hy - 200) < 0.01f);
    StEvents ev;
    memset(&ev, 0, sizeof(ev));
    for (int k = 0; k < 60; k++) st_interact(&S.s, 215, 200, 1, &ev);
    EXPECT(S.s.obj[h].done);
    EXPECT(S.s.hostage_free);
    EXPECT(S.s.exit_open);
    /* alone at the exit: not yet */
    su_place(&S, S.s.map.exit_x, S.s.map.exit_y);
    su_frame(&S, 1.0f, 0);
    EXPECT_EQ(S.s.phase, ST_PLAYING);
    /* walk there with the hostage */
    su_place(&S, 215, 200);
    float px = 215, py = 200;
    int f, far = 0;
    for (f = 0; f < 2000 && S.s.phase == ST_PLAYING; f++) {
        float dx = S.s.map.exit_x - px, dy = S.s.map.exit_y - py, l = sqrtf(dx * dx + dy * dy);
        if (l > 1.5f) { px += dx / l * 1.5f; py += dy / l * 1.5f; } else { px = S.s.map.exit_x; py = S.s.map.exit_y; }
        su_place(&S, px, py);
        su_frame(&S, 1.0f, 0);
        if (su_d(S.s.hx, S.s.hy, px, py) > 48) far++;
        if (su_d(S.s.hx, S.s.hy, px, py) < 14) far++;      /* keeps its distance */
    }
    EXPECT_EQ(S.s.phase, ST_WON);
    EXPECT_EQ(far, 0);
}

TEST(stealth_rescue_lost_when_the_hostage_dies) {
    open_with_objs(MIS_RESCUE);
    su_obj(&S.s.map, OBJ_HOSTAGE, 200, 200);
    su_setup(&S, 1);
    S.s.hostage_actor = combat_add(&S.c, &g_punk_knife, 0, 20, 20, 200, 200);
    su_frame(&S, 1.0f, 0);
    EXPECT_EQ(S.s.phase, ST_PLAYING);
    S.c.a[S.s.hostage_actor].alive = 0;
    su_frame(&S, 1.0f, 0);
    EXPECT_EQ(S.s.phase, ST_LOST);
    EXPECT(S.ev.flags & STE_LOST);
}

TEST(stealth_rescue_hostage_actor_is_steered) {
    open_with_objs(MIS_RESCUE);
    su_obj(&S.s.map, OBJ_HOSTAGE, 200, 200);
    su_setup(&S, 1);
    S.s.hostage_actor = combat_add(&S.c, &g_punk_knife, 0, 20, 20, 200, 200);
    S.s.hostage_free = 1;
    su_place(&S, 300, 200);
    su_frame(&S, 1.0f, 0);
    EXPECT(S.in[S.s.hostage_actor].mx > 0.5f);
    EXPECT(fabsf(S.s.hx - 200) < 2);                       /* read from the actor */
    su_place(&S, 210, 200);
    su_frame(&S, 1.0f, 0);
    EXPECT(S.in[S.s.hostage_actor].mx == 0 && S.in[S.s.hostage_actor].my == 0);
}

TEST(stealth_player_death_loses_the_floor) {
    open_with_objs(MIS_DATA);
    su_setup(&S, 1);
    S.c.a[S.player].alive = 0;
    su_frame(&S, 1.0f, 0);
    EXPECT_EQ(S.s.phase, ST_LOST);
    EXPECT(S.ev.flags & STE_LOST);
    su_frame(&S, 1.0f, 0);
    EXPECT_EQ(S.ev.flags, 0);                              /* over: nothing more happens */
}

TEST(stealth_cache_gives_40_credits_once) {
    open_with_objs(MIS_DATA);
    int c = su_obj(&S.s.map, OBJ_CACHE, 300, 300);
    su_setup(&S, 1);
    StEvents ev;
    memset(&ev, 0, sizeof(ev));
    EXPECT_EQ(st_obj_near(&S.s, 300, 320), c);
    EXPECT_EQ(st_interact(&S.s, 300, 320, 1, &ev), c);
    EXPECT_EQ(S.s.credits, 40);
    st_interact(&S.s, 300, 320, 1, &ev);
    EXPECT_EQ(S.s.credits, 40);
    EXPECT_EQ(st_obj_near(&S.s, 300, 320), -1);
}

TEST(stealth_keycard_opens_the_locked_door) {
    open_with_objs(MIS_DATA);
    su_wall_rect(&S.s.map, 20, 1, 20, 38, ST_WALL);
    S.s.map.t[10][20] = ST_DOOR_LOCKED; S.s.map.t[11][20] = ST_DOOR_LOCKED;
    int k = su_obj(&S.s.map, OBJ_KEYCARD, 100, 100);
    su_setup(&S, 1);
    su_place(&S, 300, 176);                                /* 28 E from the door, no key */
    su_frame(&S, 1.0f, 0);
    EXPECT_EQ(ST_KIND(S.s.map.t[10][20]), ST_DOOR_LOCKED);
    StEvents ev;
    memset(&ev, 0, sizeof(ev));
    st_interact(&S.s, 100, 110, 1, &ev);
    EXPECT(S.s.has_key);
    EXPECT(S.s.obj[k].done);
    su_frame(&S, 1.0f, 0);
    EXPECT_EQ(ST_KIND(S.s.map.t[10][20]), ST_FLOOR);
    EXPECT_EQ(ST_KIND(S.s.map.t[11][20]), ST_FLOOR);
    EXPECT(S.s.door_open);
}

/* ---------------- S18 rating */

TEST(stealth_rating_ghost_silent_loud_and_bonus) {
    open_with_objs(MIS_DATA);
    int sv = su_obj(&S.s.map, OBJ_SERVER, 300, 300);
    su_setup(&S, 1);
    EXPECT_EQ(st_rating(&S.s), RATE_GHOST);
    S.s.seen_ever = 1; EXPECT_EQ(st_rating(&S.s), RATE_SILENT);
    S.s.seen_ever = 0; S.s.kills = 1; EXPECT_EQ(st_rating(&S.s), RATE_SILENT);
    S.s.kills = 0; S.s.takedowns = 3; EXPECT_EQ(st_rating(&S.s), RATE_GHOST);
    S.s.alarm_ever = 1; EXPECT_EQ(st_rating(&S.s), RATE_LOUD);
    S.s.alarm_ever = 0;
    S.s.obj[sv].done = 1; S.s.exit_open = 1;
    su_place(&S, S.s.map.exit_x, S.s.map.exit_y);
    su_frame(&S, 1.0f, 0);
    EXPECT_EQ(S.s.phase, ST_WON);
    EXPECT_EQ(S.s.credits, 60);
    EXPECT_EQ(S.s.rating_bonus, 60);
}

/* ---------------- S20 fog */

TEST(stealth_fog_marks_what_the_player_sees) {
    open_with_objs(MIS_DATA);
    su_wall_rect(&S.s.map, 10, 1, 10, 38, ST_WALL);        /* x 160..176 */
    su_setup(&S, 1);
    su_place(&S, 100, 100);
    su_frame(&S, 1.0f, 0);
    EXPECT(S.s.map.t[6][6] & ST_SEEN);                     /* own tile */
    EXPECT(S.s.map.t[6][2] & ST_SEEN);
    EXPECT(S.s.map.t[6][10] & ST_SEEN);                    /* the wall face itself */
    EXPECT(!(S.s.map.t[6][12] & ST_SEEN));                 /* behind the wall */
    EXPECT(!(S.s.map.t[20][6] & ST_SEEN));                 /* 224 E away */
}

/* ---------------- whole floors */

TEST(stealth_generated_floor_standing_at_start_is_safe) {
    for (int lv = 0; lv < ST_LEVELS; lv++)
        for (int i = 0; i < 8; i++) {
            memset(&S, 0, sizeof(S));
            st_generate(&S.s.map, 1000u + (uint32_t)i * 31u, lv);
            su_setup(&S, 5);
            float sx[ST_GUARDS_MAX], sy[ST_GUARDS_MAX], far[ST_GUARDS_MAX];
            for (int g = 0; g < S.s.map.ng; g++) { sx[g] = A(g).x; sy[g] = A(g).y; far[g] = 0; }
            for (int f = 0; f < 900; f++) {
                su_frame(&S, 0.3f, 0);
                for (int g = 0; g < S.s.map.ng; g++) { float d = su_d(sx[g], sy[g], A(g).x, A(g).y); if (d > far[g]) far[g] = d; }
            }
            EXPECT_EQ(S.all & (STE_SUSPICIOUS | STE_SPOTTED | STE_ALARM), 0);
            for (int g = 0; g < S.s.map.ng; g++) { EXPECT(far[g] > 30); EXPECT_EQ(S.s.g[g].st, GS_PATROL); }
        }
}

TEST(stealth_lookups_guard_cam_aggressive) {
    static const float P[4] = {200, 200, 300, 300};
    memset(&S, 0, sizeof(S));
    su_open_map(&S.s.map);
    su_guard(&S.s.map, P[0], P[1]); su_guard(&S.s.map, P[2], P[3]);
    su_cam(&S.s.map, 100, 300, 0);
    su_setup(&S, 1);
    EXPECT_EQ(st_guard_of(&S.s, S.s.g[1].actor), 1);
    EXPECT_EQ(st_guard_of(&S.s, S.player), -1);
    EXPECT_EQ(st_guard_of(&S.s, -1), -1);
    EXPECT_EQ(st_cam_of(&S.s, S.s.g[1].actor), -1);
    EXPECT(!st_aggressive(&S.s, S.s.g[0].actor));
    EXPECT(!st_aggressive(&S.s, S.s.cam[0].actor));
    int drone = combat_add(&S.c, &g_punk_knife, 1, 10, 10, 500, 500);
    EXPECT(st_aggressive(&S.s, drone));                    /* not a guard: the AI drives it */
}

TEST(stealth_start_sets_up_a_floor) {
    st_start(&S.s, 4242u, 2);
    EXPECT_EQ(S.s.phase, ST_PLAYING);
    EXPECT_EQ(S.s.map.level, 2);
    EXPECT_EQ(S.s.hostage_actor, -1);
    for (int i = 0; i < S.s.map.ng; i++) { EXPECT_EQ(S.s.g[i].actor, -1); EXPECT_EQ(S.s.g[i].st, GS_PATROL); EXPECT_EQ(S.s.g[i].body, -1); }
    for (int i = 0; i < S.s.map.ncam; i++) { EXPECT_EQ(S.s.cam[i].actor, -1); EXPECT_EQ(S.s.cam[i].off, 0); }
    EXPECT_EQ(S.s.codes_need, S.s.map.mission == MIS_CODES ? 3 : 0);
    EXPECT(!S.s.exit_open && !S.s.alarm);
    /* guards without an actor are ignored, nothing crashes */
    Combat c;
    combat_init(&c);
    int p = combat_add(&c, &g_katana, 0, 100, 100, S.s.map.start_x, S.s.map.start_y);
    Intent in[CB_MAX_ACTORS];
    memset(in, 0, sizeof(in));
    StEvents ev;
    for (int f = 0; f < 60; f++) st_step(&S.s, &c, p, 1.0f, 0, in, &ev);
    EXPECT_EQ(S.s.phase, ST_PLAYING);
}

/* host cost of one st_step with 12 guards and 8 cameras on the biggest floor (printed, loose bound) */
TEST(stealth_step_cost_12_guards_8_cams) {
    memset(&S, 0, sizeof(S));
    st_generate(&S.s.map, 99u, 2);
    StMap *m = &S.s.map;
    for (int i = m->ng; i < ST_GUARDS_MAX; i++) m->g[i] = m->g[i - m->ng / 2 - 1];
    m->ng = ST_GUARDS_MAX;
    for (int i = m->ncam; i < ST_CAMS_MAX; i++) m->cam[i] = m->cam[i - m->ncam];
    m->ncam = ST_CAMS_MAX;
    su_setup(&S, 3);
    /* the player wanders the corridors (a bot walking toward the guards' waypoints) */
    float px = m->start_x, py = m->start_y;
    int target = 0, wp = 0, on = 0;
    double ns = 0, worst = 0;
    const int N = 6000;
    for (int f = 0; f < N; f++) {
        float dx, dy;
        float tx = m->g[target].wx[wp], ty = m->g[target].wy[wp];
        if (su_d(px, py, tx, ty) < 10 || ++on > 400 || !st_path_dir(m, px, py, tx, ty, &dx, &dy)) {
            target = (target + 1) % m->ng; wp = (wp + 1) % 2; on = 0;
        } else st_move(m, &px, &py, dx * 1.5f, dy * 1.5f, 6);
        su_place(&S, px, py);
        StNoise n = {f % 90 == 0 ? 170.0f : 0.0f, px, py};
        struct timespec a, b;
        clock_gettime(CLOCK_MONOTONIC, &a);
        su_frame(&S, 1.0f, &n);
        clock_gettime(CLOCK_MONOTONIC, &b);
        double d = (double)(b.tv_sec - a.tv_sec) * 1e9 + (double)(b.tv_nsec - a.tv_nsec);
        ns += d;
        if (d > worst) worst = d;
        if (S.s.phase != ST_PLAYING) S.s.phase = ST_PLAYING;
    }
    double us = ns / 1000 / N;
    int seen = 0;
    for (int y = 0; y < ST_TH; y++) for (int x = 0; x < ST_TW; x++) seen += (m->t[y][x] & ST_SEEN) != 0;
    printf("  (bot: %d tiles seen, spotted %d, alarm %d, reinforcements %d)\n", seen,
           S.s.seen_ever, S.s.alarm_ever, S.s.reinforcements);
    EXPECT(seen > 400);
    EXPECT(S.s.seen_ever);
    printf("  st_step: %.1f us per frame on average, worst %.1f us (this host)\n", us, worst / 1000);
    EXPECT(us < (getenv("CI") ? 1200 : 300));   /* B21 CI: slack on shared runners (see test_music.c) */
}
