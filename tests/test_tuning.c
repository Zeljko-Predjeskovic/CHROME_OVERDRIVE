/* Debug-menu values (CombatTuning): defaults are the spec, and each value really drives its rule. */
#include <string.h>
#include "test.h"
#include "combat/combat.h"
#include "combat/ai.h"

static Combat s_c;
static Intent s_in[CB_MAX_ACTORS];
enum { P = 0, E = 1 };

static void setup(void) {
    combat_init(&s_c);
    combat_add(&s_c, &g_katana, 0, 100, 60, 0, 0);
    s_c.a[P].is_player = 1;
    combat_add(&s_c, &g_punk_knife, 1, 40, 30, 20, 0);
    s_c.a[E].face_x = -1;
    memset(s_in, 0, sizeof(s_in));
}
static void step(void) {
    combat_step(&s_c, s_in);
    for (int i = 0; i < CB_MAX_ACTORS; i++) s_in[i].pressed = 0;
}
/* punk knife lands at step 16; the player presses guard at step g (guard frame 17 - g) */
static void parry_at(int g) {
    setup();
    s_in[E].pressed = s_in[E].held = IN_LIGHT;
    for (int i = 0; i < 20; i++) {
        if (i == g) s_in[P].pressed = s_in[P].held = IN_GUARD;
        step();
    }
}

TEST(tuning_defaults_are_the_spec_values) {
    combat_tuning_reset();
    EXPECT_EQ(g_tune.perfect_parry_end, 4);
    EXPECT_EQ(g_tune.parry_end, 10);
    EXPECT_EQ(g_tune.dash_iframe_first, 2);
    EXPECT_EQ(g_tune.dash_iframe_last, 10);
    EXPECT_EQ(g_tune.dash_perfect_last, 6);
    EXPECT_EQ(g_tune.hitstop_pct, 100);
    EXPECT_EQ(g_tune.walk_x10, 18);
    EXPECT_EQ(g_tune.od_drain, 40);
    EXPECT_EQ(g_tune.punk_react, 20);
    EXPECT_EQ(g_tune.melee_tokens, AI_MELEE_TOKENS);
}

TEST(tuned_perfect_parry_window_is_used) {
    combat_tuning_reset();
    g_tune.perfect_parry_end = 2;
    parry_at(14);                                  /* guard frame 3 */
    EXPECT_EQ(combat_count(&s_c, EV_PERFECT_PARRY), 0);
    EXPECT_EQ(combat_count(&s_c, EV_PARRY), 1);
    combat_tuning_reset();
}

TEST(tuned_parry_window_is_used) {
    combat_tuning_reset();
    g_tune.parry_end = 14;
    parry_at(5);                                   /* guard frame 12: a block by default */
    EXPECT_EQ(combat_count(&s_c, EV_PARRY), 1);
    combat_tuning_reset();
}

TEST(tuned_hitstop_and_walk_speed_are_used) {
    combat_tuning_reset();
    g_tune.hitstop_pct = 200;
    setup();
    s_in[P].pressed = s_in[P].held = IN_LIGHT;
    for (int i = 0; i < 6; i++) step();
    EXPECT_EQ(s_c.a[E].hitstop, 6 * FX_ONE);       /* light 1: 3 frames, doubled */
    combat_tuning_reset();
    g_tune.walk_x10 = 30;
    setup();
    s_c.a[E].x = 300;
    s_in[P].mx = 1;
    for (int i = 0; i < 10; i++) step();
    EXPECT(s_c.a[P].x > 29.9f && s_c.a[P].x < 30.1f);
    combat_tuning_reset();
}

TEST(tuned_dash_windows_are_used) {
    combat_tuning_reset();
    g_tune.dash_iframe_first = 1;                  /* now dash frame 1 dodges too */
    setup();
    s_c.a[E].x = 300;
    combat_add(&s_c, &g_punk_knife, 1, 40, 30, 300, 300);
    ActionDef reach;
    (void)reach;
    /* a hit landing in dash frame 1: dash pressed in the same step the knife becomes active */
    Moveset far = g_punk_knife;
    far.act[ACT_LIGHT1].range = 500; far.act[ACT_LIGHT1].arc = 360; far.act[ACT_LIGHT1].active = 1;
    s_c.a[E].moves = &far;
    s_in[E].pressed = s_in[E].held = IN_LIGHT;
    for (int i = 0; i < 20; i++) {
        if (i == 16) s_in[P].pressed = s_in[P].held = IN_DASH;
        step();
    }
    EXPECT_EQ(combat_count(&s_c, EV_DODGE) + combat_count(&s_c, EV_PERFECT_DODGE), 1);
    combat_tuning_reset();
}

TEST(tuned_overdrive_drain_is_used) {
    combat_tuning_reset();
    g_tune.od_drain = 80;
    setup();
    s_c.a[E].x = 300;
    s_c.a[P].od = 100 * FX_ONE;
    s_in[P].pressed = IN_OVERDRIVE;
    for (int i = 0; i < 60; i++) step();           /* 80 per second: about 20 left */
    EXPECT(s_c.a[P].od > 19 * FX_ONE && s_c.a[P].od < 21 * FX_ONE);
    combat_tuning_reset();
}

TEST(tuned_ai_reaction_and_tokens_are_used) {
    combat_tuning_reset();
    g_tune.punk_react = 4;
    static Ai ai;
    setup();
    ai_init(&ai, P);
    ai_add(&ai, E, AI_STREET_PUNK, 7);
    EXPECT_EQ(ai.b[E].react, 4);
    g_tune.melee_tokens = 1;
    combat_add(&s_c, &g_punk_knife, 1, 40, 30, -20, 0);
    ai_add(&ai, 2, AI_STREET_PUNK, 8);
    int worst = 0;
    for (int f = 0; f < 300; f++) {
        memset(s_in, 0, sizeof(s_in));
        ai_step(&ai, &s_c, s_in);
        combat_step(&s_c, s_in);
        int t = ai_tokens_in_use(&ai);
        if (t > worst) worst = t;
    }
    EXPECT_EQ(worst, 1);
    combat_tuning_reset();
}
