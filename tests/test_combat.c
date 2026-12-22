/* Combat rules from docs/COMBAT_SPEC.md, section 13 (scenario numbers in the comments).
 *
 * Frame convention: the step in which an action starts is its frame 1. With time factor 1,
 * an attack pressed in step 0 with startup 5 is active from step 5 (frame 6). */
#include <string.h>
#include "test.h"
#include "combat/combat.h"

static Combat s_c;
static Intent s_in[CB_MAX_ACTORS];
enum { P = 0, E = 1 };   /* player, enemy */

/* player with the katana at x=0 facing right; Street Punk at x=20 facing left */
static void setup(void) {
    combat_init(&s_c);
    combat_add(&s_c, &g_katana, 0, 100, 60, 0, 0);
    s_c.a[P].is_player = 1;
    s_c.a[P].stagger_frames = 30;
    combat_add(&s_c, &g_punk_knife, 1, 40, 30, 20, 0);
    s_c.a[E].face_x = -1;
    memset(s_in, 0, sizeof(s_in));
}

static void press(int who, uint16_t b) { s_in[who].pressed |= b; s_in[who].held |= b; }
static void hold(int who, uint16_t b) { s_in[who].held |= b; }
static void release(int who, uint16_t b) { s_in[who].held &= (uint16_t)~b; }

/* one step; pressed bits last one frame, held bits stay until released */
static void step(void) {
    combat_step(&s_c, s_in);
    for (int i = 0; i < CB_MAX_ACTORS; i++) s_in[i].pressed = 0;
}
static void steps(int n) { for (int i = 0; i < n; i++) step(); }

/* 1 */
TEST(light1_hits_for_spec_damage_and_hitstop) {
    setup();
    press(P, IN_LIGHT);
    steps(5);                                   /* frames 1-5: startup */
    EXPECT_EQ(s_c.a[E].hp, 40);
    step();                                     /* frame 6: active */
    EXPECT_EQ(s_c.a[E].hp, 30);
    EXPECT_EQ(s_c.a[E].poise, 22 * FX_ONE);
    EXPECT_EQ(combat_count(&s_c, EV_HIT), 1);
    EXPECT_EQ(s_c.a[P].hitstop, 3 * FX_ONE);
    EXPECT_EQ(s_c.a[E].hitstop, 3 * FX_ONE);
    steps(2);                                   /* active frames 7-8 must not hit again */
    EXPECT_EQ(s_c.a[E].hp, 30);
}

/* 2 */
TEST(light_inside_the_chain_becomes_light2_late_light_restarts) {
    setup();
    s_c.a[E].x = 200;                           /* out of reach: no hitstop in this test */
    press(P, IN_LIGHT);
    steps(8);
    press(P, IN_LIGHT);                         /* frame 9: buffered until the cancel point */
    steps(4);
    EXPECT_EQ(s_c.a[P].act, ACT_LIGHT2);
    setup();
    s_c.a[E].x = 200;
    press(P, IN_LIGHT);
    steps(30);                                  /* light 1 is over (22 frames) */
    press(P, IN_LIGHT);
    step();
    EXPECT_EQ(s_c.a[P].act, ACT_LIGHT1);
}

/* 3 */
TEST(buffered_press_lives_exactly_eight_frames) {
    /* light 1 may chain from step 11 (recovery frame 4). Press in step 4: 8th frame alive. */
    setup();
    s_c.a[E].x = 200;
    press(P, IN_LIGHT);
    steps(4);
    press(P, IN_LIGHT);
    steps(8);
    EXPECT_EQ(s_c.a[P].act, ACT_LIGHT2);
    /* press in step 3: expired one frame before the cancel point */
    setup();
    s_c.a[E].x = 200;
    press(P, IN_LIGHT);
    steps(3);
    press(P, IN_LIGHT);
    steps(9);
    EXPECT_EQ(s_c.a[P].act, ACT_LIGHT1);
    steps(15);
    EXPECT_EQ(s_c.a[P].act, ACT_IDLE);
}

