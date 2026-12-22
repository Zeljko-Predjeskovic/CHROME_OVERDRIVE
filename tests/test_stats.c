/* Playtest numbers per tester and minute (game/stats.c). */
#include <string.h>
#include "test.h"
#include "game/stats.h"
#include "core/log.h"

enum { P = 0, E = 1 };
static PlayStats s;
static void ev(CombatEventType t, int src, int dst) { CombatEvent e = { t, src, dst, 10 }; stats_event(&s, &e, P); }
static void play(int frames) { for (int i = 0; i < frames; i++) stats_frame(&s, 1); }

TEST(stats_start_clean_for_a_tester) {
    stats_new_tester(&s, 2);
    EXPECT_EQ(s.tester, 2);
    EXPECT_EQ(s.frames, 0);
    EXPECT_EQ(s.first_parry, -1);
    EXPECT_EQ(s.first_perfect, -1);
    EXPECT_EQ(stats_parry_pct(&s, 0), -1);
}

TEST(stats_count_what_reached_the_player) {
    stats_new_tester(&s, 1);
    ev(EV_PARRY, P, E);            /* parry: src is the parrier */
    ev(EV_PERFECT_PARRY, P, E);
    ev(EV_BLOCK, E, P);            /* block, dodge, hit: src is the attacker */
    ev(EV_DODGE, E, P);
    ev(EV_PERFECT_DODGE, E, P);
    ev(EV_HIT, E, P);
    ev(EV_HIT, P, E);              /* the player's own hit: not an attack on the player */
    ev(EV_BLOCK, P, E);
    ev(EV_PARRY, E, P);            /* an enemy parrying the player */
    StatsMinute *m = &s.m[0];
    EXPECT_EQ(m->parries, 2);
    EXPECT_EQ(m->perfect, 1);
    EXPECT_EQ(m->blocks, 1);
    EXPECT_EQ(m->dodges, 2);
    EXPECT_EQ(m->hits_taken, 1);
    EXPECT_EQ(m->reached, 6);
    EXPECT_EQ(stats_parry_pct(&s, 0), 33);
}

TEST(stats_kills_deaths_finishers_overdrive) {
    stats_new_tester(&s, 1);
    ev(EV_DEATH, P, E);
    ev(EV_DEATH, P, 2);
    ev(EV_DEATH, E, P);
    ev(EV_FINISHER, P, E);
    ev(EV_FINISHER, E, P);
    ev(EV_OVERDRIVE_ON, P, P);
    ev(EV_OVERDRIVE_ON, E, E);
    EXPECT_EQ(s.m[0].kills, 2);
    EXPECT_EQ(s.m[0].deaths, 1);
    EXPECT_EQ(s.finishers, 1);
    EXPECT_EQ(s.overdrives, 1);
}

TEST(stats_minutes_and_first_parry_time) {
    stats_new_tester(&s, 1);
    play(100);
    ev(EV_PERFECT_PARRY, P, E);
    EXPECT_EQ(s.first_parry, 100);
    EXPECT_EQ(s.first_perfect, 100);
    play(STATS_FRAMES_PER_MIN - 101);
    EXPECT_EQ(s.minute_done, 0);
    EXPECT_EQ(stats_frame(&s, 3), 1);              /* frame 3600 ends minute 1 */
    EXPECT_EQ(s.minute_done, 1);
    EXPECT_EQ(s.best_wave, 3);
    ev(EV_PARRY, P, E);
    EXPECT_EQ(s.m[1].parries, 1);
    EXPECT_EQ(s.m[0].parries, 1);
    EXPECT_EQ(s.first_parry, 100);
}

TEST(stats_late_minutes_share_the_last_slot) {
    stats_new_tester(&s, 1);
    play(STATS_FRAMES_PER_MIN * (STATS_MINUTES + 2));
    ev(EV_HIT, E, P);
    EXPECT_EQ(s.m[STATS_MINUTES - 1].hits_taken, 1);
}

TEST(stats_log_lines_fit_and_say_what_matters) {
    char line[LOG_LINE_MAX];
    stats_new_tester(&s, 3);
    play(48 * 60);
    ev(EV_PARRY, P, E); ev(EV_HIT, E, P); ev(EV_BLOCK, E, P); ev(EV_PERFECT_PARRY, P, E);
    for (int i = 0; i < 9999; i++) ev(EV_DEATH, P, E);
    int n = stats_minute_line(&s, 0, line, sizeof(line));
    EXPECT(n > 0 && n < LOG_LINE_MAX - 12);
    EXPECT(strstr(line, "T3 min 1") != 0);
    EXPECT(strstr(line, "parried 50%") != 0);
    EXPECT(strstr(line, "kills 9999") != 0);
    s.debug_used = 1;
    s.best_wave = 4;
    play(STATS_FRAMES_PER_MIN * 5 + 30 * 60);
    n = stats_summary(&s, line, sizeof(line));
    EXPECT(n > 0 && n < LOG_LINE_MAX - 12);
    EXPECT(strstr(line, "T3 total 6:18") != 0);
    EXPECT(strstr(line, "first parry 0:48") != 0);
    EXPECT(strstr(line, "best wave 4") != 0);
    EXPECT(strstr(line, "DEBUG USED") != 0);
}

TEST(stats_summary_without_a_parry) {
    char line[LOG_LINE_MAX];
    stats_new_tester(&s, 1);
    play(600);
    stats_summary(&s, line, sizeof(line));
    EXPECT(strstr(line, "first parry -") != 0);
    EXPECT(strstr(line, "DEBUG") == 0);
}
