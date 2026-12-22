/* Build 12: status effects as data and stat modifiers (V40-V44). */
#include <math.h>
#include <string.h>
#include "test.h"
#include "combat/combat.h"

static Combat c;
static Intent in[CB_MAX_ACTORS];
static GunDef pistol;
enum { P = 0, E = 1 };

static void setup(float ex, float ey) {
    combat_tuning_reset();
    combat_init(&c);
    combat_add(&c, &g_katana, 0, 100, 60, 0, 0);
    c.a[P].is_player = 1;
    combat_add(&c, &g_punk_knife, 1, 100, 30, ex, ey);
    c.a[E].face_x = -1;
    pistol = g_pistol; pistol.crit_pct = 0;
    combat_give_gun(&c, P, &pistol);
    memset(in, 0, sizeof(in));
}
static void press(int i, unsigned b) { in[i].pressed |= (uint16_t)b; in[i].held |= (uint16_t)b; }
static void step(void) { combat_step(&c, in); for (int i = 0; i < CB_MAX_ACTORS; i++) in[i].pressed = 0, in[i].held = 0; }
static void steps(int n) { for (int k = 0; k < n; k++) step(); }

TEST(status_table_is_the_proposal) {
    const StatusDef *b = status_def(ST_BURN), *s = status_def(ST_SLOW), *w = status_def(ST_WEAPON_BLOCKED),
                    *o = status_def(ST_OPTICS_JAMMED), *t = status_def(ST_STUN);
    EXPECT(b && s && w && o && t);
    if (!(b && s && w && o && t)) return;
    EXPECT(status_def(ST_NONE) == 0 && status_def(ST_COUNT) == 0);
    for (int i = 1; i < ST_COUNT; i++) EXPECT_EQ(g_status[i].id, i);
    EXPECT_EQ(b->duration, 180); EXPECT_EQ(b->stack, STACK_INTENSITY); EXPECT_EQ(b->max_stacks, 3);
    EXPECT_EQ(b->dot, 2); EXPECT_EQ(b->dot_period, 30); EXPECT_EQ(b->poise_regen_pct, -100);
    EXPECT_EQ(s->duration, 120); EXPECT_EQ(s->stack, STACK_REFRESH); EXPECT_EQ(s->move_pct, -40);
    EXPECT_EQ(w->duration, 240); EXPECT_EQ(w->flags, SF_NO_SHOOT);       /* spec 6 */
    EXPECT_EQ(o->duration, 180); EXPECT_EQ(o->flags, SF_NO_LOCK);        /* spec 7 */
    EXPECT_EQ(t->duration, 30);  EXPECT_EQ(t->stack, STACK_IGNORE); EXPECT_EQ(t->flags, SF_NO_ACT);
    EXPECT_EQ(t->dmg_taken_pct, 25);
}

TEST(burn_deals_2_every_30_frames_for_180_then_ends) {
    setup(1000, 0);
    EXPECT(combat_apply_status(&c, E, ST_BURN, P));
    EXPECT_EQ(combat_count(&c, EV_STATUS_ON), 1);
    EXPECT_EQ(combat_status_left(&c.a[E], ST_BURN), 180);
    steps(29);
    EXPECT_EQ(c.a[E].hp, 100);
    step();
    EXPECT_EQ(c.a[E].hp, 98);
    steps(149);
    EXPECT_EQ(combat_status_left(&c.a[E], ST_BURN), 1);
    step();
    EXPECT_EQ(c.a[E].hp, 88);                  /* 6 ticks */
    EXPECT_EQ(combat_status_left(&c.a[E], ST_BURN), 0);
    EXPECT_EQ(combat_count(&c, EV_STATUS_OFF), 1);
    EXPECT_EQ(combat_count(&c, EV_STATUS_DMG), 6);
    steps(100);
    EXPECT_EQ(c.a[E].hp, 88);
}

