/* Build 16: every PlayerMods field and flag changes the shared combat core (COMBAT_SPEC 22,
 * proposals V46-V60), the hack effects run on the status system, enemies follow the same rules. */
#include <math.h>
#include <string.h>
#include "test.h"
#include "combat/combat.h"
#include "progress/apply.h"
#include "input.h"

static Combat c;
static Intent in[CB_MAX_ACTORS];
static GunDef pistol;               /* the pistol without its 10 % crit: exact numbers */
enum { P = 0, E = 1, E2 = 2 };

/* player at 0,0 facing +x; a sturdy knife enemy at (ex, 0) facing the player */
static void setup(float ex) {
    combat_tuning_reset();
    combat_init(&c);
    combat_add(&c, &g_katana, 0, 100, 60, 0, 0);
    c.a[P].is_player = 1;
    c.a[P].stagger_frames = 30;
    c.a[P].ram = c.a[P].ram_max = 10;
    c.a[P].od = 0;
    combat_add(&c, &g_punk_knife, 1, 100, 100, ex, 0);
    c.a[E].face_x = -1;
    c.a[E].od = 0;
    pistol = g_pistol; pistol.crit_pct = 0;
    memset(in, 0, sizeof(in));
}
static void press(int i, unsigned b) { in[i].pressed |= (uint16_t)b; in[i].held |= (uint16_t)b; }
static void hold(int i, unsigned b) { in[i].held |= (uint16_t)b; }
static void step(void) { combat_step(&c, in); memset(in, 0, sizeof(in)); }
static void steps(int n) { for (int k = 0; k < n; k++) step(); }
static ActorMods mods0(void) { ActorMods m; memset(&m, 0, sizeof(m)); return m; }
static void give(int i, ActorMods m) { combat_set_mods(&c.a[i], &m); }
static int count(CombatEventType t) { return combat_count(&c, t); }

/* ------------------------------------------------------------ apply.c: every field, caps */

static PlayerMods neutral_pm(void) {
    PlayerMods pm; memset(&pm, 0, sizeof(pm));
    pm.damage_mul = pm.poise_dmg_mul = pm.move_mul = pm.od_gain_mul = pm.od_drain_mul = pm.ram_regen_mul = PM_ONE;
    pm.od_world_factor = PM_ONE / 4;
    return pm;
}

TEST(rules_apply_maps_every_field_and_flag) {
    setup(1000);
    PlayerMods pm = neutral_pm();
    pm.od_drain_mul = PM_ONE * 80 / 100 + 1;   /* x0.8 (205) */
    pm.od_world_factor = PM_ONE * 15 / 100;    /* Phantom: 38 */
    pm.ram_regen_mul = PM_ONE * 3 / 2;
    pm.armor_bonus = 20; pm.pistol_mag_bonus = 4; pm.dash_charge_bonus = 1; pm.parry_window_bonus = 1;
    pm.parry_heal = 10; pm.finisher_ram_bonus = 2; pm.od_kill_bonus = 10; pm.dash_trail_dmg = 16;
    pm.ram_max_bonus = 4;
    pm.flags = PMF_PARRY_HEAL | PMF_SHOCK_TRAIL | PMF_BULLET_REFLECT | PMF_HEAVY_WAVE | PMF_WEAKSPOTS | PMF_ARM_BLADE;
    progress_apply_mods(&pm, &c.a[P]);
    const ActorMods *m = &c.a[P].mods;
    EXPECT_EQ(m->od_drain_pct, -20);
    EXPECT_EQ(m->od_world_fx, 38);
    EXPECT_EQ(m->ram_regen_pct, 50);
    EXPECT_EQ(m->armor_bonus, 20);
    EXPECT_EQ(m->mag_bonus, 4);
    EXPECT_EQ(m->dash_bonus, 1);
    EXPECT_EQ(m->parry_bonus, 1);
    EXPECT_EQ(m->parry_heal, 10);
    EXPECT_EQ(m->finisher_ram, 2);
    EXPECT_EQ(m->od_kill_bonus, 10);
    EXPECT_EQ(m->trail_dmg, 16);
    EXPECT_EQ(m->flags, AMF_PARRY_HEAL | AMF_SHOCK_TRAIL | AMF_BULLET_REFLECT | AMF_HEAVY_WAVE | AMF_WEAKSPOTS | AMF_ARM_BLADE);
    EXPECT_EQ(c.a[P].ram_max, 14);             /* the RAM maximum grows at once ... */
    EXPECT_EQ(c.a[P].ram, 14);                 /* ... and the new points are full */
    EXPECT_EQ(combat_dash_max(&c.a[P]), 3);
    EXPECT_EQ(c.a[P].dash_charges, 3);
    /* back to neutral: everything as before */
    pm = neutral_pm();
    progress_apply_mods(&pm, &c.a[P]);
    ActorMods zero = mods0();
    EXPECT(memcmp(&c.a[P].mods, &zero, sizeof(zero)) == 0);
    EXPECT_EQ(c.a[P].ram_max, 10);
    EXPECT_EQ(c.a[P].ram, 10);
    EXPECT_EQ(c.a[P].dash_charges, 2);
}

