/* The open city as a game mode (B23, docs/CITY_SPEC.md C1-C4, C14, C30): title -> city, walking
 * without combat, the camera, interaction (nearest, every kind), warps and doors, pause, RAM refill,
 * the mission round trip (city -> run / infiltration -> back at the entrance, +2 h, summary) and
 * the hideout link (hub STREET -> city -> hideout_door -> hub).
 * Written so it holds with the weak stand-ins of the other parts and with their real code: what the
 * stand-ins cannot show (a dialogue, the job board) is checked through city.used_kind. */
#include <math.h>
#include <string.h>
#include "test.h"
#include "game/game.h"

static Game s_g;
static Actor *pl(void) { return &s_g.cb.a[s_g.player]; }
static void idle(int n) { for (int i = 0; i < n; i++) game_update(&s_g, 0, 0, 128, 128); }
static void tap(unsigned b) { game_update(&s_g, b, b, 128, 128); game_update(&s_g, 0, 0, 128, 128); }
static const CityMap *map(void) { return city_map(0); }
static int ent(const char *id) { return city_ent_find(map(), id); }
static const CityEnt *E(const char *id) { return &map()->ent[ent(id)]; }
static float dist_to(const char *id) {
    const CityEnt *e = E(id);
    return sqrtf((pl()->x - e->x) * (pl()->x - e->x) + (pl()->y - e->y) * (pl()->y - e->y));
}
static void set_hour(int h) { s_g.run.meta.city.minute = (uint16_t)(h * 60); }
static void to_city(void) {
    game_init(&s_g);
    world_fresh(&s_g.run.meta.city);
    city_from_title(&s_g, 77);
    set_hour(12);
}
/* in front of an entity, as the player would stand to use it */
static void stand_at(const char *id) {
    float x, y;
    city_front_of(map(), ent(id), 16, CITY_BODY_R, &x, &y);
    pl()->x = x; pl()->y = y;
    idle(1);
}

TEST(city_title_goes_to_the_city_outside_the_hideout) {
    to_city();
    EXPECT_EQ(s_g.mode, GAME_MODE_CITY);
    EXPECT(s_g.city.map == map());
    EXPECT(s_g.city.map != NULL);
    EXPECT_EQ(s_g.hub.seed, 77);                            /* the hideout terminal keeps its seed chain */
    EXPECT(dist_to("hideout_door") < 48);
    EXPECT(pl()->alive);
    EXPECT_EQ(game_enemies_alive(&s_g), 0);
    EXPECT_EQ(s_g.city.screen, CITY_SCR_NONE);
    EXPECT(!s_g.city.from_city);
    EXPECT(fabsf(s_g.cam_x - pl()->x) < 1 && fabsf(s_g.cam_y - pl()->y) < 1);
}

TEST(city_walking_collides_and_the_camera_follows) {
    to_city();
    float x0 = pl()->x, y0 = pl()->y;
    for (int i = 0; i < 120; i++) game_update(&s_g, 0, 0, 255, 128);   /* along the street */
    EXPECT(fabsf(pl()->x - x0) + fabsf(pl()->y - y0) > 60);
    EXPECT(!city_blocked(map(), pl()->x, pl()->y, CITY_BODY_R));
    EXPECT(fabsf(s_g.cam_x - pl()->x) < 40 && fabsf(s_g.cam_y - pl()->y) < 40);
    uint32_t r = 5;
    for (int i = 0; i < 3000; i++) {                       /* anywhere: never inside a building or the void */
        if (i % 40 == 0) r = r * 1103515245u + 12345u;
        game_update(&s_g, 0, 0, (int)((r >> 8) & 255), (int)((r >> 16) & 255));
        if (city_blocked(map(), pl()->x, pl()->y, CITY_BODY_R - 0.5f)) { EXPECT(!"inside a wall"); break; }
    }
    EXPECT_EQ(s_g.mode, GAME_MODE_CITY);
}

TEST(city_has_no_combat) {
    to_city();
    static const unsigned k_buttons[] = { PAD_SQUARE, PAD_TRIANGLE, PAD_CIRCLE, PAD_L, PAD_R, PAD_L | PAD_R };
    for (unsigned k = 0; k < sizeof(k_buttons) / sizeof(k_buttons[0]); k++) {
        for (int f = 0; f < 20; f++) {
            game_update(&s_g, k_buttons[k], f == 0 ? k_buttons[k] : 0, 128, 128);
            EXPECT(pl()->act == ACT_IDLE);
        }
        idle(2);
    }
    EXPECT(!pl()->od_active);
    EXPECT_EQ(s_g.cb.n, 1);                                /* nobody else in the fight */
}

