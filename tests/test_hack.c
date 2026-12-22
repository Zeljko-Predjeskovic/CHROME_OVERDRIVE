/* Quickhacks (COMBAT_SPEC 6, 7; proposals V24-V33): costs, upload in the hacker's own time,
 * aborts with half the RAM back, the effects, RAM regeneration, enemies hacking the player. */
#include <math.h>
#include <string.h>
#include "test.h"
#include "combat/combat.h"
#include "combat/ai.h"
#include "game/game.h"
#include "audio/synth.h"
#include "input.h"

static Combat s_c;
static Intent s_in[CB_MAX_ACTORS];
enum { P = 0, E = 1 };
#define PLAYER_HACKS (HACK_BIT(HACK_WEAPON_BLOCK) | HACK_BIT(HACK_SHORT_CIRCUIT) | HACK_BIT(HACK_OD_BREAK))

/* player at 0,0 facing +x with 10/10 RAM and the three hacks; a sturdy enemy 100 E ahead, locked */
static void setup(void) {
    combat_tuning_reset();
    combat_init(&s_c);
    combat_add(&s_c, &g_katana, 0, 100, 60, 0, 0);
    s_c.a[P].is_player = 1;
    s_c.a[P].stagger_frames = 30;
    s_c.a[P].ram = s_c.a[P].ram_max = 10;
    s_c.a[P].hacks = PLAYER_HACKS;
    combat_add(&s_c, &g_punk_knife, 1, 100, 100, 100, 0);
    s_c.a[E].face_x = -1;
    s_c.a[P].od = s_c.a[E].od = 0;
    memset(s_in, 0, sizeof(s_in));
    combat_lock(&s_c, P);
}
static void press(int who, uint16_t b) { s_in[who].pressed |= b; s_in[who].held |= b; }
static void hack(int who, HackId h) { press(who, IN_HACK); s_in[who].hack = (uint8_t)h; }
static void step(void) {
    combat_step(&s_c, s_in);
    memset(s_in, 0, sizeof(s_in));
}
static void steps(int n) { for (int i = 0; i < n; i++) step(); }
static int events(CombatEventType t) { return combat_count(&s_c, t); }
static int last_amount(CombatEventType t) {
    for (int k = s_c.nev - 1; k >= 0; k--) if (s_c.ev[k].type == t) return s_c.ev[k].amount;
    return -999;
}
/* steps until the upload of `who` is done (EV_HACK_DONE), at most n; returns the step or -1 */
static int steps_until_done(int n) {
    int before = events(EV_HACK_DONE);
    for (int s = 1; s <= n; s++) { step(); if (events(EV_HACK_DONE) > before) return s; }
    return -1;
}

TEST(hack_table_costs_and_upload_times) {
    EXPECT_EQ(g_hacks[HACK_WEAPON_BLOCK].ram, 3);    EXPECT_EQ(g_hacks[HACK_WEAPON_BLOCK].upload, 30);
    EXPECT_EQ(g_hacks[HACK_SHORT_CIRCUIT].ram, 4);   EXPECT_EQ(g_hacks[HACK_SHORT_CIRCUIT].upload, 45);
    EXPECT_EQ(g_hacks[HACK_OD_BREAK].ram, 5);        EXPECT_EQ(g_hacks[HACK_OD_BREAK].upload, 15);
    EXPECT(g_hacks[HACK_OPTICS].upload >= 60);       /* spec 7: at least 60 frames of warning */
    EXPECT_EQ(g_hacks[HACK_OPTICS].ram, 4);
}

TEST(hack_pays_ram_at_the_start_and_names_the_lock_target) {
    setup();
    hack(P, HACK_WEAPON_BLOCK);
    step();
    EXPECT_EQ(events(EV_HACK_START), 1);
    EXPECT_EQ(s_c.a[P].ram, 7);
    EXPECT_EQ(s_c.a[P].hack, HACK_WEAPON_BLOCK);
    EXPECT_EQ(s_c.a[P].hack_target, E);
    EXPECT(hack_progress_pct(&s_c.a[P]) >= 0);
    EXPECT_EQ(hack_progress_pct(&s_c.a[E]), -1);
}