TEST(rules_apply_keeps_the_r19_caps) {
    setup(1000);
    PlayerMods pm = neutral_pm();
    pm.damage_mul = pm.poise_dmg_mul = 3 * PM_ONE;
    pm.move_mul = PM_ONE / 2;
    pm.od_drain_mul = PM_ONE / 10;
    pm.crit_pct_bonus = 80; pm.max_hp_bonus = 300; pm.parry_window_bonus = 5;
    pm.armor_bonus = -5; pm.pistol_mag_bonus = -3; pm.dash_charge_bonus = -1;
    pm.od_world_factor = 0;                    /* not set: the spec's 0.25 */
    pm.ram_regen_mul = 0;
    progress_apply_mods(&pm, &c.a[P]);
    const ActorMods *m = &c.a[P].mods;
    EXPECT_EQ(m->damage_pct, 100);             /* x2.0 */
    EXPECT_EQ(m->poise_dmg_pct, 100);
    EXPECT_EQ(m->move_pct, -20);               /* x0.8 .. x1.3 */
    EXPECT_EQ(m->od_drain_pct, -60);           /* at least x0.4 */
    EXPECT_EQ(m->crit_pct_bonus, 50);
    EXPECT_EQ(m->max_hp_bonus, 100);
    EXPECT_EQ(m->parry_bonus, 2);
    EXPECT_EQ(m->armor_bonus, 0);
    EXPECT_EQ(m->mag_bonus, 0);
    EXPECT_EQ(m->dash_bonus, 0);
    EXPECT_EQ(m->od_world_fx, 0);
    EXPECT_EQ(m->ram_regen_pct, 0);
    pm = neutral_pm();
    pm.move_mul = 2 * PM_ONE;
    progress_apply_mods(&pm, &c.a[P]);
    EXPECT_EQ(c.a[P].mods.move_pct, 30);
}

/* ------------------------------------------------------------ Overdrive: drain, world factor, kills */

static int32_t od_after_60(int drain_pct) {
    setup(1000);
    ActorMods m = mods0(); m.od_drain_pct = (int16_t)drain_pct; give(P, m);
    c.a[P].od = 100 * FX_ONE;
    press(P, IN_OVERDRIVE);
    steps(60);
    return c.a[P].od;
}

TEST(rules_od_drain_pct_changes_the_drain) {
    EXPECT_EQ(od_after_60(0), 60 * FX_ONE);    /* 40 per second (8.2) */
    EXPECT_EQ(od_after_60(-20), 68 * FX_ONE);  /* Kuehlkreislauf: 32 */
    EXPECT_EQ(od_after_60(25), 50 * FX_ONE);   /* Phantom: 50 */
}

TEST(rules_od_world_factor_is_the_slowest_of_the_overdrives) {
    setup(1000);
    ActorMods m = mods0(); m.od_world_fx = 38; give(P, m);
    c.a[P].od = c.a[E].od = 100 * FX_ONE;
    press(P, IN_OVERDRIVE);
    step();
    EXPECT_EQ(c.world_time, 38);
    EXPECT_EQ(c.a[E].time, 38);
    EXPECT_EQ(c.a[P].time, FX_ONE);
    press(E, IN_OVERDRIVE);                     /* two Overdrives: both 1.0, the world the slowest */
    step();
    EXPECT_EQ(c.world_time, 38);
    EXPECT_EQ(c.a[E].time, FX_ONE);
    press(P, IN_OVERDRIVE);                     /* the player stops: only the enemy's 0.25 is left */
    step();
    EXPECT_EQ(c.world_time, FX_ONE / 4);
    EXPECT_EQ(c.a[P].time, FX_ONE / 2);         /* F1 unchanged */
    /* enemies follow the same rule: an enemy with Phantom slows the world to 0.15, F1 still 0.5 */
    setup(1000);
    give(E, m);
    c.a[E].od = 100 * FX_ONE;
    press(E, IN_OVERDRIVE);
    step();
    EXPECT_EQ(c.world_time, 38);
    EXPECT_EQ(c.a[P].time, FX_ONE / 2);
}