TEST(burn_stacks_in_intensity_up_to_3) {
    setup(1000, 0);
    for (int k = 0; k < 4; k++) combat_apply_status(&c, E, ST_BURN, P);
    EXPECT_EQ(combat_status_stacks(&c.a[E], ST_BURN), 3);
    steps(200);
    EXPECT_EQ(c.a[E].hp, 100 - 36);

    setup(1000, 0);                            /* again after 90 frames: 2 stacks, duration anew */
    combat_apply_status(&c, E, ST_BURN, P);
    steps(90);
    EXPECT_EQ(c.a[E].hp, 94);
    combat_apply_status(&c, E, ST_BURN, P);
    EXPECT_EQ(combat_status_left(&c.a[E], ST_BURN), 180);
    steps(180);
    EXPECT_EQ(c.a[E].hp, 94 - 24);
    EXPECT_EQ(combat_status_left(&c.a[E], ST_BURN), 0);
}

TEST(refresh_restarts_ignore_keeps_the_running_one) {
    setup(1000, 0);
    combat_apply_status(&c, E, ST_SLOW, P);
    steps(100);
    EXPECT_EQ(combat_status_left(&c.a[E], ST_SLOW), 20);
    EXPECT(combat_apply_status(&c, E, ST_SLOW, P));
    EXPECT_EQ(combat_status_left(&c.a[E], ST_SLOW), 120);
    EXPECT_EQ(combat_status_stacks(&c.a[E], ST_SLOW), 1);

    combat_apply_status(&c, E, ST_STUN, P);
    steps(10);
    EXPECT(!combat_apply_status(&c, E, ST_STUN, P));
    EXPECT_EQ(combat_status_left(&c.a[E], ST_STUN), 20);
}

TEST(statuses_run_in_the_carriers_own_time) {
    setup(1000, 0);
    g_tune.od_drain = 0;                       /* an endless player Overdrive: the world runs at 0.25 */
    c.a[P].od = 100 * FX_ONE;
    press(P, IN_OVERDRIVE);
    step();
    EXPECT(c.a[P].od_active);
    combat_apply_status(&c, E, ST_SLOW, P);
    combat_apply_status(&c, P, ST_SLOW, -1);
    steps(120);
    EXPECT_EQ(combat_status_left(&c.a[P], ST_SLOW), 0);
    EXPECT_EQ(combat_status_left(&c.a[E], ST_SLOW), 90);
    steps(359);
    EXPECT_EQ(combat_status_left(&c.a[E], ST_SLOW), 1);
    step();
    EXPECT_EQ(combat_status_left(&c.a[E], ST_SLOW), 0);
    combat_tuning_reset();
}

TEST(hitstop_pauses_a_status) {
    setup(1000, 0);
    combat_apply_status(&c, E, ST_SLOW, P);
    c.a[E].hitstop = 10 * FX_ONE;
    steps(20);
    EXPECT_EQ(combat_status_left(&c.a[E], ST_SLOW), 110);
}

TEST(slow_cuts_walk_and_dash_by_40_percent) {
    setup(1000, 0);
    combat_apply_status(&c, P, ST_SLOW, -1);
    for (int k = 0; k < 10; k++) { in[P].mx = 1; step(); }
    EXPECT(fabsf(c.a[P].x - 18.0f * 0.6f) < 0.01f);
    setup(1000, 0);
    combat_apply_status(&c, P, ST_SLOW, -1);
    press(P, IN_DASH);
    steps(20);
    EXPECT(fabsf(c.a[P].x - 64.0f * 0.6f) < 0.01f);
}

TEST(weapon_blocked_means_no_shot_until_it_runs_out) {
    setup(1000, 0);
    combat_apply_status(&c, P, ST_WEAPON_BLOCKED, E);
    EXPECT(combat_status_flags(&c.a[P]) & SF_NO_SHOOT);
    int shooting = 0;
    for (int k = 0; k < 239; k++) { press(P, IN_SHOOT); step(); shooting += c.a[P].act == ACT_SHOOT; }
    EXPECT_EQ(combat_count(&c, EV_SHOT), 0);
    EXPECT_EQ(shooting, 0);                    /* the shot does not even start */
    step();
    for (int k = 0; k < 10; k++) { press(P, IN_SHOOT); step(); }
    EXPECT_EQ(combat_count(&c, EV_SHOT), 1);
}

