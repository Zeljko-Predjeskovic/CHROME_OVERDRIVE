/* Playtest numbers inside the game: play time, tester switch, debug use. */
#include <string.h>
#include "test.h"
#include "game/game.h"
#include "game/bot.h"

static Game s_g;
static unsigned s_prev;
static void pad(unsigned held) { game_update(&s_g, held, held & ~s_prev, 128, 128); s_prev = held; }
static void fresh(void) { combat_tuning_reset(); game_init(&s_g); s_prev = 0; }

TEST(playtest_starts_with_tester_1) {
    fresh();
    EXPECT_EQ(s_g.stats.tester, 1);
    EXPECT_EQ(s_g.stats.frames, 0);
    EXPECT_EQ(s_g.tester_done, 0);
}

TEST(playtest_counts_only_running_frames) {
    fresh();
    for (int i = 0; i < 10; i++) pad(0);
    EXPECT_EQ(s_g.stats.frames, 10);
    pad(PAD_START); pad(0);                          /* paused */
    for (int i = 0; i < 10; i++) pad(0);
    pad(PAD_START); pad(0);                          /* running again: both frames count */
    EXPECT_EQ(s_g.stats.frames, 12);
}

TEST(playtest_debug_menu_and_slow_motion_mark_the_test) {
    fresh();
    pad(PAD_SELECT); pad(0);
    EXPECT(s_g.stats.debug_used);
    fresh();
    s_g.dbg.slow = 1;
    pad(0);
    EXPECT(s_g.stats.debug_used);
}

TEST(playtest_select_in_pause_starts_the_next_tester) {
    fresh();
    for (int i = 0; i < 50; i++) pad(0);
    s_g.cb.a[s_g.player].hp = 7;
    pad(PAD_START); pad(0);
    pad(PAD_SELECT); pad(0);
    EXPECT(!s_g.dbg.open);
    EXPECT_EQ(s_g.tester_done, 1);
    EXPECT_EQ(s_g.stats_prev.tester, 1);
    EXPECT_EQ(s_g.stats_prev.frames, 50);
    EXPECT_EQ(s_g.stats.tester, 2);
    EXPECT_EQ(s_g.stats.frames, 0);
    EXPECT_EQ(s_g.wave, 1);
    EXPECT_EQ(s_g.cb.a[s_g.player].hp, s_g.cb.a[s_g.player].hp_max);
    EXPECT(s_g.paused);                              /* the next tester starts with Start */
    pad(PAD_START); pad(0);
    EXPECT(!s_g.paused);
    EXPECT_EQ(s_g.stats.frames, 2);
}

TEST(playtest_numbers_match_the_fight) {
    fresh();
    s_g.cb.a[s_g.player].hp_max = s_g.cb.a[s_g.player].hp = 5000;   /* no death: kills are not reset */
    Bot b; memset(&b, 0, sizeof(b));
    for (int i = 0; i < 4000; i++) {
        int lx, ly;
        unsigned h = bot_play(&b, &s_g, &lx, &ly);
        game_update(&s_g, h, h & ~s_prev, lx, ly);
        s_prev = h;
    }
    int kills = 0, parries = 0, hits = 0;
    for (int m = 0; m < STATS_MINUTES; m++) { kills += s_g.stats.m[m].kills; parries += s_g.stats.m[m].parries; hits += s_g.stats.m[m].hits_taken; }
    EXPECT(kills >= 4);
    EXPECT_EQ(kills, s_g.kills);
    EXPECT_EQ(parries, (int)(s_g.cb.ev_total[EV_PARRY] + s_g.cb.ev_total[EV_PERFECT_PARRY]) - 0);
    EXPECT(s_g.stats.best_wave >= 2);
    EXPECT(s_g.stats.frames == 4000);
    (void)hits;
}

TEST(playtest_a_death_keeps_the_numbers) {
    fresh();
    for (int i = 0; i < 30; i++) pad(0);
    Actor *p = &s_g.cb.a[s_g.player];
    CombatEvent e = { EV_DEATH, 1, s_g.player, 0 };
    stats_event(&s_g.stats, &e, s_g.player);
    p->hp = 0; p->alive = 0;
    for (int i = 0; i < RESTART_FRAMES + 5; i++) pad(0);
    EXPECT_EQ(s_g.wave, 1);
    EXPECT_EQ(s_g.stats.tester, 1);
    EXPECT_EQ(s_g.stats.m[0].deaths, 1);
    EXPECT_EQ(s_g.stats.frames, 30 + RESTART_FRAMES + 5);
}