TEST(rules_od_kill_bonus_only_inside_overdrive) {
    for (int inside = 0; inside < 2; inside++) {
        setup(20);
        ActorMods m = mods0(); m.od_kill_bonus = 10; give(P, m);
        c.a[E].hp = 1;
        if (inside) { c.a[P].od = 100 * FX_ONE; press(P, IN_OVERDRIVE); step(); c.a[P].od = 50 * FX_ONE; steps(6); }
        press(P, IN_LIGHT);
        int32_t before = 0;
        for (int k = 0; k < 40 && c.a[E].alive; k++) { before = c.a[P].od; step(); }
        EXPECT(!c.a[E].alive);
        if (inside) {                            /* the step also drains a little: compare to +20 */
            EXPECT(c.a[P].od - before > 19 * FX_ONE && c.a[P].od - before <= 20 * FX_ONE);
        } else {
            EXPECT(c.a[P].od - before >= 10 * FX_ONE && c.a[P].od - before < 11 * FX_ONE);
        }
    }
}

/* ------------------------------------------------------------ RAM */

TEST(rules_ram_regen_pct_and_finisher_ram) {
    setup(1000);
    ActorMods m = mods0(); m.ram_regen_pct = 50; give(P, m);
    c.a[P].ram = 0;
    steps(79);
    EXPECT_EQ(c.a[P].ram, 0);
    step();
    EXPECT_EQ(c.a[P].ram, 1);                  /* 1 per 80 instead of 120 frames */
    /* Datenernte: the finisher gives 2 + finisher_ram */
    setup(20);
    m = mods0(); m.finisher_ram = 2; give(P, m);
    c.a[P].ram = 3;
    c.a[E].act = ACT_STAGGER; c.a[E].act_len = 60 * FX_ONE;
    press(P, IN_LIGHT);
    steps(10);
    EXPECT_EQ(count(EV_FINISHER), 1);
    EXPECT_EQ(c.a[P].ram, 7);
}

/* ------------------------------------------------------------ armor */

TEST(rules_armor_bonus_enters_the_damage_formula_for_everybody) {
    setup(20);
    ActorMods m = mods0(); m.armor_bonus = 20; give(E, m);
    press(P, IN_LIGHT);
    steps(10);
    EXPECT_EQ(c.a[E].hp, 92);                  /* 10 x 100 / 120 = 8.3 -> 8 */
    /* bullets and the player: the knife's 8 against 20 armor = 7 */
    setup(20);
    give(P, m);
    press(E, IN_LIGHT);
    steps(20);
    EXPECT_EQ(c.a[P].hp, 93);
    /* the Short Circuit hack: 20 -> 17 */
    setup(100);
    give(E, m);
    c.a[P].hacks = HACK_BIT(HACK_SHORT_CIRCUIT);
    combat_lock(&c, P);
    press(P, IN_HACK); in[P].hack = HACK_SHORT_CIRCUIT;
    steps(45);
    EXPECT_EQ(c.a[E].hp, 83);
}

/* ------------------------------------------------------------ magazine */

TEST(rules_mag_bonus_grows_the_magazine_and_survives_reequip) {
    setup(1000);
    combat_give_gun(&c, P, &pistol);
    EXPECT_EQ(combat_mag(&c.a[P]), 12);
    ActorMods m = mods0(); m.mag_bonus = 4; give(P, m);
    EXPECT_EQ(combat_mag(&c.a[P]), 16);
    EXPECT_EQ(c.a[P].ammo, 16);                /* a full magazine stays full */
    combat_equip_gun(&c.a[P], &pistol);        /* re-equipped: full = 16 */
    EXPECT_EQ(c.a[P].ammo, 16);
    for (int k = 0; k < 16; k++) { press(P, IN_SHOOT); steps(14); }
    EXPECT_EQ(count(EV_SHOT), 16);
    EXPECT(c.a[P].reload > 0);
    steps(46);
    EXPECT_EQ(c.a[P].ammo, 16);                /* reloads to the bigger magazine */
    /* idle reload starts below the bigger magazine */
    press(P, IN_SHOOT); steps(14);
    EXPECT_EQ(c.a[P].ammo, 15);
    steps(91);
    EXPECT(c.a[P].reload > 0);
    /* other guns pro rata: the shotgun's 4 get +1 per 4 */
    combat_equip_gun(&c.a[P], &g_shotgun);
    EXPECT_EQ(combat_mag(&c.a[P]), 5);
    EXPECT_EQ(c.a[P].ammo, 5);
    give(P, mods0());
    EXPECT_EQ(combat_mag(&c.a[P]), 4);
    EXPECT_EQ(c.a[P].ammo, 4);                 /* never more than the magazine */
    combat_equip_gun(&c.a[P], 0);
    EXPECT_EQ(combat_mag(&c.a[P]), 0);
}

/* ------------------------------------------------------------ dash charges */

