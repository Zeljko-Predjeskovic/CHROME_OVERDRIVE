/* Infiltration mode in the game (B20, docs/STEALTH_SPEC.md S1-S20): title choice, camera hacks,
 * noise, takedown and interaction input, events, walls, floors, report. The simulation itself
 * (src/stealth/) has its own tests; here only what the game does with it, written against
 * stealth.h and the spec, never against one map. */
#include <math.h>
#include <string.h>
#include "test.h"
#include "game/game.h"
#include "input.h"
#include "game/hud_names.h"

static Game s_g;
static int streq(const char *a, const char *b) { return a && b && strcmp(a, b) == 0; }
static Stealth *st(void) { return &s_g.sf.st; }
static Actor *pl(void) { return &s_g.cb.a[s_g.player]; }
static void idle(int n) { for (int i = 0; i < n; i++) game_update(&s_g, 0, 0, 128, 128); }
static void tap(unsigned b) { game_update(&s_g, b, b, 128, 128); game_update(&s_g, 0, 0, 128, 128); }

static void start(uint32_t seed) {
    game_init(&s_g);
    sf_start(&s_g, seed);
}
/* every guard and camera out of the way (the tests that need one bring it back) */
static void clear_guards(void) {
    for (int i = 0; i < s_g.cb.n; i++)
        if (i != s_g.player && s_g.cb.a[i].alive) s_g.cb.a[i].alive = 0, s_g.cb.a[i].hp = 0;
}
static int floor_at(int tx, int ty) {
    if (tx < 0 || ty < 0 || tx >= ST_TW || ty >= ST_TH) return 0;
    return ST_KIND(st()->map.t[ty][tx]) == ST_FLOOR || ST_KIND(st()->map.t[ty][tx]) == ST_EXIT;
}
/* a floor tile with `left` floor tiles to its left; 1 if found */
static int find_row(int left, int *ox, int *oy) {
    for (int y = 0; y < ST_TH; y++)
        for (int x = left; x < ST_TW; x++) {
            int ok = floor_at(x, y) && floor_at(x, y - 1) && floor_at(x, y + 1);
            for (int k = 1; k <= left && ok; k++) ok = floor_at(x - k, y) && floor_at(x - k, y - 1) && floor_at(x - k, y + 1);
            if (ok) { *ox = x; *oy = y; return 1; }
        }
    return 0;
}

/* ------------------------------------------------------------------ pure decisions */

TEST(infil_title_menu_picks_the_mode_and_starts) {
    int sel = TITLE_RUN;
    EXPECT_EQ(title_menu(&sel, PAD_DOWN), 0);
    EXPECT_EQ(sel, TITLE_INFILTRATION);
    EXPECT_EQ(title_menu(&sel, PAD_DOWN), 0);      /* wraps */
    EXPECT_EQ(sel, TITLE_RUN);
    EXPECT_EQ(title_menu(&sel, PAD_UP), 0);
    EXPECT_EQ(sel, TITLE_INFILTRATION);
    EXPECT_EQ(title_menu(&sel, 0), 0);
    EXPECT_EQ(title_menu(&sel, PAD_SQUARE), 0);
    EXPECT_EQ(title_menu(&sel, PAD_START), 1);
    EXPECT_EQ(sel, TITLE_INFILTRATION);
    EXPECT_EQ(title_menu(&sel, PAD_CROSS), 1);
}

