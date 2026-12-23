/* B21: which track the game wants (music_pick, AUDIO_SPEC M9) and the effects hooked to game
 * events (E9: alarm, camera off, takedown, door, buy, menus). */
#include <string.h>
#include "test.h"
#include "game/game.h"
#include "game/music_pick.h"
#include "audio/synth.h"
#include "input.h"

static Game s_g;
static unsigned s_prev;
static int has(int id) { for (int i = 0; i < s_g.nsfx; i++) if (s_g.sfx[i] == id) return 1; return 0; }
static void pad(unsigned held) { game_update(&s_g, held, held & ~s_prev, 128, 128); s_prev = held; }
static void idle(int n) { for (int i = 0; i < n; i++) pad(0); }
static Actor *P(void) { return &s_g.cb.a[s_g.player]; }
static void kill_all(void) {
    for (int i = 0; i < s_g.cb.n; i++)
        if (i != s_g.player && s_g.cb.a[i].alive) s_g.cb.a[i].hp = 0, s_g.cb.a[i].alive = 0;
}
static void fresh_run(uint32_t seed) { combat_tuning_reset(); game_init(&s_g); s_prev = 0; run_start(&s_g, seed); }
static int enter_type(int type) {
    int r = run_find_room(&s_g, type, 0);
    if (r < 0) return 0;
    run_debug_enter(&s_g, r);
    idle(RUN_FADE + 2);
    return 1;
}

/* ------------------------------------------------------------------ music_pick */

TEST(music_pick_wave_mode_fights_and_falls_silent_on_death) {
    combat_tuning_reset();
    game_init(&s_g);
    EXPECT_EQ(music_pick(&s_g), MUS_COMBAT);
    P()->hp = 0; P()->alive = 0;
    idle(2);
    EXPECT_EQ(s_g.state, GS_DEAD);
    EXPECT_EQ(music_pick(&s_g), MUS_NONE);
}

TEST(music_pick_run_combat_while_enemies_or_waves_remain_then_run) {
    uint32_t seed = 1;                                 /* a map whose combat room has several waves */
    for (; seed < 200; seed++) {
        RunMap m;
        runmap_generate(&m, seed);
        int r = -1;
        for (int k = 0; k < m.nrooms; k++) if (m.room[k].type == ROOM_COMBAT && m.room[k].nwaves > 1) r = k;
        if (r >= 0) break;
    }
    fresh_run(seed);
    EXPECT(game_enemies_alive(&s_g) > 0);
    EXPECT_EQ(music_pick(&s_g), MUS_COMBAT);           /* the start room has a wave too */
    EXPECT(enter_type(ROOM_COMBAT));
    EXPECT_EQ(music_pick(&s_g), MUS_COMBAT);
    EXPECT(s_g.run.map.room[s_g.run.room].nwaves > 1);
    {
        kill_all();                                    /* the pause between two waves stays combat */
        idle(3);
        EXPECT_EQ(s_g.run.phase, RP_FIGHT);
        EXPECT_EQ(game_enemies_alive(&s_g), 0);
        EXPECT_EQ(music_pick(&s_g), MUS_COMBAT);
    }
    for (int f = 0; f < 2000 && s_g.run.phase != RP_OPEN; f++) { kill_all(); idle(1); }
    EXPECT_EQ(s_g.run.phase, RP_OPEN);
    EXPECT_EQ(music_pick(&s_g), MUS_RUN);              /* cleared: the driving run track */
}

TEST(music_pick_shop_dead_and_won) {
    fresh_run(29);
    EXPECT(enter_type(ROOM_SHOP));
    EXPECT_EQ(music_pick(&s_g), MUS_SHOP);
    s_g.pf.screen = PF_SHOP;                           /* the shop screen keeps the shop music */
    EXPECT_EQ(music_pick(&s_g), MUS_SHOP);
    s_g.pf.screen = PF_NONE;
    s_g.run.phase = RP_DEAD;
    EXPECT_EQ(music_pick(&s_g), MUS_NONE);             /* the death sound stands alone */
    s_g.run.phase = RP_WON;
    EXPECT_EQ(music_pick(&s_g), MUS_TITLE);            /* the results screen */
}