TEST(rules_dash_bonus_adds_charges) {
    setup(1000);
    EXPECT_EQ(combat_dash_max(&c.a[P]), 2);
    ActorMods m = mods0(); m.dash_bonus = 1; give(P, m);
    EXPECT_EQ(combat_dash_max(&c.a[P]), 3);
    EXPECT_EQ(c.a[P].dash_charges, 3);
    int dashes = 0;
    for (int k = 0; k < 3; k++) { press(P, IN_DASH); step(); dashes += c.a[P].act == ACT_DASH; steps(13); }
    EXPECT_EQ(dashes, 3);
    EXPECT(c.a[P].dash_charges < 3);
    steps(200);
    EXPECT_EQ(c.a[P].dash_charges, 3);         /* recharges up to 3 */
    /* the enemy's dash too */
    give(E, m);
    EXPECT_EQ(c.a[E].dash_charges, 3);
}

/* ------------------------------------------------------------ parry windows and heal */

/* the knife's light hits in step 17; the guard was pressed so that frame F of it meets the hit */
static CombatEventType guard_result(int frame, int bonus, int heal_flag) {
    setup(20);
    ActorMods m = mods0(); m.parry_bonus = (int16_t)bonus;
    if (heal_flag) m.flags = AMF_PARRY_HEAL;
    give(P, m);
    c.a[P].hp = 50;
    press(E, IN_LIGHT);
    int s0 = 18 - frame;
    for (int s = 1; s <= 20; s++) {
        if (s == s0) press(P, IN_GUARD);
        else if (s > s0) hold(P, IN_GUARD);
        step();
    }
    if (count(EV_PERFECT_PARRY)) return EV_PERFECT_PARRY;
    if (count(EV_PARRY)) return EV_PARRY;
    if (count(EV_BLOCK)) return EV_BLOCK;
    return EV_HIT;
}

TEST(rules_parry_bonus_widens_both_windows) {
    EXPECT_EQ(guard_result(4, 0, 0), EV_PERFECT_PARRY);
    EXPECT_EQ(guard_result(5, 0, 0), EV_PARRY);
    EXPECT_EQ(guard_result(10, 0, 0), EV_PARRY);
    EXPECT_EQ(guard_result(11, 0, 0), EV_BLOCK);
    EXPECT_EQ(guard_result(5, 1, 0), EV_PERFECT_PARRY);   /* Reflex-Tuner: perfect 1-5 */
    EXPECT_EQ(guard_result(6, 1, 0), EV_PARRY);
    EXPECT_EQ(guard_result(11, 1, 0), EV_PARRY);           /* parry 6-11 */
    EXPECT_EQ(guard_result(12, 1, 0), EV_BLOCK);           /* block from 12 */
    EXPECT_EQ(guard_result(6, 2, 0), EV_PERFECT_PARRY);
    EXPECT_EQ(guard_result(12, 2, 0), EV_PARRY);
    setup(1000);
    ActorMods m = mods0(); m.parry_bonus = 1; give(P, m);
    EXPECT_EQ(combat_perfect_end(&c.a[P]), 5);
    EXPECT_EQ(combat_parry_end(&c.a[P]), 11);
    EXPECT_EQ(combat_parry_end(&c.a[E]), 10);
    /* the whiff moves too: released in frame 10 is no whiff yet, frame 11 is */
    press(P, IN_GUARD);
    for (int s = 2; s <= 10; s++) { hold(P, IN_GUARD); step(); }
    step();                                    /* released: frame 10 */
    EXPECT_EQ(c.a[P].act, ACT_GUARD);
    step();                                    /* frame 11 */
    EXPECT_EQ(c.a[P].act, ACT_GUARD_WHIFF);
}

TEST(rules_parry_heal_on_perfect_parry_only) {
    EXPECT_EQ(guard_result(3, 0, 1), EV_PERFECT_PARRY);
    EXPECT_EQ(c.a[P].hp, 55);
    EXPECT_EQ(count(EV_HEAL), 1);
    EXPECT_EQ(guard_result(3, 0, 0), EV_PERFECT_PARRY);
    EXPECT_EQ(c.a[P].hp, 50);                  /* no flag, no heal */
    EXPECT_EQ(guard_result(7, 0, 1), EV_PARRY);
    EXPECT_EQ(c.a[P].hp, 50);                  /* a normal parry heals nothing */
    /* parry_heal from two stacks, capped at max HP */
    setup(20);
    ActorMods m = mods0(); m.flags = AMF_PARRY_HEAL; m.parry_heal = 10; give(P, m);
    c.a[P].hp = 50;
    press(E, IN_LIGHT);
    for (int s = 1; s <= 20; s++) { if (s == 15) press(P, IN_GUARD); else if (s > 15) hold(P, IN_GUARD); step(); }
    EXPECT_EQ(count(EV_PERFECT_PARRY), 1);
    EXPECT_EQ(c.a[P].hp, 60);
    c.a[P].hp = 95;
    for (int s = 1; s <= 40; s++) step();
    press(E, IN_LIGHT);
    for (int s = 1; s <= 20; s++) { if (s == 15) press(P, IN_GUARD); else if (s > 15) hold(P, IN_GUARD); step(); }
    EXPECT_EQ(count(EV_PERFECT_PARRY), 2);
    EXPECT_EQ(c.a[P].hp, 100);
}

