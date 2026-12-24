/* The city picture's pure helpers (src/game/city_view.c, CITY_SPEC C33-C37, B23 RENDER). */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "test.h"
#include "core/pak.h"
#include "game/game.h"
#include "game/city_view.h"

static void cam_at(CvCam *c, float x, float y) { cv_camera(c, x, y, CV_ZOOM, CAM_YAW_DEG, CV_PITCH_DEG); }
static int near_f(float a, float b, float eps) { return fabsf(a - b) <= eps; }

TEST(city_view_camera_projects_like_the_run_rooms) {
    CvCam c;
    cam_at(&c, 800, 600);
    float sx, sy, sx2, sy2;
    cv_project(&c, 800, 600, 0, &sx, &sy);
    EXPECT(near_f(sx, 240, 0.01f) && near_f(sy, 136, 0.01f));      /* the camera point is the screen centre */
    cv_project(&c, 800, 600, 10, &sx2, &sy2);
    EXPECT(near_f(sx2, 240, 0.01f));
    EXPECT(near_f(sy - sy2, 10 * CV_ZOOM * cosf(CV_PITCH_DEG * 3.14159265f / 180), 0.01f));   /* up by h */
    cv_project(&c, 816, 600, 0, &sx2, &sy2);                       /* +x: right and down (camera on the +x +y side) */
    EXPECT(sx2 > sx && sy2 > sy);
    cv_project(&c, 800, 616, 0, &sx2, &sy2);                       /* +y: left and down */
    EXPECT(sx2 < sx && sy2 > sy);
    /* depth: +x +y and up is nearer the camera */
    EXPECT(cv_depth(&c, 810, 610, 0) > cv_depth(&c, 800, 600, 0));
    EXPECT(cv_depth(&c, 800, 600, 20) > cv_depth(&c, 800, 600, 0));
    EXPECT(near_f(cv_depth(&c, 810, 590, 0), cv_depth(&c, 800, 600, 0), 0.01f));   /* across the view: same depth */
}

TEST(city_view_iso_depth_order_buildings_and_sprites) {
    CvCam c;
    cam_at(&c, 200, 200);
    CvItem it[6];
    int order[6];
    /* a tall wide building 160..320 x 160..192, a sprite in front of its +y face near its -x end:
     * its x + y (176 + 200) is below the front corner's (320 + 192), still it must come later */
    cv_item_block(&c, 160, 160, 320, 192, 120, 3, &it[0]);
    cv_item_sprite(&c, 176, 200, 0, -12, -40, 24, 40, 5, &it[1]);
    /* a sprite behind the building (-y side): earlier */
    cv_item_sprite(&c, 200, 150, 0, -12, -40, 24, 40, 5, &it[2]);
    EXPECT_EQ(cv_in_front(&it[1], &it[0]), 1);
    EXPECT_EQ(cv_in_front(&it[0], &it[1]), -1);
    EXPECT_EQ(cv_in_front(&it[2], &it[0]), -1);
    EXPECT_EQ(cv_in_front(&it[0], &it[2]), 1);
    cv_order(it, 3, order);
    int pos[3];
    for (int k = 0; k < 3; k++) pos[order[k]] = k;
    EXPECT(pos[2] < pos[0] && pos[0] < pos[1]);
    /* two sprites overlapping on screen: the nearer feet later, whatever the input order */
    cv_item_sprite(&c, 210, 210, 0, -12, -40, 24, 40, 5, &it[3]);
    cv_item_sprite(&c, 204, 204, 0, -12, -40, 24, 40, 5, &it[4]);
    CvItem two[2] = { it[3], it[4] };
    cv_order(two, 2, order);
    EXPECT_EQ(order[0], 1);
    EXPECT_EQ(order[1], 0);
    /* a building east of another (in front of its +x face) comes later */
    cv_item_block(&c, 100, 100, 140, 140, 100, 1, &it[0]);
    cv_item_block(&c, 140, 100, 180, 140, 100, 1, &it[1]);
    EXPECT_EQ(cv_in_front(&it[1], &it[0]), 1);
    CvItem bb[2] = { it[1], it[0] };
    cv_order(bb, 2, order);
    EXPECT_EQ(order[0], 1);
}