/* 4 */
TEST(guard_wins_over_light_in_the_same_frame) {
    setup();
    press(P, IN_LIGHT | IN_GUARD);
    step();
    EXPECT_EQ(s_c.a[P].act, ACT_GUARD);
}

/* the punk's knife (startup 16) pressed in step 0 is active in step 16 */
static void punk_attacks_player_guarding_from(int guard_step) {
    setup();
    s_c.a[P].od = 0;
    press(E, IN_LIGHT);
    for (int i = 0; i <= 16; i++) {
        if (i == guard_step) press(P, IN_GUARD);
        else if (i > guard_step) hold(P, IN_GUARD);
        step();
    }
}

/* 5 */
TEST(guard_frame_3_is_a_perfect_parry) {
    punk_attacks_player_guarding_from(14);      /* hit lands on guard frame 3 */
    EXPECT_EQ(combat_count(&s_c, EV_PERFECT_PARRY), 1);
    EXPECT_EQ(s_c.a[P].hp, 100);
    EXPECT(s_c.a[P].od >= 20 * FX_ONE && s_c.a[P].od < 21 * FX_ONE);   /* + passive 2/s */
    EXPECT_EQ(s_c.a[E].act, ACT_STAGGER);       /* 50 poise damage, the punk has 30 */
    EXPECT_EQ(s_c.a[P].hitstop, 12 * FX_ONE);
}

/* 6 */
TEST(guard_frame_8_parries_frame_11_blocks) {
    punk_attacks_player_guarding_from(9);       /* guard frame 8 */
    EXPECT_EQ(combat_count(&s_c, EV_PARRY), 1);
    EXPECT_EQ(combat_count(&s_c, EV_PERFECT_PARRY), 0);
    EXPECT_EQ(s_c.a[P].hp, 100);
    EXPECT(s_c.a[P].od >= 10 * FX_ONE && s_c.a[P].od < 11 * FX_ONE);
    EXPECT_EQ(s_c.a[E].poise, 5 * FX_ONE);
    punk_attacks_player_guarding_from(6);       /* guard frame 11: blocking */
    EXPECT_EQ(combat_count(&s_c, EV_BLOCK), 1);
    EXPECT_EQ(s_c.a[P].hp, 98);                 /* 20 % of 8, rounded */
    EXPECT_EQ(s_c.a[P].poise, 50 * FX_ONE);
}

TEST(guard_released_without_a_hit_is_punished) {
    setup();
    s_c.a[E].x = 200;
    press(P, IN_GUARD);
    step();
    release(P, IN_GUARD);
    steps(10);
    EXPECT_EQ(s_c.a[P].act, ACT_GUARD_WHIFF);
    steps(16);
    EXPECT_EQ(s_c.a[P].act, ACT_IDLE);
}

/* 7 */
TEST(red_attack_ignores_parry_and_block) {
    static Moveset red;
    red = g_punk_knife;
    red.act[ACT_LIGHT1].flags |= AF_UNPARRYABLE;
    setup();
    s_c.a[E].moves = &red;
    press(E, IN_LIGHT);
    for (int i = 0; i <= 16; i++) {
        if (i == 14) press(P, IN_GUARD); else if (i > 14) hold(P, IN_GUARD);
        step();
    }
    EXPECT_EQ(combat_count(&s_c, EV_PERFECT_PARRY), 0);
    EXPECT_EQ(s_c.a[P].hp, 92);
}

/* a long-reaching attack so the dash can't simply run out of range */
static Moveset s_reach;
static void punk_with_reach_attacks_player_dashing_from(int dash_step) {
    s_reach = g_punk_knife;
    s_reach.act[ACT_LIGHT1].range = 500;
    s_reach.act[ACT_LIGHT1].arc = 360;
    s_reach.act[ACT_LIGHT1].active = 1;
    setup();
    s_c.a[E].moves = &s_reach;
    press(E, IN_LIGHT);
    for (int i = 0; i <= 16; i++) {
        if (i == dash_step) press(P, IN_DASH);
        step();
    }
}