TEST(hack_without_lock_does_nothing_but_a_hint) {
    setup();
    combat_lock(&s_c, P);                       /* R again: the lock is released */
    EXPECT_EQ(s_c.a[P].lock, -1);
    hack(P, HACK_WEAPON_BLOCK);
    step();
    EXPECT_EQ(events(EV_HACK_START), 0);
    EXPECT_EQ(events(EV_HACK_FAIL), 1);
    EXPECT_EQ(last_amount(EV_HACK_FAIL), HACK_FAIL_NO_TARGET);
    EXPECT_EQ(s_c.a[P].ram, 10);
    EXPECT_EQ(s_c.a[P].hack, HACK_NONE);
}

TEST(hack_needs_enough_ram_one_upload_at_a_time_and_a_known_hack) {
    setup();
    s_c.a[P].ram = 2;
    hack(P, HACK_WEAPON_BLOCK);
    step();
    EXPECT_EQ(last_amount(EV_HACK_FAIL), HACK_FAIL_NO_RAM);
    EXPECT_EQ(s_c.a[P].ram, 2);
    s_c.a[P].ram = 10;
    hack(P, HACK_SHORT_CIRCUIT);
    step();
    hack(P, HACK_WEAPON_BLOCK);                 /* the second press while uploading */
    step();
    EXPECT_EQ(last_amount(EV_HACK_FAIL), HACK_FAIL_BUSY);
    EXPECT_EQ(s_c.a[P].ram, 6);                 /* paid once */
    EXPECT_EQ(s_c.a[P].hack, HACK_SHORT_CIRCUIT);
    setup();
    hack(P, HACK_OPTICS);                       /* not one of the player's hacks */
    step();
    EXPECT_EQ(last_amount(EV_HACK_FAIL), HACK_FAIL_UNKNOWN);
    EXPECT_EQ(s_c.a[P].ram, 10);
}

TEST(hack_upload_takes_exactly_its_frames) {
    static const HackId k[3] = { HACK_WEAPON_BLOCK, HACK_SHORT_CIRCUIT, HACK_OD_BREAK };
    for (int i = 0; i < 3; i++) {
        setup();
        hack(P, k[i]);
        EXPECT_EQ(steps_until_done(200), g_hacks[k[i]].upload);   /* the press frame is upload frame 1 */
        EXPECT_EQ(s_c.a[P].hack, HACK_NONE);
    }
}

TEST(hack_upload_runs_in_the_hackers_own_time) {
    /* own Overdrive: the player runs 1.0 while the world runs 0.25 - same 30 own frames */
    setup();
    s_c.a[P].od = 100 * FX_ONE;
    press(P, IN_OVERDRIVE);
    step();
    EXPECT(s_c.a[P].od_active);
    EXPECT_EQ(s_c.a[E].time, FX_ONE / 4);
    hack(P, HACK_WEAPON_BLOCK);
    EXPECT_EQ(steps_until_done(200), 30);
    /* only the enemy in Overdrive: the player runs 0.5 (F1), so 30 own frames take 60 */
    setup();
    s_c.a[E].od = 100 * FX_ONE;
    press(E, IN_OVERDRIVE);
    step();
    EXPECT(s_c.a[E].od_active);
    hack(P, HACK_WEAPON_BLOCK);
    EXPECT_EQ(steps_until_done(200), 60);
}

TEST(hack_upload_waits_during_own_hitstop) {
    setup();
    hack(P, HACK_WEAPON_BLOCK);
    step();
    s_c.a[P].hitstop = 5 * FX_ONE;              /* 5 frames frozen: the upload waits */
    EXPECT_EQ(steps_until_done(200), 29 + 5);
}

TEST(hack_player_moves_and_fights_while_uploading) {
    setup();
    hack(P, HACK_SHORT_CIRCUIT);
    step();
    float x0 = s_c.a[P].y;
    for (int s = 0; s < 10; s++) { s_in[P].my = 1; step(); }
    EXPECT(s_c.a[P].y > x0 + 10);               /* walked */
    press(P, IN_LIGHT);
    step();
    EXPECT_EQ(s_c.a[P].act, ACT_LIGHT1);        /* attacked */
    EXPECT_EQ(s_c.a[P].hack, HACK_SHORT_CIRCUIT);
    EXPECT_EQ(steps_until_done(200), 45 - 12);
}

/* the enemy knife hits the uploading player in step 16 (test_overdrive) */
static int abort_by_knife(HackId h, int poise) {
    setup();
    static Moveset knife;
    knife = g_punk_knife;
    knife.act[ACT_LIGHT1].poise = (int16_t)poise;
    s_c.a[E].moves = &knife;
    s_c.a[E].x = 20;                            /* still the lock target */
    hack(P, h);
    press(E, IN_LIGHT);
    int hit = 0;
    for (int s = 0; s < 20 && !hit; s++) { step(); hit = events(EV_HIT) > 0; }
    EXPECT(hit);
    return events(EV_HACK_ABORT);
}

