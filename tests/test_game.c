/* Graybox arena rules (game.c) and the feedback table of COMBAT_SPEC 12. */
#include <math.h>
#include <string.h>
#include "test.h"
#include "game/game.h"

static Game s_g;
static void idle(int n) { for (int i = 0; i < n; i++) game_update(&s_g, 0, 0, 128, 128); }
static void kill_all_enemies(void) {
    for (int i = 0; i < s_g.cb.n; i++)
        if (i != s_g.player && s_g.cb.a[i].alive) s_g.cb.a[i].hp = 0, s_g.cb.a[i].alive = 0;
}

TEST(arena_starts_with_wave_1_of_3_punks) {
    game_init(&s_g);
    EXPECT_EQ(s_g.wave, 1);
    EXPECT_EQ(game_enemies_alive(&s_g), WAVE_FIRST);
    EXPECT(s_g.cb.a[s_g.player].is_player);
    EXPECT_EQ(s_g.cb.a[s_g.player].hp, 100);
}

TEST(cleared_wave_brings_the_next_with_one_more_punk) {
    game_init(&s_g);
    kill_all_enemies();
    idle(1);
    EXPECT_EQ(s_g.state, GS_WAVE_CLEAR);
    idle(WAVE_PAUSE - 2);
    EXPECT_EQ(game_enemies_alive(&s_g), 0);
    idle(2);
    EXPECT_EQ(s_g.state, GS_FIGHT);
    EXPECT_EQ(s_g.wave, 2);
    EXPECT_EQ(game_enemies_alive(&s_g), WAVE_FIRST + 1);
    EXPECT(s_g.cb.n <= CB_MAX_ACTORS);
}

TEST(waves_never_exceed_the_actor_pool) {
    game_init(&s_g);
    for (int w = 0; w < 12; w++) { kill_all_enemies(); idle(WAVE_PAUSE + 2); }
    EXPECT_EQ(s_g.wave, 13);
    EXPECT_EQ(game_enemies_alive(&s_g), WAVE_MAX);
    EXPECT(s_g.cb.n <= 1 + WAVE_MAX);   /* dead actors are reused, the pool does not grow */
}

TEST(player_death_restarts_wave_1_after_150_frames) {
    game_init(&s_g);
    kill_all_enemies();
    idle(WAVE_PAUSE + 2);                 /* wave 2 */
    s_g.cb.a[s_g.player].hp = 0;
    s_g.cb.a[s_g.player].alive = 0;
    idle(1);
    EXPECT_EQ(s_g.state, GS_DEAD);
    idle(RESTART_FRAMES - 2);
    EXPECT_EQ(s_g.state, GS_DEAD);
    idle(2);
    EXPECT_EQ(s_g.state, GS_FIGHT);
    EXPECT_EQ(s_g.wave, 1);
    EXPECT_EQ(s_g.kills, 0);
    EXPECT_EQ(s_g.cb.a[s_g.player].hp, 100);
    EXPECT_EQ(game_enemies_alive(&s_g), WAVE_FIRST);
}

TEST(kills_are_counted) {
    game_init(&s_g);
    CombatEvent e = { EV_DEATH, 0, 1, 0 };
    game_feedback(&s_g, &e);
    EXPECT_EQ(s_g.kills, 1);
    e.dst = s_g.player;                   /* the player's own death is no kill */
    game_feedback(&s_g, &e);
    EXPECT_EQ(s_g.kills, 1);
}

TEST(everyone_stays_inside_the_arena) {
    game_init(&s_g);
    for (int i = 0; i < 400; i++) game_update(&s_g, 0, 0, 255, 255);    /* run into a corner */
    for (int i = 0; i < s_g.cb.n; i++) {
        EXPECT(fabsf(s_g.cb.a[i].x) <= ARENA_HALF);
        EXPECT(fabsf(s_g.cb.a[i].y) <= ARENA_HALF);
    }
}

TEST(start_pauses_and_resumes) {
    game_init(&s_g);
    idle(5);
    uint32_t f = s_g.cb.frame;
    game_update(&s_g, PAD_START, PAD_START, 128, 128);
    EXPECT(s_g.paused);
    idle(30);
    EXPECT_EQ(s_g.cb.frame, f);
    game_update(&s_g, PAD_START, PAD_START, 128, 128);
    idle(1);
    EXPECT(!s_g.paused);
    EXPECT(s_g.cb.frame > f);
}

TEST(r_locks_through_the_pad) {
    game_init(&s_g);
    game_update(&s_g, PAD_R, PAD_R, 128, 128);
    for (int i = 0; i < INPUT_CHORD; i++) game_update(&s_g, PAD_R, 0, 128, 128);
    int t = s_g.cb.a[s_g.player].lock;
    EXPECT(t >= 0 && t != s_g.player && s_g.cb.a[t].alive && s_g.cb.a[t].team != 0);
}