TEST(weapon_blocked_stops_a_running_burst) {
    setup(-200, 0);
    combat_give_gun(&c, E, &g_jackal_pistol);
    c.a[E].face_x = 1;
    press(E, IN_SHOOT);
    int first = g_jackal_pistol.aim + g_jackal_pistol.startup + 1;
    steps(first);
    EXPECT_EQ(combat_count(&c, EV_SHOT), 1);
    combat_apply_status(&c, E, ST_WEAPON_BLOCKED, P);
    steps(40);
    EXPECT_EQ(combat_count(&c, EV_SHOT), 1);
}

TEST(optics_jammed_drops_lock_and_aim_assist) {
    setup(100, 10);                            /* about 6 degrees off the facing */
    EXPECT_EQ(combat_lock(&c, P), E);
    combat_apply_status(&c, P, ST_OPTICS_JAMMED, E);
    step();
    EXPECT_EQ(c.a[P].lock, -1);
    EXPECT_EQ(combat_lock(&c, P), -1);
    press(P, IN_SHOOT);
    steps(4);
    int k = 0;
    while (k < CB_MAX_PROJ && !c.p[k].alive) k++;
    EXPECT(k < CB_MAX_PROJ && fabsf(c.p[k].dy) < 0.0001f);   /* straight ahead, no help */

    setup(100, 10);                            /* without the status the 15 degree help turns it */
    press(P, IN_SHOOT);
    steps(4);
    k = 0;
    while (k < CB_MAX_PROJ && !c.p[k].alive) k++;
    EXPECT(k < CB_MAX_PROJ && c.p[k].dy > 0.05f);
}

TEST(stun_cuts_the_action_and_freezes_for_30_frames) {
    setup(20, 0);
    press(E, IN_LIGHT);
    steps(5);
    EXPECT_EQ(c.a[E].act, ACT_LIGHT1);
    combat_apply_status(&c, E, ST_STUN, P);
    EXPECT_EQ(c.a[E].act, ACT_IDLE);
    float x0 = c.a[E].x;
    for (int k = 0; k < 29; k++) { press(E, IN_LIGHT); in[E].mx = -1; step(); }
    EXPECT_EQ(c.a[E].act, ACT_IDLE);
    EXPECT(fabsf(c.a[E].x - x0) < 0.001f);
    EXPECT_EQ(c.a[P].hp, 100);
    press(E, IN_LIGHT);
    step();                                    /* own frame 30: still stunned */
    step();                                    /* the buffered press comes out */
    EXPECT_EQ(c.a[E].act, ACT_LIGHT1);
}

TEST(stun_raises_damage_taken_by_25_percent) {
    setup(20, 0);
    combat_apply_status(&c, E, ST_STUN, P);
    press(P, IN_LIGHT);
    steps(8);
    EXPECT_EQ(c.a[E].hp, 100 - 13);            /* 10 x 1.25 = 12.5, rounded */
}

TEST(burn_stops_poise_regen) {
    setup(1000, 0);
    c.a[E].poise = 10 * FX_ONE;
    combat_apply_status(&c, E, ST_BURN, P);
    steps(150);
    EXPECT_EQ(c.a[E].poise, 10 * FX_ONE);
    steps(60);                                 /* burn over at 180: regen runs again */
    EXPECT(c.a[E].poise > 10 * FX_ONE);

    setup(1000, 0);                            /* two stacks: still no regen, and never a drain */
    c.a[E].poise = 10 * FX_ONE;
    combat_apply_status(&c, E, ST_BURN, P);
    combat_apply_status(&c, E, ST_BURN, P);
    steps(150);
    EXPECT_EQ(c.a[E].poise, 10 * FX_ONE);
}

TEST(a_burn_kill_counts_for_the_source) {
    setup(1000, 0);
    c.a[E].hp = 3;
    int32_t od0 = c.a[P].od;
    combat_apply_status(&c, E, ST_BURN, P);
    steps(60);
    EXPECT(!c.a[E].alive);
    EXPECT_EQ(combat_count(&c, EV_DEATH), 1);
    EXPECT(c.a[P].od - od0 >= 10 * FX_ONE);
}

