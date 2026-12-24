/* B23 LIFE (docs/CITY_SPEC.md C30-C32): city hacks (terminal, camera, door, billboard), RAM cost,
 * abort with refund, RAM refill, heat seen by cameras with line of sight, the drone patrol,
 * shards. */
#include "test.h"
#include "life_util.h"
#include "audio/synth.h"

static Game s_g;
static CityMap *s_m;
static int s_freeze_ram;   /* 1: the RAM refill stays out of the exact RAM checks */
static int T_CAM, T_FREE, T_WALL, C_T, C_FREE, C_WALL, D1, D2, BB, SH;

static void setup(void) {
    if (s_m) free(s_m);
    s_m = lu_map(0);
    T_CAM  = lu_ent(s_m, CE_TERMINAL, "term_cam", 1300, 1100, 0, 3, 50);   /* watched by C_T */
    C_T    = lu_ent(s_m, CE_CAMERA, "cam_t", 1300, 1000, 2, 0, 0);         /* looks +y, at the terminal */
    T_FREE = lu_ent(s_m, CE_TERMINAL, "term_free", 700, 1100, 0, 3, 50);
    C_FREE = lu_ent(s_m, CE_CAMERA, "cam_free", 700, 1030, 0, 1, 0);       /* looks +x, past the terminal */
    T_WALL = lu_ent(s_m, CE_TERMINAL, "term_wall", 1900, 1100, 0, 3, 50);
    C_WALL = lu_ent(s_m, CE_CAMERA, "cam_wall", 1900, 990, 2, 0, 0);       /* a building in between */
    lu_block(s_m, 117, 63, 4, 2);                                          /* x 1872..1935, y 1008..1039 */
    D1 = lu_ent(s_m, CE_DOOR, "door_a", 400, 400, 0, 2, 0);
    D2 = lu_ent(s_m, CE_DOOR, "door_b", 600, 400, 0, 2, 0);
    BB = lu_ent(s_m, CE_PROP, "billboard", 400, 700, 0, 1, 0);
    s_m->ent[BB].hack = 1;
    SH = lu_ent(s_m, CE_SHARD, "shard_06", 400, 1000, 0, 5, 0);
    lu_ent(s_m, CE_PROP, "plain_prop", 1000, 1500, 0, 0, 0);                 /* not hackable */
    lu_game(&s_g, s_m, 1, 12);
    s_freeze_ram = 1;
}

static void at(float x, float y) { lu_player(&s_g)->x = x; lu_player(&s_g)->y = y; }
/* with s_freeze_ram the combat RAM timer moves each frame, as if combat_step refilled the RAM:
 * life then adds nothing (see cityhack_ram_refills_one_point_per_two_seconds) */
static void frame(unsigned held, unsigned pressed) {
    if (s_freeze_ram) lu_player(&s_g)->ram_regen++;
    s_g.nsfx = 0; s_g.frame++; life_hack_input(&s_g, held, pressed); life_update(&s_g); }
/* hold up for n frames, then let go; returns what life_hack_input said on the release */
static int hold_release(int n) {
    for (int i = 0; i < n; i++) frame(PAD_UP, i == 0 ? PAD_UP : 0);
    if (s_freeze_ram) lu_player(&s_g)->ram_regen++;
    s_g.nsfx = 0; s_g.frame++;
    int r = life_hack_input(&s_g, 0, 0);
    life_update(&s_g);
    return r;
}
static void steps(int n) { for (int i = 0; i < n; i++) frame(0, 0); }
static int credits(void) { return s_g.pf.p.credits; }
static int heat(void) { return s_g.run.meta.city.heat; }