TEST(hack_aborts_on_poise_damage_and_gives_half_the_ram_back) {
    EXPECT_EQ(abort_by_knife(HACK_SHORT_CIRCUIT, 8), 1);
    EXPECT_EQ(s_c.a[P].hack, HACK_NONE);
    EXPECT_EQ(s_c.a[P].ram, 10 - 4 + 2);
    EXPECT_EQ(last_amount(EV_HACK_ABORT), 2);
    steps(60);
    EXPECT_EQ(events(EV_HACK_DONE), 0);          /* nothing lands later */
    EXPECT_EQ(abort_by_knife(HACK_WEAPON_BLOCK, 8), 1);
    EXPECT_EQ(s_c.a[P].ram, 10 - 3 + 2);         /* half of 3 lost, rounded for the player */
}

TEST(hack_hit_without_poise_damage_does_not_abort) {
    EXPECT_EQ(abort_by_knife(HACK_SHORT_CIRCUIT, 0), 0);
    EXPECT_EQ(s_c.a[P].hack, HACK_SHORT_CIRCUIT);
}

TEST(hack_od_break_abort_refunds_3_of_5) {
    setup();
    hack(P, HACK_OD_BREAK);
    step();
    s_c.a[P].poise -= FX_ONE;                    /* as if hit with poise damage ... */
    int32_t before[CB_MAX_ACTORS];
    for (int i = 0; i < s_c.n; i++) before[i] = s_c.a[i].poise + (i == P ? FX_ONE : 0);
    hack_update(&s_c, before);                   /* ... in this step */
    EXPECT_EQ(events(EV_HACK_ABORT), 1);
    EXPECT_EQ(s_c.a[P].ram, 10 - 5 + 3);
}

TEST(hack_aborts_after_30_frames_out_of_sight) {
    setup();
    hack(P, HACK_SHORT_CIRCUIT);
    step();
    s_c.a[E].x = 400;                            /* past 300 E: no line of sight (V27) */
    steps(29);
    EXPECT_EQ(events(EV_HACK_ABORT), 0);
    step();
    EXPECT_EQ(events(EV_HACK_ABORT), 1);
    EXPECT_EQ(s_c.a[P].ram, 10 - 4 + 2);
}

TEST(hack_sight_count_starts_again_when_the_target_is_back) {
    setup();
    hack(P, HACK_SHORT_CIRCUIT);
    step();
    s_c.a[E].x = 400; steps(20);
    s_c.a[E].x = 100; step();
    s_c.a[E].x = 400; steps(20);                 /* 40 frames out, never 30 in a row */
    EXPECT_EQ(events(EV_HACK_ABORT), 0);
    EXPECT_EQ(s_c.a[P].lock, -1);                /* the lock broke at 300 E; the upload keeps its target */
    EXPECT_EQ(steps_until_done(10), 3);
    EXPECT_EQ(s_c.a[E].hp, 80);
}

TEST(hack_aborts_when_the_target_dies) {
    setup();
    hack(P, HACK_WEAPON_BLOCK);
    steps(5);
    s_c.a[E].hp = 0; s_c.a[E].alive = 0;
    step();
    EXPECT_EQ(events(EV_HACK_ABORT), 1);
    EXPECT_EQ(s_c.a[P].ram, 9);
}

/* ------------------------------------------------------------ effects */

TEST(hack_weapon_block_240_frames_and_breaks_a_running_shot) {
    setup();
    combat_give_gun(&s_c, E, &g_jackal_pistol);
    hack(P, HACK_WEAPON_BLOCK);
    for (int s = 1; s <= 30; s++) { if (s == 10) press(E, IN_SHOOT); step(); }
    EXPECT_EQ(events(EV_HACK_DONE), 1);
    EXPECT(s_c.a[E].act != ACT_SHOOT);           /* the laser was cut */
    for (int s = 1; s <= 240; s++) {
        press(E, IN_SHOOT);
        step();
        if (s_c.a[E].act == ACT_SHOOT) { EXPECT_EQ(s, -1); break; }
    }
    EXPECT_EQ(events(EV_SHOT), 0);
    press(E, IN_SHOOT);
    step();
    EXPECT_EQ(s_c.a[E].act, ACT_SHOOT);          /* frame 241: the gun works again */
}