TEST(city_interaction_picks_the_nearest_present_entity) {
    to_city();
    const CityEnt *b = E("board_plaza"), *v = E("vex");
    pl()->x = (float)b->x + 4; pl()->y = (float)b->y + 12;
    idle(1);
    EXPECT_EQ(city_interactable(&s_g), ent("board_plaza"));
    EXPECT_EQ(s_g.city.near, ent("board_plaza"));
    pl()->x = (float)v->x + 4; pl()->y = (float)v->y + 12;
    idle(1);
    EXPECT_EQ(city_interactable(&s_g), ent("vex"));
    pl()->x = (float)v->x + 200; pl()->y = (float)v->y;   /* nothing in reach */
    idle(1);
    EXPECT_EQ(city_interactable(&s_g), -1);
    /* UNIT 7 only at night (C38) */
    stand_at("unit7");
    EXPECT(city_interactable(&s_g) != ent("unit7"));
    EXPECT(!city_ent_here(&s_g, ent("unit7")));
    set_hour(22);
    idle(1);
    EXPECT(city_ent_here(&s_g, ent("unit7")));
    EXPECT_EQ(city_interactable(&s_g), ent("unit7"));
    set_hour(3);
    idle(1);
    EXPECT_EQ(city_interactable(&s_g), ent("unit7"));
    /* the tower lobby only with the flag (stand-in: no flag is ever set) */
    EXPECT_EQ(city_ent_here(&s_g, ent("tower_lobby")), world_flag(&s_g.run.meta.city, "tower_pass"));
    EXPECT(city_prompt(&s_g, ent("vex")) != NULL);
    EXPECT(city_prompt(&s_g, ent("board_plaza")) != NULL);
    EXPECT(city_prompt(&s_g, ent("spawn")) == NULL);
}

TEST(city_each_kind_dispatches) {
    to_city();
    stand_at("vex");                                        /* npc: the dialogue */
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.city.used_ent, ent("vex"));
    EXPECT_EQ(s_g.city.used_kind, CE_NPC);
    for (int i = 0; i < 600 && dlg_active(&s_g); i++) tap(PAD_CIRCLE);
    stand_at("board_plaza");                                /* the job board, by up-tap */
    tap(PAD_UP);
    EXPECT_EQ(s_g.city.used_kind, CE_JOBBOARD);
    for (int i = 0; i < 60 && jobs_board_active(&s_g); i++) tap(PAD_CIRCLE);
    stand_at("term_plaza");                                 /* a terminal: life */
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.city.used_kind, CE_TERMINAL);
    stand_at("mara");                                       /* a vendor: the vendor screen */
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.city.used_kind, CE_VENDOR);
    EXPECT_EQ(s_g.pf.screen, PF_VENDOR);
    EXPECT_EQ(s_g.pf.vendor, ROOM_CLINIC);
    float x = pl()->x;
    for (int i = 0; i < 30; i++) game_update(&s_g, 0, 0, 255, 128);   /* the screen holds the player */
    EXPECT(fabsf(pl()->x - x) < 0.01f);
    tap(PAD_CIRCLE);
    EXPECT_EQ(s_g.pf.screen, PF_NONE);
    stand_at("brick");
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.pf.vendor, ROOM_WEAPONS);
    tap(PAD_CIRCLE);
    EXPECT(city_open_vendor(&s_g, "blackmarket"));
    EXPECT_EQ(s_g.pf.vendor, ROOM_BLACKMARKET);
    tap(PAD_CIRCLE);
    EXPECT(!city_open_vendor(&s_g, "spa"));
    EXPECT_EQ(s_g.pf.screen, PF_NONE);
    stand_at("alley_gate");                                 /* a mission entrance: a job or a message */
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.city.used_kind, CE_ENTRANCE);
    if (s_g.mode == GAME_MODE_CITY) EXPECT(s_g.city.msg != NULL);
    else EXPECT(s_g.city.from_city && s_g.city.return_ent == ent("alley_gate"));
}