TEST(city_view_order_groups_pages_and_survives_cycles) {
    CvCam c;
    cam_at(&c, 0, 0);
    CvItem it[CV_ITEMS_MAX];
    int order[CV_ITEMS_MAX];
    /* 8 sprites far apart on screen, pages alternating: free to go, so one change only */
    for (int k = 0; k < 8; k++) cv_item_sprite(&c, (float)(k * 40 - 160), (float)(160 - k * 40), 0, -8, -16, 16, 16, k & 1, &it[k]);
    int changes = cv_order(it, 8, order);
    EXPECT(changes <= 1);
    int seen = 0;
    for (int k = 0; k < 8; k++) seen |= 1 << order[k];
    EXPECT_EQ(seen, 255);
    /* a forced cycle (three overlapping items each in front of the next by hand-made keys and
     * footprints) still gives every item once */
    for (int k = 0; k < 3; k++) {
        it[k] = (CvItem){ 0 };
        it[k].sx0 = 0; it[k].sy0 = 0; it[k].sx1 = 100; it[k].sy1 = 100;
        it[k].page = k;
        it[k].key = (float)k;
    }
    it[0].x0 = 0; it[0].x1 = 10; it[0].y0 = 0; it[0].y1 = 10;     /* 1 in front of 0 by x */
    it[1].x0 = 10; it[1].x1 = 20; it[1].y0 = -10; it[1].y1 = 0;
    it[2].x0 = -20; it[2].x1 = -10; it[2].y0 = 0; it[2].y1 = 10;
    cv_order(it, 3, order);
    seen = 0;
    for (int k = 0; k < 3; k++) seen |= 1 << order[k];
    EXPECT_EQ(seen, 7);
    /* the full item budget sorts */
    for (int k = 0; k < CV_ITEMS_MAX; k++) cv_item_sprite(&c, (float)((k * 37) % 300 - 150), (float)((k * 53) % 300 - 150), 0, -12, -40, 24, 40, k % 4, &it[k]);
    cv_order(it, CV_ITEMS_MAX, order);
    int ok = 1;
    for (int a = 0; a < CV_ITEMS_MAX && ok; a++)
        for (int b = a + 1; b < CV_ITEMS_MAX; b++) {   /* every ordered pair respects the rule */
            int r = cv_in_front(&it[order[a]], &it[order[b]]);
            int overlap = it[order[a]].sx0 < it[order[b]].sx1 && it[order[b]].sx0 < it[order[a]].sx1 &&
                          it[order[a]].sy0 < it[order[b]].sy1 && it[order[b]].sy0 < it[order[a]].sy1;
            if (overlap && r == 1) { ok = 0; break; }
        }
    EXPECT(ok);
}