TEST(hack_weapon_block_turns_a_drone_off) {
    setup();
    combat_give_gun(&s_c, E, &g_drone_gun);
    s_c.a[E].hover = 1; s_c.a[E].machine = 1; s_c.a[E].poise = s_c.a[E].poise_max = 0;
    hack(P, HACK_WEAPON_BLOCK);
    steps(30);
    for (int s = 0; s < 200; s++) { press(E, IN_SHOOT); step(); }
    EXPECT_EQ(events(EV_SHOT), 0);
}

TEST(hack_short_circuit_20_damage_40_poise) {
    setup();
    hack(P, HACK_SHORT_CIRCUIT);
    steps(45);
    EXPECT_EQ(s_c.a[E].hp, 80);
    EXPECT_EQ(s_c.a[E].poise, 60 * FX_ONE);
    EXPECT_EQ(last_amount(EV_HIT), 20);
    /* a punk (30 poise) is staggered by it */
    setup();
    s_c.a[E].poise = s_c.a[E].poise_max = 30 * FX_ONE;
    hack(P, HACK_SHORT_CIRCUIT);
    steps(45);
    EXPECT_EQ(s_c.a[E].act, ACT_STAGGER);
}

TEST(hack_short_circuit_double_against_machines) {
    setup();
    s_c.a[E].machine = 1;
    hack(P, HACK_SHORT_CIRCUIT);
    steps(45);
    EXPECT_EQ(s_c.a[E].hp, 60);
    EXPECT_EQ(s_c.a[E].poise, 20 * FX_ONE);
    /* the drone has no poise: Short Circuit is what staggers it (spec 11) */
    setup();
    s_c.a[E].machine = 1; s_c.a[E].hover = 1; s_c.a[E].poise = s_c.a[E].poise_max = 0;
    s_c.a[E].hp = 50;
    hack(P, HACK_SHORT_CIRCUIT);
    steps(45);
    EXPECT_EQ(s_c.a[E].hp, 10);
    EXPECT_EQ(s_c.a[E].act, ACT_STAGGER);
}

TEST(hack_short_circuit_breaks_a_startup_and_counts_the_kill) {
    setup();
    hack(P, HACK_SHORT_CIRCUIT);
    steps(40);
    press(E, IN_LIGHT);                          /* knife startup 16: the hack lands in it */
    steps(5);
    EXPECT_EQ(events(EV_INTERRUPT), 1);
    EXPECT_EQ(s_c.a[E].act, ACT_IDLE);
    setup();
    s_c.a[E].hp = 15;
    hack(P, HACK_SHORT_CIRCUIT);
    steps(45);
    EXPECT_EQ(events(EV_DEATH), 1);
    EXPECT(s_c.a[P].od >= 10 * FX_ONE);          /* the kill's Overdrive goes to the hacker */
}

TEST(hack_od_break_ends_overdrive_halves_energy_freezes_30) {
    setup();
    s_c.a[E].od = 100 * FX_ONE;
    press(E, IN_OVERDRIVE);
    hack(P, HACK_OD_BREAK);                      /* only the enemy in Overdrive: 15 own frames = 30 steps (F1) */
    steps(29);
    EXPECT(s_c.a[E].od_active);
    EXPECT_EQ(events(EV_HACK_DONE), 0);
    int32_t od = s_c.a[E].od;
    step();
    EXPECT_EQ(events(EV_HACK_DONE), 1);
    EXPECT(!s_c.a[E].od_active);
    EXPECT(s_c.a[E].od >= od / 2 && s_c.a[E].od < od / 2 + FX_ONE);
    EXPECT_EQ(s_c.a[E].act, ACT_RECOIL);
    steps(28);
    EXPECT_EQ(s_c.a[E].act, ACT_RECOIL);         /* frame 30 of the freeze */
    step();
    EXPECT_EQ(s_c.a[E].act, ACT_IDLE);
}

/* blocked 300 own frames from the step the hack lands */
static void expect_od_blocked_300(void) {
    s_c.a[E].od = 100 * FX_ONE;
    steps(298);
    s_c.a[E].od = 100 * FX_ONE;
    press(E, IN_OVERDRIVE);                      /* blocked frame 299 */
    step();
    EXPECT(!s_c.a[E].od_active);
    press(E, IN_OVERDRIVE);                      /* blocked frame 300 */
    step();
    EXPECT(!s_c.a[E].od_active);
    press(E, IN_OVERDRIVE);
    step();
    EXPECT(s_c.a[E].od_active);
}

