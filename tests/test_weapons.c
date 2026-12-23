/* Build 12: weapon switch (COMBAT_SPEC 4.6), mono hammer, shotgun, weapon registry (V34-V39). */
#include <math.h>
#include <string.h>
#include "test.h"
#include "combat/combat.h"
#include "combat/weapons.h"
#include "game/game.h"

static Combat c;
static Intent in[CB_MAX_ACTORS];
static GunDef pistol, shotgun;   /* without crits: exact numbers */
enum { P = 0, E = 1 };

static void setup(float ex, float ey) {
    combat_tuning_reset();
    combat_init(&c);
    combat_add(&c, &g_katana, 0, 100, 60, 0, 0);
    c.a[P].is_player = 1;
    c.a[P].stagger_frames = 30;
    combat_add(&c, &g_punk_knife, 1, 500, 500, ex, ey);
    c.a[E].face_x = -1;
    pistol = g_pistol; pistol.crit_pct = 0;
    shotgun = g_shotgun; shotgun.crit_pct = 0;
    combat_give_gun(&c, P, &pistol);
    memset(in, 0, sizeof(in));
}
static void press(int i, unsigned b) { in[i].pressed |= (uint16_t)b; in[i].held |= (uint16_t)b; }
static void hold(int i, unsigned b) { in[i].held |= (uint16_t)b; }
static void step(void) { combat_step(&c, in); for (int i = 0; i < CB_MAX_ACTORS; i++) in[i].pressed = 0; }
static void steps(int n) { for (int k = 0; k < n; k++) step(); }
static void release_all(void) { for (int i = 0; i < CB_MAX_ACTORS; i++) in[i].held = 0; }

/* ------------------------------------------------------------------ switch (4.6, V34) */

TEST(switch_takes_8_frames_and_brings_the_other_weapon) {
    setup(1000, 0);
    combat_equip_melee(&c.a[P], 1, &g_mono_hammer);
    EXPECT(c.a[P].moves == &g_katana);
    press(P, IN_SWITCH);
    step();
    EXPECT_EQ(c.a[P].act, ACT_SWITCH);
    EXPECT_EQ(c.a[P].melee_slot, 1);
    EXPECT(c.a[P].moves == &g_mono_hammer);
    EXPECT_EQ(combat_count(&c, EV_SWITCH), 1);
    press(P, IN_LIGHT);                        /* buffered during the switch */
    for (int s = 2; s <= 7; s++) { step(); EXPECT_EQ(c.a[P].act, ACT_SWITCH); }
    step();                                    /* frame 8 is the last: idle afterwards */
    EXPECT_EQ(c.a[P].act, ACT_IDLE);
    step();                                    /* frame 9: the light comes out, with the hammer */
    EXPECT_EQ(c.a[P].act, ACT_LIGHT1);
    EXPECT(c.a[P].moves == &g_mono_hammer);
    release_all();
    steps(60);
    press(P, IN_SWITCH);
    step();
    EXPECT_EQ(c.a[P].melee_slot, 0);
    EXPECT(c.a[P].moves == &g_katana);
}

TEST(switch_without_a_second_weapon_does_nothing) {
    setup(1000, 0);
    press(P, IN_SWITCH);
    step();
    EXPECT_EQ(c.a[P].act, ACT_IDLE);
    EXPECT_EQ(combat_count(&c, EV_SWITCH), 0);
    EXPECT(c.a[P].moves == &g_katana);
}