/* 8 */
TEST(dash_frames_2_to_10_dodge_2_to_6_are_perfect) {
    punk_with_reach_attacks_player_dashing_from(13);   /* hit on dash frame 4 */
    EXPECT_EQ(s_c.a[P].hp, 100);
    EXPECT_EQ(combat_count(&s_c, EV_PERFECT_DODGE), 1);
    punk_with_reach_attacks_player_dashing_from(9);    /* dash frame 8: dodge, not perfect */
    EXPECT_EQ(s_c.a[P].hp, 100);
    EXPECT_EQ(combat_count(&s_c, EV_DODGE), 1);
    EXPECT_EQ(combat_count(&s_c, EV_PERFECT_DODGE), 0);
    punk_with_reach_attacks_player_dashing_from(5);    /* dash frame 12: hit */
    EXPECT_EQ(s_c.a[P].hp, 92);
}

TEST(dash_has_two_charges_that_recharge) {
    setup();
    s_c.a[E].x = 300;
    press(P, IN_DASH); steps(20);
    press(P, IN_DASH); steps(20);
    EXPECT_EQ(s_c.a[P].dash_charges, 0);
    press(P, IN_DASH); step();
    EXPECT(s_c.a[P].act != ACT_DASH);
    steps(60);
    EXPECT(s_c.a[P].dash_charges >= 1);
}

/* 9 */
TEST(poise_break_staggers_and_allows_a_finisher) {
    setup();
    press(P, IN_HEAVY);                         /* tapped: uncharged, 24 damage, 30 poise */
    step();
    release(P, IN_HEAVY);
    steps(16);
    EXPECT_EQ(combat_count(&s_c, EV_STAGGER), 1);
    EXPECT_EQ(s_c.a[E].act, ACT_STAGGER);
    EXPECT_EQ(s_c.a[E].hp, 16);
    steps(40);                                  /* heavy recovery (and its hitstop) over */
    press(P, IN_LIGHT);                         /* light next to a staggered enemy = finisher */
    step();
    EXPECT_EQ(s_c.a[P].act, ACT_FINISHER);
    steps(8);
    EXPECT_EQ(combat_count(&s_c, EV_FINISHER), 1);
    EXPECT_EQ(combat_count(&s_c, EV_DEATH), 1);  /* 16 HP <= 40 % of 40 */
    EXPECT(!s_c.a[E].alive);
}

TEST(stagger_ends_with_full_poise) {
    setup();
    press(P, IN_HEAVY);
    step();
    release(P, IN_HEAVY);
    steps(16);
    steps(80);                                  /* 7 hitstop + 60 stagger + margin */
    EXPECT_EQ(s_c.a[E].act, ACT_IDLE);
    EXPECT_EQ(s_c.a[E].poise, 30 * FX_ONE);
}

TEST(light_on_a_standing_enemy_is_not_a_finisher) {
    setup();
    press(P, IN_LIGHT);
    step();
    EXPECT_EQ(s_c.a[P].act, ACT_LIGHT1);
}

TEST(poise_regenerates_only_after_90_quiet_frames) {
    setup();
    press(P, IN_LIGHT);
    steps(6);                                   /* hit: punk poise 22 */
    s_c.a[P].x = -300;                          /* walk away */
    steps(3 + 89);                              /* hitstop, then 89 quiet frames */
    EXPECT_EQ(s_c.a[E].poise, 22 * FX_ONE);
    steps(31);
    EXPECT(s_c.a[E].poise > 22 * FX_ONE);
    steps(60);
    EXPECT_EQ(s_c.a[E].poise, 30 * FX_ONE);     /* capped */
}

