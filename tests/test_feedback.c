/* User playtest 2026-12-23 (B20): fairer guard drone (V61-V63), hold to auto-fire (V64),
 * drones only as assistance (R71-R73), and the drone swarm with one shared hurtbox (V65-V67, R74). */
#include <math.h>
#include <string.h>
#include "test.h"
#include "combat/combat.h"
#include "combat/ai.h"
#include "game/game.h"

static Combat c;
static Intent in[CB_MAX_ACTORS];
enum { P = 0, D = 1 };

static void press(int i, unsigned bits) { in[i].pressed |= (uint16_t)bits; in[i].held |= (uint16_t)bits; }
static void step(void) {
    combat_step(&c, in);
    for (int i = 0; i < CB_MAX_ACTORS; i++) in[i].pressed = 0, in[i].held = 0;
}
/* player at the origin facing +x, a guard drone at (x, y) */
static void drone_at(float x, float y) {
    combat_tuning_reset();
    combat_init(&c);
    combat_add(&c, &g_katana, 0, 100, 60, 0, 0);
    c.a[P].is_player = 1;
    combat_add(&c, &g_punk_knife, 1, 30, 0, x, y);
    c.a[D].face_x = -1;
    combat_give_gun(&c, D, &g_drone_gun);
    combat_make_drone(&c.a[D]);
    memset(in, 0, sizeof(in));
}

/* ------------------------------------------------------------ V61: bigger hurtbox */

TEST(drone_setup_has_big_hurtbox_and_slow_legs) {
    drone_at(100, 0);
    const Actor *d = &c.a[D];
    EXPECT(d->hover);
    EXPECT_EQ(d->parry_stagger, 2);
    EXPECT(d->machine);
    EXPECT(d->hurt == CB_DRONE_HURT);
    EXPECT(CB_DRONE_HURT >= 10.0f);
    EXPECT_EQ(d->mods.move_pct, CB_DRONE_MOVE_PCT);
    EXPECT(CB_DRONE_MOVE_PCT <= -40);
}

/* the katana's light reaches 34 E; the drone's hurtbox adds 10: at 42 E a low drone is hit */
TEST(drone_blade_reaches_its_bigger_hurtbox) {
    drone_at(42, 0);
    c.a[D].low_left = 60 * FX_ONE;
    press(P, IN_LIGHT);
    for (int s = 0; s < 12; s++) { c.a[D].low_left = 60 * FX_ONE; step(); }
    EXPECT(combat_count(&c, EV_HIT) >= 1);
    /* a body without the hurtbox at the same distance is missed (the rule is the drone's) */
    drone_at(42, 0);
    c.a[D].hurt = 0;
    press(P, IN_LIGHT);
    for (int s = 0; s < 12; s++) { c.a[D].low_left = 60 * FX_ONE; step(); }
    EXPECT_EQ(combat_count(&c, EV_HIT), 0);
}

/* a bullet that passes 17 E beside its centre still hits it (body 8 + bullet 3 + hurtbox 10 = 21) */
TEST(drone_bullets_hit_its_bigger_hurtbox) {
    static GunDef straight;
    straight = g_pistol; straight.assist = 0; straight.crit_pct = 0;
    drone_at(100, 17);
    combat_give_gun(&c, P, &straight);
    press(P, IN_SHOOT);
    for (int s = 0; s < 40; s++) step();
    EXPECT_EQ(combat_count(&c, EV_HIT), 1);
    drone_at(100, 17);
    c.a[D].hurt = 0;
    combat_give_gun(&c, P, &straight);
    press(P, IN_SHOOT);
    for (int s = 0; s < 40; s++) step();
    EXPECT_EQ(combat_count(&c, EV_HIT), 0);
}