TEST(infil_camera_hacks_in_the_table_and_the_choice) {
    EXPECT(streq(g_hacks[HACK_CAM_LOOP].name, "CAM LOOP"));
    EXPECT_EQ(g_hacks[HACK_CAM_LOOP].ram, 2);
    EXPECT_EQ(g_hacks[HACK_CAM_LOOP].upload, 20);
    EXPECT(streq(g_hacks[HACK_SHUTDOWN].name, "SHUTDOWN"));
    EXPECT_EQ(g_hacks[HACK_SHUTDOWN].ram, 4);
    EXPECT_EQ(g_hacks[HACK_SHUTDOWN].upload, 45);
    for (int k = 0; k < INPUT_HACKS; k++) EXPECT_EQ(sf_hack_choice(k, 0), HACK_WEAPON_BLOCK + k);
    EXPECT_EQ(sf_hack_choice(0, 1), HACK_CAM_LOOP);
    EXPECT_EQ(sf_hack_choice(1, 1), HACK_SHUTDOWN);
    EXPECT_EQ(sf_hack_choice(2, 1), HACK_NONE);
    EXPECT_EQ(sf_cam_hack_frames(HACK_CAM_LOOP), SF_CAM_LOOP_FRAMES);
    EXPECT_EQ(sf_cam_hack_frames(HACK_SHUTDOWN), -1);
    EXPECT_EQ(sf_cam_hack_frames(HACK_SHORT_CIRCUIT), 0);
    EXPECT(streq(hud_icon_hack(HACK_CAM_LOOP), "icon_camera_off"));
    EXPECT(streq(hud_icon_hack(HACK_SHUTDOWN), "icon_camera_off"));
}

/* the combat rule: camera hacks only on cameras, and a camera takes no other hack */
static Combat s_c;
static Intent s_in[CB_MAX_ACTORS];
static void hack_setup(int camera) {
    combat_tuning_reset();
    combat_init(&s_c);
    combat_add(&s_c, &g_katana, 0, 100, 60, 0, 0);
    s_c.a[0].is_player = 1;
    s_c.a[0].ram = s_c.a[0].ram_max = 10;
    s_c.a[0].hacks = HACK_BIT(HACK_WEAPON_BLOCK) | HACK_BIT(HACK_SHORT_CIRCUIT) | HACK_BIT(HACK_CAM_LOOP) | HACK_BIT(HACK_SHUTDOWN);
    combat_add(&s_c, &g_punk_knife, 1, camera ? 1 : 100, camera ? 0 : 100, 100, 0);
    s_c.a[1].camera = camera;
    s_c.a[0].lock = 1;
    memset(s_in, 0, sizeof(s_in));
}
static int hack_try(HackId h) {   /* returns EV_HACK_FAIL's reason, 0 if it started */
    s_in[0].pressed = s_in[0].held = IN_HACK;
    s_in[0].hack = (uint8_t)h;
    combat_step(&s_c, s_in);
    memset(s_in, 0, sizeof(s_in));
    for (int k = 0; k < s_c.nev; k++) if (s_c.ev[k].type == EV_HACK_FAIL) return s_c.ev[k].amount;
    return 0;
}

TEST(hack_camera_hacks_work_only_on_cameras) {
    hack_setup(0);
    EXPECT_EQ(hack_try(HACK_CAM_LOOP), HACK_FAIL_NO_TARGET);
    EXPECT_EQ(hack_try(HACK_SHUTDOWN), HACK_FAIL_NO_TARGET);
    EXPECT_EQ(s_c.a[0].ram, 10);
    hack_setup(1);
    EXPECT_EQ(hack_try(HACK_WEAPON_BLOCK), HACK_FAIL_NO_TARGET);
    EXPECT_EQ(hack_try(HACK_SHORT_CIRCUIT), HACK_FAIL_NO_TARGET);
    EXPECT_EQ(s_c.a[1].alive, 1);
    EXPECT_EQ(hack_try(HACK_CAM_LOOP), 0);
    EXPECT_EQ(s_c.a[0].ram, 8);
    EXPECT_EQ(s_c.a[0].hack, HACK_CAM_LOOP);
    int done = -1;
    for (int f = 2; f <= 30 && done < 0; f++) {
        combat_step(&s_c, s_in);
        for (int k = 0; k < s_c.nev; k++)
            if (s_c.ev[k].type == EV_HACK_DONE) { done = f; EXPECT_EQ(s_c.ev[k].amount, HACK_CAM_LOOP); EXPECT_EQ(s_c.ev[k].dst, 1); }
    }
    EXPECT_EQ(done, 20);                       /* upload 20 own frames */
    EXPECT_EQ(s_c.a[1].alive, 1);              /* the camera itself is untouched by combat */
}

