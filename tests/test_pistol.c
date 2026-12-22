/* Pistol and projectiles (COMBAT_SPEC 4.4, 4.3 projectiles, 5.4, 8.1 world time, test 11). */
#include <math.h>
#include <string.h>
#include "test.h"
#include "combat/combat.h"

static Combat c;
static Intent in[CB_MAX_ACTORS];
static GunDef gun;          /* pistol without crits: exact numbers */
static Moveset still;       /* katana whose dash does not move */
enum { P = 0, E = 1 };

static void setup(float ex, float ey) {
    combat_tuning_reset();
    combat_init(&c);
    combat_add(&c, &g_katana, 0, 100, 60, 0, 0);
    c.a[P].is_player = 1;
    combat_add(&c, &g_punk_knife, 1, 40, 30, ex, ey);
    c.a[E].face_x = -1;
    gun = g_pistol; gun.crit_pct = 0;
    combat_give_gun(&c, P, &gun);
    memset(in, 0, sizeof(in));
}
static void press(int i, unsigned bits) { in[i].pressed |= (uint16_t)bits; in[i].held |= (uint16_t)bits; }
static void step(void) {
    combat_step(&c, in);
    for (int i = 0; i < CB_MAX_ACTORS; i++) in[i].pressed = 0, in[i].held = 0;
}
static int first_proj(void) { for (int k = 0; k < CB_MAX_PROJ; k++) if (c.p[k].alive) return k; return -1; }

TEST(pistol_values_are_the_spec) {
    EXPECT_EQ(g_pistol.startup, 3);
    EXPECT_EQ(g_pistol.recovery, 10);
    EXPECT_EQ(g_pistol.damage, 6);
    EXPECT_EQ(g_pistol.poise, 4);
    EXPECT_EQ(g_pistol.crit_pct, 10);
    EXPECT(g_pistol.speed == 7.0f && g_pistol.range == 260.0f && g_pistol.radius == 3.0f);
    EXPECT_EQ(g_pistol.mag, 12);
    EXPECT_EQ(g_pistol.reload, 45);
    EXPECT_EQ(g_pistol.idle_reload, 90);
    EXPECT(g_pistol.assist == 15.0f);
    EXPECT_EQ(g_pistol.weave, 24);
    EXPECT(g_pistol.knock == 2.0f);
}

TEST(pistol_shot_leaves_on_frame_4_and_flies_7_per_frame) {
    setup(1000, 0);
    press(P, IN_SHOOT);
    for (int s = 1; s <= 3; s++) { step(); EXPECT_EQ(combat_projectiles(&c), 0); }
    EXPECT_EQ(c.a[P].act, ACT_SHOOT);
    step();
    EXPECT_EQ(combat_projectiles(&c), 1);
    EXPECT_EQ(combat_count(&c, EV_SHOT), 1);
    EXPECT_EQ(c.a[P].ammo, 11);
    int k = first_proj();
    float x0 = c.p[k].x;
    step();
    EXPECT(fabsf(c.p[k].x - x0 - 7.0f) < 0.001f);
    EXPECT(fabsf(c.p[k].y) < 0.001f);
}

TEST(pistol_next_shot_after_13_frames) {
    setup(1000, 0);
    for (int s = 0; s < 40; s++) { press(P, IN_SHOOT); step(); }
    EXPECT_EQ(combat_count(&c, EV_SHOT), 3);      /* frames 4, 17, 30 */
}

TEST(pistol_hit_does_6_damage_4_poise_2_knock) {
    setup(60, 0);
    press(P, IN_SHOOT);
    int hit_step = -1;
    for (int s = 1; s <= 20 && hit_step < 0; s++) {
        step();
        if (combat_count(&c, EV_HIT)) hit_step = s;
    }
    EXPECT(hit_step > 4);
    EXPECT_EQ(c.a[E].hp, 34);
    EXPECT_EQ(c.a[E].poise, 26 * FX_ONE);
    EXPECT(fabsf(c.a[E].x - 62.0f) < 0.01f);
    EXPECT_EQ(c.a[P].hitstop, 0);                  /* 5.4: hitstop on the target only */
    EXPECT_EQ(c.ev[0].src, P);
    EXPECT_EQ(combat_projectiles(&c), 0);
}