TEST(switch_comes_from_recovery_never_from_startup_or_active) {
    setup(1000, 0);
    combat_equip_melee(&c.a[P], 1, &g_mono_hammer);
    press(P, IN_LIGHT | IN_SWITCH);           /* same frame: the light wins (3.2) */
    step();
    EXPECT_EQ(c.a[P].act, ACT_LIGHT1);
    steps(30);                                 /* the press expired in startup / active */
    EXPECT(c.a[P].moves == &g_katana);
    release_all();

    setup(1000, 0);
    combat_equip_melee(&c.a[P], 1, &g_mono_hammer);
    press(P, IN_LIGHT);
    steps(5);                                  /* frames 1-5 startup */
    press(P, IN_SWITCH);
    for (int s = 6; s <= 8; s++) { step(); EXPECT_EQ(c.a[P].act, ACT_LIGHT1); }   /* active 6-8 */
    step();                                    /* recovery frame 1 */
    EXPECT_EQ(c.a[P].act, ACT_SWITCH);
    EXPECT(c.a[P].moves == &g_mono_hammer);
    release_all();
    steps(8);
    press(P, IN_LIGHT);                        /* the chain does not carry over */
    step();
    EXPECT_EQ(c.a[P].act, ACT_LIGHT1);
}

TEST(switch_from_shot_and_dash_recovery_not_from_guard) {
    setup(1000, 0);
    combat_equip_melee(&c.a[P], 1, &g_mono_hammer);
    press(P, IN_SHOOT);
    step();
    press(P, IN_SWITCH);
    steps(3);                                  /* frames 2-4: the bullet leaves on frame 4 */
    EXPECT_EQ(c.a[P].act, ACT_SHOOT);
    step();
    EXPECT_EQ(c.a[P].act, ACT_SWITCH);
    release_all();

    setup(1000, 0);
    combat_equip_melee(&c.a[P], 1, &g_mono_hammer);
    press(P, IN_DASH);
    steps(10);
    press(P, IN_SWITCH);                       /* buffered until the dash's recovery (frame 15) */
    steps(4);
    EXPECT_EQ(c.a[P].act, ACT_DASH);
    step();
    EXPECT_EQ(c.a[P].act, ACT_SWITCH);
    release_all();

    setup(1000, 0);
    combat_equip_melee(&c.a[P], 1, &g_mono_hammer);
    press(P, IN_GUARD);
    step();
    for (int s = 0; s < 8; s++) { press(P, IN_SWITCH); hold(P, IN_GUARD); step(); }
    EXPECT_EQ(c.a[P].act, ACT_GUARD);
    EXPECT(c.a[P].moves == &g_katana);
}

TEST(switch_lasts_8_own_frames_in_enemy_overdrive) {
    setup(1000, 0);
    combat_equip_melee(&c.a[P], 1, &g_mono_hammer);
    c.a[E].od_active = 1;
    c.a[E].od = 100 * FX_ONE;                  /* player runs at 0.5 (F1) */
    press(P, IN_SWITCH);
    int n = 0;
    do { step(); n++; } while (c.a[P].act == ACT_SWITCH && n < 40);
    EXPECT_EQ(n, 16);                          /* 8 own frames = 16 steps at 0.5 */
}

TEST(walking_continues_during_the_switch) {
    setup(1000, 0);
    combat_equip_melee(&c.a[P], 1, &g_mono_hammer);
    press(P, IN_SWITCH);
    in[P].mx = 1;
    steps(8);
    EXPECT(fabsf(c.a[P].x - 8 * 1.8f) < 0.01f);
}

/* ------------------------------------------------------------------ mono hammer (V35-V37) */

TEST(hammer_is_slow_heavy_and_armored) {
    const Moveset *h = &g_mono_hammer, *k = &g_katana;
    EXPECT(h->act[ACT_LIGHT1].startup >= 2 * k->act[ACT_LIGHT1].startup);
    EXPECT(h->act[ACT_LIGHT1].damage >= 18 && h->act[ACT_LIGHT1].poise >= 18);
    EXPECT(h->act[ACT_LIGHT3].startup == 0 && h->act[ACT_LIGHT3].active == 0);   /* two-hit chain */
    EXPECT(h->act[ACT_HEAVY].flags & AF_SUPERARMOR);
    EXPECT(h->act[ACT_HEAVY_COMBO].flags & AF_SUPERARMOR);
    EXPECT_EQ(h->charge_max, 60);
    EXPECT_EQ(h->charge_levels, 3);
    EXPECT_EQ(k->charge_max, 40);              /* the katana keeps 4.1 */
    EXPECT_EQ(k->charge_levels, 0);
    EXPECT_EQ(k->charge_dmg, 38);
    EXPECT_EQ(k->charge_poise, 48);
}