/* the shock trail (V50) also reaches the bigger hurtbox of a low drone: 18 E beside the path */
TEST(drone_shock_trail_reaches_its_bigger_hurtbox) {
    for (int k = 0; k < 2; k++) {
        drone_at(30, 18);
        if (k) c.a[D].hurt = 0;
        ActorMods m;
        memset(&m, 0, sizeof(m));
        m.flags = AMF_SHOCK_TRAIL;
        combat_set_mods(&c.a[P], &m);
        press(P, IN_DASH);
        in[P].mx = 1;
        for (int s = 0; s < 16; s++) { c.a[D].low_left = 60 * FX_ONE; step(); }
        EXPECT_EQ(c.a[D].hp, k ? 30 : 30 - CB_TRAIL_DMG);
    }
}

/* ------------------------------------------------------------ V62: slower */

TEST(drone_walks_at_60_percent) {
    drone_at(100, 0);
    float x0 = c.a[D].x;
    for (int s = 0; s < 60; s++) { in[D].mx = 1; step(); }
    float v = (c.a[D].x - x0) / 60.0f;
    EXPECT(fabsf(v - 1.08f) < 0.02f);
}

TEST(drone_game_spawn_uses_the_drone_setup) {
    static Game g;
    game_init(&g);
    int id = game_debug_spawn(&g, AI_DRONE);
    EXPECT(id >= 0);
    EXPECT(g.cb.a[id].hurt == CB_DRONE_HURT);
    EXPECT_EQ(g.cb.a[id].mods.move_pct, CB_DRONE_MOVE_PCT);
}

/* ------------------------------------------------------------ V63: low more often, heavies reach up */

TEST(drone_flies_low_during_its_whole_shot) {
    drone_at(100, 0);
    EXPECT(combat_flies_high(&c.a[D]));
    press(D, IN_SHOOT);
    step();
    EXPECT_EQ(c.a[D].act, ACT_SHOOT);
    EXPECT(!combat_flies_high(&c.a[D]));         /* the red laser is the window */
    for (int s = 2; s <= 33; s++) { step(); EXPECT(!combat_flies_high(&c.a[D])); }
    step();                                      /* the shot leaves: 45 more frames low */
    EXPECT_EQ(combat_count(&c, EV_SHOT), 1);
    for (int s = 0; s < 43; s++) { step(); EXPECT(!combat_flies_high(&c.a[D])); }
    step(); step();                              /* as V17: up again 45 frames after the shot */
    EXPECT(combat_flies_high(&c.a[D]));
}

TEST(drone_heavy_reaches_it_while_high) {
    drone_at(30, 0);
    EXPECT(combat_flies_high(&c.a[D]));
    press(P, IN_HEAVY);
    in[P].held = 0;                              /* a tap: no charge */
    for (int s = 0; s < 30; s++) step();
    EXPECT(combat_count(&c, EV_HIT) >= 1);
    EXPECT(c.a[D].hp < 30);
}

TEST(drone_light_still_passes_under_it_high) {
    drone_at(30, 0);
    press(P, IN_LIGHT);
    for (int s = 0; s < 30; s++) step();
    EXPECT_EQ(combat_count(&c, EV_HIT), 0);
}

/* ------------------------------------------------------------ V64: hold to auto-fire */

static void lone_gunner(const GunDef *g) {
    combat_tuning_reset();
    combat_init(&c);
    combat_add(&c, &g_katana, 0, 100, 60, 0, 0);
    c.a[P].is_player = 1;
    combat_add(&c, &g_punk_knife, 1, 1000, 1000, 0, 400);   /* far away and out of range: nobody is hit */
    combat_give_gun(&c, P, g);
    memset(in, 0, sizeof(in));
}
/* holds circle for `frames` steps (pressed on the first); returns the shot count, fills at[] */
static int hold_circle(int frames, int *at, int max) {
    int n = 0;
    for (int s = 0; s < frames; s++) {
        if (s == 0) press(P, IN_SHOOT); else in[P].held = IN_SHOOT;
        int k = combat_count(&c, EV_SHOT);
        step();
        if (combat_count(&c, EV_SHOT) > k && n < max) at[n++] = s;
    }
    return n;
}