/* a bullet from 80 E meets guard frame `frame`: the step it hits is measured without a guard */
static CombatEventType bullet_guard(int frame, int bonus) {
    int hit_step = 0;
    setup(80);
    combat_give_gun(&c, E, &pistol);
    press(E, IN_SHOOT);
    for (int s = 1; s <= 40 && !hit_step; s++) { step(); if (count(EV_HIT)) hit_step = s; }
    setup(80);
    combat_give_gun(&c, E, &pistol);
    ActorMods m = mods0(); m.parry_bonus = (int16_t)bonus; give(P, m);
    press(E, IN_SHOOT);
    int s0 = hit_step - frame + 1;
    for (int s = 1; s <= 40; s++) {
        if (s == s0) press(P, IN_GUARD);
        else if (s > s0) hold(P, IN_GUARD);
        step();
    }
    if (count(EV_PERFECT_PARRY)) return EV_PERFECT_PARRY;
    if (count(EV_PARRY)) return EV_PARRY;
    if (count(EV_BLOCK)) return EV_BLOCK;
    return EV_HIT;
}

TEST(rules_parry_bonus_widens_the_windows_against_bullets) {
    EXPECT_EQ(bullet_guard(4, 0), EV_PERFECT_PARRY);
    EXPECT_EQ(bullet_guard(5, 0), EV_PARRY);
    EXPECT_EQ(bullet_guard(11, 0), EV_BLOCK);
    EXPECT_EQ(bullet_guard(5, 1), EV_PERFECT_PARRY);
    EXPECT_EQ(bullet_guard(11, 1), EV_PARRY);
    EXPECT_EQ(bullet_guard(12, 1), EV_BLOCK);
}

/* a bullet from the enemy at 80 E; the player presses guard when it is close (perfect parry) */
static void parry_a_bullet(int reflect, int heal) {
    setup(80);
    combat_give_gun(&c, E, &pistol);
    ActorMods m = mods0();
    if (reflect) m.flags |= AMF_BULLET_REFLECT;
    if (heal) m.flags |= AMF_PARRY_HEAL;
    give(P, m);
    c.a[P].hp = 50;
    press(E, IN_SHOOT);
    int guard = 0;
    for (int s = 0; s < 40; s++) {
        int near = 0;
        for (int k = 0; k < CB_MAX_PROJ; k++)
            if (c.p[k].alive && c.p[k].owner == E && fabsf(c.p[k].x) < 30) near = 1;
        if (near && !guard) { press(P, IN_GUARD); guard = 1; }
        else if (guard) hold(P, IN_GUARD);
        step();
        if (count(EV_PERFECT_PARRY)) break;
    }
    EXPECT_EQ(count(EV_PERFECT_PARRY), 1);
}

TEST(rules_bullet_reflect_sends_the_parried_bullet_back) {
    parry_a_bullet(0, 0);
    EXPECT_EQ(combat_projectiles(&c), 0);      /* V8 unchanged without the upgrade */
    steps(40);
    EXPECT_EQ(c.a[E].hp, 100);
    parry_a_bullet(1, 0);
    EXPECT_EQ(combat_projectiles(&c), 1);
    int k = 0;
    while (k < CB_MAX_PROJ && !c.p[k].alive) k++;
    EXPECT(k < CB_MAX_PROJ && c.p[k].owner == P && c.p[k].team == 0 && c.p[k].reflected && c.p[k].dx > 0.9f);
    steps(30);
    EXPECT_EQ(c.a[E].hp, 94);                  /* the shooter takes the bullet's 6 */
    EXPECT_EQ(c.a[P].hp, 50);
    /* the heal works on bullets too */
    parry_a_bullet(0, 1);
    EXPECT_EQ(c.a[P].hp, 55);
}

TEST(rules_bullet_reflect_works_for_enemies_too) {
    setup(80);
    combat_give_gun(&c, P, &pistol);
    ActorMods m = mods0(); m.flags = AMF_BULLET_REFLECT; give(E, m);
    press(P, IN_SHOOT);
    int guard = 0;
    for (int s = 0; s < 40; s++) {
        int near = 0;
        for (int k = 0; k < CB_MAX_PROJ; k++) if (c.p[k].alive && c.p[k].owner == P && c.p[k].x > 50) near = 1;
        if (near && !guard) { press(E, IN_GUARD); guard = 1; }
        else if (guard) hold(E, IN_GUARD);
        step();
    }
    EXPECT_EQ(count(EV_PERFECT_PARRY), 1);
    EXPECT_EQ(c.a[P].hp, 94);
}