/* 10 */
TEST(poise_hit_of_10_interrupts_a_startup_unless_superarmor) {
    static Moveset jab;
    jab = g_katana;
    jab.act[ACT_LIGHT1].poise = 12;
    setup();
    s_c.a[P].moves = &jab;
    s_c.a[E].poise = s_c.a[E].poise_max = 100 * FX_ONE;
    press(E, IN_LIGHT);
    steps(2);
    press(P, IN_LIGHT);
    steps(6);                                   /* player active in enemy startup */
    EXPECT_EQ(combat_count(&s_c, EV_INTERRUPT), 1);
    EXPECT(s_c.a[E].act != ACT_LIGHT1);

    static Moveset armored;
    armored = g_punk_knife;
    armored.act[ACT_LIGHT1].flags |= AF_SUPERARMOR;
    setup();
    s_c.a[P].moves = &jab;
    s_c.a[E].moves = &armored;
    s_c.a[E].poise = s_c.a[E].poise_max = 100 * FX_ONE;
    press(E, IN_LIGHT);
    steps(2);
    press(P, IN_LIGHT);
    steps(6);
    EXPECT_EQ(combat_count(&s_c, EV_INTERRUPT), 0);
    EXPECT_EQ(s_c.a[E].act, ACT_LIGHT1);
    EXPECT_EQ(s_c.a[E].poise, 94 * FX_ONE);     /* superarmor halves poise damage */
}

/* 12 */
TEST(overdrive_slows_the_enemy_to_a_quarter) {
    setup();
    s_c.a[P].od = 100 * FX_ONE;
    s_c.a[P].x = -200;                          /* out of the knife's reach */
    press(P, IN_OVERDRIVE);
    step();
    EXPECT(s_c.a[P].od_active);
    EXPECT_EQ(s_c.a[P].time, FX_ONE);
    EXPECT_EQ(s_c.a[E].time, FX_ONE / 4);
    press(E, IN_LIGHT);
    int first_active = -1;
    for (int i = 0; i < 100 && first_active < 0; i++) {
        step();
        if (combat_phase(&s_c.a[E]) == 1) first_active = i;
    }
    EXPECT_EQ(first_active, 64);                /* 16 startup frames at 0.25 */
}

TEST(overdrive_needs_30_energy) {
    setup();
    s_c.a[P].od = 29 * FX_ONE;
    press(P, IN_OVERDRIVE);
    step();
    EXPECT(!s_c.a[P].od_active);
}

TEST(overdrive_drains_40_per_second_and_ends_empty) {
    setup();
    s_c.a[E].x = 300;
    s_c.a[P].od = 100 * FX_ONE;
    press(P, IN_OVERDRIVE);
    steps(60);
    EXPECT(s_c.a[P].od > 59 * FX_ONE && s_c.a[P].od < 61 * FX_ONE);
    steps(100);
    EXPECT(!s_c.a[P].od_active);
    EXPECT_EQ(s_c.a[E].time, FX_ONE);
}

/* 13 */
TEST(two_overdrives_fight_at_full_speed_the_rest_at_a_quarter) {
    setup();
    combat_add(&s_c, &g_punk_knife, 1, 40, 30, 300, 0);
    s_c.a[P].od = s_c.a[E].od = 100 * FX_ONE;
    press(P, IN_OVERDRIVE);
    press(E, IN_OVERDRIVE);
    step();
    EXPECT_EQ(s_c.a[P].time, FX_ONE);
    EXPECT_EQ(s_c.a[E].time, FX_ONE);
    EXPECT_EQ(s_c.a[2].time, FX_ONE / 4);
}

/* 14, decision F1 */
TEST(enemy_overdrive_slows_the_player_only_to_half) {
    setup();
    combat_add(&s_c, &g_punk_knife, 1, 40, 30, 300, 0);
    s_c.a[E].od = 100 * FX_ONE;
    press(E, IN_OVERDRIVE);
    step();
    EXPECT_EQ(s_c.a[E].time, FX_ONE);
    EXPECT_EQ(s_c.a[P].time, FX_ONE / 2);
    EXPECT_EQ(s_c.a[2].time, FX_ONE / 4);
}