TEST(autofire_pistol_holds_its_own_cadence) {
    int at[16];
    lone_gunner(&g_pistol);
    int n = hold_circle(100, at, 16);
    EXPECT(n >= 7);
    for (int k = 1; k < n; k++) EXPECT_EQ(at[k] - at[k - 1], combat_gun_frames(&g_pistol));   /* 13 frames */
    EXPECT_EQ(combat_gun_frames(&g_pistol), 13);
}

TEST(autofire_shotgun_holds_its_pump_rate) {
    int at[16];
    lone_gunner(&g_shotgun);
    int n = hold_circle(100, at, 16);
    EXPECT_EQ(n, 4);                             /* the 4-shell magazine */
    for (int k = 1; k < n; k++) EXPECT_EQ(at[k] - at[k - 1], combat_gun_frames(&g_shotgun));   /* 29 frames */
    EXPECT_EQ(combat_gun_frames(&g_shotgun), 29);
}

/* a tap shorter than the cadence fires exactly once, as before */
TEST(autofire_a_tap_still_fires_once) {
    int at[16];
    for (int len = 1; len <= 12; len++) {
        lone_gunner(&g_pistol);
        hold_circle(len, at, 16);
        for (int s = 0; s < 80; s++) step();
        EXPECT_EQ(combat_count(&c, EV_SHOT), 1);
    }
    /* quick taps every 13 frames give the same rhythm as holding */
    lone_gunner(&g_pistol);
    for (int s = 0; s < 52; s++) { if (s % 13 == 0) press(P, IN_SHOOT); step(); }
    EXPECT_EQ(combat_count(&c, EV_SHOT), 4);
}

TEST(autofire_stops_when_let_go) {
    int at[16];
    lone_gunner(&g_pistol);
    int n = hold_circle(30, at, 16);
    EXPECT_EQ(n, 3);                             /* frames 0, 13, 26 */
    for (int s = 0; s < 100; s++) step();
    EXPECT_EQ(combat_count(&c, EV_SHOT), 3);
}

/* weaving still needs a press: a held trigger waits until a light has ended */
TEST(autofire_does_not_weave_out_of_a_light) {
    lone_gunner(&g_pistol);
    int shots_in_light = 0, light_seen = 0;
    for (int s = 0; s < 80; s++) {
        if (s == 0) press(P, IN_SHOOT); else in[P].held = IN_SHOOT;
        if (s == 20) press(P, IN_LIGHT);
        ActionId before = c.a[P].act;
        step();
        if (before == ACT_LIGHT1) light_seen = 1;
        if (before == ACT_LIGHT1 && c.a[P].act == ACT_SHOOT) shots_in_light++;   /* a shot out of the light */
    }
    EXPECT(light_seen);
    EXPECT_EQ(shots_in_light, 0);
    EXPECT(combat_count(&c, EV_SHOT) >= 4);      /* and fires on after the light */
}

/* holding through an empty magazine: one reload, then the held trigger fires on */
TEST(autofire_empty_mag_reloads_once_then_goes_on) {
    int at[40];
    lone_gunner(&g_pistol);
    int n = hold_circle(12 * 13 + 45 + 13 * 3, at, 40);
    EXPECT_EQ(combat_count(&c, EV_RELOAD), 1);
    EXPECT(n >= 14 && n <= 16);
    EXPECT(at[12] - at[11] >= g_pistol.reload);  /* the reload sits between shot 12 and 13 */
    /* held on and on: exactly one reload per magazine, never a loop of reloads */
    lone_gunner(&g_pistol);
    n = hold_circle(600, at, 40);
    int mags = (n + g_pistol.mag - 1) / g_pistol.mag;
    EXPECT_EQ(combat_count(&c, EV_RELOAD), n % g_pistol.mag ? mags - 1 : mags);
}

/* a press during the reload, held: the shot comes when the gun is ready */
TEST(autofire_held_through_a_reload_fires_when_ready) {
    lone_gunner(&g_pistol);
    c.a[P].ammo = 0;
    c.a[P].reload = 20 * FX_ONE;
    int at[4];
    int n = hold_circle(40, at, 4);
    EXPECT(n >= 1);
    EXPECT(at[0] >= 19 && at[0] <= 24);
}