/* ------------------------------------------------------------ shock trail */

TEST(rules_shock_trail_hits_each_enemy_on_the_path_once) {
    setup(32);
    combat_add(&c, &g_punk_knife, 1, 100, 100, 1000, 0);
    int ally = combat_add(&c, &g_katana, 0, 100, 60, 20, 30);
    ActorMods m = mods0(); m.flags = AMF_SHOCK_TRAIL; give(P, m);
    press(P, IN_DASH);
    steps(16);
    EXPECT_EQ(c.a[E].hp, 100 - CB_TRAIL_DMG);
    c.a[ally].x = 20; c.a[ally].y = 2;         /* the own team is never hit */
    step();
    EXPECT_EQ(c.a[ally].hp, 100);
    EXPECT(c.a[P].x > 50);
    EXPECT(c.a[P].trail_left > 0);
    c.a[E].x = 10; c.a[E].y = 4;               /* still on the trail: hit once only */
    steps(5);
    EXPECT_EQ(c.a[E].hp, 100 - CB_TRAIL_DMG);
    c.a[E2].x = 20; c.a[E2].y = -6;            /* a second enemy steps on it */
    step();
    EXPECT_EQ(c.a[E2].hp, 100 - CB_TRAIL_DMG);
    EXPECT_EQ(c.a[E].poise, 100 * FX_ONE);     /* no poise damage */
    steps(40);                                 /* burnt out */
    EXPECT_EQ(c.a[P].trail_left, 0);
    c.a[E2].hp = 100;
    c.a[E2].x = 30; c.a[E2].y = 0;
    steps(3);
    EXPECT_EQ(c.a[E2].hp, 100);
    /* the trail damage from two stacks; without the flag nothing */
    setup(32);
    m.trail_dmg = 16; give(P, m);
    press(P, IN_DASH);
    steps(16);
    EXPECT_EQ(c.a[E].hp, 84);
    setup(32);
    press(P, IN_DASH);
    steps(16);
    EXPECT_EQ(c.a[E].hp, 100);
}

TEST(rules_shock_trail_of_an_enemy_hits_the_player) {
    setup(64);
    c.a[E].face_x = -1;
    ActorMods m = mods0(); m.flags = AMF_SHOCK_TRAIL; give(E, m);
    press(E, IN_DASH);
    steps(16);
    EXPECT_EQ(c.a[P].hp, 100 - CB_TRAIL_DMG);
}

/* ------------------------------------------------------------ heavy shock wave */

static void charged_heavy(int hold_frames, unsigned flags) {
    setup(-50);                                /* behind the player, out of the blade */
    combat_add(&c, &g_punk_knife, 1, 100, 100, -120, 0);   /* too far for the wave */
    ActorMods m = mods0(); m.flags = (uint16_t)flags; give(P, m);
    press(P, IN_HEAVY);
    for (int s = 1; s < hold_frames; s++) { hold(P, IN_HEAVY); step(); }
    steps(12);
}

TEST(rules_heavy_wave_only_from_a_full_charge) {
    charged_heavy(60, AMF_HEAVY_WAVE);
    EXPECT_EQ(c.a[E].hp, 88);                  /* 12 damage all around in 72 E */
    EXPECT_EQ(c.a[E].poise, 75 * FX_ONE);      /* 25 poise */
    EXPECT_EQ(c.a[E2].hp, 100);
    EXPECT(c.a[E].x < -50.5f);                 /* pushed away */
    charged_heavy(30, AMF_HEAVY_WAVE);         /* half charged */
    EXPECT_EQ(c.a[E].hp, 100);
    charged_heavy(60, 0);                      /* no upgrade */
    EXPECT_EQ(c.a[E].hp, 100);
}

TEST(rules_heavy_wave_does_not_hit_twice_with_the_blade) {
    setup(30);                                 /* in front, in the blade */
    ActorMods m = mods0(); m.flags = AMF_HEAVY_WAVE; give(P, m);
    press(P, IN_HEAVY);
    for (int s = 1; s < 60; s++) { hold(P, IN_HEAVY); step(); }
    steps(12);
    EXPECT_EQ(c.a[E].hp, 100 - 38);            /* the full blade only */
}

/* ------------------------------------------------------------ weak spots */