/* hold the heavy `charge` frames past its startup, then let go; returns damage and hits */
static int heavy_hits;
static int heavy_damage(const Moveset *m, int charge) {
    setup(30, 0);
    combat_equip_melee(&c.a[P], 0, m);
    int startup = m->act[ACT_HEAVY].startup;
    press(P, IN_HEAVY);
    for (int s = 0; s < startup - 1 + charge; s++) { hold(P, IN_HEAVY); step(); }
    release_all();
    steps(40);
    heavy_hits = combat_count(&c, EV_HIT);
    return 500 - c.a[E].hp;
}

TEST(hammer_charge_has_three_levels) {
    EXPECT_EQ(heavy_damage(&g_mono_hammer, 0), 30);
    EXPECT_EQ(heavy_damage(&g_mono_hammer, 19), 30);
    EXPECT_EQ(heavy_damage(&g_mono_hammer, 20), 40);
    EXPECT_EQ(heavy_damage(&g_mono_hammer, 39), 40);
    EXPECT_EQ(heavy_damage(&g_mono_hammer, 40), 50);
    EXPECT_EQ(heavy_damage(&g_mono_hammer, 60), 60);
    EXPECT_EQ(heavy_damage(&g_mono_hammer, 90), 60);   /* the charge stops at 60 */
    EXPECT_EQ(heavy_damage(&g_katana, 20), 31);        /* katana: smooth, 24 + 14 x 20/40 */
}

TEST(charge_level_is_reported_while_holding) {
    setup(1000, 0);
    combat_equip_melee(&c.a[P], 0, &g_mono_hammer);
    press(P, IN_HEAVY);
    int startup = g_mono_hammer.act[ACT_HEAVY].startup;
    for (int s = 0; s < startup - 1 + 19; s++) { hold(P, IN_HEAVY); step(); }
    EXPECT_EQ(combat_charge_level(&c.a[P]), 0);
    hold(P, IN_HEAVY); step();
    EXPECT_EQ(combat_charge_level(&c.a[P]), 1);
    for (int s = 0; s < 40; s++) { hold(P, IN_HEAVY); step(); }
    EXPECT_EQ(combat_charge_level(&c.a[P]), 3);
}

/* enemies in front, beside, far behind (only a charged reach) and one out of reach */
static int slam_hits(const Moveset *m, int charge) {
    setup(30, 0);
    combat_add(&c, &g_punk_knife, 1, 500, 500, -55, 0);
    combat_add(&c, &g_punk_knife, 1, 500, 500, 0, 30);
    combat_add(&c, &g_punk_knife, 1, 500, 500, 0, -75);
    combat_equip_melee(&c.a[P], 0, m);
    int startup = m->act[ACT_HEAVY].startup;
    press(P, IN_HEAVY);
    for (int s = 0; s < startup - 1 + charge; s++) { hold(P, IN_HEAVY); step(); }
    release_all();
    steps(40);
    EXPECT_EQ(c.a[4].hp, 500);
    return combat_count(&c, EV_HIT);
}

TEST(full_hammer_charge_slams_all_around) {
    EXPECT_EQ(slam_hits(&g_mono_hammer, 60), 3);
    EXPECT_EQ(slam_hits(&g_mono_hammer, 0), 1);     /* uncharged: only the front */
    EXPECT_EQ(slam_hits(&g_katana, 40), 1);         /* the katana never sweeps */
}