TEST(music_pick_boss_wins_over_everything_in_a_fight) {
    fresh_run(11);
    EXPECT(enter_type(ROOM_ELITE));
    int e = -1;
    for (int i = 0; i < s_g.cb.n; i++) if (i != s_g.player && s_g.cb.a[i].alive) { e = i; break; }
    EXPECT(e >= 0);
    if (e < 0) return;
    EXPECT_EQ(music_pick(&s_g), MUS_COMBAT);
    s_g.ai.b[e].kind = (AiKind)MUSIC_BOSS_KIND;
    EXPECT_EQ(music_pick(&s_g), MUS_BOSS);
    s_g.cb.a[e].alive = 0;                             /* a dead boss is no boss fight */
    EXPECT(music_pick(&s_g) != MUS_BOSS);
    EXPECT_EQ(MUSIC_BOSS_KIND, AI_BOSS);               /* B21 merge: wired to the boss kind */
}

TEST(music_pick_infiltration_alarm_and_report) {
    combat_tuning_reset();
    game_init(&s_g);
    sf_start(&s_g, 99);
    EXPECT_EQ(music_pick(&s_g), MUS_INFIL);
    s_g.sf.st.alarm = 300;
    EXPECT_EQ(music_pick(&s_g), MUS_ALARM);
    s_g.sf.st.alarm = 0;
    EXPECT_EQ(music_pick(&s_g), MUS_INFIL);
    s_g.sf.phase = SF_FLOOR_DONE;
    EXPECT_EQ(music_pick(&s_g), MUS_INFIL);
    s_g.sf.phase = SF_DEAD;
    EXPECT_EQ(music_pick(&s_g), MUS_NONE);
    s_g.sf.phase = SF_REPORT;
    EXPECT_EQ(music_pick(&s_g), MUS_TITLE);
}

/* B23 (CITY_SPEC C36, AUDIO_SPEC M14): the city plays day or night by the clock; a dialogue keeps
 * the track that played when it began */
TEST(music_pick_city_day_night_and_dialogue_keeps_it) {
    combat_tuning_reset();
    game_init(&s_g);
    s_g.mode = GAME_MODE_CITY;
    world_fresh(&s_g.run.meta.city);
    s_g.city.map = NULL;
    life_init(&s_g, 1);
    s_g.run.meta.city.minute = 12 * 60;
    EXPECT_EQ(music_pick(&s_g), MUS_CITY_DAY);
    life_update(&s_g);
    EXPECT_EQ(music_pick(&s_g), MUS_CITY_DAY);
    s_g.run.meta.city.minute = 21 * 60;
    life_update(&s_g);
    EXPECT_EQ(music_pick(&s_g), MUS_CITY_NIGHT);
    s_g.run.meta.city.minute = 5 * 60 + 59;
    life_update(&s_g);
    EXPECT_EQ(music_pick(&s_g), MUS_CITY_NIGHT);
    s_g.city.dlg.active = 1;                          /* talking while the sun comes up */
    s_g.run.meta.city.minute = 6 * 60 + 5;
    life_update(&s_g);
    EXPECT_EQ(music_pick(&s_g), MUS_CITY_NIGHT);
    s_g.city.dlg.active = 0;                          /* the dialogue ends: the day starts */
    life_update(&s_g);
    EXPECT_EQ(music_pick(&s_g), MUS_CITY_DAY);
    s_g.mode = GAME_MODE_HUB;                         /* the hideout keeps its own */
    EXPECT_EQ(music_pick(&s_g), MUS_HUB);
}

/* ------------------------------------------------------------------ effect hooks */