TEST(infil_noise_dash_melee_shot) {
    EXPECT(sf_noise_radius(0) == 0.0f);
    EXPECT(sf_noise_radius(SF_SRC_DASH) == SF_NOISE_DASH);
    EXPECT(sf_noise_radius(SF_SRC_MELEE) == SF_NOISE_MELEE);
    EXPECT(sf_noise_radius(SF_SRC_SHOT) == SF_NOISE_SHOT);
    EXPECT(sf_noise_radius(SF_SRC_DASH | SF_SRC_SHOT) == SF_NOISE_SHOT);   /* the loudest */
    EXPECT(SF_NOISE_DASH == 40.0f && SF_NOISE_MELEE == 60.0f && SF_NOISE_SHOT == 170.0f);   /* S11 */
    Combat c;
    combat_init(&c);
    EXPECT_EQ(sf_noise_sources(&c, 0, 0), 0u);
    EXPECT_EQ(sf_noise_sources(&c, 0, 1), (unsigned)SF_SRC_DASH);
    c.ev[c.nev++] = (CombatEvent){ EV_SHOT, 1, -1, 0 };          /* an enemy's shot is not the player's noise */
    c.ev[c.nev++] = (CombatEvent){ EV_HIT, 1, 0, 10 };
    EXPECT_EQ(sf_noise_sources(&c, 0, 0), 0u);
    c.ev[c.nev++] = (CombatEvent){ EV_HIT, 0, 1, 10 };
    EXPECT_EQ(sf_noise_sources(&c, 0, 0), (unsigned)SF_SRC_MELEE);
    c.ev[c.nev++] = (CombatEvent){ EV_SHOT, 0, -1, 0 };
    EXPECT_EQ(sf_noise_sources(&c, 0, 1), (unsigned)(SF_SRC_DASH | SF_SRC_MELEE | SF_SRC_SHOT));
}

TEST(infil_bonus_floors_stick_and_ratings) {
    EXPECT_EQ(sf_floor_bonus(RATE_GHOST), 60);
    EXPECT_EQ(sf_floor_bonus(RATE_SILENT), 30);
    EXPECT_EQ(sf_floor_bonus(RATE_LOUD), 0);
    EXPECT_EQ(sf_after_floor(0), SF_NEXT_FLOOR);
    EXPECT_EQ(sf_after_floor(ST_LEVELS - 2), SF_NEXT_FLOOR);
    EXPECT_EQ(sf_after_floor(ST_LEVELS - 1), SF_TO_REPORT);
    EXPECT(sf_stick01(128, 128) == 0.0f);
    EXPECT(fabsf(sf_stick01(255, 128) - 1.0f) < 0.01f);
    EXPECT(fabsf(sf_stick01(128, 0) - 1.0f) < 0.01f);
    EXPECT(sf_stick01(0, 0) == 1.0f);                       /* corner: clamped */
    EXPECT(fabsf(sf_stick01(128 + 64, 128) - 0.5f) < 0.02f);
    EXPECT(streq(sf_rating_name(RATE_GHOST), "GHOST"));
    EXPECT(streq(sf_rating_name(RATE_SILENT), "SILENT"));
    EXPECT(streq(sf_rating_name(RATE_LOUD), "LOUD"));
    EXPECT(streq(sf_rating_name(-1), "-"));
}