TEST(city_view_culling_window_holds_the_tile_budget) {
    CvCam c;
    cam_at(&c, 80 * CITY_TILE, 80 * CITY_TILE);
    int x0, y0, x1, y1, n = 0, inside = 1;
    cv_tile_window(&c, &x0, &y0, &x1, &y1);
    EXPECT(x1 - x0 + 1 <= 40 && y1 - y0 + 1 <= 40);
    for (int ty = y0; ty <= y1; ty++)
        for (int tx = x0; tx <= x1; tx++) n += cv_tile_visible(&c, tx, ty);
    EXPECT(n >= 400);
    EXPECT(n <= 600);                                   /* C37 */
    /* every tile whose centre is on screen is inside the window and visible */
    for (int ty = 40; ty < 120; ty++)
        for (int tx = 40; tx < 120; tx++) {
            float sx, sy;
            cv_project(&c, ((float)tx + 0.5f) * CITY_TILE, ((float)ty + 0.5f) * CITY_TILE, 0, &sx, &sy);
            if (sx < 0 || sx > CV_SCR_W || sy < 0 || sy > CV_SCR_H) continue;
            if (tx < x0 || tx > x1 || ty < y0 || ty > y1 || !cv_tile_visible(&c, tx, ty)) inside = 0;
        }
    EXPECT(inside);
    EXPECT(cv_tile_visible(&c, 80, 80));
    EXPECT(!cv_tile_visible(&c, 80 + 30, 80));
    EXPECT(!cv_tile_visible(&c, 80 - 25, 80 - 25));
    /* the map corner: the window is clamped */
    cam_at(&c, 0, 0);
    cv_tile_window(&c, &x0, &y0, &x1, &y1);
    EXPECT(x0 == 0 && y0 == 0 && x1 >= 10 && y1 >= 10);
    cam_at(&c, CITY_TW * CITY_TILE, CITY_TH * CITY_TILE);
    cv_tile_window(&c, &x0, &y0, &x1, &y1);
    EXPECT(x1 == CITY_TW - 1 && y1 == CITY_TH - 1);
    /* a building box: on screen near the camera, off far away; a tall one far below still shows its top */
    float bb[4];
    cam_at(&c, 500, 500);
    EXPECT(cv_box_screen(&c, 480, 480, 520, 520, 40, bb));
    EXPECT(bb[0] < bb[2] && bb[1] < bb[3]);
    EXPECT(!cv_box_screen(&c, 1500, 500, 1540, 540, 40, bb));
    EXPECT(cv_box_screen(&c, 650, 650, 690, 690, 240, bb));   /* base below the screen, roof on it */
}

TEST(city_view_tint_follows_the_clock) {
    uint32_t noon = cv_tint(12 * 60), night = cv_tint(23 * 60), dusk = cv_tint(19 * 60), dawn = cv_tint(6 * 60);
#define R(c) ((int)((c) & 255))
#define G(c) ((int)(((c) >> 8) & 255))
#define B(c) ((int)(((c) >> 16) & 255))
    EXPECT(R(noon) >= 240 && G(noon) >= 235 && B(noon) >= 220);      /* warm day, nearly white */
    EXPECT(B(night) > R(night) + 40 && R(night) < 140);             /* deep blue */
    EXPECT(R(dusk) > B(dusk) + 60 && R(dusk) > G(dusk));            /* orange */
    EXPECT(R(dawn) > B(night) - 100);
    EXPECT_EQ(night >> 24, 255);
    EXPECT_EQ(cv_tint(3 * 60), cv_tint(3 * 60 + 1440));            /* wraps over days */
    int maxstep = 0;
    for (int m = 0; m < 1440; m++) {                                 /* smooth: no jump between minutes */
        uint32_t a = cv_tint(m), b = cv_tint(m + 1);
        int d = abs(R(a) - R(b)) > abs(G(a) - G(b)) ? abs(R(a) - R(b)) : abs(G(a) - G(b));
        if (abs(B(a) - B(b)) > d) d = abs(B(a) - B(b));
        if (d > maxstep) maxstep = d;
    }
    EXPECT(maxstep <= 2);
#undef R
#undef G
#undef B
    EXPECT(cv_lights_on(23 * 60));
    EXPECT(cv_lights_on(20 * 60));
    EXPECT(cv_lights_on(5 * 60 + 59));
    EXPECT(!cv_lights_on(6 * 60));
    EXPECT(!cv_lights_on(12 * 60));
    EXPECT(!cv_lights_on(19 * 60 + 59));
    char s[6];
    cv_clock(605, s);
    EXPECT(strcmp(s, "10:05") == 0);
    cv_clock(1439, s);
    EXPECT(strcmp(s, "23:59") == 0);
    cv_clock(1440 + 61, s);
    EXPECT(strcmp(s, "01:01") == 0);
}

static CityMap s_map;