/* the AI presses for one frame: its shots stay exactly as before */
TEST(autofire_one_frame_presses_unchanged_for_the_ai) {
    lone_gunner(&g_jackal_pistol);
    press(P, IN_SHOOT);
    for (int s = 0; s < 200; s++) step();
    EXPECT_EQ(combat_count(&c, EV_SHOT), 3);     /* one burst */
}

/* ------------------------------------------------------------ R71-R73: drones only as assistance */
#include "run/runmap.h"

TEST(runmap_drones_one_per_wave_two_at_the_top_tier) {
    EXPECT_EQ(runmap_wave_drones(0), 0);
    EXPECT_EQ(runmap_wave_drones(1), 0);
    EXPECT_EQ(runmap_wave_drones(2), 1);
    EXPECT_EQ(runmap_wave_drones(3), 1);
    EXPECT_EQ(runmap_wave_drones(RUN_TIER_MAX), 2);
    EXPECT_EQ(RUN_ROOM_DRONES, 3);
}

TEST(runmap_drones_come_only_with_other_enemies_and_a_room_cap) {
    RunMap m;
    int bad_wave = 0, alone = 0, bad_room = 0, budget = 0, drones = 0, waves_with = 0;
    for (uint32_t s = 0; s < 2000; s++) {
        runmap_generate(&m, s * 2654435761u + 99u);
        for (int r = 0; r < m.nrooms; r++) {
            const Room *R = &m.room[r];
            int room = 0;
            if (runmap_room_cost(R) != runmap_room_budget(R)) budget++;
            for (int w = 0; w < R->nwaves; w++) {
                const RoomWave *W = &R->wave[w];
                int d = W->n[AI_DRONE];
                if (d > runmap_wave_drones(R->tier)) bad_wave++;
                if (d && runmap_wave_count(W) <= d) alone++;
                room += d;
                drones += d;
                waves_with += d > 0;
            }
            if (room > RUN_ROOM_DRONES) bad_room++;
        }
    }
    EXPECT_EQ(bad_wave, 0);
    EXPECT_EQ(alone, 0);
    EXPECT_EQ(bad_room, 0);
    EXPECT_EQ(budget, 0);                        /* gunslingers take the drones' places: budgets stay exact */
    EXPECT(drones > 1000);                       /* still there, as assistance */
    EXPECT(waves_with > 1000);
}

/* the arena (waves mode): one drone at most per wave, always with others */
TEST(arena_waves_bring_one_drone_at_most) {
    static Game g;
    game_init(&g);
    int seen = 0;
    for (int w = 1; w <= 16; w++) {
        int d = 0, n = 0;
        for (int i = 0; i < g.cb.n; i++) {
            if (i == g.player || !g.cb.a[i].alive) continue;
            n++;
            d += g.ai.b[i].kind == AI_DRONE;
        }
        EXPECT(d <= 1);
        if (d) EXPECT(n > d);
        seen += d;
        for (int i = 0; i < g.cb.n; i++)
            if (i != g.player && g.cb.a[i].alive) g.cb.a[i].hp = 0, g.cb.a[i].alive = 0;
        for (int f = 0; f < WAVE_PAUSE + 2; f++) game_update(&g, 0, 0, 128, 128);
    }
    EXPECT(seen >= 8);
}

/* ------------------------------------------------------------ V65-V67, R74: the drone swarm */
#include "progress/progress.h"

TEST(swarm_kind_is_appended_after_razor) {
    EXPECT_EQ(AI_SWARM, AI_RAZOR + 1);
    EXPECT_EQ(AI_BOSS, AI_SWARM + 1);            /* B21: the boss comes after the swarm */
    EXPECT_EQ(AI_KIND_COUNT, AI_ENFORCER + 1);   /* B24: the Enforcer after the boss (V78) */
    EXPECT_EQ((int)sizeof(((RoomWave *)0)->n), AI_KIND_COUNT);
}

