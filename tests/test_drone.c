/* Guard drone (COMBAT_SPEC 11; proposals V16-V19): hovers, single shot every 90 frames, no poise,
 * melee only reaches it while it flies low after its shot, two parried bullets stagger it. */
#include <math.h>
#include <string.h>
#include "test.h"
#include "combat/combat.h"
#include "combat/ai.h"
#include "game/game.h"

static Combat c;
static Intent in[CB_MAX_ACTORS];
enum { P = 0, D = 1 };

static void make_drone(Combat *cb, int i) {
    combat_give_gun(cb, i, &g_drone_gun);
    cb->a[i].hover = 1;
    cb->a[i].parry_stagger = 2;
}
static void duel(float dx) {
    combat_tuning_reset();
    combat_init(&c);
    combat_add(&c, &g_katana, 0, 100, 60, 0, 0);
    c.a[P].is_player = 1;
    combat_add(&c, &g_punk_knife, 1, 30, 0, dx, 0);
    c.a[D].face_x = -1;
    make_drone(&c, D);
    memset(in, 0, sizeof(in));
}
static void press(int i, unsigned bits) { in[i].pressed |= (uint16_t)bits; in[i].held |= (uint16_t)bits; }
static void step(void) {
    combat_step(&c, in);
    for (int i = 0; i < CB_MAX_ACTORS; i++) in[i].pressed = 0, in[i].held = 0;
}

TEST(drone_gun_values) {
    const GunDef *g = &g_drone_gun;
    EXPECT_EQ(g->aim, 30);
    EXPECT(g->burst <= 1);
    EXPECT_EQ(g->startup, 3);
    EXPECT_EQ(g->recovery, 20);
    EXPECT_EQ(g->damage, 6);
    EXPECT_EQ(g->crit_pct, 0);
    EXPECT(g->speed == 5.0f && g->range == 300.0f);
    EXPECT_EQ(combat_gun_frames(g), 53);
    EXPECT_EQ(combat_gun_frames(&g_jackal_pistol), 73);
    EXPECT_EQ(combat_gun_frames(&g_pistol), 13);
}

TEST(drone_melee_passes_under_it_while_high) {
    duel(20);
    EXPECT(combat_flies_high(&c.a[D]));
    press(P, IN_LIGHT);
    for (int s = 0; s < 30; s++) step();
    EXPECT_EQ(combat_count(&c, EV_HIT), 0);
    EXPECT_EQ(c.a[D].hp, 30);
}

TEST(drone_flies_low_for_45_frames_after_its_shot) {
    duel(20);
    press(D, IN_SHOOT);
    for (int s = 1; s <= 33; s++) step();
    EXPECT(!combat_flies_high(&c.a[D]));         /* V63 (B20): low during its whole shot, laser included */
    step();                                      /* step 34: the shot leaves */
    EXPECT_EQ(combat_count(&c, EV_SHOT), 1);
    EXPECT(!combat_flies_high(&c.a[D]));
    for (int s = 0; s < 43; s++) step();
    EXPECT(!combat_flies_high(&c.a[D]));
    step(); step();
    EXPECT(combat_flies_high(&c.a[D]));
}

TEST(drone_melee_hits_it_low) {
    duel(20);
    press(D, IN_SHOOT);
    for (int s = 1; s <= 40; s++) step();
    int hp0 = c.a[D].hp, hits0 = combat_count(&c, EV_HIT);
    press(P, IN_LIGHT);
    for (int s = 0; s < 20; s++) step();
    EXPECT(combat_count(&c, EV_HIT) > hits0);
    EXPECT(c.a[D].hp < hp0);
}

TEST(drone_bullets_hit_it_high) {
    duel(100);
    static GunDef plain;
    plain = g_pistol; plain.crit_pct = 0;
    combat_give_gun(&c, P, &plain);
    press(P, IN_SHOOT);
    for (int s = 0; s < 30; s++) step();
    EXPECT(combat_flies_high(&c.a[D]));
    EXPECT_EQ(combat_count(&c, EV_HIT), 1);
    EXPECT_EQ(c.a[D].hp, 24);
}