static int light_on_enemy(int behind, int flags, int enemy_attacks) {
    setup(20);
    if (behind) c.a[E].face_x = 1;
    ActorMods m = mods0(); m.flags = (uint16_t)flags; give(P, m);
    press(P, IN_LIGHT);
    if (enemy_attacks) press(E, IN_LIGHT);
    steps(8);
    return 100 - c.a[E].hp;
}

TEST(rules_weak_spots_always_crit) {
    EXPECT_EQ(light_on_enemy(1, 0, 0), 10);
    uint32_t r0 = c.rng;
    EXPECT_EQ(light_on_enemy(1, AMF_WEAKSPOTS, 0), 15);   /* from behind */
    EXPECT(c.rng == r0);                                    /* no roll needed */
    EXPECT_EQ(light_on_enemy(0, AMF_WEAKSPOTS, 0), 10);   /* from the front, idle: none */
    EXPECT_EQ(light_on_enemy(0, AMF_WEAKSPOTS, 1), 15);   /* in its attack startup */
    EXPECT_EQ(light_on_enemy(0, 0, 1), 10);
    setup(20);
    EXPECT(!combat_weak_spot(&c, P, E));
    ActorMods m = mods0(); m.flags = AMF_WEAKSPOTS; give(P, m);
    c.a[E].face_x = 1;
    EXPECT(combat_weak_spot(&c, P, E));
    EXPECT(!combat_weak_spot(&c, E, P));       /* the enemy has no such optics */
}

TEST(rules_weak_spots_for_bullets_and_for_enemies) {
    setup(80);
    c.a[E].face_x = 1;
    combat_give_gun(&c, P, &pistol);
    ActorMods m = mods0(); m.flags = AMF_WEAKSPOTS; give(P, m);
    press(P, IN_SHOOT);
    steps(20);
    EXPECT_EQ(c.a[E].hp, 91);                  /* 6 x 1.5 */
    /* an enemy with the optics crits the player's back */
    setup(20);
    c.a[P].face_x = -1;
    give(E, m);
    press(E, IN_LIGHT);
    steps(20);
    EXPECT_EQ(c.a[P].hp, 88);                  /* knife 8 x 1.5 */
}

/* ------------------------------------------------------------ arm blade (D-pad left) */

TEST(rules_arm_blade_lunges_hits_and_cools_down) {
    setup(60);
    press(P, IN_CYBER);
    step();
    EXPECT_EQ(c.a[P].act, ACT_IDLE);           /* without the implant: nothing */
    ActorMods m = mods0(); m.flags = AMF_ARM_BLADE; give(P, m);
    press(P, IN_CYBER);
    step();
    EXPECT_EQ(c.a[P].act, ACT_ARM_BLADE);
    int len = g_arm_blade.startup + g_arm_blade.active + g_arm_blade.recovery;
    steps(g_arm_blade.startup + g_arm_blade.active);
    EXPECT_EQ(c.a[E].hp, 100 - g_arm_blade.damage);
    steps(len);
    EXPECT(c.a[P].x > g_arm_blade.step - 1);   /* the whole lunge */
    EXPECT_EQ(c.a[P].act, ACT_IDLE);
    press(P, IN_CYBER);                        /* cooling down */
    step();
    EXPECT_EQ(c.a[P].act, ACT_IDLE);
    steps(90);
    press(P, IN_CYBER);
    step();
    EXPECT_EQ(c.a[P].act, ACT_ARM_BLADE);
    EXPECT_EQ(g_arm_blade.damage, 14);
    EXPECT_EQ(g_arm_blade.startup, 6);
    /* an enemy with the implant uses the same rule */
    setup(60);
    give(E, m);
    press(E, IN_CYBER);
    steps(12);
    EXPECT_EQ(c.a[P].hp, 100 - g_arm_blade.damage);
}

TEST(rules_arm_blade_is_d_pad_left_unless_the_hack_choice_is_open) {
    InputState s;
    input_init(&s);
    PadOut o = input_map(&s, PAD_LEFT, PAD_LEFT, 128, 128, 0);
    EXPECT(o.intent.pressed & IN_CYBER);
    EXPECT(o.intent.held & IN_CYBER);
    input_init(&s);
    for (int k = 0; k < INPUT_HACK_HOLD; k++) o = input_map(&s, PAD_UP, k ? 0 : PAD_UP, 128, 128, 0);
    o = input_map(&s, PAD_UP | PAD_LEFT, PAD_LEFT, 128, 128, 0);
    EXPECT(!(o.intent.pressed & IN_CYBER));    /* V24: left picks the hack */
    EXPECT_EQ(s.hack_sel, 2);
}

/* ------------------------------------------------------------ hacks on the status system */