TEST(city_view_lane_line_tile_variants) {
    memset(&s_map, 0, sizeof(s_map));
    for (int x = 0; x < 40; x++) {          /* a road along x on rows 10, 11; sidewalks rows 9, 12 */
        s_map.g[9][x] = CG_SIDEWALK; s_map.g[10][x] = CG_ROAD; s_map.g[11][x] = CG_ROAD; s_map.g[12][x] = CG_SIDEWALK;
    }
    for (int y = 20; y < 40; y++) {         /* a road along y on columns 20, 21; sidewalks 19, 22 */
        s_map.g[y][19] = CG_SIDEWALK; s_map.g[y][20] = CG_ROAD; s_map.g[y][21] = CG_ROAD; s_map.g[y][22] = CG_SIDEWALK;
    }
    for (int y = 50; y < 54; y++) for (int x = 50; x < 54; x++) s_map.g[y][x] = CG_ROAD;   /* a road square */
    s_map.g[10][40] = CG_CROSSWALK; s_map.g[11][40] = CG_CROSSWALK;   /* the road row goes on into it */
    s_map.g[30][20] = CG_CROSSWALK;
    s_map.g[5][5] = CG_PLAZA; s_map.g[5][6] = CG_ALLEY; s_map.g[5][7] = CG_PARK; s_map.g[5][8] = CG_WATER;
    int rot;
    EXPECT_EQ(cv_ground_variant(&s_map, 5, 10, &rot), CV_TEX_ROAD_LINE); EXPECT_EQ(rot, 0);
    EXPECT_EQ(cv_ground_variant(&s_map, 5, 11, &rot), CV_TEX_ROAD_LINE); EXPECT_EQ(rot, 2);
    EXPECT_EQ(cv_ground_variant(&s_map, 20, 25, &rot), CV_TEX_ROAD_LINE); EXPECT_EQ(rot, 3);
    EXPECT_EQ(cv_ground_variant(&s_map, 21, 25, &rot), CV_TEX_ROAD_LINE); EXPECT_EQ(rot, 1);
    EXPECT_EQ(cv_ground_variant(&s_map, 51, 51, &rot), CV_TEX_ROAD);      /* road all round */
    EXPECT_EQ(cv_ground_variant(&s_map, 0, 10, &rot), CV_TEX_ROAD_LINE);  /* the map edge counts as road onward */
    EXPECT_EQ(cv_ground_variant(&s_map, 20, 20, &rot), CV_TEX_ROAD);      /* road ends: no length along the edge */
    EXPECT_EQ(cv_ground_variant(&s_map, 20, 39, &rot), CV_TEX_ROAD);
    EXPECT_EQ(cv_ground_variant(&s_map, 5, 9, &rot), CV_TEX_SIDEWALK); EXPECT_EQ(rot, 0);
    EXPECT_EQ(cv_ground_variant(&s_map, 40, 10, &rot), CV_TEX_CROSSWALK); EXPECT_EQ(rot, 1);   /* road along x */
    EXPECT_EQ(cv_ground_variant(&s_map, 20, 30, &rot), CV_TEX_CROSSWALK); EXPECT_EQ(rot, 0);   /* road along y */
    EXPECT_EQ(cv_ground_variant(&s_map, 5, 5, &rot), CV_TEX_PLAZA);
    EXPECT_EQ(cv_ground_variant(&s_map, 6, 5, &rot), CV_TEX_ALLEY);
    EXPECT_EQ(cv_ground_variant(&s_map, 7, 5, &rot), CV_TEX_PARK);
    EXPECT_EQ(cv_ground_variant(&s_map, 8, 5, &rot), CV_TEX_WATER);
    EXPECT_EQ(cv_ground_variant(&s_map, 100, 100, &rot), CV_TEX_NONE);  /* void */
    EXPECT_EQ(cv_ground_variant(&s_map, -1, 0, &rot), CV_TEX_NONE);
    EXPECT_EQ(cv_ground_variant(&s_map, 0, CITY_TH, &rot), CV_TEX_NONE);
    EXPECT_EQ(cv_ground_variant(NULL, 0, 0, &rot), CV_TEX_NONE);
    EXPECT(strcmp(cv_ground_tex_name(CV_TEX_ROAD_LINE), "tex_city_road_line") == 0);
    EXPECT(strcmp(cv_ground_tex_name(CV_TEX_WATER), "tex_city_water") == 0);
    EXPECT(cv_ground_tex_name(CV_TEX_NONE) == NULL);
    /* rotation puts the texture's top edge (v = 0) on the named side */
    static const int side[4][2] = { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 } };   /* corners of -y, +x, +y, -x */
    for (int r = 0; r < 4; r++) {
        int u0, v0, u1, v1;
        cv_rot_uv(r, side[r][0], &u0, &v0);
        cv_rot_uv(r, side[r][1], &u1, &v1);
        EXPECT(v0 == 0 && v1 == 0 && u0 != u1);
    }
    int u, v;
    cv_rot_uv(0, 2, &u, &v);
    EXPECT(u == 1 && v == 1);
}