/* no poise: nothing staggers or interrupts it, however hard */
TEST(drone_has_no_poise) {
    static GunDef heavy;
    heavy = g_pistol; heavy.crit_pct = 0; heavy.poise = 40; heavy.damage = 1;
    duel(60);
    combat_give_gun(&c, P, &heavy);
    press(D, IN_SHOOT);
    for (int s = 1; s <= 40; s++) { if (s % 13 == 1) press(P, IN_SHOOT); step(); }
    EXPECT(combat_count(&c, EV_HIT) >= 2);
    EXPECT_EQ(combat_count(&c, EV_STAGGER), 0);
    EXPECT_EQ(combat_count(&c, EV_INTERRUPT), 0);
    EXPECT(c.a[D].ammo < g_drone_gun.mag);     /* its aim was not broken: it fired */
}

/* the step its bullet reaches an unguarded player, for a shot pressed on step `at` */
static int impact_after(int at) {
    duel(100);
    for (int s = 1; s < 200; s++) {
        if (s == at) press(D, IN_SHOOT);
        int h = combat_count(&c, EV_HIT);
        step();
        if (combat_count(&c, EV_HIT) > h) return s;
    }
    return -1;
}
/* drone shoots on steps 1 and 61; the player guards so that each bullet meets guard frame 3 */
static void two_shots_parried(int parry_second) {
    int h1 = impact_after(1), h2 = impact_after(61);
    duel(100);
    for (int s = 1; s < 200; s++) {
        if (s == 1 || s == 61) press(D, IN_SHOOT);
        if (s == h1 - 2 || (parry_second && s == h2 - 2)) press(P, IN_GUARD);
        else if ((s > h1 - 2 && s < h1 + 3) || (parry_second && s > h2 - 2 && s < h2 + 3)) in[P].held = IN_GUARD;
        step();
    }
}

TEST(drone_one_parry_does_not_stagger) {
    two_shots_parried(0);
    EXPECT_EQ(combat_count(&c, EV_PERFECT_PARRY), 1);
    EXPECT_EQ(combat_count(&c, EV_STAGGER), 0);
    EXPECT_EQ(c.a[D].parry_count, 1);
}

TEST(drone_two_parries_stagger_it_low) {
    int h2 = impact_after(61);
    two_shots_parried(1);
    EXPECT_EQ(combat_count(&c, EV_PERFECT_PARRY), 2);
    EXPECT_EQ(combat_count(&c, EV_STAGGER), 1);
    EXPECT_EQ(c.a[D].parry_count, 0);           /* counts again from zero */
    /* replay to the moment after the second parry: staggered and low */
    int h1 = impact_after(1);
    duel(100);
    for (int s = 1; s <= h2 + 2; s++) {
        if (s == 1 || s == 61) press(D, IN_SHOOT);
        if (s == h1 - 2 || s == h2 - 2) press(P, IN_GUARD);
        else if ((s > h1 - 2 && s < h1 + 3) || (s > h2 - 2)) in[P].held = IN_GUARD;
        step();
    }
    EXPECT_EQ(c.a[D].act, ACT_STAGGER);
    EXPECT(!combat_flies_high(&c.a[D]));
    c.a[D].low_left = 0;                         /* staggered alone keeps it low */
    EXPECT(!combat_flies_high(&c.a[D]));
}

/* even a hard blade in its laser phase neither interrupts nor staggers it */
TEST(drone_melee_never_interrupts_its_laser) {
    static Moveset quick;
    quick = g_katana;
    quick.act[ACT_LIGHT1].startup = 1;
    quick.act[ACT_LIGHT1].poise = 40;
    duel(20);
    c.a[P].moves = &quick;
    press(D, IN_SHOOT);
    for (int s = 1; s <= 40; s++) {
        c.a[D].low_left = 60 * FX_ONE;           /* held low by hand, so the blade reaches it */
        if (s == 10) press(P, IN_LIGHT);
        step();
    }
    EXPECT(combat_count(&c, EV_HIT) >= 1);
    EXPECT_EQ(combat_count(&c, EV_INTERRUPT), 0);
    EXPECT_EQ(combat_count(&c, EV_STAGGER), 0);
    EXPECT(c.a[D].ammo < g_drone_gun.mag);
}

TEST(drone_fights_are_deterministic) {
    uint32_t h[2];
    for (int r = 0; r < 2; r++) {
        duel(60);
        for (int s = 0; s < 300; s++) { if (s % 60 == 0) press(D, IN_SHOOT); if (s % 7 == 0) press(P, IN_LIGHT); step(); }
        h[r] = combat_hash(&c);
    }
    EXPECT_EQ(h[0], h[1]);
}

