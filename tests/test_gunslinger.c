/* Gunslinger (COMBAT_SPEC 11, 9 laser line, 10 tokens and distance; proposals V12-V15). */
#include <math.h>
#include <string.h>
#include "test.h"
#include "combat/combat.h"
#include "combat/ai.h"
#include "game/game.h"
#include "audio/synth.h"

/* ------------------------------------------------------------ core: aim phase and burst */
static Combat c;
static Intent in[CB_MAX_ACTORS];
enum { P = 0, E = 1 };

static void duel(float ex) {
    combat_tuning_reset();
    combat_init(&c);
    combat_add(&c, &g_katana, 0, 100, 60, 0, 0);
    c.a[P].is_player = 1;
    combat_add(&c, &g_punk_knife, 1, 35, 25, ex, 0);
    c.a[E].face_x = -1;
    combat_give_gun(&c, E, &g_jackal_pistol);
    memset(in, 0, sizeof(in));
}
static void press(int i, unsigned bits) { in[i].pressed |= (uint16_t)bits; in[i].held |= (uint16_t)bits; }
static void step(void) {
    combat_step(&c, in);
    for (int i = 0; i < CB_MAX_ACTORS; i++) in[i].pressed = 0, in[i].held = 0;
}
static int newest_proj(void) {
    int best = -1;
    for (int k = 0; k < CB_MAX_PROJ; k++) if (c.p[k].alive && (best < 0 || c.p[k].left > c.p[best].left)) best = k;
    return best;
}

TEST(gunslinger_pistol_values) {
    const GunDef *g = &g_jackal_pistol;
    EXPECT_EQ(g->aim, 30);              /* spec 9: laser line 30 frames */
    EXPECT_EQ(g->burst, 3);             /* spec 11: 3-shot burst */
    EXPECT_EQ(g->gap, 8);
    EXPECT_EQ(g->startup, 3);
    EXPECT_EQ(g->recovery, 24);
    EXPECT_EQ(g->damage, 5);
    EXPECT_EQ(g->crit_pct, 0);
    EXPECT(g->speed == 5.0f && g->range == 300.0f);
    EXPECT_EQ(g->mag, 3);
    EXPECT_EQ(g->reload, 60);
    EXPECT(g->assist >= 180.0f);
    EXPECT_EQ(g_pistol.aim, 0);         /* the player's pistol keeps its frame data */
    EXPECT(g_pistol.burst <= 1);
}

TEST(gunslinger_aims_30_frames_then_fires_three) {
    duel(150);
    press(E, IN_SHOOT);
    int at[4] = { 0 }, n = 0;
    for (int s = 1; s <= 60; s++) {
        int before = combat_count(&c, EV_SHOT);
        step();
        if (s == 1) EXPECT_EQ(c.a[E].act, ACT_SHOOT);
        if (combat_count(&c, EV_SHOT) > before && n < 4) at[n++] = s;
    }
    EXPECT_EQ(n, 3);
    EXPECT_EQ(at[0], 34);               /* aim 30 + startup 3, leaves on the next frame */
    EXPECT_EQ(at[1], 42);
    EXPECT_EQ(at[2], 50);
    EXPECT_EQ(c.a[E].ammo, 0);
    EXPECT(c.a[E].reload > 0);
}

TEST(gunslinger_burst_is_73_frames_long) {
    duel(150);
    press(E, IN_SHOOT);
    for (int s = 0; s < 72; s++) step();
    EXPECT_EQ(c.a[E].act, ACT_SHOOT);
    step(); step();
    EXPECT_EQ(c.a[E].act, ACT_IDLE);
}

TEST(gunslinger_aim_phase_is_startup) {
    duel(150);
    press(E, IN_SHOOT);
    for (int s = 0; s < 20; s++) step();
    EXPECT_EQ(combat_phase(&c.a[E]), 0);
    EXPECT(combat_aiming(&c.a[E]));
    EXPECT(!combat_aim_locked(&c.a[E]));
    for (int s = 0; s < 5; s++) step();
    EXPECT(combat_aiming(&c.a[E]));
    EXPECT(combat_aim_locked(&c.a[E]));   /* V12: the last 10 aim frames are frozen */
    for (int s = 0; s < 10; s++) step();
    EXPECT(!combat_aiming(&c.a[E]));
}

TEST(gunslinger_laser_follows_the_player_for_20_frames) {
    duel(150);
    press(E, IN_SHOOT);
    for (int s = 1; s <= 34; s++) { if (s == 10) c.a[P].y = 40; step(); }
    int k = newest_proj();
    EXPECT(k >= 0 && c.p[k].dy > 0.2f);
    for (int s = 0; s < 40; s++) step();
    EXPECT(combat_count(&c, EV_HIT) >= 1);
}

TEST(gunslinger_frozen_laser_misses_a_late_sidestep) {
    duel(150);
    press(E, IN_SHOOT);
    for (int s = 1; s <= 34; s++) { if (s == 25) c.a[P].y = 40; step(); }
    int k = newest_proj();
    EXPECT(k >= 0 && fabsf(c.p[k].dy) < 0.01f);
    for (int s = 0; s < 60; s++) step();
    EXPECT_EQ(combat_count(&c, EV_HIT), 0);   /* all three go where the laser froze */
}