static Game s_g;
static int swarm_spawn(void) {
    game_init(&s_g);
    return game_debug_spawn(&s_g, AI_SWARM);
}

TEST(swarm_spawns_as_one_actor_with_a_big_hurtbox) {
    int id = swarm_spawn();
    EXPECT(id >= 0);
    const Actor *a = &s_g.cb.a[id];
    EXPECT_EQ(s_g.ai.b[id].kind, AI_SWARM);
    EXPECT_EQ(game_enemies_alive(&s_g), 4);      /* wave 1 (3 punks) + the one swarm actor */
    EXPECT_EQ(a->hp, 70);                        /* more than a drone (30) */
    EXPECT_EQ(a->poise_max, 0);
    EXPECT(!a->hover);                           /* a low cloud: every blade reaches it */
    EXPECT(a->machine);
    EXPECT_EQ(a->parry_stagger, CB_SWARM_PARRIES);
    EXPECT(a->hurt == CB_SWARM_HURT);
    EXPECT(CB_SWARM_HURT > CB_DRONE_HURT);
    EXPECT_EQ(a->mods.move_pct, CB_SWARM_MOVE_PCT);
    EXPECT(a->gun == &g_drone_gun);
}

TEST(swarm_drawn_drones_fall_with_its_hp) {
    Actor a;
    memset(&a, 0, sizeof(a));
    a.alive = 1; a.hp_max = 70;
    a.hp = 70; EXPECT_EQ(combat_swarm_drones(&a), 5);
    a.hp = 57; EXPECT_EQ(combat_swarm_drones(&a), 5);
    a.hp = 56; EXPECT_EQ(combat_swarm_drones(&a), 4);
    a.hp = 29; EXPECT_EQ(combat_swarm_drones(&a), 3);
    a.hp = 14; EXPECT_EQ(combat_swarm_drones(&a), 1);
    a.hp = 1;  EXPECT_EQ(combat_swarm_drones(&a), 1);
    a.hp = 0; a.alive = 0; EXPECT_EQ(combat_swarm_drones(&a), 0);
    a.alive = 1; a.hp_max = 196; a.hp = 196; EXPECT_EQ(combat_swarm_drones(&a), 5);   /* tier HP scaling */
}

/* one shared hurtbox: a bullet 28 E beside the centre still hits (8 + 3 + 20 = 31) */
TEST(swarm_bullets_hit_the_shared_hurtbox) {
    static GunDef straight;
    straight = g_pistol; straight.assist = 0; straight.crit_pct = 0;
    drone_at(100, 28);
    c.a[D].hover = 0;
    combat_make_swarm(&c.a[D]);
    combat_give_gun(&c, P, &straight);
    press(P, IN_SHOOT);
    for (int s = 0; s < 40; s++) step();
    EXPECT_EQ(combat_count(&c, EV_HIT), 1);
}

/* the katana light (34 E) reaches it at 50 E; a shotgun blast is many hits on ONE actor */
TEST(swarm_blade_and_pellets_hit_one_body) {
    drone_at(50, 0);
    combat_make_swarm(&c.a[D]);
    c.a[D].hp = c.a[D].hp_max = 70;
    press(P, IN_LIGHT);
    for (int s = 0; s < 12; s++) step();
    EXPECT_EQ(combat_count(&c, EV_HIT), 1);
    drone_at(40, 0);
    combat_make_swarm(&c.a[D]);
    c.a[D].hp = c.a[D].hp_max = 70;
    combat_give_gun(&c, P, &g_shotgun);
    press(P, IN_SHOOT);
    for (int s = 0; s < 20; s++) step();
    EXPECT(combat_count(&c, EV_HIT) >= 5);       /* nearly every pellet finds the cloud */
    for (int k = 0; k < c.nev; k++) if (c.ev[k].type == EV_HIT) EXPECT_EQ(c.ev[k].dst, D);
    EXPECT(c.a[D].alive);
}