TEST(infil_objective_line_per_mission) {
    static Stealth s;
    char line[32];
    memset(&s, 0, sizeof(s));
    s.map.mission = MIS_CODES;
    s.codes = 1; s.codes_need = 3;
    sf_objective_line(&s, line, sizeof(line));
    EXPECT(streq(line, "CODES 1/3"));
    s.codes = 3;
    sf_objective_line(&s, line, sizeof(line));
    EXPECT(streq(line, "OPEN THE VAULT"));
    s.exit_open = 1;
    sf_objective_line(&s, line, sizeof(line));
    EXPECT(streq(line, "TO THE EXIT"));
    memset(&s, 0, sizeof(s));
    s.map.mission = MIS_RESCUE;
    sf_objective_line(&s, line, sizeof(line));
    EXPECT(streq(line, "RESCUE"));
    s.hostage_free = 1;
    sf_objective_line(&s, line, sizeof(line));
    EXPECT(streq(line, "ESCORT TO THE EXIT"));
    memset(&s, 0, sizeof(s));
    s.map.mission = MIS_DATA;
    s.map.nobj = 2;
    s.map.obj[0].kind = OBJ_CACHE;
    s.map.obj[1].kind = OBJ_SERVER;
    s.obj[1].progress = 120;                                /* of 5 s = 300 frames */
    sf_objective_line(&s, line, sizeof(line));
    EXPECT(streq(line, "DOWNLOAD 40%"));
}

TEST(infil_report_lists_every_floor_and_the_credits) {
    static SfState f;
    char line[64];
    memset(&f, 0, sizeof(f));
    f.rating[0] = RATE_GHOST; f.bonus[0] = 60; f.cache[0] = 40;
    f.rating[1] = RATE_LOUD;  f.bonus[1] = 0;  f.cache[1] = 0;
    f.rating[2] = -1;
    f.credits = 100;
    EXPECT(sf_report_line(&f, 0, line, sizeof(line)));
    EXPECT(streq(line, "FLOOR 1   GHOST    +60 CR   CACHE +40"));
    EXPECT(sf_report_line(&f, 1, line, sizeof(line)));
    EXPECT(streq(line, "FLOOR 2   LOUD      +0 CR"));
    EXPECT(sf_report_line(&f, 2, line, sizeof(line)));
    EXPECT(streq(line, "FLOOR 3   -"));
    EXPECT(sf_report_line(&f, 3, line, sizeof(line)));
    EXPECT(streq(line, "CREDITS 100"));
    EXPECT(!sf_report_line(&f, 4, line, sizeof(line)));
}

/* ------------------------------------------------------------------ the floor in the game */

TEST(infil_start_spawns_guards_as_fighters_and_cameras_as_fixed_targets) {
    start(1234);
    EXPECT_EQ(s_g.mode, GAME_MODE_STEALTH);
    EXPECT_EQ(s_g.sf.phase, SF_PLAY);
    EXPECT_EQ(s_g.sf.level, 0);
    EXPECT_EQ(st()->map.level, 0);
    EXPECT(st()->map.ng > 0);
    EXPECT(fabsf(pl()->x - st()->map.start_x) < 0.01f && fabsf(pl()->y - st()->map.start_y) < 0.01f);
    EXPECT(pl()->hacks & HACK_BIT(HACK_CAM_LOOP));
    EXPECT(pl()->hacks & HACK_BIT(HACK_SHUTDOWN));
    for (int i = 0; i < st()->map.ng; i++) {
        int a = st()->g[i].actor;
        EXPECT(a >= 0 && a != s_g.player);
        if (a < 0) continue;
        EXPECT(s_g.cb.a[a].alive && s_g.cb.a[a].team == 1 && !s_g.cb.a[a].camera);
        EXPECT_EQ(s_g.ai.b[a].kind, st()->map.g[i].kind);
        EXPECT_EQ(st_guard_of(st(), a), i);
        EXPECT(fabsf(s_g.cb.a[a].x - st()->map.g[i].x) < 0.01f);
    }
    for (int k = 0; k < st()->map.ncam; k++) {
        int a = st()->cam[k].actor;
        EXPECT(a >= 0);
        if (a < 0) continue;
        EXPECT(s_g.cb.a[a].alive && s_g.cb.a[a].camera && s_g.cb.a[a].team == 1);
        EXPECT_EQ(s_g.cb.a[a].hp, SF_CAM_HP);
        EXPECT(s_g.cb.a[a].hover);                     /* the blade passes under it */
        EXPECT(!s_g.cb.a[a].gun);
        EXPECT_EQ(s_g.ai.b[a].kind, AI_NONE);          /* never moves or attacks by itself */
        EXPECT_EQ(st_cam_of(st(), a), k);
        EXPECT(sf_is_camera(&s_g, a));
    }
    EXPECT(!sf_is_camera(&s_g, s_g.player));
}