TEST(gunslinger_burst_hits_for_5_each) {
    duel(150);
    press(E, IN_SHOOT);
    for (int s = 0; s < 120; s++) step();
    EXPECT_EQ(combat_count(&c, EV_HIT), 3);
    EXPECT_EQ(c.a[P].hp, 85);
}

TEST(gunslinger_aim_is_interrupted_by_a_heavy_hit) {
    static Moveset quick;
    quick = g_katana;
    quick.act[ACT_LIGHT1].startup = 1;
    quick.act[ACT_LIGHT1].poise = 20;
    duel(20);
    c.a[P].moves = &quick;
    press(E, IN_SHOOT);
    for (int s = 1; s <= 40; s++) { if (s == 14) press(P, IN_LIGHT); step(); }
    EXPECT_EQ(combat_count(&c, EV_INTERRUPT), 1);
    EXPECT_EQ(combat_count(&c, EV_SHOT), 0);
}

TEST(gunslinger_laser_runs_in_its_own_time) {
    duel(150);
    c.a[P].od = 100 * FX_ONE;
    press(P, IN_OVERDRIVE);
    press(E, IN_SHOOT);
    int first = -1;
    for (int s = 1; s <= 200 && first < 0; s++) { step(); if (combat_count(&c, EV_SHOT)) first = s; }
    EXPECT(c.a[P].od_active);
    EXPECT(first > 120);                /* 34 own frames at x0.25 */
}

/* ------------------------------------------------------------ AI */
static Combat s_c;
static Ai s_ai;
static Intent s_in[CB_MAX_ACTORS];

static void field(int n, float r) {
    combat_tuning_reset();
    combat_init(&s_c);
    combat_add(&s_c, &g_katana, 0, 100000, 100000, 0, 0);
    s_c.a[P].is_player = 1;
    ai_init(&s_ai, P);
    for (int i = 0; i < n; i++) {
        float a = 6.2831853f * (float)i / (float)n;
        int e = combat_add(&s_c, &g_punk_knife, 1, 35, 25, r * cosf(a), r * sinf(a));
        combat_give_gun(&s_c, e, &g_jackal_pistol);
        ai_add(&s_ai, e, AI_GUNSLINGER, 777u + (uint32_t)i);
    }
}
static void tick(void) {
    memset(s_in, 0, sizeof(s_in));
    ai_step(&s_ai, &s_c, s_in);
    combat_step(&s_c, s_in);
}
static float dist(int i) {
    float dx = s_c.a[i].x - s_c.a[P].x, dy = s_c.a[i].y - s_c.a[P].y;
    return sqrtf(dx * dx + dy * dy);
}

TEST(gunslinger_backs_off_to_its_range) {
    field(1, 70);
    for (int s = 0; s < 300; s++) tick();
    EXPECT(dist(1) >= 110.0f);
}

TEST(gunslinger_closes_in_from_far) {
    field(1, 220);
    s_c.a[1].x = 400;
    for (int s = 0; s < 400; s++) tick();
    EXPECT(dist(1) <= 195.0f);
}

TEST(gunslinger_shoots_the_player) {
    field(1, 150);
    int hit = 0;
    for (int s = 0; s < 400; s++) {
        tick();
        for (int k = 0; k < s_c.nev; k++) hit |= s_c.ev[k].type == EV_HIT && s_c.ev[k].dst == P;
    }
    EXPECT(hit);
    EXPECT(combat_count(&s_c, EV_SHOT) >= 3);
}

TEST(gunslinger_never_uses_the_knife) {
    field(1, 30);
    int melee = 0;
    for (int s = 0; s < 900; s++) {
        tick();
        melee |= s_c.a[1].act >= ACT_LIGHT1 && s_c.a[1].act <= ACT_DASH_ATTACK;
    }
    EXPECT(!melee);
}

/* spec 10: at most 2 shoot at the same time */
TEST(gunslinger_at_most_two_shoot_at_once) {
    field(4, 150);
    int worst = 0;
    for (int s = 0; s < 1500; s++) {
        tick();
        int n = 0;
        for (int i = 1; i <= 4; i++) n += s_c.a[i].act == ACT_SHOOT;
        if (n > worst) worst = n;
    }
    EXPECT(worst <= AI_GUN_TOKENS);
    EXPECT_EQ(AI_GUN_TOKENS, 2);
    EXPECT(combat_count(&s_c, EV_SHOT) >= 12);
}