TEST(cityhack_terminal_costs_ram_pays_credits_once_per_day) {
    setup();
    at(700, 1130);
    EXPECT_EQ(life_hack_target(&s_g), T_FREE);
    EXPECT(life_hack_action(&s_g, T_FREE) != NULL);
    int c0 = credits();
    for (int i = 0; i < LIFE_HACK_HOLD + 2; i++) frame(PAD_UP, i == 0 ? PAD_UP : 0);
    EXPECT(life_hack_shown(&s_g) != NULL);                              /* one action while held */
    s_g.nsfx = 0;
    EXPECT_EQ(life_hack_input(&s_g, 0, 0), 1);                          /* release: upload */
    EXPECT(lu_has_sfx(&s_g, SFX_HACK_UP));
    EXPECT_EQ(lu_player(&s_g)->ram, 7);
    EXPECT_EQ(s_g.city.life.hack_ent, T_FREE);
    int landed = -1;
    for (int f = 0; f < 40; f++) {
        frame(0, 0);
        if (lu_has_sfx(&s_g, SFX_HACK_DONE)) landed = f;
    }
    EXPECT(landed >= LIFE_HACK_FRAMES - 2 && landed <= LIFE_HACK_FRAMES);   /* 30 frames */
    EXPECT_EQ(credits(), c0 + 50);
    EXPECT(s_g.city.msg != NULL && s_g.city.msg_frames > 0);
    EXPECT(s_g.city.msg && strstr(s_g.city.msg, "50"));
    EXPECT_EQ(s_g.city.life.hack_ent, -1);
    EXPECT(life_ent_state(&s_g, T_FREE) & LIFE_ENT_DONE);
    /* once per day: no second payout, no RAM spent */
    EXPECT_EQ(life_hack_target(&s_g), -1);
    hold_release(LIFE_HACK_HOLD + 2);
    steps(40);
    EXPECT_EQ(credits(), c0 + 50);
    EXPECT_EQ(lu_player(&s_g)->ram, 7);
    /* × on it now: not "HACK IT" */
    life_interact(&s_g, T_FREE);
    EXPECT(s_g.city.msg && strcmp(s_g.city.msg, "HACK IT") != 0);
    /* the next day it pays again */
    s_g.run.meta.city.day++;
    steps(1);
    EXPECT_EQ(life_hack_target(&s_g), T_FREE);
    hold_release(LIFE_HACK_HOLD + 2);
    steps(40);
    EXPECT_EQ(credits(), c0 + 100);
    EXPECT_EQ(lu_player(&s_g)->ram, 4);
}

TEST(cityhack_interact_on_a_fresh_terminal_says_hack_it) {
    setup();
    life_interact(&s_g, T_FREE);
    EXPECT(s_g.city.msg && strcmp(s_g.city.msg, "HACK IT") == 0);
    EXPECT(s_g.city.msg_frames > 0);
}

TEST(cityhack_a_short_tap_is_no_hack) {
    setup();
    at(700, 1130);
    for (int i = 0; i < 5; i++) frame(PAD_UP, i == 0 ? PAD_UP : 0);
    EXPECT(life_hack_shown(&s_g) == NULL);
    EXPECT_EQ(life_hack_input(&s_g, 0, 0), 0);                          /* CORE may treat it as "use" */
    steps(40);
    EXPECT_EQ(lu_player(&s_g)->ram, 10);
    EXPECT_EQ(s_g.city.life.hack_ent, -1);
    /* nothing hackable in reach: nothing happens even when held */
    at(1000, 1500);
    EXPECT_EQ(life_hack_target(&s_g), -1);
    EXPECT_EQ(hold_release(LIFE_HACK_HOLD + 2), 0);
    EXPECT_EQ(lu_player(&s_g)->ram, 10);
}

TEST(cityhack_walking_out_of_reach_aborts_with_half_refund) {
    setup();
    at(700, 1130);
    hold_release(LIFE_HACK_HOLD + 2);
    EXPECT_EQ(lu_player(&s_g)->ram, 7);
    steps(10);
    at(700, 1130 + CITY_HACK_REACH + 10);
    s_g.nsfx = 0;
    frame(0, 0);
    EXPECT_EQ(s_g.city.life.hack_ent, -1);
    EXPECT(lu_has_sfx(&s_g, SFX_HACK_ABORT));
    EXPECT_EQ(lu_player(&s_g)->ram, 9);                                 /* 3 paid, 2 back (like hack.c) */
    steps(40);
    EXPECT_EQ(credits(), 0);
    EXPECT(!(life_ent_state(&s_g, T_FREE) & LIFE_ENT_DONE));
}

TEST(cityhack_without_ram_there_is_no_upload) {
    setup();
    at(700, 1130);
    lu_player(&s_g)->ram = 2;
    hold_release(LIFE_HACK_HOLD + 2);
    EXPECT_EQ(s_g.city.life.hack_ent, -1);
    EXPECT_EQ(lu_player(&s_g)->ram, 2);
    EXPECT(s_g.city.msg != NULL);
}

TEST(cityhack_camera_goes_off_for_thirty_seconds) {
    setup();
    EXPECT(life_camera_sees(&s_g, 800, 1030, -1));                       /* cam_free looks +x */
    at(700, 1050);
    EXPECT_EQ(life_hack_target(&s_g), C_FREE);
    hold_release(LIFE_HACK_HOLD + 2);
    EXPECT_EQ(lu_player(&s_g)->ram, 9);                                 /* its a = 1 */
    int off = 0;
    for (int f = 0; f < 40; f++) { frame(0, 0); off |= lu_has_sfx(&s_g, SFX_CAM_OFF); }
    EXPECT(off);
    EXPECT(life_ent_state(&s_g, C_FREE) & LIFE_ENT_OFF);
    EXPECT(!life_camera_sees(&s_g, 800, 1030, -1));
    EXPECT_EQ(life_hack_target(&s_g), -1);                              /* nothing to do while off */
    steps(LIFE_CAM_OFF - 60);
    EXPECT(!life_camera_sees(&s_g, 800, 1030, -1));
    steps(60);
    EXPECT(life_camera_sees(&s_g, 800, 1030, -1));
}