TEST(infil_cameras_stay_where_they_hang) {
    start(77);
    for (int k = 0; k < st()->map.ncam; k++) {
        int a = st()->cam[k].actor;
        if (a < 0) continue;
        s_g.cb.a[a].x += 9;                            /* pushed: a body, a knockback */
        s_g.cb.a[a].y -= 5;
    }
    idle(3);
    for (int k = 0; k < st()->map.ncam; k++) {
        int a = st()->cam[k].actor;
        if (a < 0) continue;
        EXPECT(fabsf(s_g.cb.a[a].x - st()->map.cam[k].x) < 0.01f);
        EXPECT(fabsf(s_g.cb.a[a].y - st()->map.cam[k].y) < 0.01f);
    }
}

TEST(infil_walls_stop_the_player) {
    start(5);
    clear_guards();
    static const int k_dir[4][2] = { { 0, 128 }, { 255, 128 }, { 128, 0 }, { 128, 255 } };
    int bad = 0, tested = 0;
    float walked = 0;
    for (int y = 1; y < ST_TH - 1 && tested < 6; y++)
        for (int x = 1; x < ST_TW - 1 && tested < 6; x++) {
            if (!floor_at(x, y) || ST_KIND(st()->map.t[y][x - 1]) != ST_WALL) continue;
            float cx, cy;
            st_tile_center(x, y, &cx, &cy);
            for (int d = 0; d < 4; d++) {              /* every stick direction, 40 frames from the tile */
                pl()->x = cx; pl()->y = cy;
                for (int f = 0; f < 40; f++) {
                    game_update(&s_g, 0, 0, k_dir[d][0], k_dir[d][1]);
                    if (st_blocked(&st()->map, pl()->x, pl()->y)) bad++;
                }
                walked += fabsf(pl()->x - cx) + fabsf(pl()->y - cy);
            }
            tested++;
        }
    EXPECT(tested > 0);
    EXPECT(walked > 100);                              /* it did walk */
    EXPECT_EQ(bad, 0);
}

TEST(infil_up_at_an_objective_interacts_instead_of_hacking) {
    start(31);
    clear_guards();
    int k = -1;
    for (int i = 0; i < st()->map.nobj; i++) if (!st()->obj[i].done) { k = i; break; }
    EXPECT(k >= 0);
    if (k < 0) return;
    pl()->x = st()->map.obj[k].x; pl()->y = st()->map.obj[k].y;
    EXPECT_EQ(sf_obj_near(st(), pl()->x, pl()->y), k);
    int fails = combat_count(&s_g.cb, EV_HACK_FAIL), starts = combat_count(&s_g.cb, EV_HACK_START);
    game_update(&s_g, PAD_UP, PAD_UP, 128, 128);
    for (int f = 0; f < 70; f++) game_update(&s_g, PAD_UP, 0, 128, 128);
    EXPECT(st()->obj[k].done || st()->obj[k].progress > 0);
    EXPECT(s_g.sf.up_used);
    game_update(&s_g, 0, 0, 128, 128);                 /* letting go uploads nothing */
    idle(2);
    EXPECT_EQ(combat_count(&s_g.cb, EV_HACK_FAIL), fails);
    EXPECT_EQ(combat_count(&s_g.cb, EV_HACK_START), starts);
    EXPECT(!s_g.sf.up_used);
    /* far from every objective up is the hack again (no lock: "NO TARGET") */
    int x, y;
    for (y = 0; y < ST_TH; y++) {
        for (x = 0; x < ST_TW; x++) {
            float cx, cy;
            st_tile_center(x, y, &cx, &cy);
            if (floor_at(x, y) && sf_obj_near(st(), cx, cy) < 0) { pl()->x = cx; pl()->y = cy; break; }
        }
        if (x < ST_TW) break;
    }
    pl()->lock = -1;
    tap(PAD_UP);
    idle(1);
    EXPECT_EQ(combat_count(&s_g.cb, EV_HACK_FAIL), fails + 1);
}