TEST(pistol_range_is_260) {
    setup(300, 0);
    press(P, IN_SHOOT);
    for (int s = 0; s < 80; s++) step();
    EXPECT_EQ(combat_count(&c, EV_HIT), 0);
    EXPECT_EQ(c.a[E].hp, 40);
    EXPECT_EQ(combat_projectiles(&c), 0);
    setup(255, 0);                                 /* inside: hit */
    press(P, IN_SHOOT);
    for (int s = 0; s < 80; s++) step();
    EXPECT_EQ(combat_count(&c, EV_HIT), 1);
}

TEST(pistol_magazine_12_then_reload_45) {
    setup(5000, 0);
    for (int s = 0; s < 190; s++) { press(P, IN_SHOOT); step(); }   /* 12th shot on step 147 */
    EXPECT_EQ(combat_count(&c, EV_SHOT), 12);
    EXPECT_EQ(combat_count(&c, EV_RELOAD), 1);
    EXPECT_EQ(c.a[P].ammo, 0);                     /* steps 147..190: 44 reload frames */
    press(P, IN_SHOOT); step();
    EXPECT_EQ(c.a[P].ammo, 12);                    /* the 45th */
    EXPECT_EQ(combat_count(&c, EV_SHOT), 12);
    for (int s = 0; s < 9; s++) { press(P, IN_SHOOT); step(); }    /* starts on 192, leaves on 195 */
    EXPECT_EQ(combat_count(&c, EV_SHOT), 13);
    EXPECT_EQ(c.a[P].ammo, 11);
}

TEST(pistol_reloads_after_90_frames_without_a_shot) {
    setup(5000, 0);
    for (int s = 0; s < 30; s++) { press(P, IN_SHOOT); step(); }   /* shots on frames 4, 17, 30 */
    EXPECT_EQ(c.a[P].ammo, 9);
    for (int s = 0; s < 85; s++) step();
    EXPECT_EQ(c.a[P].ammo, 9);
    EXPECT_EQ(combat_count(&c, EV_RELOAD), 0);
    for (int s = 0; s < 55; s++) step();
    EXPECT_EQ(combat_count(&c, EV_RELOAD), 1);
    EXPECT_EQ(c.a[P].ammo, 12);
}

TEST(pistol_aims_at_the_lock_target) {
    setup(60, 40);
    combat_lock(&c, P);
    EXPECT_EQ(c.a[P].lock, E);
    press(P, IN_SHOOT);
    for (int s = 0; s < 30; s++) step();
    EXPECT_EQ(combat_count(&c, EV_HIT), 1);
}

TEST(pistol_aim_help_is_15_degrees) {
    setup(80, 14);                                 /* about 10 degrees off: helped */
    press(P, IN_SHOOT);
    for (int s = 0; s < 30; s++) step();
    EXPECT_EQ(combat_count(&c, EV_HIT), 1);
    setup(80, 46);                                 /* about 30 degrees off: straight on */
    press(P, IN_SHOOT);
    for (int s = 0; s < 5; s++) step();
    int k = first_proj();
    EXPECT(k >= 0 && fabsf(c.p[k].dy) < 0.001f);
    for (int s = 0; s < 40; s++) step();
    EXPECT_EQ(combat_count(&c, EV_HIT), 0);
}