TEST(full_status_list_replaces_the_one_ending_soonest) {
    setup(1000, 0);
    combat_apply_status(&c, E, ST_WEAPON_BLOCKED, P);   /* 240 */
    combat_apply_status(&c, E, ST_OPTICS_JAMMED, P);    /* 180 */
    combat_apply_status(&c, E, ST_BURN, P);             /* 180 */
    steps(10);
    combat_apply_status(&c, E, ST_SLOW, P);             /* 120: ends first */
    EXPECT(combat_apply_status(&c, E, ST_STUN, P));
    EXPECT_EQ(combat_status_left(&c.a[E], ST_SLOW), 0);
    EXPECT_EQ(combat_status_left(&c.a[E], ST_STUN), 30);
    EXPECT_EQ(combat_status_left(&c.a[E], ST_BURN), 170);
    combat_clear_status(&c.a[E], ST_BURN);
    EXPECT_EQ(combat_status_left(&c.a[E], ST_BURN), 0);
    EXPECT(!combat_apply_status(&c, E, ST_NONE, P));
    EXPECT(!combat_apply_status(&c, 99, ST_BURN, P));
}

/* ------------------------------------------------------------------ stat modifiers (V44) */

TEST(damage_and_poise_mods_raise_melee_and_bullets) {
    setup(20, 0);
    ActorMods m = { 0 };
    m.damage_pct = 50; m.poise_dmg_pct = 50;
    combat_set_mods(&c.a[P], &m);
    press(P, IN_LIGHT);
    steps(8);
    EXPECT_EQ(c.a[E].hp, 85);
    EXPECT_EQ(c.a[E].poise, 18 * FX_ONE);

    setup(60, 0);
    combat_set_mods(&c.a[P], &m);
    press(P, IN_SHOOT);
    steps(20);
    EXPECT_EQ(c.a[E].hp, 91);
    EXPECT_EQ(c.a[E].poise, 24 * FX_ONE);
}

TEST(move_mod_changes_walk) {
    setup(1000, 0);
    ActorMods m = { 0 };
    m.move_pct = 50;
    combat_set_mods(&c.a[P], &m);
    for (int k = 0; k < 10; k++) { in[P].mx = 1; step(); }
    EXPECT(fabsf(c.a[P].x - 27.0f) < 0.01f);
    combat_apply_status(&c, P, ST_SLOW, -1);   /* +50 and -40 add up */
    float x0 = c.a[P].x;
    for (int k = 0; k < 10; k++) { in[P].mx = 1; step(); }
    EXPECT(fabsf(c.a[P].x - x0 - 19.8f) < 0.01f);
}

TEST(max_hp_bonus_grows_and_shrinks_hp_max) {
    setup(1000, 0);
    ActorMods m = { 0 };
    m.max_hp_bonus = 20;
    combat_set_mods(&c.a[P], &m);
    EXPECT_EQ(c.a[P].hp_max, 120);
    EXPECT_EQ(c.a[P].hp, 120);
    m.max_hp_bonus = 0;
    combat_set_mods(&c.a[P], &m);
    EXPECT_EQ(c.a[P].hp_max, 100);
    EXPECT_EQ(c.a[P].hp, 100);
    EXPECT_EQ(c.a[P].mods.max_hp_bonus, 0);
}

static int32_t od_after_kill(int pct) {
    setup(20, 0);
    c.a[E].hp = 5;
    ActorMods m = { 0 };
    m.od_gain_pct = (int16_t)pct;
    combat_set_mods(&c.a[P], &m);
    press(P, IN_LIGHT);
    steps(8);
    EXPECT(!c.a[E].alive);
    return c.a[P].od;
}

TEST(od_gain_mod_scales_kill_gain) {
    EXPECT_EQ(od_after_kill(50) - od_after_kill(0), 5 * FX_ONE);
}

TEST(crit_bonus_makes_hits_crit) {
    setup(20, 0);
    ActorMods m = { 0 };
    m.crit_pct_bonus = 100;
    combat_set_mods(&c.a[P], &m);
    press(P, IN_LIGHT);
    steps(8);
    EXPECT_EQ(c.a[E].hp, 85);                  /* melee crits only with a bonus */
    setup(60, 0);
    combat_set_mods(&c.a[P], &m);
    press(P, IN_SHOOT);
    steps(20);
    EXPECT_EQ(c.a[E].hp, 91);
}