TEST(hack_od_break_blocks_overdrive_300_frames) {
    setup();
    s_c.a[E].od = 100 * FX_ONE;
    hack(P, HACK_OD_BREAK);
    steps(15);
    EXPECT_EQ(events(EV_HACK_DONE), 1);
    EXPECT_EQ(s_c.a[E].od, 100 * FX_ONE);        /* not running: nothing halved */
    EXPECT_EQ(s_c.a[E].act, ACT_IDLE);           /* and nobody frozen */
    expect_od_blocked_300();
}

TEST(hack_od_break_on_running_overdrive_also_blocks_300) {
    setup();
    s_c.a[E].od = 100 * FX_ONE;
    press(E, IN_OVERDRIVE);
    hack(P, HACK_OD_BREAK);
    steps(30);
    EXPECT_EQ(events(EV_HACK_DONE), 1);
    EXPECT(!s_c.a[E].od_active);
    expect_od_blocked_300();
}

/* ------------------------------------------------------------ RAM */

TEST(ram_regenerates_one_per_120_own_frames_up_to_max) {
    setup();
    s_c.a[P].ram = 0;
    steps(119);
    EXPECT_EQ(s_c.a[P].ram, 0);
    step();
    EXPECT_EQ(s_c.a[P].ram, 1);
    steps(120 * 9);
    EXPECT_EQ(s_c.a[P].ram, 10);
    steps(500);
    EXPECT_EQ(s_c.a[P].ram, 10);
    /* own time: with only the enemy in Overdrive the player runs 0.5 */
    setup();
    g_tune.od_drain = 10;                        /* the enemy's Overdrive lasts the whole test */
    s_c.a[P].ram = 0;
    s_c.a[E].od = 100 * FX_ONE;
    press(E, IN_OVERDRIVE);
    steps(239);
    EXPECT_EQ(s_c.a[P].ram, 0);
    step();
    EXPECT_EQ(s_c.a[P].ram, 1);
}

static void finisher(int ram) {
    setup();
    s_c.a[P].ram = ram;
    s_c.a[E].x = 20;
    s_c.a[E].act = ACT_STAGGER; s_c.a[E].act_len = 60 * FX_ONE; s_c.a[E].t = 0;
    press(P, IN_LIGHT);
    steps(10);
    EXPECT_EQ(events(EV_FINISHER), 1);
}

TEST(ram_finisher_gives_2_capped_at_max) {
    finisher(3);
    EXPECT_EQ(s_c.a[P].ram, 5);
    finisher(9);
    EXPECT_EQ(s_c.a[P].ram, 10);
}

/* ------------------------------------------------------------ enemies hacking the player (spec 7) */

/* the enemy, a Gunslinger with 4 RAM, uploads Jam Optics on the player */
static void enemy_hacks(void) {
    setup();
    combat_give_gun(&s_c, E, &g_jackal_pistol);
    s_c.a[E].ram = s_c.a[E].ram_max = 4;
    s_c.a[E].hacks = HACK_BIT(HACK_OPTICS);
    s_c.a[E].poise = s_c.a[E].poise_max = 25 * FX_ONE;
    hack(E, HACK_OPTICS);
    s_in[E].hack_at = P + 1;
    step();
    EXPECT_EQ(s_c.a[E].hack, HACK_OPTICS);
    EXPECT_EQ(s_c.a[E].hack_target, P);
}

TEST(enemy_hack_warns_at_least_60_frames) {
    enemy_hacks();
    EXPECT_EQ(events(EV_HACK_START), 1);
    for (int s = 2; s < 60; s++) { step(); EXPECT_EQ(s_c.a[E].hack, HACK_OPTICS); }
    EXPECT_EQ(events(EV_HACK_DONE), 0);
    step();
    EXPECT_EQ(events(EV_HACK_DONE), 1);
    EXPECT(combat_status_left(&s_c.a[P], ST_OPTICS_JAMMED) > 0);
}

TEST(enemy_hack_dodging_does_not_help) {
    enemy_hacks();
    for (int s = 2; s <= 60; s++) { if (s % 20 == 0) press(P, IN_DASH); step(); }
    EXPECT_EQ(events(EV_HACK_DONE), 1);
}

TEST(enemy_hack_broken_by_hitting_the_hacker) {
    enemy_hacks();
    s_c.a[P].face_x = 1;
    combat_give_gun(&s_c, P, &g_pistol);
    press(P, IN_SHOOT);                          /* 4 poise: any poise damage aborts */
    for (int s = 0; s < 40 && !events(EV_HACK_ABORT); s++) step();
    EXPECT_EQ(events(EV_HACK_ABORT), 1);
    steps(60);
    EXPECT_EQ(events(EV_HACK_DONE), 0);
    EXPECT_EQ(combat_status_left(&s_c.a[P], ST_OPTICS_JAMMED), 0);
}