TEST(city_hideout_door_leads_to_the_hub) {
    to_city();
    stand_at("hideout_door");
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.mode, GAME_MODE_HUB);
    EXPECT_EQ(s_g.hub.seed, 77);
}

TEST(city_warps_and_doors) {
    to_city();
    stand_at("metro_stairs");
    tap(PAD_CROSS);
    EXPECT(dist_to("metro_platform") < 40);
    EXPECT(!city_blocked(map(), pl()->x, pl()->y, CITY_BODY_R));
    EXPECT_EQ(s_g.city.warps, 1);
    EXPECT(fabsf(s_g.cam_x - pl()->x) < 1);                 /* the camera jumps along */
    stand_at("metro_platform");
    tap(PAD_CROSS);
    EXPECT(dist_to("metro_stairs") < 40);
    /* the roof door: locked until hacked open (world doors bit) */
    stand_at("roof_door");
    float x = pl()->x, y = pl()->y;
    EXPECT(!city_door_open(&s_g, ent("roof_door")));
    tap(PAD_CROSS);
    EXPECT(s_g.city.msg != NULL);
    EXPECT(fabsf(pl()->x - x) + fabsf(pl()->y - y) < 1);
    int d = city_door_index(map(), ent("roof_door"));
    EXPECT(d >= 0);
    s_g.run.meta.city.doors[d / 8] |= (uint8_t)(1u << (d % 8));
    EXPECT(city_door_open(&s_g, ent("roof_door")));
    tap(PAD_CROSS);
    EXPECT(dist_to("roof_glitch") < 40);
    EXPECT(dist_to("glitch") < 120);                         /* GLITCH's rooftop */
    stand_at("roof_glitch");
    tap(PAD_CROSS);
    EXPECT(dist_to("roof_door") < 40);
}

TEST(city_pause_and_back_to_the_title) {
    to_city();
    tap(PAD_START);
    EXPECT_EQ(s_g.city.screen, CITY_SCR_PAUSE);
    float x = pl()->x;
    for (int i = 0; i < 20; i++) game_update(&s_g, 0, 0, 255, 128);
    EXPECT(fabsf(pl()->x - x) < 0.01f);
    int tab = s_g.city.pause_tab;
    tap(PAD_R);
    EXPECT_EQ(s_g.city.pause_tab, (tab + 1) % CITY_PAUSE_TABS);
    tap(PAD_L);
    EXPECT_EQ(s_g.city.pause_tab, tab);
    tap(PAD_TRIANGLE);
    EXPECT(s_g.city.title_armed);
    EXPECT(!s_g.to_title);
    tap(PAD_START);                                         /* resume: the question is reset */
    EXPECT_EQ(s_g.city.screen, CITY_SCR_NONE);
    tap(PAD_START);
    EXPECT(!s_g.city.title_armed);
    tap(PAD_TRIANGLE);
    tap(PAD_TRIANGLE);
    EXPECT(s_g.to_title);
    EXPECT(s_g.run.meta_dirty);                             /* saved on the way out */
}

TEST(city_ram_refills) {
    to_city();
    pl()->ram = 0;
    idle(2 * CITY_RAM_FRAMES + 1);
    EXPECT_EQ(pl()->ram, 2);
    pl()->ram = pl()->ram_max;
    idle(CITY_RAM_FRAMES + 1);
    EXPECT_EQ(pl()->ram, pl()->ram_max);
}

static void die_until_city(void) {
    for (int f = 0; f < 2000 && s_g.mode != GAME_MODE_CITY; f++) {
        if (pl()->alive && (s_g.mode == GAME_MODE_RUN || s_g.mode == GAME_MODE_STEALTH)) { pl()->hp = 0; pl()->alive = 0; }
        game_update(&s_g, f % 2 ? PAD_CROSS : 0, f % 2 ? PAD_CROSS : 0, 128, 128);
    }
}