/* the enemy shoots at the player; returns the step its projectile hits an unguarded player */
static void enemy_gun(void) { combat_give_gun(&c, E, &gun); }
static int impact_step(void) {
    setup(100, 0); enemy_gun();
    press(E, IN_SHOOT);
    for (int s = 1; s < 40; s++) { step(); if (combat_count(&c, EV_HIT)) return s; }
    return -1;
}
static void enemy_shot_with(int at, unsigned bits, int hold) {
    setup(100, 0); enemy_gun();
    press(E, IN_SHOOT);
    for (int s = 1; s < 40; s++) {
        if (s == at) press(P, bits);
        else if (hold && s > at) in[P].held = (uint16_t)bits;
        step();
    }
}

TEST(pistol_projectile_parry_perfect_parry_block) {
    int H = impact_step();
    EXPECT(H > 4);
    EXPECT_EQ(c.a[P].hp, 94);
    int od0 = c.a[P].od;
    enemy_shot_with(H - 2, IN_GUARD, 1);           /* guard frame 3 at impact */
    EXPECT_EQ(combat_count(&c, EV_PERFECT_PARRY), 1);
    EXPECT_EQ(c.a[P].hp, 100);
    EXPECT_EQ(combat_projectiles(&c), 0);
    EXPECT(c.a[P].od > od0 + 19 * FX_ONE);
    enemy_shot_with(H - 6, IN_GUARD, 1);           /* frame 7: parry */
    EXPECT_EQ(combat_count(&c, EV_PARRY), 1);
    EXPECT_EQ(c.a[P].hp, 100);
    EXPECT(H > 14);
    enemy_shot_with(H - 13, IN_GUARD, 1);          /* frame 14: block, 20 % chip of 6 */
    EXPECT_EQ(combat_count(&c, EV_BLOCK), 1);
    EXPECT_EQ(c.a[P].hp, 99);
    EXPECT_EQ(combat_projectiles(&c), 0);
}

TEST(pistol_projectile_from_behind_is_not_parried) {
    int H = impact_step();
    setup(100, 0); enemy_gun();
    c.a[P].face_x = -1;                            /* back to the shooter */
    press(E, IN_SHOOT);
    for (int s = 1; s < 40; s++) { if (s == H - 2) press(P, IN_GUARD); else if (s > H - 2) in[P].held = IN_GUARD; step(); }
    EXPECT_EQ(combat_count(&c, EV_PERFECT_PARRY) + combat_count(&c, EV_PARRY), 0);
    EXPECT_EQ(c.a[P].hp, 94);
}

TEST(pistol_dash_goes_through_the_projectile) {
    int H = impact_step();
    still = g_katana;
    still.act[ACT_DASH].step = 0;
    setup(100, 0); enemy_gun();
    c.a[P].moves = &still;
    press(E, IN_SHOOT);
    int alive_after = 0;
    for (int s = 1; s < 40; s++) {
        if (s == H - 3) press(P, IN_DASH);         /* dash frame 4 at impact */
        step();
        if (s == H) alive_after = combat_projectiles(&c);
    }
    EXPECT_EQ(combat_count(&c, EV_PERFECT_DODGE), 1);
    EXPECT_EQ(c.a[P].hp, 100);
    EXPECT_EQ(alive_after, 1);                     /* it flies on */
}

TEST(pistol_weaving_light_shot_light_is_light2) {
    setup(1000, 0);
    press(P, IN_LIGHT); step();                    /* light 1: recovery from frame 9 */
    for (int s = 2; s < 9; s++) step();
    press(P, IN_SHOOT); step();                    /* step 9: recovery frame 1 */
    EXPECT_EQ(c.a[P].act, ACT_SHOOT);
    for (int s = 10; s < 25; s++) step();
    EXPECT_EQ(c.a[P].act, ACT_IDLE);
    press(P, IN_LIGHT); step();
    EXPECT_EQ(c.a[P].act, ACT_LIGHT2);
}

