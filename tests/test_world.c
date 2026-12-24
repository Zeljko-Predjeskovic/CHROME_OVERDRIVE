/* City world state (CITY_SPEC C12-C14, C21): clock, night, sleep, flags by name through the
 * generated table, reputation, factions, done jobs that come back the next day. */
#include <string.h>
#include "test.h"
#include "city/world.h"
#include "city/jobs.h"
#include "gen/flags_gen.h"
#include "gen/jobs_gen.h"

TEST(world_fresh_starts_at_eight_on_day_one_without_a_job) {
    CityWorld w;
    memset(&w, 0x5A, sizeof(w));
    world_fresh(&w);
    EXPECT_EQ(w.minute, 8 * 60);
    EXPECT_EQ(w.day, 0);
    EXPECT_EQ(w.job, -1);
    for (int f = 0; f < FAC_COUNT; f++) EXPECT_EQ(w.rep[f], 0);
    EXPECT_EQ(w.credits, 0);
    EXPECT_EQ(world_shards_found(&w), 0);
    EXPECT(!world_is_night(&w));
}

TEST(world_one_game_hour_is_1800_frames_and_the_day_rolls_over) {
    CityWorld w, v;
    world_fresh(&w);
    world_fresh(&v);
    world_tick(&w, WORLD_HOUR_FRAMES);
    EXPECT_EQ(w.minute, 9 * 60);
    for (int i = 0; i < WORLD_HOUR_FRAMES; i++) world_tick(&v, 1);   /* frame by frame: the same */
    EXPECT_EQ(v.minute, w.minute);
    EXPECT_EQ(v.frac, w.frac);
    world_tick(&w, 29);
    EXPECT_EQ(w.minute, 9 * 60);
    world_tick(&w, 1);
    EXPECT_EQ(w.minute, 9 * 60 + 1);
    world_add_minutes(&w, 15 * 60);                     /* 09:01 + 15 h = 00:01 next day */
    EXPECT_EQ(w.minute, 1);
    EXPECT_EQ(w.day, 1);
    world_add_minutes(&w, 3 * 1440);
    EXPECT_EQ(w.day, 4);
    EXPECT_EQ(w.minute, 1);
    world_add_minutes(&w, -50);                         /* the clock never runs back */
    EXPECT_EQ(w.minute, 1);
}

TEST(world_night_is_20_to_6) {
    CityWorld w;
    world_fresh(&w);
    int night[24];
    for (int h = 0; h < 24; h++) { w.minute = (uint16_t)(h * 60 + 59); night[h] = world_is_night(&w); EXPECT_EQ(world_hour(&w), h); }
    for (int h = 0; h < 24; h++) EXPECT_EQ(night[h], h >= 20 || h < 6);
    w.minute = 20 * 60;
    EXPECT(world_is_night(&w));
    w.minute = 6 * 60;
    EXPECT(!world_is_night(&w));
}

TEST(world_sleep_wakes_at_the_next_eight) {
    CityWorld w;
    world_fresh(&w);
    w.minute = 23 * 60;
    world_sleep(&w);
    EXPECT_EQ(w.minute, 8 * 60);
    EXPECT_EQ(w.day, 1);
    w.minute = 7 * 60;
    world_sleep(&w);
    EXPECT_EQ(w.minute, 8 * 60);
    EXPECT_EQ(w.day, 1);
    world_sleep(&w);                                     /* at 08:00: a whole day */
    EXPECT_EQ(w.day, 2);
}

TEST(world_flags_by_name_and_negation) {
    CityWorld w;
    world_fresh(&w);
    EXPECT_EQ(world_flag_id("met_glitch"), FLG_MET_GLITCH);
    EXPECT_EQ(world_flag_id("tower_pass"), FLG_TOWER_PASS);
    EXPECT_EQ(world_flag_id("no_such_flag"), -1);
    EXPECT_EQ(world_flag_id(NULL), -1);
    EXPECT_EQ(world_flag(&w, "met_glitch"), 0);
    EXPECT_EQ(world_flag(&w, "!met_glitch"), 1);
    world_set_flag(&w, "met_glitch", 1);
    EXPECT_EQ(world_flag(&w, "met_glitch"), 1);
    EXPECT_EQ(world_flag(&w, "!met_glitch"), 0);
    EXPECT(world_flag_get(&w, FLG_MET_GLITCH));
    EXPECT(!world_flag_get(&w, FLG_TOWER_PASS));
    world_set_flag(&w, "!met_glitch", 1);                /* "!x" on = x off */
    EXPECT_EQ(world_flag(&w, "met_glitch"), 0);
    EXPECT_EQ(world_flag(&w, "no_such_flag"), 0);        /* unknown = not set */
    EXPECT_EQ(world_flag(&w, "!no_such_flag"), 1);
    world_set_flag(&w, "no_such_flag", 1);               /* ignored, nothing else changes */
    for (int i = 0; i < WORLD_FLAGS_MAX / 8; i++) EXPECT_EQ(w.flags[i], 0);
    world_flag_put(&w, WORLD_FLAGS_MAX, 1);              /* out of range: ignored */
    world_flag_put(&w, -1, 1);
    EXPECT_EQ(world_flag_get(&w, WORLD_FLAGS_MAX), 0);
}

