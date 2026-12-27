/* PSP debug tools (game.c): menu, slow motion, single step, live values. */
#include <string.h>
#include "test.h"
#include "game/game.h"

static Game s_g;
static unsigned s_prev;
static void pad(unsigned held) {
    game_update(&s_g, held, held & ~s_prev, 128, 128);
    s_prev = held;
}
static void tap(unsigned b) { pad(b); pad(0); }
static void fresh(void) { combat_tuning_reset(); game_init(&s_g); s_prev = 0; }

TEST(select_opens_the_menu_and_freezes_the_fight) {
    fresh();
    pad(0); pad(0);
    uint32_t f = s_g.cb.frame;
    tap(PAD_SELECT);
    EXPECT(s_g.dbg.open);
    for (int i = 0; i < 20; i++) pad(0);
    EXPECT_EQ(s_g.cb.frame, f);
    tap(PAD_SELECT);
    EXPECT(!s_g.dbg.open);
    pad(0);
    EXPECT(s_g.cb.frame > f);
}

TEST(menu_moves_and_toggles) {
    fresh();
    tap(PAD_SELECT);
    tap(PAD_RIGHT);                                   /* HITBOXES on */
    EXPECT_EQ(s_g.dbg.hitboxes, 1);
    tap(PAD_DOWN); tap(PAD_RIGHT);                    /* FRAME INFO on */
    EXPECT_EQ(s_g.dbg.info, 1);
    tap(PAD_DOWN); tap(PAD_RIGHT); tap(PAD_RIGHT);    /* SPEED 1/4 */
    EXPECT_EQ(s_g.dbg.slow, 2);
    tap(PAD_LEFT);
    EXPECT_EQ(s_g.dbg.slow, 1);
    tap(PAD_UP); tap(PAD_UP); tap(PAD_UP);            /* wraps to the last line */
    EXPECT_EQ(s_g.dbg.sel, DBG_COUNT - 1);
    tap(PAD_DOWN);
    EXPECT_EQ(s_g.dbg.sel, 0);
    /* in the menu the D-pad must not reach the fight (up would be a hack) */
    EXPECT_EQ(s_g.cb.a[s_g.player].buf_age[6], 0);
}

TEST(menu_changes_live_values_within_limits) {
    fresh();
    tap(PAD_SELECT);
    for (int i = 0; i < DBG_PERFECT_PARRY; i++) tap(PAD_DOWN);
    tap(PAD_LEFT);
    EXPECT_EQ(g_tune.perfect_parry_end, 3);
    for (int i = 0; i < 20; i++) tap(PAD_LEFT);
    EXPECT_EQ(g_tune.perfect_parry_end, 1);
    for (int i = 0; i < 30; i++) tap(PAD_RIGHT);       /* never past the parry window */
    EXPECT_EQ(g_tune.perfect_parry_end, g_tune.parry_end);
    tap(PAD_DOWN);
    for (int i = 0; i < 30; i++) tap(PAD_LEFT);        /* and the parry window not below it */
    EXPECT(g_tune.parry_end >= g_tune.perfect_parry_end);
    char line[48];
    game_menu_line(DBG_PERFECT_PARRY, &s_g, line, sizeof(line));
    EXPECT(strstr(line, "PERFECT PARRY") != 0);
    EXPECT(strstr(line, "10") != 0);
    combat_tuning_reset();
}

TEST(reset_restores_the_spec_values) {
    fresh();
    g_tune.hitstop_pct = 0;
    g_tune.melee_tokens = 4;
    tap(PAD_SELECT);
    tap(PAD_UP);                                       /* RESET is the last line */
    tap(PAD_CROSS);
    EXPECT_EQ(g_tune.hitstop_pct, 100);
    EXPECT_EQ(g_tune.melee_tokens, 2);
}

TEST(slow_motion_steps_the_fight_every_nth_frame) {
    fresh();
    s_g.dbg.slow = 2;                                  /* 1/4 */
    uint32_t f = s_g.cb.frame;
    for (int i = 0; i < 40; i++) pad(0);
    EXPECT_EQ(s_g.cb.frame - f, 10u);
}