TEST(pistol_weave_ends_24_frames_after_the_shot) {
    setup(1000, 0);
    press(P, IN_LIGHT); step();
    for (int s = 2; s < 9; s++) step();
    press(P, IN_SHOOT); step();
    for (int s = 10; s < 50; s++) step();          /* shot ends after step 21, + 24 */
    press(P, IN_LIGHT); step();
    EXPECT_EQ(c.a[P].act, ACT_LIGHT1);
    setup(1000, 0);                                /* without a shot the chain is gone too */
    press(P, IN_LIGHT); step();
    for (int s = 2; s < 30; s++) step();
    press(P, IN_LIGHT); step();
    EXPECT_EQ(c.a[P].act, ACT_LIGHT1);
}

TEST(pistol_light_wins_over_shoot_and_no_shot_in_startup) {
    setup(1000, 0);
    press(P, IN_LIGHT | IN_SHOOT); step();
    EXPECT_EQ(c.a[P].act, ACT_LIGHT1);
    step(); step();
    EXPECT_EQ(c.a[P].act, ACT_LIGHT1);             /* startup is a commitment */
}

TEST(pistol_enemy_bullets_fly_in_world_time) {
    setup(200, 0); enemy_gun();
    c.a[P].od = 100 * FX_ONE;
    press(P, IN_OVERDRIVE);
    press(E, IN_SHOOT);
    int k = -1;
    for (int s = 0; s < 40 && k < 0; s++) { step(); k = first_proj(); }
    EXPECT(k >= 0);
    EXPECT(c.a[P].od_active);
    float x0 = c.p[k].x;
    step();
    EXPECT(fabsf(x0 - c.p[k].x - 1.75f) < 0.001f);
}

TEST(pistol_nothing_without_a_gun) {
    setup(100, 0);
    press(E, IN_SHOOT); step();
    EXPECT_EQ(c.a[E].act, ACT_IDLE);
    for (int s = 0; s < 10; s++) step();
    EXPECT_EQ(combat_count(&c, EV_SHOT), 0);
}

TEST(pistol_shot_startup_is_interrupted_like_melee) {
    static Moveset quick;
    quick = g_katana;
    quick.act[ACT_LIGHT1].startup = 1;
    quick.act[ACT_LIGHT1].poise = 20;
    setup(20, 0); enemy_gun();
    c.a[P].moves = &quick;
    press(E, IN_SHOOT);
    press(P, IN_LIGHT);
    step(); step();
    EXPECT_EQ(combat_count(&c, EV_INTERRUPT), 1);
    for (int s = 0; s < 10; s++) step();
    EXPECT_EQ(combat_count(&c, EV_SHOT), 0);
}

TEST(pistol_crits_about_one_in_ten_for_9) {
    setup(40, 0);
    combat_give_gun(&c, P, &g_pistol);
    c.a[E].hp = c.a[E].hp_max = 1000000;
    c.a[E].poise = c.a[E].poise_max = 1000000 * FX_ONE;
    int hits = 0, crits = 0, other = 0;
    for (int s = 0; s < 6000 && hits < 200; s++) {
        press(P, IN_SHOOT);
        c.a[E].x = 40; c.a[E].y = 0;               /* knockback would push it out of range */
        step();
        for (int k = 0; k < c.nev; k++) if (c.ev[k].type == EV_HIT) {
            hits++;
            if (c.ev[k].amount == 9) crits++; else if (c.ev[k].amount != 6) other++;
        }
    }
    EXPECT_EQ(hits, 200);
    EXPECT(crits >= 10 && crits <= 30);
    EXPECT_EQ(other, 0);
}

TEST(pistol_fights_are_deterministic) {
    uint32_t h[2];
    for (int r = 0; r < 2; r++) {
        setup(70, 10);
        combat_give_gun(&c, P, &g_pistol);
        enemy_gun();
        for (int s = 0; s < 300; s++) { press(P, IN_SHOOT); if (s % 3 == 0) press(E, IN_SHOOT); step(); }
        h[r] = combat_hash(&c);
    }
    EXPECT_EQ(h[0], h[1]);
    EXPECT(combat_count(&c, EV_SHOT) > 10);
}