TEST(world_generated_flag_table_is_unique_and_fits) {
    EXPECT(g_flag_count > 0);
    EXPECT(g_flag_count <= WORLD_FLAGS_MAX);
    for (int i = 0; i < g_flag_count; i++) {
        EXPECT_EQ(world_flag_id(g_flag_names[i]), i);
        EXPECT(g_flag_labels[i] != NULL);
    }
    EXPECT(world_flag_id("met_glitch") >= 0);            /* C40 content flags */
    EXPECT(world_flag_id("tower_pass") >= 0);
}

TEST(world_reputation_is_clamped_and_factions_have_names) {
    CityWorld w;
    world_fresh(&w);
    world_rep_add(&w, FAC_FIXERS, 70);
    world_rep_add(&w, FAC_FIXERS, 70);
    EXPECT_EQ(w.rep[FAC_FIXERS], 100);
    world_rep_add(&w, FAC_JACKALS, -250);
    EXPECT_EQ(w.rep[FAC_JACKALS], -100);
    world_rep_add(&w, FAC_COUNT, 5);                     /* bad faction: nothing */
    world_rep_add(&w, -1, 5);
    EXPECT_EQ(w.rep[FAC_MACHINE] + w.rep[FAC_STREET], 0);
    const char *names[] = { "jackals", "machine", "fixers", "street" };
    for (int f = 0; f < FAC_COUNT; f++) {
        EXPECT(strcmp(world_faction_name(f), names[f]) == 0);
        EXPECT_EQ(world_faction_id(names[f]), f);
    }
    EXPECT_EQ(world_faction_id("police"), -1);
    EXPECT(strcmp(world_faction_name(9), "?") == 0);
}

TEST(world_repeatable_jobs_come_back_the_next_day) {
    jobs_use_table(NULL);
    CityWorld w;
    world_fresh(&w);
    EXPECT(g_job_table.job[JB_BOARD_SCRAP].repeat);
    EXPECT(!g_job_table.job[JB_DOCK_CODES].repeat);
    world_set_job_done(&w, JB_BOARD_SCRAP, 1);
    world_set_job_done(&w, JB_DOCK_CODES, 1);
    world_add_minutes(&w, 60);                           /* same day */
    EXPECT(world_job_done(&w, JB_BOARD_SCRAP));
    world_add_minutes(&w, 24 * 60);
    EXPECT(!world_job_done(&w, JB_BOARD_SCRAP));
    EXPECT(world_job_done(&w, JB_DOCK_CODES));
}

TEST(world_shards_doors_and_clock_text) {
    CityWorld w;
    world_fresh(&w);
    world_set_shard(&w, 0);
    world_set_shard(&w, 11);
    world_set_shard(&w, 11);
    world_set_shard(&w, WORLD_SHARDS_MAX);               /* ignored */
    EXPECT_EQ(world_shards_found(&w), 2);
    EXPECT(world_shard(&w, 11) && !world_shard(&w, 10));
    world_set_door(&w, 3);
    EXPECT(world_door_open(&w, 3) && !world_door_open(&w, 2));
    char s[32];
    w.minute = 21 * 60 + 5; w.day = 2;
    world_clock_text(&w, s, sizeof(s));
    EXPECT(strcmp(s, "21:05 DAY 3") == 0);
}

TEST(world_city_purse_and_lore_text) {
    CityWorld w;
    world_fresh(&w);
    world_add_credits(&w, 120);
    world_add_credits(&w, -500);
    EXPECT_EQ(w.credits, 0);
    world_add_credits(&w, 75);
    EXPECT_EQ(world_take_credits(&w), 75);           /* C60: into the next run's purse */
    EXPECT_EQ(w.credits, 0);
    EXPECT_EQ(world_take_credits(&w), 0);
    EXPECT(lore_text(0) != NULL);
    EXPECT(lore_text(11) != NULL);
    EXPECT(lore_text(12) == NULL);
    EXPECT(lore_text(-1) == NULL);
}