TEST(city_view_see_through_only_when_the_building_hides_the_player) {
    CityBlock b = { 10, 10, 4, 4, 96, 0, 0, NULL };    /* 160..224 E, 96 E tall */
    CvCam c;
    cam_at(&c, 190, 150);                               /* player behind it (-y side), camera on the player */
    EXPECT(cv_covers(&c, &b, 190, 150, 16));
    EXPECT(cv_see_through(&c, &b, 190, 150));
    cam_at(&c, 190, 240);                               /* in front of it (+y side) */
    EXPECT(!cv_see_through(&c, &b, 190, 240));
    cam_at(&c, 240, 190);                               /* in front of its +x face */
    EXPECT(!cv_see_through(&c, &b, 240, 190));
    cam_at(&c, 150, 190);                               /* behind its -x face */
    EXPECT(cv_see_through(&c, &b, 150, 190));
    cam_at(&c, 600, 600);                               /* behind, but far from the screen centre */
    EXPECT(!cv_see_through(&c, &b, 190, 150));
    CityBlock low = { 10, 10, 4, 4, 16, 0, 0, NULL };  /* a low wall does not reach over the player far behind */
    cam_at(&c, 150, 110);
    EXPECT(!cv_see_through(&c, &low, 150, 110));
    EXPECT(!cv_see_through(&c, NULL, 150, 110));
}

TEST(city_view_edge_arrow_sits_on_the_screen_edge) {
    float ax, ay, dx, dy;
    EXPECT_EQ(cv_edge_arrow(240, 136, 16, &ax, &ay, &dx, &dy), 0);
    EXPECT_EQ(cv_edge_arrow(470, 260, 16, &ax, &ay, &dx, &dy), 0);   /* inside the screen, near the edge */
    EXPECT_EQ(cv_edge_arrow(1000, 136, 16, &ax, &ay, &dx, &dy), 1);
    EXPECT(near_f(ax, 480 - 16, 0.01f) && near_f(ay, 136, 0.01f) && near_f(dx, 1, 0.001f) && near_f(dy, 0, 0.001f));
    EXPECT_EQ(cv_edge_arrow(240, 600, 16, &ax, &ay, &dx, &dy), 1);
    EXPECT(near_f(ay, 272 - 16, 0.01f) && near_f(ax, 240, 0.01f) && dy > 0.99f);
    EXPECT_EQ(cv_edge_arrow(-500, -500, 16, &ax, &ay, &dx, &dy), 1);  /* toward the top-left: on the edge, inset */
    EXPECT(ax >= 16 - 0.01f && ay >= 16 - 0.01f && (near_f(ax, 16, 0.01f) || near_f(ay, 16, 0.01f)));
    EXPECT(dx < 0 && dy < 0 && near_f(dx * dx + dy * dy, 1, 0.001f));
    /* the arrow lies on the line from the centre to the target */
    EXPECT_EQ(cv_edge_arrow(800, 0, 16, &ax, &ay, &dx, &dy), 1);
    EXPECT(near_f((ax - 240) * (0 - 136) - (ay - 136) * (800 - 240), 0, 1.0f));
}