/* guard 0 alone at a floor tile with room behind it, facing +x; the player 20 E behind (or in front) */
static int guard_scene(int behind) {
    int tx, ty;
    if (!find_row(3, &tx, &ty)) return -1;
    clear_guards();
    int a = st()->g[0].actor;
    if (a < 0) return -1;
    float cx, cy;
    st_tile_center(tx, ty, &cx, &cy);
    Actor *e = &s_g.cb.a[a];
    e->alive = 1; e->hp = e->hp_max;
    e->x = cx; e->y = cy; e->face_x = behind ? 1 : -1; e->face_y = 0;
    st()->g[0].st = GS_PATROL; st()->g[0].meter = 0;
    st()->g[0].face = behind ? 0.0f : 3.14159265f;
    pl()->x = cx - 20; pl()->y = cy; pl()->face_x = 1; pl()->face_y = 0;
    return a;
}

TEST(infil_square_from_behind_takes_a_guard_down_silently) {
    start(99);
    int kills = s_g.kills;
    int a = guard_scene(1);
    EXPECT(a >= 0);
    if (a < 0) return;
    EXPECT_EQ(sf_takedown_target(st(), &s_g.cb, s_g.player), a);
    game_update(&s_g, PAD_SQUARE, PAD_SQUARE, 128, 128);
    EXPECT(!s_g.cb.a[a].alive);
    EXPECT_EQ(st()->g[0].st, GS_DOWN);
    EXPECT_EQ(st()->alarm, 0);
    EXPECT(pl()->act != ACT_LIGHT1);                   /* no swing: the press was the takedown */
    EXPECT_EQ(s_g.kills, kills);                       /* taken down, not killed (S18 GHOST) */
    EXPECT_EQ(s_g.sf.takedowns, 1);
}

TEST(infil_square_from_the_front_is_a_normal_hit_that_alerts) {
    start(99);
    int a = guard_scene(0);
    EXPECT(a >= 0);
    if (a < 0) return;
    EXPECT_EQ(sf_takedown_target(st(), &s_g.cb, s_g.player), -1);
    game_update(&s_g, PAD_SQUARE, PAD_SQUARE, 128, 128);
    EXPECT_EQ(pl()->act, ACT_LIGHT1);
    int hit = 0;
    for (int f = 0; f < 20 && !hit; f++) {
        game_update(&s_g, 0, 0, 128, 128);
        hit = s_g.cb.a[a].hp < s_g.cb.a[a].hp_max;
    }
    EXPECT(hit);
    EXPECT_EQ(st()->g[0].st, GS_ALERT);                /* S9: hit = alert at once */
    EXPECT(st_aggressive(st(), a));
}