TEST(enemy_hack_broken_by_od_break_on_the_hacker) {
    enemy_hacks();
    hack(P, HACK_OD_BREAK);
    steps(15);
    EXPECT_EQ(events(EV_HACK_DONE), 1);          /* the player's, after 15 */
    EXPECT_EQ(events(EV_HACK_ABORT), 1);         /* the enemy's, broken by it */
    EXPECT_EQ(s_c.a[E].hack, HACK_NONE);
    steps(60);
    EXPECT_EQ(combat_status_left(&s_c.a[P], ST_OPTICS_JAMMED), 0);
}

TEST(jammed_optics_lock_and_aim_help_off_for_180_frames) {
    enemy_hacks();
    steps(59);
    EXPECT(combat_status_left(&s_c.a[P], ST_OPTICS_JAMMED) > 0);
    EXPECT_EQ(s_c.a[P].lock, -1);                /* the lock drops */
    EXPECT_EQ(combat_lock(&s_c, P), -1);         /* and R finds nothing */
    hack(P, HACK_WEAPON_BLOCK);                  /* no lock, no hack */
    step();
    EXPECT_EQ(last_amount(EV_HACK_FAIL), HACK_FAIL_NO_TARGET);
    /* shot: no 15 degree assist toward the enemy 10 degrees off */
    combat_give_gun(&s_c, P, &g_pistol);
    s_c.a[P].face_x = cosf(0.1745f); s_c.a[P].face_y = sinf(0.1745f);
    press(P, IN_SHOOT);
    step();
    EXPECT(fabsf(s_c.a[P].face_y - sinf(0.1745f)) < 0.001f);
    EXPECT_EQ(s_c.a[P].aim_target, -1);
    /* light attack: no 30 degree magnetism toward an enemy close by */
    steps(20);
    s_c.a[E].x = 45; s_c.a[E].y = 0;            /* inside 1.5 x reach, out of the blade: no hitstop */
    s_c.a[P].face_x = cosf(0.35f); s_c.a[P].face_y = sinf(0.35f);
    press(P, IN_LIGHT);
    step();
    EXPECT(fabsf(s_c.a[P].face_y - sinf(0.35f)) < 0.001f);
    /* 180 frames from the step it landed: frame 180 still jammed, then R locks again */
    steps(180 - 1 - 1 - 20 - 1 - 1);
    EXPECT(combat_status_left(&s_c.a[P], ST_OPTICS_JAMMED) > 0);
    EXPECT_EQ(combat_lock(&s_c, P), -1);
    step();
    EXPECT_EQ(combat_status_left(&s_c.a[P], ST_OPTICS_JAMMED), 0);
    EXPECT_EQ(combat_lock(&s_c, P), E);
}

/* ------------------------------------------------------------ the Gunslinger's hack (V31) */

static Ai s_ai;
static void field(int n, int ram) {
    combat_tuning_reset();
    combat_init(&s_c);
    combat_add(&s_c, &g_katana, 0, 100000, 100000, 0, 0);
    s_c.a[P].is_player = 1;
    ai_init(&s_ai, P);
    for (int i = 0; i < n; i++) {
        float a = 6.2831853f * (float)i / (float)n;
        int e = combat_add(&s_c, &g_punk_knife, 1, 35, 25, 150 * cosf(a), 150 * sinf(a));
        combat_give_gun(&s_c, e, &g_jackal_pistol);
        s_c.a[e].ram = s_c.a[e].ram_max = ram;
        s_c.a[e].hacks = HACK_BIT(HACK_OPTICS);
        ai_add(&s_ai, e, AI_GUNSLINGER, 4242u + (uint32_t)i);
    }
}
static void tick(void) {
    memset(s_in, 0, sizeof(s_in));
    ai_step(&s_ai, &s_c, s_in);
    combat_step(&s_c, s_in);
}