TEST(hammer_heavy_keeps_going_through_a_punk_hit) {
    setup(20, 0);
    combat_equip_melee(&c.a[P], 0, &g_mono_hammer);
    press(P, IN_HEAVY);
    press(E, IN_LIGHT);
    for (int s = 0; s < 18; s++) { hold(P, IN_HEAVY); step(); }   /* the punk's light hits on frame 17 */
    EXPECT_EQ(c.a[P].hp, 92);
    EXPECT_EQ(c.a[P].poise, 55 * FX_ONE);       /* 10 poise halved */
    EXPECT_EQ(c.a[P].act, ACT_HEAVY);
    EXPECT_EQ(combat_count(&c, EV_INTERRUPT), 0);

    setup(20, 0);                               /* a charging katana is cut off by the same hit */
    press(P, IN_HEAVY);
    press(E, IN_LIGHT);
    for (int s = 0; s < 18; s++) { hold(P, IN_HEAVY); step(); }
    EXPECT_EQ(combat_count(&c, EV_INTERRUPT), 1);
}

/* ------------------------------------------------------------------ shotgun (V38, V39) */

TEST(shotgun_fires_a_fan_of_6_pellets_for_one_shell) {
    setup(1000, 300);
    combat_equip_gun(&c.a[P], &shotgun);
    EXPECT_EQ(c.a[P].ammo, 4);
    press(P, IN_SHOOT);
    int first = shotgun.startup + 1;
    steps(first);
    EXPECT_EQ(combat_projectiles(&c), 6);
    EXPECT_EQ(c.a[P].ammo, 3);
    EXPECT_EQ(combat_count(&c, EV_SHOT), 1);
    float lo = 0, hi = 0;
    for (int k = 0; k < CB_MAX_PROJ; k++) {
        if (!c.p[k].alive) continue;
        float ang = atan2f(c.p[k].dy, c.p[k].dx) * 180.0f / 3.14159265f;
        if (ang < lo) lo = ang;
        if (ang > hi) hi = ang;
    }
    EXPECT(fabsf(lo + 15.0f) < 0.01f && fabsf(hi - 15.0f) < 0.01f);
}

static int pellets_hitting(float d) {
    setup(d, 0);
    combat_equip_gun(&c.a[P], &shotgun);
    press(P, IN_SHOOT);
    step();
    release_all();                               /* B20, V64: a held trigger would fire on by itself */
    steps(59);
    return combat_count(&c, EV_HIT);
}

TEST(shotgun_pellets_that_hit_fall_with_distance) {
    EXPECT_EQ(pellets_hitting(30), 6);
    EXPECT_EQ(pellets_hitting(55), 4);
    EXPECT_EQ(pellets_hitting(100), 2);
    EXPECT_EQ(pellets_hitting(140), 0);         /* range 110 */
}

TEST(shotgun_point_blank_staggers_a_punk_the_pistol_does_not) {
    setup(30, 0);
    c.a[E].hp = c.a[E].hp_max = 40;
    c.a[E].poise = c.a[E].poise_max = 30 * FX_ONE;
    combat_equip_gun(&c.a[P], &shotgun);
    press(P, IN_SHOOT);
    steps(20);
    EXPECT_EQ(combat_count(&c, EV_STAGGER), 1);
    EXPECT_EQ(combat_count(&c, EV_HIT), 6);
    EXPECT_EQ(c.a[E].hp, 40 - 5 * 4 - 5);      /* pellet 5 breaks the poise, pellet 6 hits the stagger x1.25 */

    setup(30, 0);
    c.a[E].poise = c.a[E].poise_max = 30 * FX_ONE;
    press(P, IN_SHOOT);
    steps(20);
    EXPECT_EQ(combat_count(&c, EV_STAGGER), 0);
}

/* ------------------------------------------------------------------ registry and equip */