TEST(city_mission_round_trip_run) {
    to_city();
    set_hour(10);
    uint32_t runs = s_g.run.meta.runs;
    JobMission m = { JOB_RUN, 1, 0, 0, 99, -1 };
    city_start_mission(&s_g, ent("alley_gate"), &m);
    EXPECT_EQ(s_g.mode, GAME_MODE_RUN);
    EXPECT_EQ(s_g.run.seed, 99);
    EXPECT(s_g.city.from_city);
    EXPECT_EQ(s_g.city.return_ent, ent("alley_gate"));
    EXPECT(s_g.run.meta_dirty);                             /* C23: saved at the start */
    die_until_city();
    EXPECT_EQ(s_g.mode, GAME_MODE_CITY);
    EXPECT(!s_g.city.from_city);
    EXPECT(dist_to("alley_gate") < 40);                     /* back at the entrance it left from */
    EXPECT_EQ(s_g.run.meta.city.minute, 12 * 60);           /* + 2 hours */
    EXPECT_EQ(s_g.city.screen, CITY_SCR_SUMMARY);
    EXPECT_EQ(s_g.hub.sum.kind, HUB_SUM_RUN);
    EXPECT_EQ(s_g.hub.sum.won, 0);
    EXPECT_EQ(s_g.run.meta.runs, runs + 1);                 /* DATA and meta as in the hub */
    EXPECT(s_g.run.meta_dirty);
    tap(PAD_CROSS);                                         /* too early: the summary stays */
    EXPECT_EQ(s_g.city.screen, CITY_SCR_SUMMARY);
    idle(HUB_SUMMARY_MIN);
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.city.screen, CITY_SCR_NONE);
    EXPECT_EQ(s_g.hub.sum.kind, HUB_SUM_NONE);              /* the hideout will not show it again */
    stand_at("hideout_door");
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.mode, GAME_MODE_HUB);
    EXPECT_EQ(s_g.hub.screen, HUB_SCR_NONE);
}

TEST(city_mission_round_trip_infiltration_and_abandon) {
    to_city();
    set_hour(23);
    JobMission m = { JOB_INFIL, 0, 0, MIS_DATA, 1234, -1 };
    city_start_mission(&s_g, ent("warehouse_dock"), &m);
    EXPECT_EQ(s_g.mode, GAME_MODE_STEALTH);
    EXPECT_EQ(s_g.sf.level, 0);
    EXPECT_EQ(s_g.sf.st.map.mission, MIS_DATA);
    tap(PAD_START);                                         /* H23: abandon = a loss, back to the city */
    tap(PAD_TRIANGLE);
    tap(PAD_TRIANGLE);
    EXPECT_EQ(s_g.mode, GAME_MODE_CITY);
    EXPECT(dist_to("warehouse_dock") < 40);
    EXPECT_EQ(s_g.run.meta.city.minute, 60);                /* 23:00 + 2 h wraps midnight */
    EXPECT_EQ(s_g.hub.sum.kind, HUB_SUM_INFIL);
    EXPECT_EQ(s_g.city.screen, CITY_SCR_SUMMARY);
    /* level and mission from the job (tower: level 2) */
    JobMission t = { JOB_INFIL, 0, 2, MIS_RESCUE, 555, -1 };
    city_start_mission(&s_g, ent("tower_lobby"), &t);
    EXPECT_EQ(s_g.sf.level, 2);
    EXPECT_EQ(s_g.sf.st.map.mission, MIS_RESCUE);
    die_until_city();
    EXPECT_EQ(s_g.mode, GAME_MODE_CITY);
    EXPECT(dist_to("tower_lobby") < 40);
}

TEST(city_job_tier_raises_the_run_tier) {
    to_city();
    JobMission m = { JOB_RUN, 3, 0, 0, 4242, -1 };
    city_start_mission(&s_g, ent("scrapyard_gate"), &m);
    EXPECT_EQ(s_g.run.tier_bonus, 2);
    EXPECT_EQ(s_g.run.map.room[0].tier, 2);                 /* the start room is tier 0 in a plain run */
    Game plain;
    game_init(&plain);
    run_start(&plain, 4242);
    EXPECT_EQ(plain.run.tier_bonus, 0);
    EXPECT_EQ(plain.run.map.room[0].tier, 0);
    for (int i = 0; i < plain.run.map.nrooms; i++) {
        int t = plain.run.map.room[i].tier + 2;
        EXPECT_EQ(s_g.run.map.room[i].tier, t > RUN_TIER_MAX ? RUN_TIER_MAX : t);
    }
}