/* ------------------------------------------------------------ AI */
static Combat s_c;
static Ai s_ai;
static Intent s_in[CB_MAX_ACTORS];

static void field(int drones, int guns, float r) {
    combat_tuning_reset();
    combat_init(&s_c);
    combat_add(&s_c, &g_katana, 0, 100000, 100000, 0, 0);
    s_c.a[P].is_player = 1;
    ai_init(&s_ai, P);
    int n = drones + guns;
    for (int i = 0; i < n; i++) {
        float a = 6.2831853f * (float)i / (float)n;
        int drone = i < drones;
        int e = combat_add(&s_c, &g_punk_knife, 1, 30, drone ? 0 : 25, r * cosf(a), r * sinf(a));
        if (drone) make_drone(&s_c, e); else combat_give_gun(&s_c, e, &g_jackal_pistol);
        ai_add(&s_ai, e, drone ? AI_DRONE : AI_GUNSLINGER, 99u + (uint32_t)i);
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

TEST(drone_fires_every_90_frames) {
    field(1, 0, 150);
    int at[6], n = 0;
    for (int s = 0; s < 500 && n < 6; s++) {
        int k = combat_count(&s_c, EV_SHOT);
        tick();
        if (combat_count(&s_c, EV_SHOT) > k) at[n++] = s;
    }
    EXPECT(n >= 4);
    for (int k = 1; k < n; k++) EXPECT_EQ(at[k] - at[k - 1], 90);
}

TEST(drone_never_dashes_or_stabs) {
    field(1, 0, 30);
    int bad = 0;
    for (int s = 0; s < 900; s++) {
        tick();
        ActionId a = s_c.a[1].act;
        bad |= a == ACT_DASH || (a >= ACT_LIGHT1 && a <= ACT_DASH_ATTACK);
    }
    EXPECT(!bad);
}

TEST(drone_keeps_its_distance) {
    field(1, 0, 70);
    for (int s = 0; s < 300; s++) tick();
    EXPECT(dist(1) >= 110.0f);
}

TEST(drone_shares_the_two_gun_tokens) {
    field(2, 2, 150);
    int worst = 0, drone_shots = 0;
    for (int s = 0; s < 1500; s++) {
        tick();
        int n = 0;
        for (int i = 1; i <= 4; i++) n += s_c.a[i].act == ACT_SHOOT;
        if (n > worst) worst = n;
        for (int k = 0; k < s_c.nev; k++) drone_shots += s_c.ev[k].type == EV_SHOT && s_c.ev[k].src <= 2;
    }
    EXPECT(worst <= AI_GUN_TOKENS);
    EXPECT(drone_shots >= 4);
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

/* B20, R73: from wave 4 one drone per wave (was: two from wave 5), always with others */
TEST(drone_waves_from_4_one_from_5_two) {
    game_init(&s_g);
    clear_wave(); clear_wave();
    EXPECT_EQ(s_g.wave, 3);
    EXPECT_EQ(count_kind(AI_DRONE), 0);
    clear_wave();
    EXPECT_EQ(count_kind(AI_DRONE), 1);
    EXPECT_EQ(count_kind(AI_GUNSLINGER), 2);
    EXPECT_EQ(count_kind(AI_STREET_PUNK), 3);
    clear_wave();
    EXPECT_EQ(count_kind(AI_DRONE), 1);
    EXPECT_EQ(count_kind(AI_GUNSLINGER), 2);
    EXPECT_EQ(count_kind(AI_STREET_PUNK), 3);
    for (int w = 0; w < 6; w++) clear_wave();
    EXPECT_EQ(count_kind(AI_DRONE), 1);
    EXPECT_EQ(game_enemies_alive(&s_g), WAVE_MAX);
}

TEST(drone_spawns_with_30_hp_no_poise_hovering) {
    game_init(&s_g);
    for (int w = 0; w < 3; w++) clear_wave();
    int found = 0;
    for (int i = 0; i < s_g.cb.n; i++) {
        const Actor *a = &s_g.cb.a[i];
        if (!a->alive || s_g.ai.b[i].kind != AI_DRONE) continue;
        found = 1;
        EXPECT_EQ(a->hp, 30);
        EXPECT_EQ(a->poise_max, 0);
        EXPECT(a->hover);
        EXPECT_EQ(a->parry_stagger, 2);
        EXPECT(a->gun == &g_drone_gun);
    }
    EXPECT(found);
}