TEST(weapon_registry_finds_definitions_and_names) {
    for (int i = 0; i < WPN_COUNT; i++) {
        const WeaponDef *w = weapon_get((WeaponId)i);
        EXPECT(w != 0);
        if (!w) continue;
        EXPECT_EQ(w->id, i);
        EXPECT(w->name && w->name[0]);
        EXPECT(w->kind == WK_MELEE ? w->melee != 0 && w->gun == 0 : w->gun != 0 && w->melee == 0);
    }
    EXPECT(weapon_get(WPN_COUNT) == 0);
    EXPECT(weapon_get(WPN_NONE) == 0);
    EXPECT(weapon_get(WPN_SHOTGUN) && weapon_get(WPN_SHOTGUN)->gun == &g_shotgun);
    EXPECT_EQ(weapon_of_melee(&g_mono_hammer), WPN_MONO_HAMMER);
    EXPECT_EQ(weapon_of_gun(&g_pistol), WPN_PISTOL);
    EXPECT_EQ(weapon_of_gun(&shotgun), WPN_NONE);
    EXPECT(strcmp(weapon_melee_name(&g_katana), "KATANA") == 0);
    EXPECT(strcmp(weapon_gun_name(&g_shotgun), "SHOTGUN") == 0);
    EXPECT(strcmp(weapon_melee_name(0), "-") == 0);
    EXPECT(weapon_get(WPN_KATANA)->player && !weapon_get(WPN_PUNK_KNIFE)->player);
}

TEST(equip_api_puts_weapons_into_slots) {
    setup(1000, 0);
    Actor *a = &c.a[P];
    EXPECT(a->melee[0] == &g_katana && a->melee[1] == 0);
    EXPECT(weapon_equip(a, WPN_SHOTGUN, 0));
    EXPECT(a->gun == &g_shotgun && a->ammo == g_shotgun.mag);
    EXPECT(weapon_equip(a, WPN_MONO_HAMMER, 1));
    EXPECT(a->melee[1] == &g_mono_hammer && a->moves == &g_katana);
    EXPECT(!weapon_equip(a, WPN_MONO_HAMMER, 2));
    EXPECT(!weapon_equip(a, WPN_NONE, 0));
    press(P, IN_SWITCH);
    step();
    EXPECT(a->moves == &g_mono_hammer);
    combat_equip_melee(a, 1, 0);                /* emptying the active slot goes back to slot 0 */
    EXPECT(a->moves == &g_katana && a->melee_slot == 0);
    combat_equip_melee(a, 0, &g_mono_hammer);   /* the active slot: the new weapon at once */
    EXPECT(a->moves == &g_mono_hammer);
    combat_equip_gun(a, 0);
    EXPECT(a->gun == 0);
}

/* ------------------------------------------------------------------ game hooks */

TEST(pad_down_is_the_weapon_switch) {
    InputState s;
    input_init(&s);
    PadOut o = input_map(&s, PAD_DOWN, PAD_DOWN, 128, 128, 0);
    EXPECT(o.intent.pressed & IN_SWITCH);
    EXPECT(o.intent.held & IN_SWITCH);
}

static Game s_g;
static unsigned s_prev;
static void pad(unsigned held) { game_update(&s_g, held, held & ~s_prev, 128, 128); s_prev = held; }
static void tap(unsigned b) { pad(b); pad(0); }

TEST(debug_menu_equips_the_second_melee_and_the_gun_for_every_run) {
    combat_tuning_reset();
    game_init(&s_g);
    s_prev = 0;
    const Actor *p = &s_g.cb.a[s_g.player];
    EXPECT(p->moves == &g_katana && p->melee[1] == 0 && p->gun == &g_pistol);
    tap(PAD_SELECT);
    while (s_g.dbg.sel != DBG_MELEE2) tap(PAD_DOWN);
    tap(PAD_RIGHT);
    EXPECT(p->melee[1] == &g_mono_hammer);
    while (s_g.dbg.sel != DBG_GUN) tap(PAD_DOWN);
    tap(PAD_RIGHT);
    EXPECT(p->gun == &g_shotgun && p->ammo == g_shotgun.mag);
    tap(PAD_SELECT);
    tap(PAD_START);                             /* next tester: a new run keeps the debug loadout */
    tap(PAD_SELECT);
    p = &s_g.cb.a[s_g.player];
    EXPECT(p->melee[1] == &g_mono_hammer && p->gun == &g_shotgun);
    tap(PAD_START);
    tap(PAD_DOWN);                              /* and down switches in the fight */
    EXPECT(p->moves == &g_mono_hammer);
}
