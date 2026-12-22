/* Overdrive energy and its rules (COMBAT_SPEC 8.2, 8.3) beyond the basics in test_combat.c. */
#include <string.h>
#include "test.h"
#include "combat/combat.h"
#include "game/game.h"

static Combat s_c;
static Intent s_in[CB_MAX_ACTORS];
static Moveset s_still;          /* katana whose dash stays on the spot */
enum { P = 0, E = 1 };

static void setup(void) {
    combat_tuning_reset();
    combat_init(&s_c);
    combat_add(&s_c, &g_katana, 0, 100, 60, 0, 0);
    s_c.a[P].is_player = 1;
    s_c.a[P].stagger_frames = 30;
    combat_add(&s_c, &g_punk_knife, 1, 40, 30, 20, 0);
    s_c.a[E].face_x = -1;
    s_c.a[P].od = s_c.a[E].od = 0;
    memset(s_in, 0, sizeof(s_in));
}
static void press(int who, uint16_t b) { s_in[who].pressed |= b; s_in[who].held |= b; }
static void step(void) {
    combat_step(&s_c, s_in);
    for (int i = 0; i < CB_MAX_ACTORS; i++) s_in[i].pressed = 0, s_in[i].held = 0;
}
static void steps(int n) { for (int i = 0; i < n; i++) step(); }
static int od_in(int who, int lo, int hi) { return s_c.a[who].od >= lo * FX_ONE && s_c.a[who].od < hi * FX_ONE; }
static void stagger_enemy(void) {
    s_c.a[E].act = ACT_STAGGER; s_c.a[E].act_len = 60 * FX_ONE; s_c.a[E].t = 0;
}

TEST(od_perfect_dodge_gives_15) {
    setup();
    s_still = g_katana;
    s_still.act[ACT_DASH].step = 0;
    s_c.a[P].moves = &s_still;
    press(E, IN_LIGHT);                          /* the knife is active in step 16 */
    for (int s = 0; s <= 16; s++) { if (s == 13) press(P, IN_DASH); step(); }
    EXPECT_EQ(combat_count(&s_c, EV_PERFECT_DODGE), 1);
    EXPECT(od_in(P, 15, 16));                    /* + passive 2/s */
}

TEST(od_kill_gives_10) {
    setup();
    s_c.a[E].hp = 1;
    press(P, IN_LIGHT);
    steps(8);
    EXPECT_EQ(combat_count(&s_c, EV_DEATH), 1);
    EXPECT(od_in(P, 10, 11));
}

TEST(od_finisher_gives_25) {
    setup();
    stagger_enemy();                             /* full HP: the finisher does not kill */
    press(P, IN_LIGHT);
    steps(12);
    EXPECT_EQ(combat_count(&s_c, EV_FINISHER), 1);
    EXPECT_EQ(combat_count(&s_c, EV_DEATH), 0);
    EXPECT(od_in(P, 25, 26));
}

TEST(od_passive_2_per_second_and_capped_at_100) {
    setup();
    steps(60);
    EXPECT(od_in(P, 1, 3));
    EXPECT(s_c.a[P].od >= 2 * FX_ONE - 8 && s_c.a[P].od <= 2 * FX_ONE + 8);
    s_c.a[P].od = 99 * FX_ONE;
    s_c.a[E].hp = 1;
    press(P, IN_LIGHT);
    steps(8);
    EXPECT_EQ(s_c.a[P].od, 100 * FX_ONE);
    steps(120);
    EXPECT_EQ(s_c.a[P].od, 100 * FX_ONE);
}

/* exact over time: 40 per second drain, 2 per second gain, no rounding loss */
TEST(od_drain_and_gain_are_exact_over_ten_seconds) {
    setup();
    steps(600);
    EXPECT(s_c.a[P].od >= 20 * FX_ONE - 2 && s_c.a[P].od <= 20 * FX_ONE + 2);
    setup();
    s_c.a[P].od = 100 * FX_ONE;
    press(P, IN_OVERDRIVE);
    steps(120);                                  /* 2 s at 40 per second */
    EXPECT(s_c.a[P].od >= 20 * FX_ONE - 2 && s_c.a[P].od <= 20 * FX_ONE + 2);
}

TEST(od_no_passive_gain_while_active) {
    setup();
    s_c.a[P].od = 50 * FX_ONE;
    press(P, IN_OVERDRIVE);
    steps(30);
    EXPECT(s_c.a[P].od_active);
    EXPECT(od_in(P, 29, 31));                    /* 50 - 40 * 0.5 s, nothing added */
}