TEST(infil_events_reach_the_simulation) {
    start(8);
    int cam = st()->map.ncam > 0 ? st()->cam[0].actor : -1;
    EXPECT(cam >= 0);
    if (cam < 0) return;
    s_g.cb.nev = 0;
    s_g.cb.ev[s_g.cb.nev++] = (CombatEvent){ EV_HACK_DONE, s_g.player, cam, HACK_CAM_LOOP };
    sf_events(&s_g);
    EXPECT_EQ(st()->cam[0].off, SF_CAM_LOOP_FRAMES);
    s_g.cb.nev = 0;
    s_g.cb.ev[s_g.cb.nev++] = (CombatEvent){ EV_HACK_DONE, s_g.player, cam, HACK_SHUTDOWN };
    sf_events(&s_g);
    EXPECT_EQ(st()->cam[0].off, -1);
    /* a shot destroys a camera for good, and it is not a kill */
    start(8);
    cam = st()->cam[0].actor;
    int kills = s_g.kills;
    s_g.cb.a[cam].hp = 0; s_g.cb.a[cam].alive = 0;
    s_g.cb.nev = 0;
    s_g.cb.ev[s_g.cb.nev++] = (CombatEvent){ EV_HIT, s_g.player, cam, 12 };
    s_g.cb.ev[s_g.cb.nev++] = (CombatEvent){ EV_DEATH, s_g.player, cam, 0 };
    for (int k = 0; k < s_g.cb.nev; k++) game_feedback(&s_g, &s_g.cb.ev[k]);
    sf_events(&s_g);
    EXPECT_EQ(st()->cam[0].off, -1);
    EXPECT_EQ(s_g.kills, kills);
    /* a hit guard is alerted */
    int a = st()->g[0].actor;
    s_g.cb.nev = 0;
    s_g.cb.ev[s_g.cb.nev++] = (CombatEvent){ EV_HIT, s_g.player, a, 10 };
    sf_events(&s_g);
    EXPECT_EQ(st()->g[0].st, GS_ALERT);
    /* noise: a shot of the player is heard next frame at the player */
    s_g.cb.nev = 0;
    s_g.cb.ev[s_g.cb.nev++] = (CombatEvent){ EV_SHOT, s_g.player, -1, 0 };
    sf_events(&s_g);
    EXPECT(s_g.sf.noise.radius == SF_NOISE_SHOT);
    EXPECT(s_g.sf.noise.x == pl()->x && s_g.sf.noise.y == pl()->y);
    s_g.cb.nev = 0;
    pl()->act = ACT_DASH;
    s_g.sf.prev_act = ACT_IDLE;
    sf_events(&s_g);
    EXPECT(s_g.sf.noise.radius == SF_NOISE_DASH);
    s_g.cb.nev = 0;
    sf_events(&s_g);                                   /* still dashing: no new noise */
    EXPECT(s_g.sf.noise.radius == 0.0f);
}

TEST(infil_alarm_reinforcement_is_a_drone) {
    start(8);
    int before = game_enemies_alive(&s_g);
    StEvents ev = { STE_REINFORCE, 0, st()->map.start_x + 30, st()->map.start_y };
    sf_apply_events(&s_g, &ev);
    EXPECT_EQ(game_enemies_alive(&s_g), before + 1);
    int d = -1;
    for (int i = 0; i < s_g.cb.n; i++) if (s_g.cb.a[i].alive && s_g.ai.b[i].kind == AI_DRONE) d = i;
    EXPECT(d >= 0);
    if (d >= 0) EXPECT(fabsf(s_g.cb.a[d].x - ev.rx) < 0.01f);
    StEvents al = { STE_ALARM, 0, 0, 0 };
    sf_apply_events(&s_g, &al);
    EXPECT(s_g.banner && streq(s_g.banner, "ALARM"));
}

TEST(infil_up_on_a_locked_camera_uploads_a_camera_hack) {
    start(12);
    clear_guards();
    int cam = st()->cam[0].actor;
    EXPECT(cam >= 0);
    if (cam < 0) return;
    s_g.cb.a[cam].alive = 1; s_g.cb.a[cam].hp = SF_CAM_HP;
    /* B20 merge: 30 E along the camera's view (the real map has a wall right below some cameras) */
    pl()->x = s_g.cb.a[cam].x + 30 * cosf(st()->map.cam[0].base);
    pl()->y = s_g.cb.a[cam].y + 30 * sinf(st()->map.cam[0].base);
    EXPECT(!st_blocked(&st()->map, pl()->x, pl()->y));
    pl()->lock = cam;
    EXPECT_EQ(game_hack_choice(&s_g, 0), HACK_CAM_LOOP);
    EXPECT_EQ(game_hack_choice(&s_g, 1), HACK_SHUTDOWN);
    tap(PAD_UP);
    EXPECT_EQ(pl()->hack, HACK_CAM_LOOP);
    idle(25);
    EXPECT(st()->cam[0].off > 0);
    pl()->lock = -1;
    EXPECT_EQ(game_hack_choice(&s_g, 0), HACK_WEAPON_BLOCK);
}