static void land_hack(HackId h, int target_hacks) {
    setup(100);
    c.a[P].hacks = HACK_BIT(HACK_WEAPON_BLOCK) | HACK_BIT(HACK_SHORT_CIRCUIT) | HACK_BIT(HACK_OD_BREAK);
    if (target_hacks) {                          /* the enemy hacks the player */
        c.a[E].ram = c.a[E].ram_max = 4;
        c.a[E].hacks = HACK_BIT(HACK_OPTICS);
        press(E, IN_HACK); in[E].hack = (uint8_t)h; in[E].hack_at = P + 1;
    } else {
        combat_lock(&c, P);
        press(P, IN_HACK); in[P].hack = (uint8_t)h;
    }
    for (int s = 0; s < 100 && !count(EV_HACK_DONE); s++) step();
    EXPECT_EQ(count(EV_HACK_DONE), 1);
}

TEST(rules_hacks_apply_statuses_with_their_durations) {
    land_hack(HACK_WEAPON_BLOCK, 0);
    EXPECT_EQ(combat_status_left(&c.a[E], ST_WEAPON_BLOCKED), 240);
    land_hack(HACK_OD_BREAK, 0);
    EXPECT_EQ(combat_status_left(&c.a[E], ST_OD_BLOCKED), 300);
    land_hack(HACK_OPTICS, 1);
    EXPECT_EQ(combat_status_left(&c.a[P], ST_OPTICS_JAMMED), 180);
    EXPECT_EQ(count(EV_STATUS_ON), 1);
}

TEST(rules_od_blocked_status_stops_overdrive) {
    const StatusDef *d = status_def(ST_OD_BLOCKED);
    EXPECT(d != 0);
    if (!d) return;
    EXPECT_EQ(d->duration, 300);
    EXPECT_EQ(d->flags, SF_NO_OD);
    setup(1000);
    c.a[P].od = 100 * FX_ONE;
    combat_apply_status(&c, P, ST_OD_BLOCKED, E);
    press(P, IN_OVERDRIVE);
    step();
    EXPECT(!c.a[P].od_active);
    steps(300);
    press(P, IN_OVERDRIVE);
    step();
    EXPECT(c.a[P].od_active);
}

TEST(rules_optics_jammed_status_also_stops_melee_magnetism) {
    setup(1000);
    c.a[E].x = 20; c.a[E].y = 8;               /* about 22 degrees off, in reach */
    combat_apply_status(&c, P, ST_OPTICS_JAMMED, E);
    press(P, IN_LIGHT);
    step();
    EXPECT(fabsf(c.a[P].face_y) < 0.001f);     /* V56: no turn toward the enemy */
    setup(1000);
    c.a[E].x = 20; c.a[E].y = 8;
    press(P, IN_LIGHT);
    step();
    EXPECT(c.a[P].face_y > 0.2f);              /* without it the 30 degree help turns */
}

/* ------------------------------------------------------------ debug menu: toggle the rules */

#include "game/game.h"
static Game s_g;
static void tapg(unsigned b) { game_update(&s_g, b, b, 128, 128); game_update(&s_g, 0, 0, 128, 128); }

TEST(rules_debug_menu_toggles_the_upgrade_rules) {
    combat_tuning_reset();
    game_init(&s_g);
    tapg(PAD_SELECT);
    while (s_g.dbg.sel != DBG_RULES) tapg(PAD_DOWN);
    const Actor *p = &s_g.cb.a[s_g.player];
    EXPECT_EQ(p->mods.flags, 0);
    tapg(PAD_RIGHT);
    EXPECT_EQ(p->mods.flags, AMF_PARRY_HEAL);
    char line[48];
    game_menu_line(DBG_RULES, &s_g, line, sizeof(line));
    EXPECT(strstr(line, "PARRY HEAL") != 0);
    for (int k = 0; k < 6; k++) tapg(PAD_RIGHT);
    EXPECT_EQ(p->mods.flags, AMF_PARRY_HEAL | AMF_SHOCK_TRAIL | AMF_BULLET_REFLECT | AMF_HEAVY_WAVE | AMF_WEAKSPOTS | AMF_ARM_BLADE);
    game_menu_line(DBG_RULES, &s_g, line, sizeof(line));
    EXPECT(strstr(line, "ALL") != 0);
    game_new_run(&s_g);                        /* kept for the next run, like the debug loadout */
    p = &s_g.cb.a[s_g.player];
    EXPECT_EQ(p->mods.flags, AMF_PARRY_HEAL | AMF_SHOCK_TRAIL | AMF_BULLET_REFLECT | AMF_HEAVY_WAVE | AMF_WEAKSPOTS | AMF_ARM_BLADE);
    for (int k = 0; k < 7; k++) tapg(PAD_LEFT);
    EXPECT_EQ(p->mods.flags, 0);
    s_g.dbg.rules = 0;
}