TEST(feedback_follows_the_spec_table) {
    game_init(&s_g);
    CombatEvent e = { EV_PERFECT_PARRY, s_g.player, 1, 0 };
    game_feedback(&s_g, &e);
    EXPECT(fabsf(s_g.shake_px - 4.0f) < 0.01f);
    EXPECT(s_g.banner != 0 && s_g.banner_frames > 0);

    game_init(&s_g);
    e = (CombatEvent){ EV_PARRY, s_g.player, 1, 0 };
    game_feedback(&s_g, &e);
    EXPECT(fabsf(s_g.shake_px - 2.0f) < 0.01f);

    game_init(&s_g);
    e = (CombatEvent){ EV_HIT, 1, s_g.player, 8 };       /* player hit: red edge 30, shake 3 */
    game_feedback(&s_g, &e);
    EXPECT_EQ(s_g.red_edge, 30);
    EXPECT(fabsf(s_g.shake_px - 3.0f) < 0.01f);
    EXPECT_EQ(s_g.flash[s_g.player], 2);

    game_init(&s_g);
    e = (CombatEvent){ EV_HIT, s_g.player, 1, 10 };      /* light: 2 white frames, no shake */
    game_feedback(&s_g, &e);
    EXPECT_EQ(s_g.flash[1], 2);
    EXPECT_EQ(s_g.shake_frames, 0);
    e.amount = 24;                                        /* heavy: 3 frames, shake 3 px 8 frames */
    game_feedback(&s_g, &e);
    EXPECT_EQ(s_g.flash[1], 3);
    EXPECT_EQ(s_g.shake_frames, 8);

    game_init(&s_g);
    e = (CombatEvent){ EV_FINISHER, s_g.player, 1, 40 };
    game_feedback(&s_g, &e);
    EXPECT(fabsf(s_g.shake_px - 5.0f) < 0.01f);
}

TEST(stronger_shake_is_not_cut_by_a_weaker_one) {
    game_init(&s_g);
    CombatEvent e = { EV_FINISHER, s_g.player, 1, 40 };
    game_feedback(&s_g, &e);
    e = (CombatEvent){ EV_PARRY, s_g.player, 1, 0 };
    game_feedback(&s_g, &e);
    EXPECT(fabsf(s_g.shake_px - 5.0f) < 0.01f);
}

TEST(camera_follows_the_player) {
    game_init(&s_g);
    s_g.cb.a[s_g.player].x = 100;
    idle(60);
    EXPECT(fabsf(s_g.cam_x - s_g.cb.a[s_g.player].x) < 2.0f);
}

#include "game/bot.h"
/* balance smoke test: a strong player (the bot sees every signal) clears the first waves */
TEST(strong_player_clears_wave_1_and_2_in_two_minutes) {
    game_init(&s_g);
    Bot b = { .tick = 0, .target = -1 };
    unsigned prev = 0;
    for (int f = 0; f < 7200 && s_g.wave < 3; f++) {
        int lx, ly;
        unsigned h = bot_play(&b, &s_g, &lx, &ly);
        game_update(&s_g, h, h & ~prev, lx, ly);
        prev = h;
    }
    EXPECT(s_g.wave >= 3);
    EXPECT(s_g.state != GS_DEAD);
}

/* and the other side: standing still is not safe */
TEST(idle_player_dies_to_wave_1) {
    game_init(&s_g);
    for (int f = 0; f < 7200 && s_g.state != GS_DEAD; f++) idle(1);
    EXPECT_EQ(s_g.state, GS_DEAD);
}

/* the PPSSPP run locked on first: the bot must cope with a lock (switch or drop it) */
TEST(strong_player_clears_waves_after_locking_on) {
    game_init(&s_g);
    game_update(&s_g, PAD_R, PAD_R, 128, 128);
    for (int i = 0; i < 8; i++) game_update(&s_g, PAD_R, 0, 128, 128);
    game_update(&s_g, 0, 0, 128, 128);
    EXPECT(s_g.cb.a[s_g.player].lock >= 0);
    Bot b = { .tick = 0, .target = -1 };
    unsigned prev = 0;
    for (int f = 0; f < 7200 && s_g.wave < 3; f++) {
        int lx, ly;
        unsigned h = bot_play(&b, &s_g, &lx, &ly);
        game_update(&s_g, h, h & ~prev, lx, ly);
        prev = h;
        if (f == 30) EXPECT_EQ(s_g.cb.a[s_g.player].lock, -1);   /* the guard must face the attacker */
    }
    EXPECT(s_g.wave >= 3);
}

/* the bot plays defence first, as the spec intends a good player to: parry, then punish */
TEST(strong_player_wins_by_parrying) {
    game_init(&s_g);
    Bot b = { .tick = 0, .target = -1 };
    unsigned prev = 0;
    int parries = 0;
    for (int f = 0; f < 3600; f++) {
        int lx, ly;
        unsigned h = bot_play(&b, &s_g, &lx, &ly);
        game_update(&s_g, h, h & ~prev, lx, ly);
        prev = h;
        for (int k = 0; k < s_g.cb.nev; k++)
            parries += s_g.cb.ev[k].type == EV_PARRY || s_g.cb.ev[k].type == EV_PERFECT_PARRY;
    }
    EXPECT(parries >= 10);
}

TEST(player_has_the_pistol_with_a_full_magazine) {
    game_init(&s_g);
    const Actor *p = &s_g.cb.a[s_g.player];
    EXPECT(p->gun == &g_pistol);
    EXPECT_EQ(p->ammo, 12);
    for (int i = 0; i < s_g.cb.n; i++) if (i != s_g.player) EXPECT(s_g.cb.a[i].gun == 0);   /* punks: knives only */
    game_update(&s_g, PAD_CIRCLE, PAD_CIRCLE, 128, 128);
    idle(5);
    EXPECT_EQ(s_g.cb.a[s_g.player].ammo, 11);
    s_g.cb.a[s_g.player].hp = 0; s_g.cb.a[s_g.player].alive = 0;
    idle(RESTART_FRAMES + 2);
    EXPECT_EQ(s_g.cb.a[s_g.player].ammo, 12);
}