TEST(cityhack_door_opens_for_good_by_its_door_order) {
    setup();
    at(600, 430);
    EXPECT_EQ(life_hack_target(&s_g), D2);
    hold_release(LIFE_HACK_HOLD + 2);
    int door = 0;
    for (int f = 0; f < 40; f++) { frame(0, 0); door |= lu_has_sfx(&s_g, SFX_DOOR); }
    EXPECT(door);
    EXPECT_EQ(s_g.run.meta.city.doors[0], 2);                           /* the second door: bit 1 */
    EXPECT(life_ent_state(&s_g, D2) & LIFE_ENT_OPEN);
    EXPECT(!(life_ent_state(&s_g, D1) & LIFE_ENT_OPEN));
    EXPECT_EQ(life_hack_target(&s_g), -1);
    life_init(&s_g, 2);                                                  /* back in the city later: still open */
    EXPECT(life_ent_state(&s_g, D2) & LIFE_ENT_OPEN);
}

TEST(cityhack_billboard_flips_and_pays_street_rep_once) {
    setup();
    at(400, 730);
    EXPECT_EQ(life_hack_target(&s_g), BB);
    hold_release(LIFE_HACK_HOLD + 2);
    steps(40);
    EXPECT(life_ent_state(&s_g, BB) & LIFE_ENT_FLIPPED);
    EXPECT_EQ(s_g.run.meta.city.rep[FAC_STREET], 1);
    hold_release(LIFE_HACK_HOLD + 2);                                   /* flip back: for fun only */
    steps(40);
    EXPECT(!(life_ent_state(&s_g, BB) & LIFE_ENT_FLIPPED));
    EXPECT_EQ(s_g.run.meta.city.rep[FAC_STREET], 1);
    EXPECT_EQ(lu_player(&s_g)->ram, 8);
    at(1000, 1530);                                                     /* a plain prop is no target */
    EXPECT_EQ(life_hack_target(&s_g), -1);
}

TEST(cityhack_heat_only_when_a_camera_sees_the_hack) {
    setup();
    /* the cone and the line of sight */
    EXPECT(life_camera_sees(&s_g, 1300, 1130, -1));                     /* straight ahead, 130 E */
    EXPECT(!life_camera_sees(&s_g, 1300, 1160, -1));                    /* 160 E: too far */
    EXPECT(life_camera_sees(&s_g, 1340, 1100, -1));                     /* 22 degrees off */
    EXPECT(!life_camera_sees(&s_g, 1380, 1060, -1));                    /* 53 degrees off */
    EXPECT(!life_camera_sees(&s_g, 1900, 1130, -1));                    /* behind the building */
    EXPECT(life_camera_sees(&s_g, 1900, 1005, -1));                     /* in front of it */
    EXPECT(!life_camera_sees(&s_g, 1300, 1130, C_T));                   /* that camera excluded */
    /* a hack seen: +40 */
    at(1300, 1130);
    hold_release(LIFE_HACK_HOLD + 2);
    steps(40);
    EXPECT_EQ(heat(), LIFE_HEAT_HACK);
    /* behind the building: nothing (heat only decays) */
    int h0 = heat();
    at(1900, 1130);
    hold_release(LIFE_HACK_HOLD + 2);
    steps(40);
    EXPECT(heat() <= h0 && heat() >= h0 - 1);
    EXPECT(credits() == 100);
    /* the camera looks away: nothing */
    h0 = heat();
    at(700, 1130);
    hold_release(LIFE_HACK_HOLD + 2);
    steps(40);
    EXPECT(heat() <= h0 && heat() >= h0 - 1);
    EXPECT(credits() == 150);
    /* hacking the camera that sees you does not count that camera */
    s_g.run.meta.city.heat = 0;
    at(1300, 1040);
    EXPECT_EQ(life_hack_target(&s_g), C_T);
    lu_player(&s_g)->ram = 10;
    hold_release(LIFE_HACK_HOLD + 2);
    steps(40);
    EXPECT_EQ(heat(), 0);
    EXPECT(life_ent_state(&s_g, C_T) & LIFE_ENT_OFF);
    /* the camera is off: a hack in its view now is unseen */
    s_g.run.meta.city.day++;
    at(1300, 1130);
    hold_release(LIFE_HACK_HOLD + 2);
    steps(40);
    EXPECT_EQ(heat(), 0);
}