/* 8.2: activating takes 6 frames, invulnerable */
/* the enemy is in overdrive too, so both run at full speed and its knife lands in step 16 */
static int hp_after_od_at(int od_step) {
    setup();
    s_c.a[P].od = s_c.a[E].od = 100 * FX_ONE;
    s_c.a[E].od_active = 1;
    press(E, IN_LIGHT);
    for (int s = 0; s <= 16; s++) { if (s == od_step) press(P, IN_OVERDRIVE); step(); }
    return s_c.a[P].hp;
}
TEST(od_activation_is_6_frames_invulnerable) {
    EXPECT_EQ(hp_after_od_at(11), 100);          /* activation frame 6 at the hit */
    EXPECT_EQ(hp_after_od_at(16), 100);          /* frame 1 */
    EXPECT(hp_after_od_at(10) < 100);            /* frame 7: over */
}

TEST(od_parry_gain_is_capped_at_100) {
    setup();
    s_c.a[P].od = 95 * FX_ONE;
    press(E, IN_LIGHT);
    for (int s = 0; s <= 16; s++) { if (s == 14) press(P, IN_GUARD); else if (s > 14) s_in[P].held = IN_GUARD; step(); }
    EXPECT_EQ(combat_count(&s_c, EV_PERFECT_PARRY), 1);
    EXPECT_EQ(s_c.a[P].od, 100 * FX_ONE);
}

/* 8.2: a stagger ends overdrive; 60 frames of cooldown follow every end */
TEST(od_stagger_ends_it_and_cooldown_is_60) {
    setup();
    s_c.a[P].od = 100 * FX_ONE;
    press(P, IN_OVERDRIVE);
    steps(10);
    EXPECT(s_c.a[P].od_active);
    s_c.a[P].poise = 1;
    press(E, IN_LIGHT);
    steps(80);                                   /* the punk runs at 0.25: 17 own frames = 68 steps */
    EXPECT(combat_count(&s_c, EV_STAGGER) >= 1);
    EXPECT(!s_c.a[P].od_active);
    EXPECT(combat_count(&s_c, EV_OVERDRIVE_OFF) >= 1);
}

TEST(od_ends_on_l_plus_r_then_60_frames_cooldown) {
    setup();
    s_c.a[P].od = 100 * FX_ONE;
    press(P, IN_OVERDRIVE);
    steps(20);
    press(P, IN_OVERDRIVE);
    step();
    EXPECT(!s_c.a[P].od_active);
    steps(57);
    press(P, IN_OVERDRIVE);
    step();
    EXPECT(!s_c.a[P].od_active);                 /* 58 frames later: still cooling down */
    steps(5);
    press(P, IN_OVERDRIVE);
    step();
    EXPECT(s_c.a[P].od_active);
}

/* 8.3: in overdrive an afterimage every 4th frame, each visible 12 frames */
static Game s_g;
static int ghosts(int who) {
    int n = 0;
    for (int k = 0; k < TRAIL_LEN; k++) n += s_g.trail[who][k].age > 0 && s_g.trail[who][k].age <= 12;
    return n;
}
TEST(od_afterimage_every_4th_frame_for_12) {
    combat_tuning_reset();
    game_init(&s_g);
    int p = s_g.player;
    s_g.cb.a[p].od = 100 * FX_ONE;
    s_g.cb.a[p].od_cooldown = 0;
    s_g.cb.a[p].od_active = 1;
    memset(s_g.trail, 0, sizeof(s_g.trail));
    int most = 0, made = 0;
    for (int f = 0; f < 48; f++) {
        int before = s_g.trail[p][0].age == 1;
        game_update(&s_g, 0, 0, 128, 128);
        made += s_g.trail[p][0].age == 1 && !before;
        int n = ghosts(p);
        if (n > most) most = n;
    }
    EXPECT(s_g.cb.a[p].od_active);
    EXPECT_EQ(made, 12);                         /* 48 frames / 4 */
    EXPECT_EQ(most, 3);                          /* 12 frames / 4 */
}

TEST(od_dash_trail_stays_dense) {
    combat_tuning_reset();
    game_init(&s_g);
    int p = s_g.player;
    memset(s_g.trail, 0, sizeof(s_g.trail));
    game_update(&s_g, PAD_CROSS, PAD_CROSS, 255, 128);
    int made = 0;
    for (int f = 0; f < 12; f++) {
        int before = s_g.trail[p][0].age;
        game_update(&s_g, 0, 0, 255, 128);
        made += s_g.trail[p][0].age == 1 && before != 1;
    }
    EXPECT(made >= 5);                           /* dash: every 2nd frame as before */
}