TEST(city_view_life_sprite_names_dirs_and_mirroring) {
    CvCam c;
    cam_at(&c, 0, 0);
    CvRef r;
    LifeSprite s = { "civ_a", 0, 0, 0, 0, 1, 0 };
    EXPECT(cv_life_ref(&c, &s, &r));                         /* +x: screen down-right */
    EXPECT(strcmp(r.name, "civ_a_walk") == 0); EXPECT_EQ(r.dir, PAK_DIR_SE); EXPECT_EQ(r.mirror, 0);
    s.face = 3.14159265f;                                    /* -x: up-left = ne mirrored */
    cv_life_ref(&c, &s, &r); EXPECT_EQ(r.dir, PAK_DIR_NE); EXPECT_EQ(r.mirror, 1);
    s.face = 3.14159265f / 2;                                /* +y: down-left = se mirrored */
    cv_life_ref(&c, &s, &r); EXPECT_EQ(r.dir, PAK_DIR_SE); EXPECT_EQ(r.mirror, 1);
    s.face = -3.14159265f / 2;                               /* -y: up-right */
    cv_life_ref(&c, &s, &r); EXPECT_EQ(r.dir, PAK_DIR_NE); EXPECT_EQ(r.mirror, 0);
    s.face = 3.14159265f / 4;                                /* +x +y: straight down */
    cv_life_ref(&c, &s, &r); EXPECT_EQ(r.dir, PAK_DIR_S); EXPECT_EQ(r.mirror, 0);
    s.face = -3.0f * 3.14159265f / 4;                        /* -x -y: straight up */
    cv_life_ref(&c, &s, &r); EXPECT_EQ(r.dir, PAK_DIR_N); EXPECT_EQ(r.mirror, 0);
    s.face = 3.14159265f / 4 + 3.14159265f / 2;              /* -x +y: left */
    cv_life_ref(&c, &s, &r); EXPECT_EQ(r.dir, PAK_DIR_E); EXPECT_EQ(r.mirror, 1);
    s.moving = 0;                                            /* standing: the idle strip, facing the camera */
    cv_life_ref(&c, &s, &r);
    EXPECT(strcmp(r.name, "civ_a_idle") == 0); EXPECT_EQ(r.dir, PAK_DIR_S); EXPECT_EQ(r.mirror, 0);
    LifeSprite car = { "car_b", 0, 0, 0, 3.14159265f, 1, 1 };
    cv_life_ref(&c, &car, &r);
    EXPECT(strcmp(r.name, "car_b") == 0); EXPECT_EQ(r.dir, PAK_DIR_NE); EXPECT_EQ(r.mirror, 1);
    car.moving = 0;                                          /* a parked car keeps its direction */
    cv_life_ref(&c, &car, &r);
    EXPECT(strcmp(r.name, "car_b") == 0); EXPECT_EQ(r.dir, PAK_DIR_NE);
    LifeSprite none = { NULL, 0, 0, 0, 0, 0, 0 };
    EXPECT_EQ(cv_life_ref(&c, &none, &r), 0);
    char base[32];
    EXPECT_EQ(cv_split_dir("npc_fixer_s", base, sizeof(base)), PAK_DIR_S); EXPECT(strcmp(base, "npc_fixer") == 0);
    EXPECT_EQ(cv_split_dir("civ_a_walk_ne", base, sizeof(base)), PAK_DIR_NE); EXPECT(strcmp(base, "civ_a_walk") == 0);
    EXPECT_EQ(cv_split_dir("npc_rook", base, sizeof(base)), PAK_DIR_NONE); EXPECT(strcmp(base, "npc_rook") == 0);
    EXPECT_EQ(cv_split_dir("s", base, sizeof(base)), PAK_DIR_NONE);
    EXPECT_EQ(cv_split_dir(NULL, base, sizeof(base)), PAK_DIR_NONE); EXPECT(base[0] == 0);
}