/* it shoots like a drone, but slower: one shot every 150 frames */
TEST(swarm_fires_every_150_frames) {
    static Combat cb;
    static Ai ai;
    static Intent io[CB_MAX_ACTORS];
    combat_tuning_reset();
    combat_init(&cb);
    combat_add(&cb, &g_katana, 0, 100000, 100000, 0, 0);
    cb.a[0].is_player = 1;
    ai_init(&ai, 0);
    int e = combat_add(&cb, &g_punk_knife, 1, 70, 0, 150, 0);
    combat_give_gun(&cb, e, &g_drone_gun);
    combat_make_swarm(&cb.a[e]);
    ai_add(&ai, e, AI_SWARM, 7);
    int at[8], n = 0, bad = 0;
    for (int s = 0; s < 900 && n < 6; s++) {
        memset(io, 0, sizeof(io));
        ai_step(&ai, &cb, io);
        int k = combat_count(&cb, EV_SHOT);
        combat_step(&cb, io);
        if (combat_count(&cb, EV_SHOT) > k) at[n++] = s;
        bad |= cb.a[e].act == ACT_DASH || (cb.a[e].act >= ACT_LIGHT1 && cb.a[e].act <= ACT_DASH_ATTACK);
    }
    EXPECT(n >= 4);
    for (int k = 1; k < n; k++) EXPECT_EQ(at[k] - at[k - 1], 150);
    EXPECT(!bad);
}

TEST(swarm_in_the_debug_spawn_menu) {
    game_init(&s_g);
    char line[48];
    s_g.dbg.spawn = 4;
    game_menu_line(DBG_SPAWN, &s_g, line, sizeof(line));
    EXPECT(strstr(line, "SWARM") != 0);
}

TEST(swarm_gives_xp_and_loot) {
    EXPECT(progress_xp_for_kill(AI_SWARM) > progress_xp_for_kill(AI_DRONE));
    static Progress pr;
    memset(&pr, 0, sizeof(pr));
    pr.rng_loot = 12345;
    int cr = 0;
    for (int k = 0; k < 50; k++) cr += progress_roll_drop(&pr, AI_SWARM).credits;
    EXPECT(cr > 0);
}

/* R74: rare, only from tier 3, at most one per room, and drones stay away from its room */
TEST(runmap_swarm_rare_from_tier_3_one_per_room_no_drones_beside_it) {
    RunMap m;
    int low = 0, many = 0, with_drones = 0, deep = 0, swarm_rooms = 0, maps_with = 0, budget = 0;
    for (uint32_t s = 0; s < 2000; s++) {
        runmap_generate(&m, s * 2654435761u + 99u);
        int any = 0;
        for (int r = 0; r < m.nrooms; r++) {
            const Room *R = &m.room[r];
            int sw = runmap_room_swarms(R), dr = 0;
            for (int w = 0; w < R->nwaves; w++) {
                dr += R->wave[w].n[AI_DRONE];
                if (R->wave[w].n[AI_SWARM] && runmap_wave_count(&R->wave[w]) <= 1) with_drones++;   /* never alone */
            }
            if (runmap_room_cost(R) != runmap_room_budget(R)) budget++;
            if (sw && R->tier < RUN_SWARM_TIER) low++;
            if (sw > 1) many++;
            if (sw && dr) with_drones++;
            if (R->tier >= RUN_SWARM_TIER && R->nwaves) { deep++; swarm_rooms += sw > 0; }
            any |= sw > 0;
        }
        maps_with += any;
    }
    EXPECT_EQ(low, 0);
    EXPECT_EQ(many, 0);
    EXPECT_EQ(with_drones, 0);
    EXPECT_EQ(budget, 0);
    EXPECT(deep > 0);
    EXPECT(swarm_rooms * 100 >= deep * 20 && swarm_rooms * 100 <= deep * 45);   /* rare: about a third */
    EXPECT(maps_with > 400);
}