TEST(city_hub_street_leads_out_and_hub_missions_still_return_to_the_hub) {
    game_init(&s_g);
    world_fresh(&s_g.run.meta.city);
    hub_enter(&s_g, 31);
    EXPECT_EQ(s_g.mode, GAME_MODE_HUB);
    const HubStation *st = &g_hub_stations[HUB_ST_STREET];
    EXPECT(fabsf(st->x) < HUB_HW && fabsf(st->y) < HUB_HH);
    EXPECT_EQ(hub_station_near(HUB_START_X, HUB_START_Y), -1);
    pl()->x = st->x; pl()->y = st->y - st->bd / 2 - 10;
    idle(1);
    EXPECT_EQ(s_g.hub.near, HUB_ST_STREET);
    tap(PAD_UP);
    EXPECT_EQ(s_g.mode, GAME_MODE_CITY);
    EXPECT(dist_to("hideout_door") < 40);                   /* out of the hideout door */
    stand_at("hideout_door");
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.mode, GAME_MODE_HUB);
    /* the hub's own terminal: the run ends in the hideout, not in the city */
    run_start(&s_g, 5);
    EXPECT(!s_g.city.from_city);
    pl()->hp = 0; pl()->alive = 0;
    for (int f = 0; f < 400 && s_g.mode == GAME_MODE_RUN; f++) idle(1);
    EXPECT_EQ(s_g.mode, GAME_MODE_HUB);
    EXPECT_EQ(s_g.hub.screen, HUB_SCR_SUMMARY);
}

TEST(city_clock_saves_every_two_hours) {
    to_city();
    s_g.run.meta_dirty = 0;
    set_hour(9);
    idle(1);
    s_g.city.save_hour = 9;                                 /* the last save at 9:00 */
    s_g.run.meta_dirty = 0;
    s_g.run.meta.city.minute = 10 * 60 + 59;
    idle(1);
    EXPECT(!s_g.run.meta_dirty);                            /* 10:59: not yet */
    s_g.run.meta.city.minute = 11 * 60;
    idle(1);
    EXPECT(s_g.run.meta_dirty);                             /* two hours after 9:00 */
}

/* B23 integration with SYSTEMS (C60, C66-C69) and LIFE (C31): the purse, the journal, the saves */
TEST(city_purse_journal_and_saves_with_the_real_parts) {
    to_city();
    CityWorld *w = &s_g.run.meta.city;
    world_add_credits(w, 500);
    EXPECT(city_open_vendor(&s_g, "clinic"));               /* the vendor screen spends the purse */
    EXPECT_EQ(s_g.pf.p.credits, 500);
    s_g.pf.p.credits -= 120;                                /* as if something was bought */
    s_g.run.meta_dirty = 0;
    tap(PAD_CIRCLE);
    EXPECT_EQ(s_g.pf.screen, PF_NONE);
    EXPECT_EQ(w->credits, 380);                             /* what is left goes back */
    EXPECT(s_g.run.meta_dirty);
    tap(PAD_CIRCLE);                                        /* the input reached pf_update only while open */
    EXPECT_EQ(s_g.city.screen, CITY_SCR_NONE);

    w->job = 0;                                             /* the journal: X twice drops the job */
    tap(PAD_START);
    while (s_g.city.pause_tab != CITY_PAUSE_JOURNAL) tap(PAD_R);
    tap(PAD_CROSS);
    EXPECT_EQ(w->job, 0);
    EXPECT(s_g.city.dlg.drop_armed);
    tap(PAD_CROSS);
    EXPECT_EQ(w->job, -1);
    EXPECT(s_g.run.meta_dirty);
    tap(PAD_START);

    set_hour(10);
    JobMission m = { JOB_RUN, 1, 0, 0, 99, -1 };
    city_start_mission(&s_g, ent("alley_gate"), &m);        /* the purse goes into the run (C60) */
    EXPECT_EQ(w->credits, 0);
    EXPECT(s_g.pf.p.credits >= 380);
    die_until_city();
    EXPECT_EQ(w->minute, 12 * 60);                          /* + 2 hours once (C66), not 4 */

    s_g.city.screen = CITY_SCR_NONE;
    s_g.hub.sum.kind = HUB_SUM_NONE;
    stand_at("hideout_door");
    s_g.run.meta_dirty = 0;
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.mode, GAME_MODE_HUB);
    EXPECT(s_g.run.meta_dirty);                             /* saved on entering the hideout */
}