TEST(slow_motion_keeps_presses_from_skipped_frames) {
    fresh();
    s_g.dbg.slow = 3;                                  /* 1/8 */
    for (int i = 0; i < 8; i++) pad(0);                /* line up with a step */
    pad(PAD_SQUARE);                                   /* a skipped frame */
    for (int i = 0; i < 7; i++) pad(0);
    EXPECT_EQ(s_g.cb.a[s_g.player].act, ACT_LIGHT1);
}

TEST(r_in_the_menu_steps_exactly_one_frame) {
    fresh();
    tap(PAD_SELECT);
    uint32_t f = s_g.cb.frame;
    tap(PAD_R);
    EXPECT_EQ(s_g.cb.frame - f, 1u);
    pad(0); pad(0);
    EXPECT_EQ(s_g.cb.frame - f, 1u);
}

TEST(debug_settings_survive_a_restart) {
    fresh();
    s_g.dbg.hitboxes = 1;
    g_tune.walk_x10 = 25;
    s_g.cb.a[s_g.player].hp = 0;
    s_g.cb.a[s_g.player].alive = 0;
    for (int i = 0; i < RESTART_FRAMES + 2; i++) pad(0);
    EXPECT_EQ(s_g.wave, 1);
    EXPECT_EQ(s_g.dbg.hitboxes, 1);
    EXPECT_EQ(g_tune.walk_x10, 25);
    combat_tuning_reset();
}

/* Z1 (T36): X on TIME SELFTEST asks for the test; main.c runs it and writes OK or FAIL back */
TEST(time_selftest_item_asks_for_the_test) {
    fresh();
    tap(PAD_SELECT);
    while (s_g.dbg.sel != DBG_TIMETEST) tap(PAD_DOWN);
    tap(PAD_RIGHT);                                   /* not a value: left/right change nothing */
    tap(PAD_LEFT);
    EXPECT_EQ(s_g.dbg.timetest, DBG_TT_NONE);
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.dbg.timetest, DBG_TT_ASKED);
    char line[48];
    game_menu_line(DBG_TIMETEST, &s_g, line, sizeof(line));
    EXPECT(strstr(line, "TIME SELFTEST") != 0);
    EXPECT(strstr(line, "RUNNING") != 0);
    s_g.dbg.timetest = DBG_TT_OK;
    game_menu_line(DBG_TIMETEST, &s_g, line, sizeof(line));
    EXPECT(strstr(line, "OK") != 0);
    s_g.dbg.timetest = DBG_TT_FAIL;
    game_menu_line(DBG_TIMETEST, &s_g, line, sizeof(line));
    EXPECT(strstr(line, "FAIL") != 0);
    EXPECT(g_tune.walk_x10 == 18);                    /* X here is not RESET VALUES */
}

/* Z2: X on TIME ROOM starts the time room: an arena fight that records, menu closed */
TEST(time_room_item_starts_the_room) {
    fresh();
    s_g.mode = GAME_MODE_RUN;
    tap(PAD_SELECT);
    while (s_g.dbg.sel != DBG_TIMEROOM) tap(PAD_DOWN);
    char line[48];
    game_menu_line(DBG_TIMEROOM, &s_g, line, sizeof(line));
    EXPECT(strstr(line, "TIME ROOM") != 0);
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.tr.phase, TR_REC);
    EXPECT_EQ(s_g.mode, GAME_MODE_WAVES);
    EXPECT(!s_g.dbg.open);
    pad(0); pad(0);
    EXPECT_EQ(s_g.tr.t, 3);                           /* it records from the first step: the release of X and two more */
}

/* K1: X on FUTURE ROOM starts the future room: the future runs backwards, menu closed */
TEST(future_room_item_starts_the_future_room) {
    fresh();
    tap(PAD_SELECT);
    while (s_g.dbg.sel != DBG_FUTUREROOM) tap(PAD_DOWN);
    char line[48];
    game_menu_line(DBG_FUTUREROOM, &s_g, line, sizeof(line));
    EXPECT(strstr(line, "FUTURE ROOM") != 0);
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.tr.kind, TR_KIND_FUTURE);
    EXPECT_EQ(s_g.tr.phase, TR_INV);
    EXPECT(!s_g.dbg.open);
}