TEST(gunslinger_hacks_the_player_not_before_5s_then_every_10s) {
    field(1, 4);
    int starts[8], n = 0;
    for (int s = 1; s <= 2000; s++) {
        tick();
        for (int k = 0; k < s_c.nev; k++)
            if (s_c.ev[k].type == EV_HACK_START && n < 8) {
                EXPECT_EQ(s_c.ev[k].dst, P);
                EXPECT_EQ(s_c.ev[k].amount, HACK_OPTICS);
                starts[n++] = s;
            }
    }
    EXPECT(n >= 2);
    if (n >= 1) EXPECT(starts[0] >= 300);
    for (int k = 1; k < n; k++) EXPECT(starts[k] - starts[k - 1] >= 600);
    EXPECT(events(EV_HACK_DONE) >= 1);            /* the dummy player never fights back */
}

TEST(gunslinger_hacks_one_at_a_time_and_never_without_ram) {
    field(3, 4);
    for (int s = 0; s < 2000; s++) {
        tick();
        int up = 0;
        for (int i = 1; i < s_c.n; i++) up += s_c.a[i].hack != HACK_NONE;
        if (up > 1) { EXPECT(up <= 1); break; }
        if (combat_status_left(&s_c.a[P], ST_OPTICS_JAMMED) > 0)                  /* no new upload while the player is jammed */
            for (int k = 0; k < s_c.nev; k++) EXPECT(s_c.ev[k].type != EV_HACK_START);
    }
    field(1, 0);
    for (int s = 0; s < 1500; s++) tick();
    EXPECT_EQ(events(EV_HACK_START), 0);
    EXPECT_EQ(events(EV_HACK_FAIL), 0);
}

TEST(gunslinger_does_not_try_to_shoot_a_blocked_gun) {
    field(1, 0);
    combat_apply_status(&s_c, 1, ST_WEAPON_BLOCKED, P);   /* B16: the block is a status; make it last */
    for (int k = 0; k < CB_MAX_STATUS; k++) if (s_c.a[1].st[k].id == ST_WEAPON_BLOCKED) s_c.a[1].st[k].left = 1000 * FX_ONE;
    int tokens = 0;
    for (int s = 0; s < 600; s++) { tick(); tokens += ai_gun_tokens_in_use(&s_ai); }
    EXPECT_EQ(events(EV_SHOT), 0);
    EXPECT_EQ(tokens, 0);                         /* it never takes a shooting token for nothing */
}

/* ------------------------------------------------------------ game: setup, hint, sound */

static Game s_g;
static int has_sfx(int id) { for (int i = 0; i < s_g.nsfx; i++) if (s_g.sfx[i] == id) return 1; return 0; }
static void ev(CombatEventType t, int src, int dst, int amount) {
    s_g.nsfx = 0;
    CombatEvent e = { t, src, dst, amount };
    game_feedback(&s_g, &e);
}

TEST(game_gives_ram_hacks_and_machines) {
    combat_tuning_reset();
    game_init(&s_g);
    const Actor *p = &s_g.cb.a[s_g.player];
    EXPECT_EQ(p->ram, 10);
    EXPECT_EQ(p->ram_max, 10);
    EXPECT_EQ(p->hacks, PLAYER_HACKS);
    int g = game_debug_spawn(&s_g, AI_GUNSLINGER), d = game_debug_spawn(&s_g, AI_DRONE);
    int k = game_debug_spawn(&s_g, AI_STREET_PUNK);
    EXPECT(s_g.cb.a[g].hacks & HACK_BIT(HACK_OPTICS));
    EXPECT_EQ(s_g.cb.a[g].ram, 4);
    EXPECT_EQ(s_g.cb.a[d].machine, 1);
    EXPECT_EQ(s_g.cb.a[d].hacks, 0u);
    EXPECT_EQ(s_g.cb.a[k].hacks, 0u);
    EXPECT_EQ(s_g.cb.a[k].machine, 0);
}

TEST(game_tap_up_without_lock_shows_a_hint) {
    combat_tuning_reset();
    game_init(&s_g);
    game_update(&s_g, PAD_UP, PAD_UP, 128, 128);
    game_update(&s_g, 0, 0, 128, 128);           /* the tap goes out on release */
    EXPECT(s_g.banner_frames > 0 && s_g.banner && strcmp(s_g.banner, "NO TARGET") == 0);
    EXPECT_EQ(s_g.cb.a[s_g.player].ram, 10);
}

TEST(game_tap_up_with_lock_uploads_the_selected_hack) {
    combat_tuning_reset();
    game_init(&s_g);
    game_update(&s_g, PAD_R, PAD_R, 128, 128);   /* R tap: lock on release */
    game_update(&s_g, 0, 0, 128, 128);
    EXPECT(s_g.cb.a[s_g.player].lock >= 0);
    game_update(&s_g, PAD_UP, PAD_UP, 128, 128);
    game_update(&s_g, 0, 0, 128, 128);
    EXPECT_EQ(s_g.cb.a[s_g.player].hack, HACK_WEAPON_BLOCK);
    EXPECT(has_sfx(SFX_HACK_UP));
}

