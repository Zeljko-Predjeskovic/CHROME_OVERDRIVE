/* Enemy AI (COMBAT_SPEC 10, 11; scenario 18) and who may finish whom (5.5). */
#include <math.h>
#include <string.h>
#include "test.h"
#include "combat/combat.h"
#include "combat/ai.h"

static Combat s_c;
static Ai s_ai;
static Intent s_in[CB_MAX_ACTORS];
enum { P = 0 };

/* player (tough, never acts) at the origin and n Street Punks on a ring of radius r */
static void setup(int n, float r) {
    combat_init(&s_c);
    combat_add(&s_c, &g_katana, 0, 100000, 100000, 0, 0);
    s_c.a[P].is_player = 1;
    ai_init(&s_ai, P);
    for (int i = 0; i < n; i++) {
        float a = 6.2831853f * (float)i / (float)n;
        int e = combat_add(&s_c, &g_punk_knife, 1, 40, 30, r * cosf(a), r * sinf(a));
        ai_add(&s_ai, e, AI_STREET_PUNK, 1234u + (uint32_t)i);
    }
    memset(s_in, 0, sizeof(s_in));
}
static void step(void) {
    memset(s_in, 0, sizeof(s_in));
    ai_step(&s_ai, &s_c, s_in);
    combat_step(&s_c, s_in);
}
static int attacking(int i) { ActionId a = s_c.a[i].act; return a >= ACT_LIGHT1 && a <= ACT_DASH_ATTACK; }
/* distance to the player (bodies push the player around too) */
static float dist(int i) {
    float dx = s_c.a[i].x - s_c.a[P].x, dy = s_c.a[i].y - s_c.a[P].y;
    return sqrtf(dx * dx + dy * dy);
}

TEST(punk_walks_up_to_the_player) {
    setup(1, 200);
    for (int i = 0; i < 150; i++) step();
    EXPECT(dist(1) < 40.0f);
}

/* 18 */
TEST(never_more_than_two_punks_attack_at_once) {
    setup(4, 60);
    int worst = 0, two = 0, hits = 0, tokens_ok = 1;
    for (int f = 0; f < 1800; f++) {
        step();
        int n = 0;
        for (int i = 1; i <= 4; i++) n += attacking(i);
        if (n > worst) worst = n;
        two += n == 2;
        tokens_ok &= ai_tokens_in_use(&s_ai) <= AI_MELEE_TOKENS;
    }
    hits = combat_count(&s_c, EV_HIT);
    EXPECT(worst <= 2);
    EXPECT(two > 0);                  /* the pressure is real: two do attack together */
    EXPECT(hits >= 10);
    EXPECT(tokens_ok);
}

TEST(punks_without_token_keep_their_distance) {
    setup(4, 60);
    int waited[5] = { 0 }, close = 0, waiting = 0;
    for (int f = 0; f < 1200; f++) {
        step();
        for (int i = 1; i <= 4; i++) {
            waited[i] = s_ai.b[i].token ? 0 : waited[i] + 1;
            if (waited[i] > 30 && f > 60) { waiting++; close += dist(i) < 40.0f; }
        }
    }
    EXPECT(waiting > 600);            /* there is waiting to measure */
    EXPECT_EQ(close, 0);              /* a punk waiting over 30 frames is never within 40 E */
}

TEST(punk_sees_the_player_only_after_its_reaction_time) {
    setup(1, 0);
    s_c.a[1].x = 0; s_c.a[1].y = 0;
    s_c.a[P].x = 400;                 /* far away: the punk walks toward x=400 */
    for (int i = 0; i < 40; i++) step();
    float px = s_c.a[1].x;
    s_c.a[P].x = px - 20;             /* teleport right behind the punk */
    int first = -1;
    for (int i = 0; i < 90; i++) {
        step();
        if (first < 0 && attacking(1)) first = i;
    }
    EXPECT(first >= 20);              /* reaction time of the Street Punk: 20 frames */
    EXPECT(first >= 0 && first <= 75); /* then turn, walk back about 50 E, next decision */
}

TEST(punk_chains_its_two_hit_combo) {
    setup(1, 22);
    int l2 = 0;
    for (int f = 0; f < 200; f++) { step(); l2 |= s_c.a[1].act == ACT_LIGHT2; }
    EXPECT(l2);
}

TEST(staggered_punk_gives_its_token_back) {
    setup(1, 22);
    int f = 0;
    while (f++ < 200 && !s_ai.b[1].token) step();
    EXPECT(s_ai.b[1].token);
    s_c.a[1].poise = 1;               /* its knife is still in startup (16 frames) */
    /* player light hits for 8 poise: stagger */
    memset(s_in, 0, sizeof(s_in));
    ai_step(&s_ai, &s_c, s_in);
    s_in[P].pressed = s_in[P].held = IN_LIGHT;
    combat_step(&s_c, s_in);
    for (int i = 0; i < 8; i++) step();
    EXPECT_EQ(s_c.a[1].act, ACT_STAGGER);
    EXPECT_EQ(s_ai.b[1].token, 0);
}

TEST(only_the_player_can_finish) {
    setup(1, 22);
    s_ai.b[1].kind = AI_NONE;         /* scripted punk */
    s_c.a[P].act = ACT_STAGGER;
    s_c.a[P].act_len = 60 * FX_ONE;
    s_c.a[P].hp = 30;
    s_c.a[P].hp_max = 100;
    s_c.a[1].x = 20; s_c.a[1].y = 0; s_c.a[1].face_x = -1; s_c.a[1].face_y = 0;
    memset(s_in, 0, sizeof(s_in));
    s_in[1].pressed = s_in[1].held = IN_LIGHT;
    combat_step(&s_c, s_in);
    EXPECT(s_c.a[1].act != ACT_FINISHER);
    EXPECT_EQ(combat_count(&s_c, EV_FINISHER), 0);
}

TEST(ai_fight_is_deterministic) {
    uint32_t h[2];
    for (int run = 0; run < 2; run++) {
        setup(4, 80);
        for (int f = 0; f < 1200; f++) step();
        h[run] = combat_hash(&s_c);
    }
    EXPECT_EQ(h[0], h[1]);
}

TEST(punk_in_reach_waits_its_reaction_time_before_the_first_attack) {
    setup(1, 22);                     /* already in reach from frame 0 */
    int first = -1;
    for (int i = 0; i < 60 && first < 0; i++) { step(); if (attacking(1)) first = i; }
    EXPECT(first >= 20);
    EXPECT(first >= 0 && first <= 31); /* reaction 20 + at most one decision interval */
}