TEST(sfx_hooks_stealth_alarm_camera_takedown) {
    combat_tuning_reset();
    game_init(&s_g);
    sf_start(&s_g, 99);
    StEvents ev;
    memset(&ev, 0, sizeof(ev));
    s_g.nsfx = 0;
    ev.flags = STE_ALARM;
    sf_apply_events(&s_g, &ev);
    EXPECT(has(SFX_ALARM));
    s_g.nsfx = 0;
    ev.flags = STE_CAM_OFF;
    sf_apply_events(&s_g, &ev);
    EXPECT(has(SFX_CAM_OFF));
    /* a guard from behind (the scene of test_stealth_flow.c): the takedown sound, not the finisher */
    Stealth *st = &s_g.sf.st;
    int tx = -1, ty = -1;
    for (int y = 1; y < ST_TH - 1 && tx < 0; y++)
        for (int x = 4; x < ST_TW - 1 && tx < 0; x++) {
            int ok = 1;
            for (int k = 0; k <= 3 && ok; k++)
                for (int dy = -1; dy <= 1 && ok; dy++) ok = ST_KIND(st->map.t[y + dy][x - k]) == ST_FLOOR;
            if (ok) { tx = x; ty = y; }
        }
    EXPECT(tx >= 0);
    if (tx < 0) return;
    for (int i = 0; i < s_g.cb.n; i++)
        if (i != s_g.player && s_g.cb.a[i].alive) s_g.cb.a[i].alive = 0, s_g.cb.a[i].hp = 0;
    int a = st->g[0].actor;
    EXPECT(a >= 0);
    if (a < 0) return;
    float cx, cy;
    st_tile_center(tx, ty, &cx, &cy);
    Actor *e = &s_g.cb.a[a];
    e->alive = 1; e->hp = e->hp_max;
    e->x = cx; e->y = cy; e->face_x = 1; e->face_y = 0;
    st->g[0].st = GS_PATROL; st->g[0].meter = 0; st->g[0].face = 0.0f;
    P()->x = cx - 20; P()->y = cy; P()->face_x = 1; P()->face_y = 0;
    EXPECT_EQ(sf_takedown_target(st, &s_g.cb, s_g.player), a);
    game_update(&s_g, PAD_SQUARE, PAD_SQUARE, 128, 128);
    EXPECT(has(SFX_TAKEDOWN));
    EXPECT(!has(SFX_FINISHER));
}

TEST(sfx_hooks_door_opens_when_the_room_is_cleared) {
    fresh_run(7);
    int door = 0;
    for (int f = 0; f < 2000 && s_g.run.phase != RP_OPEN; f++) { kill_all(); idle(1); if (has(SFX_DOOR)) door++; }
    EXPECT_EQ(s_g.run.phase, RP_OPEN);
    EXPECT_EQ(door, 1);
    idle(5);
    EXPECT(!has(SFX_DOOR));
}

TEST(sfx_hooks_shop_buy_and_menu) {
    fresh_run(29);
    EXPECT(enter_type(ROOM_SHOP));
    P()->x = PF_MERCHANT_X; P()->y = PF_MERCHANT_Y + 20;
    s_g.pf.p.credits = 2000;
    idle(1);
    pad(PAD_CROSS);
    EXPECT_EQ(s_g.pf.screen, PF_SHOP);
    EXPECT(has(SFX_MENU_OK));
    pad(0);
    pad(PAD_DOWN);
    EXPECT(has(SFX_MENU_MOVE));
    pad(0);
    pad(PAD_UP);
    pad(0);
    pad(PAD_CROSS);
    EXPECT_EQ(s_g.pf.bought, 1);
    EXPECT(has(SFX_BUY));
    pad(0);
    s_g.pf.p.credits = 0;
    pad(PAD_DOWN); pad(0);
    pad(PAD_CROSS);                                    /* no money: a refusal, not a purchase */
    EXPECT(!has(SFX_BUY));
    EXPECT(has(SFX_HACK_ABORT));
}