TEST(cityhack_heat_decays_faster_in_alleys) {
    setup();
    at(1000, 1500);
    s_g.run.meta.city.heat = 40;
    steps(LIFE_HEAT_DECAY);
    EXPECT_EQ(heat(), 39);
    steps(LIFE_HEAT_DECAY * 9);
    EXPECT_EQ(heat(), 30);
    at(170, 1500);                                                      /* the alley strip */
    steps(LIFE_HEAT_DECAY);
    EXPECT_EQ(heat(), 30 - LIFE_HEAT_ALLEY);
    steps(LIFE_HEAT_DECAY * 20);
    EXPECT_EQ(heat(), 0);
}

TEST(cityhack_full_heat_sends_a_patrol_that_blocks_entrances) {
    setup();
    LifeSprite out[64];
    s_g.run.meta.city.heat = 70;
    EXPECT(!life_blocks_entrances(&s_g));
    at(1300, 1130);
    hold_release(LIFE_HACK_HOLD + 2);
    EXPECT_EQ(heat(), LIFE_HEAT_MAX);
    EXPECT(lu_has_sfx(&s_g, SFX_ALARM));
    EXPECT(life_blocks_entrances(&s_g));
    steps(40);
    int n = life_drawables(&s_g, out, 64), drone = -1;
    for (int i = 0; i < n; i++) if (out[i].sprite && !strncmp(out[i].sprite, "drone", 5)) drone = i;
    EXPECT(drone >= 0);
    if (drone >= 0) {
        float d = lu_d(out[drone].x, out[drone].y, 1300, 1130);
        EXPECT(d > 20.0f && d < 60.0f);                                 /* it orbits the player */
        EXPECT(out[drone].h > 0);
    }
    steps(LIFE_PATROL - 100);
    EXPECT(life_blocks_entrances(&s_g));
    steps(100);
    EXPECT(!life_blocks_entrances(&s_g));
    n = life_drawables(&s_g, out, 64);
    for (int i = 0; i < n; i++) EXPECT(!out[i].sprite || strncmp(out[i].sprite, "drone", 5));
    /* again, then an alley shakes it off */
    s_g.run.meta.city.day++;
    s_g.run.meta.city.heat = 90;
    at(1300, 1130);
    hold_release(LIFE_HACK_HOLD + 2);
    EXPECT(life_blocks_entrances(&s_g));
    at(170, 1500);
    steps(1);
    EXPECT(!life_blocks_entrances(&s_g));
    /* and the hideout clears everything */
    s_g.run.meta.city.day++;
    s_g.run.meta.city.heat = 90;
    lu_player(&s_g)->ram = 10;
    at(1300, 1130);
    hold_release(LIFE_HACK_HOLD + 2);
    EXPECT(life_blocks_entrances(&s_g));
    life_enter_hideout(&s_g);
    EXPECT(!life_blocks_entrances(&s_g));
    EXPECT_EQ(heat(), 0);
}

TEST(cityhack_shard_pickup_keeps_it_and_shows_the_lore) {
    setup();
    EXPECT(!(life_ent_state(&s_g, SH) & LIFE_ENT_GONE));
    s_g.nsfx = 0;
    life_interact(&s_g, SH);
    EXPECT_EQ(s_g.run.meta.city.shards[0], 1 << 5);
    EXPECT(s_g.city.msg != NULL && s_g.city.msg_frames > 0);
    EXPECT(lu_has_sfx(&s_g, SFX_BUY));
    EXPECT(life_ent_state(&s_g, SH) & LIFE_ENT_GONE);
    s_g.nsfx = 0;
    life_interact(&s_g, SH);                                            /* only once */
    EXPECT(!lu_has_sfx(&s_g, SFX_BUY));
    EXPECT_EQ(s_g.run.meta.city.shards[0], 1 << 5);
}

TEST(cityhack_ram_refills_one_point_per_two_seconds) {
    setup();
    s_freeze_ram = 0;
    at(1000, 1500);
    Actor *p = lu_player(&s_g);
    p->ram = 4;
    steps(2 * LIFE_RAM_FRAMES);
    EXPECT_EQ(p->ram, 6);
    p->ram = p->ram_max;
    steps(5 * LIFE_RAM_FRAMES);
    EXPECT_EQ(p->ram, p->ram_max);                                      /* never above the maximum */
    /* when combat runs in the city and regenerates the RAM itself, life does not add a second point */
    p->ram = 4;
    for (int f = 0; f < 2 * LIFE_RAM_FRAMES - 1; f++) { p->ram_regen += 256; frame(0, 0); }
    EXPECT_EQ(p->ram, 4);
}