/* 16 */
TEST(simultaneous_hits_trade) {
    setup();
    s_c.a[E].moves = &g_katana;                 /* same startup on both sides */
    press(P, IN_LIGHT);
    press(E, IN_LIGHT);
    steps(6);
    EXPECT_EQ(s_c.a[P].hp, 90);
    EXPECT_EQ(s_c.a[E].hp, 30);
}

/* 17 */
static uint32_t scripted_fight_hash(void) {
    setup();
    combat_add(&s_c, &g_punk_knife, 1, 40, 30, -30, 10);
    uint32_t r = 12345;
    for (int f = 0; f < 3600; f++) {
        for (int i = 0; i < s_c.n; i++) {
            r = r * 1103515245u + 12345u;
            uint16_t b = (uint16_t)((r >> 16) & 0x2F);   /* light, heavy, dash, guard, overdrive */
            s_in[i].pressed = (uint16_t)(b & ~s_in[i].held);
            s_in[i].held = b;
            s_in[i].mx = (float)((int)((r >> 8) & 7) - 3) / 3.0f;
            s_in[i].my = (float)((int)((r >> 11) & 7) - 3) / 3.0f;
        }
        combat_step(&s_c, s_in);
    }
    return combat_hash(&s_c);
}

TEST(same_inputs_same_fight_after_3600_frames) {
    uint32_t a = scripted_fight_hash();
    uint32_t b = scripted_fight_hash();
    EXPECT(a == b);
    EXPECT(s_c.frame == 3600);
}

TEST(walking_moves_1_8_per_frame) {
    setup();
    s_c.a[E].x = 300;
    s_in[P].mx = 1;
    steps(10);
    EXPECT(s_c.a[P].x > 17.9f && s_c.a[P].x < 18.1f);
}

/* window edges: parry 4|5 and 10|11, dash 6|7 and 10|11 */
TEST(parry_window_edges_are_exact) {
    punk_attacks_player_guarding_from(13);      /* guard frame 4 */
    EXPECT_EQ(combat_count(&s_c, EV_PERFECT_PARRY), 1);
    punk_attacks_player_guarding_from(12);      /* guard frame 5 */
    EXPECT_EQ(combat_count(&s_c, EV_PERFECT_PARRY), 0);
    EXPECT_EQ(combat_count(&s_c, EV_PARRY), 1);
    punk_attacks_player_guarding_from(7);       /* guard frame 10 */
    EXPECT_EQ(combat_count(&s_c, EV_PARRY), 1);
    punk_attacks_player_guarding_from(6);       /* guard frame 11 */
    EXPECT_EQ(combat_count(&s_c, EV_PARRY), 0);
    EXPECT_EQ(combat_count(&s_c, EV_BLOCK), 1);
}

TEST(dash_window_edges_are_exact) {
    punk_with_reach_attacks_player_dashing_from(11);   /* dash frame 6 */
    EXPECT_EQ(combat_count(&s_c, EV_PERFECT_DODGE), 1);
    punk_with_reach_attacks_player_dashing_from(10);   /* dash frame 7 */
    EXPECT_EQ(combat_count(&s_c, EV_PERFECT_DODGE), 0);
    EXPECT_EQ(combat_count(&s_c, EV_DODGE), 1);
    punk_with_reach_attacks_player_dashing_from(7);    /* dash frame 10 */
    EXPECT_EQ(combat_count(&s_c, EV_DODGE), 1);
    punk_with_reach_attacks_player_dashing_from(6);    /* dash frame 11 */
    EXPECT_EQ(s_c.a[P].hp, 92);
    punk_with_reach_attacks_player_dashing_from(16);   /* dash frame 1: not yet invulnerable */
    EXPECT_EQ(s_c.a[P].hp, 92);
}