/* the arena: wave 8, 12, 16 ... bring the swarm instead of the drone */
TEST(arena_swarm_replaces_the_drone_every_4th_wave_from_8) {
    game_init(&s_g);
    for (int w = 1; w <= 12; w++) {
        int sw = 0, dr = 0;
        for (int i = 0; i < s_g.cb.n; i++) {
            if (i == s_g.player || !s_g.cb.a[i].alive) continue;
            sw += s_g.ai.b[i].kind == AI_SWARM;
            dr += s_g.ai.b[i].kind == AI_DRONE;
        }
        EXPECT_EQ(sw, w >= 8 && w % 4 == 0);
        if (sw) EXPECT_EQ(dr, 0);
        for (int i = 0; i < s_g.cb.n; i++)
            if (i != s_g.player && s_g.cb.a[i].alive) s_g.cb.a[i].hp = 0, s_g.cb.a[i].alive = 0;
        for (int f = 0; f < WAVE_PAUSE + 2; f++) game_update(&s_g, 0, 0, 128, 128);
    }
}

/* B20b (V68, user 2026-12-23: "too small, as big as normal drones, and they may move"):
 * full-size drones that each move on their own, always inside the shared hurtbox */
static float sw_dist(float ax, float ay, float bx, float by) { return sqrtf((ax - bx) * (ax - bx) + (ay - by) * (ay - by)); }

TEST(swarm_drones_stay_inside_the_shared_hurtbox) {
    EXPECT(CB_SWARM_SPREAD >= 26.0f);                          /* full-size drones need room */
    EXPECT(CB_SWARM_SPREAD <= CB_SWARM_HURT + CB_BODY_RADIUS);  /* a blade at a drone always hits */
    float far = 0;
    for (uint32_t t = 0; t < 2000; t++)
        for (int n = 1; n <= CB_SWARM_DRONES; n++)
            for (int k = 0; k < n; k++) {
                float dx, dy, dh;
                combat_swarm_offset(k, n, t, 7, &dx, &dy, &dh);
                float d = sqrtf(dx * dx + dy * dy);
                EXPECT(d <= CB_SWARM_SPREAD);
                EXPECT(dh >= 0.0f && dh <= 10.0f);
                if (d > far) far = d;
            }
    EXPECT(far > 22.0f);                                       /* and they do use the room */
}

TEST(swarm_drones_move_each_on_their_own) {
    float x0[5], y0[5], x1[5], y1[5], h;
    for (int k = 0; k < 5; k++) { combat_swarm_offset(k, 5, 100, 7, &x0[k], &y0[k], &h); combat_swarm_offset(k, 5, 130, 7, &x1[k], &y1[k], &h); }
    int changed = 0;
    for (int a = 0; a < 5; a++) {
        EXPECT(sw_dist(x0[a], y0[a], x1[a], y1[a]) > 4.0f);   /* every drone moves */
        for (int b = a + 1; b < 5; b++)                       /* not one rigid ring turning */
            changed += fabsf(sw_dist(x0[a], y0[a], x0[b], y0[b]) - sw_dist(x1[a], y1[a], x1[b], y1[b])) > 3.0f;
    }
    EXPECT(changed >= 5);
    float a0, b0, c0;
    combat_swarm_offset(0, 5, 100, 7, &a0, &b0, &c0);
    float a1, b1, c1;
    combat_swarm_offset(0, 5, 100, 8, &a1, &b1, &c1);
    EXPECT(sw_dist(a0, b0, a1, b1) > 1.0f);                    /* two swarms do not move in step */
}

TEST(swarm_drones_do_not_pile_up) {
    float worst = 1e9f;
    for (uint32_t t = 0; t < 2000; t++) {
        float x[5], y[5], h;
        for (int k = 0; k < 5; k++) combat_swarm_offset(k, 5, t, 7, &x[k], &y[k], &h);
        for (int a = 0; a < 5; a++) for (int b = a + 1; b < 5; b++) if (sw_dist(x[a], y[a], x[b], y[b]) < worst) worst = sw_dist(x[a], y[a], x[b], y[b]);
    }
    EXPECT(worst >= 8.0f);
}

TEST(swarm_moves_like_a_drone) {
    EXPECT_EQ(CB_SWARM_MOVE_PCT, CB_DRONE_MOVE_PCT);
}