TEST(sound_for_hacks) {
    combat_tuning_reset();
    game_init(&s_g);
    int P_ = s_g.player, E_ = P_ == 0 ? 1 : 0;
    ev(EV_HACK_START, P_, E_, HACK_WEAPON_BLOCK);   EXPECT(has_sfx(SFX_HACK_UP)); EXPECT(!has_sfx(SFX_HACK_WARN));
    ev(EV_HACK_DONE, P_, E_, HACK_WEAPON_BLOCK);    EXPECT(has_sfx(SFX_HACK_DONE));
    ev(EV_HACK_ABORT, P_, E_, 2);                   EXPECT(has_sfx(SFX_HACK_ABORT));
    ev(EV_HACK_FAIL, P_, -1, HACK_FAIL_NO_TARGET);  EXPECT(has_sfx(SFX_HACK_ABORT));
    ev(EV_HACK_START, E_, P_, HACK_OPTICS);         EXPECT(has_sfx(SFX_HACK_WARN)); EXPECT(!has_sfx(SFX_HACK_UP));
    EXPECT(s_g.banner && strstr(s_g.banner, "ENEMY") != 0);
    ev(EV_HACK_DONE, E_, P_, HACK_OPTICS);          EXPECT(has_sfx(SFX_HACK_DONE));
    ev(EV_HACK_ABORT, E_, P_, 2);                   EXPECT(has_sfx(SFX_HACK_ABORT));
    ev(EV_HACK_START, E_, E_ + 1, HACK_OPTICS);     EXPECT_EQ(s_g.nsfx, 0);   /* enemies among themselves: quiet */
}

/* ------------------------------------------------------------ input: tap uploads, hold picks (V24) */

static InputState s_pad;
static unsigned s_prev;
static PadOut pad(unsigned held) {
    unsigned pressed = held & ~s_prev;
    s_prev = held;
    return input_map(&s_pad, held, pressed, 128, 128, 0);
}

TEST(input_tap_up_uploads_hack_1_on_release) {
    input_init(&s_pad); s_prev = 0;
    PadOut o = pad(PAD_UP);
    EXPECT(!(o.intent.pressed & IN_HACK));
    o = pad(PAD_UP);
    EXPECT(!(o.intent.pressed & IN_HACK));
    o = pad(0);
    EXPECT(o.intent.pressed & IN_HACK);
    EXPECT_EQ(o.intent.hack, HACK_WEAPON_BLOCK);
    o = pad(0);
    EXPECT(!(o.intent.pressed & IN_HACK));
}

TEST(input_hold_up_12_frames_opens_the_choice) {
    input_init(&s_pad); s_prev = 0;
    PadOut o;
    for (int f = 1; f <= 11; f++) pad(PAD_UP);
    EXPECT_EQ(s_pad.hack_menu, 0);
    o = pad(PAD_UP);                              /* frame 12 */
    EXPECT_EQ(s_pad.hack_menu, 1);
    pad(PAD_UP | PAD_RIGHT);                      /* -> Short Circuit */
    pad(PAD_UP);
    o = pad(PAD_UP | PAD_RIGHT);                  /* -> Overdrive Break */
    EXPECT(!(o.intent.pressed & IN_HACK));
    o = pad(0);                                   /* release: uploads the pick */
    EXPECT(o.intent.pressed & IN_HACK);
    EXPECT_EQ(o.intent.hack, HACK_OD_BREAK);
    EXPECT_EQ(s_pad.hack_menu, 0);
    pad(PAD_UP);
    o = pad(0);                                   /* a tap now uploads the last pick */
    EXPECT_EQ(o.intent.hack, HACK_OD_BREAK);
    for (int f = 0; f < 12; f++) pad(PAD_UP);
    pad(PAD_UP | PAD_LEFT); pad(PAD_UP);
    pad(PAD_UP | PAD_LEFT); pad(PAD_UP);
    pad(PAD_UP | PAD_LEFT);                       /* wraps: 3 -> 2 -> 1 -> 3 */
    o = pad(0);
    EXPECT_EQ(o.intent.hack, HACK_OD_BREAK);
    EXPECT_EQ(s_pad.hack_sel, 2);
}