TEST(infil_three_floors_then_the_report_then_the_title) {
    start(4321);
    int credits = 0;
    for (int lv = 0; lv < ST_LEVELS; lv++) {
        EXPECT_EQ(s_g.sf.level, lv);
        EXPECT_EQ(st()->map.level, lv);
        st()->phase = ST_WON;
        idle(1);
        EXPECT_EQ(s_g.sf.phase, lv < ST_LEVELS - 1 ? SF_FLOOR_DONE : SF_REPORT);
        EXPECT_EQ(s_g.sf.rating[lv], (int)st_rating(st()));
        EXPECT_EQ(s_g.sf.bonus[lv], sf_floor_bonus(st_rating(st())));
        EXPECT_EQ(s_g.sf.cache[lv], st()->credits);
        credits += s_g.sf.bonus[lv] + s_g.sf.cache[lv];
        uint32_t f = s_g.cb.frame;
        tap(PAD_CROSS);                                /* too early: ignored */
        EXPECT(s_g.sf.phase != SF_PLAY);
        EXPECT_EQ(s_g.cb.frame, f);                    /* the fight stands on a screen */
        idle(SF_SCREEN_MIN);
        if (lv < ST_LEVELS - 1) {
            pl()->hp = 10;
            tap(PAD_CROSS);
            EXPECT_EQ(s_g.sf.phase, SF_PLAY);
            EXPECT(pl()->hp > 10);                     /* healed between floors */
        }
    }
    EXPECT(s_g.sf.won);
    EXPECT_EQ(s_g.sf.credits, credits);
    EXPECT_EQ(s_g.mode, GAME_MODE_STEALTH);
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.mode, GAME_MODE_HUB);              /* B21 (H21): the report leads to the hideout */
}

TEST(infil_death_shows_the_report_then_the_hub) {
    start(55);
    pl()->hp = 0; pl()->alive = 0;
    idle(1);
    EXPECT_EQ(s_g.sf.phase, SF_DEAD);
    idle(SF_DEAD_FRAMES);
    EXPECT_EQ(s_g.sf.phase, SF_REPORT);
    EXPECT(!s_g.sf.won);
    idle(SF_SCREEN_MIN);
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.mode, GAME_MODE_HUB);
}

TEST(infil_lost_floor_ends_the_mission) {
    start(56);
    st()->phase = ST_LOST;
    idle(1);
    EXPECT_EQ(s_g.sf.phase, SF_REPORT);
    EXPECT(!s_g.sf.won);
}

TEST(infil_select_shows_the_map_and_stops_the_fight) {
    start(3);
    idle(2);
    uint32_t f = s_g.cb.frame;
    tap(PAD_SELECT);
    EXPECT(s_g.sf.map_open);
    EXPECT(!s_g.dbg.open);
    idle(10);
    EXPECT_EQ(s_g.cb.frame, f);
    tap(PAD_SELECT);
    EXPECT(!s_g.sf.map_open);
    idle(1);
    EXPECT(s_g.cb.frame > f);
}

TEST(infil_shots_stop_at_the_maze_walls) {
    start(21);
    clear_guards();
    int wx = -1, wy = -1;
    for (int y = 1; y < ST_TH - 1 && wx < 0; y++)
        for (int x = 1; x < ST_TW - 1; x++)
            if (ST_KIND(st()->map.t[y][x]) == ST_WALL) { wx = x; wy = y; break; }
    EXPECT(wx >= 0);
    float cx, cy;
    st_tile_center(wx, wy, &cx, &cy);
    Projectile *p = &s_g.cb.p[0];
    memset(p, 0, sizeof(*p));
    p->alive = 1; p->owner = s_g.player; p->team = 0; p->gun = &g_pistol;
    p->x = cx; p->y = cy; p->dx = 1; p->dy = 0; p->left = 200;
    idle(1);
    EXPECT(!p->alive);
}