/* spec 11: dash to the side when the player comes close */
TEST(gunslinger_dashes_sideways_from_melee) {
    field(1, 150);
    for (int s = 0; s < 5; s++) tick();
    s_c.a[1].x = 36; s_c.a[1].y = 0;           /* the player is suddenly in its face */
    float x0 = 0, y0 = 0;
    int dashed = 0, done = 0;
    for (int s = 0; s < 80 && !done; s++) {
        ActionId was = s_c.a[1].act;
        if (s_c.a[1].act != ACT_SHOOT && s_c.a[1].act != ACT_DASH) { x0 = s_c.a[1].x; y0 = s_c.a[1].y; }
        tick();
        if (s_c.a[1].act == ACT_DASH) dashed = 1;
        if (dashed && was == ACT_DASH && s_c.a[1].act != ACT_DASH) done = 1;
    }
    EXPECT(dashed);
    float mx = s_c.a[1].x - x0, my = s_c.a[1].y - y0, l = sqrtf(mx * mx + my * my);
    EXPECT(l > 10.0f);
    EXPECT(fabsf(mx) < 0.6f * l);               /* mostly across the line to the player (the y axis) */
}

TEST(gunslinger_staggered_gives_its_gun_token_back) {
    field(2, 150);
    int had = 0;
    for (int s = 0; s < 400 && !had; s++) { tick(); had = s_c.a[1].act == ACT_SHOOT && s_c.a[1].frame > 5; }
    EXPECT(had);
    EXPECT(ai_gun_tokens_in_use(&s_ai) >= 1);
    s_c.a[1].act = ACT_STAGGER; s_c.a[1].act_len = 60 * FX_ONE; s_c.a[1].t = 0;
    if (s_c.a[2].act == ACT_SHOOT) { s_c.a[2].act = ACT_STAGGER; s_c.a[2].act_len = 60 * FX_ONE; s_c.a[2].t = 0; }
    tick();
    EXPECT_EQ(ai_gun_tokens_in_use(&s_ai), 0);
}

/* ------------------------------------------------------------ game */
static Game s_g;
static void idle(int n) { for (int i = 0; i < n; i++) game_update(&s_g, 0, 0, 128, 128); }
static void clear_wave(void) {
    for (int i = 0; i < s_g.cb.n; i++)
        if (i != s_g.player && s_g.cb.a[i].alive) s_g.cb.a[i].hp = 0, s_g.cb.a[i].alive = 0;
    idle(WAVE_PAUSE + 2);
}
static int count_kind(AiKind k) {
    int n = 0;
    for (int i = 0; i < s_g.cb.n; i++) n += s_g.cb.a[i].alive && s_g.ai.b[i].kind == k;
    return n;
}

TEST(gunslinger_waves_1_none_2_one_3_two) {
    game_init(&s_g);
    EXPECT_EQ(count_kind(AI_GUNSLINGER), 0);
    EXPECT_EQ(count_kind(AI_STREET_PUNK), 3);
    clear_wave();
    EXPECT_EQ(s_g.wave, 2);
    EXPECT_EQ(count_kind(AI_GUNSLINGER), 1);
    EXPECT_EQ(count_kind(AI_STREET_PUNK), 3);
    clear_wave();
    EXPECT_EQ(count_kind(AI_GUNSLINGER), 2);
    EXPECT_EQ(count_kind(AI_STREET_PUNK), 3);
    for (int w = 0; w < 8; w++) clear_wave();
    EXPECT_EQ(count_kind(AI_GUNSLINGER), 2);
    EXPECT_EQ(game_enemies_alive(&s_g), WAVE_MAX);
}

TEST(gunslinger_has_35_hp_25_poise_and_its_gun) {
    game_init(&s_g);
    clear_wave();
    int found = 0;
    for (int i = 0; i < s_g.cb.n; i++) {
        const Actor *a = &s_g.cb.a[i];
        if (!a->alive || s_g.ai.b[i].kind != AI_GUNSLINGER) continue;
        found = 1;
        EXPECT_EQ(a->hp, 35);
        EXPECT_EQ(a->poise_max, 25 * FX_ONE);
        EXPECT(a->gun == &g_jackal_pistol);
        EXPECT_EQ(a->ammo, 3);
    }
    EXPECT(found);
    clear_wave();                                 /* a reused slot is a punk again: no gun */
    for (int i = 0; i < s_g.cb.n; i++)
        if (s_g.cb.a[i].alive && s_g.ai.b[i].kind == AI_STREET_PUNK) EXPECT(s_g.cb.a[i].gun == 0);
}

TEST(gunslinger_laser_has_a_sound) {
    combat_tuning_reset();
    game_init(&s_g);
    clear_wave();
    int heard = 0;
    for (int s = 0; s < 600 && !heard; s++) {
        idle(1);
        for (int k = 0; k < s_g.nsfx; k++) heard |= s_g.sfx[k] == SFX_LASER;
    }
    EXPECT(heard);
}

/* fleeing never runs into the arena wall: it slides along it toward open space */
TEST(gunslinger_does_not_get_pinned_at_the_wall) {
    field(1, 150);
    s_ai.bound = 230.0f;
    s_c.a[1].x = 215; s_c.a[1].y = 0;
    s_c.a[P].x = 160; s_c.a[P].y = 0;
    float worst = 0;
    for (int s = 0; s < 300; s++) {
        tick();
        float m = fabsf(s_c.a[1].x) > fabsf(s_c.a[1].y) ? fabsf(s_c.a[1].x) : fabsf(s_c.a[1].y);
        if (m > worst) worst = m;
    }
    EXPECT(worst <= 232.0f);
    EXPECT(dist(1) >= 100.0f);
}
