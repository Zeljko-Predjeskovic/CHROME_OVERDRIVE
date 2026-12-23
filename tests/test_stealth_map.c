/* Infiltration map (docs/STEALTH_SPEC.md S3-S7): generation invariants over many seeds and the
 * geometry helpers (tiles, blocking, sliding, line of sight, vision cones). */
#include <stdlib.h>
#include "test.h"
#include "stealth_util.h"

#define SEEDS 50

static StMap g_m;
static uint16_t g_dist[ST_TW * ST_TH], g_dist2[ST_TW * ST_TH];

static uint32_t seed_of(int i) { return 0x9E3779B9u * (uint32_t)(i + 1) + 17u; }

static void start_bfs(const StMap *m, int door_open, uint16_t *d) {
    int tx, ty;
    st_tile_of(m->start_x, m->start_y, &tx, &ty);
    su_bfs(m, tx, ty, door_open, d);
}

static int count_kind(const StMap *m, StObjKind k) {
    int n = 0;
    for (int i = 0; i < m->nobj; i++) n += m->obj[i].kind == k;
    return n;
}

static int find_obj(const StMap *m, StObjKind k) {
    for (int i = 0; i < m->nobj; i++) if (m->obj[i].kind == k) return i;
    return -1;
}

static int main_obj(const StMap *m) {
    return find_obj(m, m->mission == MIS_CODES ? OBJ_VAULT : m->mission == MIS_RESCUE ? OBJ_HOSTAGE : OBJ_SERVER);
}

/* ---------------- geometry */

TEST(stealth_tile_center_and_tile_of_agree) {
    float x, y;
    int tx, ty;
    st_tile_center(3, 5, &x, &y);
    EXPECT(fabsf(x - 56.0f) < 0.001f && fabsf(y - 88.0f) < 0.001f);
    EXPECT(st_tile_of(x, y, &tx, &ty));
    EXPECT_EQ(tx, 3); EXPECT_EQ(ty, 5);
    EXPECT(st_tile_of(0.0f, 0.0f, &tx, &ty)); EXPECT_EQ(tx, 0);
    EXPECT(st_tile_of(767.9f, 639.9f, &tx, &ty)); EXPECT_EQ(tx, 47); EXPECT_EQ(ty, 39);
    EXPECT(!st_tile_of(-0.5f, 10.0f, &tx, &ty));
    EXPECT(!st_tile_of(10.0f, -0.5f, &tx, &ty));
    EXPECT(!st_tile_of(768.0f, 10.0f, &tx, &ty));
    EXPECT(!st_tile_of(10.0f, 640.0f, &tx, &ty));
}

TEST(stealth_blocked_walls_doors_and_outside_not_floor_or_exit) {
    su_open_map(&g_m);
    g_m.t[5][5] = ST_DOOR_LOCKED | ST_DARK;
    EXPECT(st_blocked(&g_m, 8.0f, 8.0f));                 /* border wall */
    EXPECT(!st_blocked(&g_m, 40.0f, 40.0f));
    EXPECT(st_blocked(&g_m, 5 * 16 + 8.0f, 5 * 16 + 8.0f));
    EXPECT(!st_blocked(&g_m, g_m.exit_x, g_m.exit_y));
    EXPECT(st_blocked(&g_m, -1.0f, 40.0f));
    EXPECT(st_blocked(&g_m, 40.0f, 9999.0f));
    g_m.t[2][2] = ST_FLOOR | ST_DARK | ST_SEEN;
    EXPECT(!st_blocked(&g_m, 2 * 16 + 8.0f, 2 * 16 + 8.0f));
}

TEST(stealth_los_open_wall_door_and_corner) {
    su_open_map(&g_m);
    EXPECT(st_los(&g_m, 40, 40, 700, 600));
    su_wall_rect(&g_m, 20, 1, 20, 30, ST_WALL);            /* column of wall at x 320..336, gap below */
    EXPECT(!st_los(&g_m, 300, 100, 360, 100));
    EXPECT(!st_los(&g_m, 360, 100, 300, 100));            /* symmetric */
    EXPECT(st_los(&g_m, 300, 520, 360, 520));             /* below the wall */
    EXPECT(st_los(&g_m, 300, 100, 300, 500));             /* along it */
    g_m.t[33][20] = ST_DOOR_LOCKED;
    EXPECT(!st_los(&g_m, 300, 536, 360, 536));            /* a locked door blocks */
    g_m.t[33][20] = ST_FLOOR | ST_DARK;
    EXPECT(st_los(&g_m, 300, 536, 360, 536));             /* dark does not */
    EXPECT(!st_los(&g_m, 300, 100, 360, 530));            /* diagonal through the wall */
    EXPECT(st_los(&g_m, 100, 100, 100, 100));             /* same point */
    /* a ray through the gap between two walls that only touch at a corner does not pass */
    su_open_map(&g_m);
    g_m.t[10][10] = ST_WALL; g_m.t[11][11] = ST_WALL;
    EXPECT(!st_los(&g_m, 168.0f, 184.0f, 184.0f, 168.0f));   /* exactly through the shared corner */
    EXPECT(!st_los(&g_m, 184.0f, 168.0f, 168.0f, 184.0f));
}

TEST(stealth_sees_cone_range_and_walls) {
    su_open_map(&g_m);
    float half = 35 * SU_DEG;
    EXPECT(st_sees(&g_m, 200, 200, 0, half, 130, 300, 200));         /* straight ahead */
    EXPECT(st_sees(&g_m, 200, 200, 0, half, 130, 300, 250));         /* 26.6 deg */
    EXPECT(!st_sees(&g_m, 200, 200, 0, half, 130, 300, 280));        /* 38.7 deg */
    EXPECT(!st_sees(&g_m, 200, 200, 0, half, 130, 100, 200));        /* behind */
    EXPECT(!st_sees(&g_m, 200, 200, 0, half, 130, 335, 200));        /* 135 E */
    EXPECT(st_sees(&g_m, 200, 200, 0, half, 130, 329, 200));
    EXPECT(st_sees(&g_m, 200, 200, 3.14159265f / 2, half, 130, 200, 300));   /* facing +y */
    EXPECT(st_sees(&g_m, 200, 200, 2 * 3.14159265f, half, 130, 300, 200));   /* angles wrap */
    EXPECT(st_sees(&g_m, 200, 200, -3.14159265f, half, 130, 100, 210));
    su_wall_rect(&g_m, 15, 10, 15, 15, ST_WALL);
    EXPECT(!st_sees(&g_m, 200, 200, 0, half, 130, 300, 200));
}

TEST(stealth_move_slides_along_walls) {
    su_open_map(&g_m);
    su_wall_rect(&g_m, 10, 1, 10, 38, ST_WALL);            /* x 160..176 */
    float x = 150, y = 100;
    st_move(&g_m, &x, &y, 5, 3, 6);
    EXPECT(x <= 154.0f && x > 150.0f);                     /* stops at the wall face */
    EXPECT(fabsf(y - 103.0f) < 0.001f);                    /* and slides */
    x = 150; y = 100;
    st_move(&g_m, &x, &y, 40, 0, 6);                       /* a long step does not tunnel */
    EXPECT(x <= 154.0f);
    x = 100; y = 100;
    st_move(&g_m, &x, &y, 3, -4, 6);                       /* free */
    EXPECT(fabsf(x - 103.0f) < 0.001f && fabsf(y - 96.0f) < 0.001f);
    x = 30; y = 30;
    st_move(&g_m, &x, &y, -20, -20, 6);                    /* into the corner */
    EXPECT(x >= 22.0f && y >= 22.0f);
}

static int box_free(const StMap *m, float x, float y, float r) {
    float e = r * 0.99f;
    return !st_blocked(m, x - e, y - e) && !st_blocked(m, x + e, y - e) &&
           !st_blocked(m, x - e, y + e) && !st_blocked(m, x + e, y + e) && !st_blocked(m, x, y);
}

TEST(stealth_move_never_enters_walls_fuzz) {
    uint32_t r = 12345;
    int bad = 0, moved = 0;
    for (int i = 0; i < 6; i++) {
        st_generate(&g_m, seed_of(i), i % 3);
        float x = g_m.start_x, y = g_m.start_y;
        for (int k = 0; k < 4000; k++) {
            r = r * 1664525u + 1013904223u;
            float dx = (float)((int)(r >> 16) % 21 - 10) * 0.7f;
            r = r * 1664525u + 1013904223u;
            float dy = (float)((int)(r >> 16) % 21 - 10) * 0.7f;
            float ox = x, oy = y;
            st_move(&g_m, &x, &y, dx, dy, 6);
            if (!box_free(&g_m, x, y, 6)) bad++;
            if (ox != x || oy != y) moved++;
        }
    }
    EXPECT_EQ(bad, 0);
    EXPECT(moved > 12000);
}

TEST(stealth_path_dir_goes_around_a_wall) {
    su_open_map(&g_m);
    su_wall_rect(&g_m, 20, 1, 20, 30, ST_WALL);            /* gap below row 30 */
    float dx, dy;
    EXPECT(st_path_dir(&g_m, 300, 100, 360, 100, &dx, &dy));
    EXPECT(dy > 0.5f);                                     /* down toward the gap */
    EXPECT(fabsf(dx * dx + dy * dy - 1) < 0.01f);
    EXPECT(st_path_dir(&g_m, 300, 520, 360, 520, &dx, &dy));
    EXPECT(dx > 0.9f);                                     /* straight when in sight */
    su_wall_rect(&g_m, 20, 31, 20, 38, ST_WALL);           /* closed: no way */
    EXPECT(!st_path_dir(&g_m, 300, 100, 360, 100, &dx, &dy));
}

/* ---------------- generation (the counts, sizes, cell layout and seed spread are the maze's own: those
 * tests call st_generate_maze; the rest go through st_generate, so they hold for the hand-drawn
 * templates (EDITOR_SPEC D11) too) */

TEST(stealth_gen_every_floor_tile_reachable_from_start) {
    int bad = 0;
    for (int lv = 0; lv < ST_LEVELS; lv++)
        for (int i = 0; i < SEEDS; i++) {
            st_generate(&g_m, seed_of(i), lv);
            EXPECT(!st_blocked(&g_m, g_m.start_x, g_m.start_y));
            start_bfs(&g_m, 1, g_dist);
            for (int y = 0; y < ST_TH; y++)
                for (int x = 0; x < ST_TW; x++)
                    if (ST_KIND(g_m.t[y][x]) != ST_WALL && g_dist[y * ST_TW + x] == 0xFFFF) bad++;
        }
    EXPECT_EQ(bad, 0);
}

TEST(stealth_gen_border_is_wall) {
    for (int lv = 0; lv < ST_LEVELS; lv++)
        for (int i = 0; i < 10; i++) {
            st_generate(&g_m, seed_of(i), lv);
            int open = 0;
            for (int x = 0; x < ST_TW; x++) open += ST_KIND(g_m.t[0][x]) != ST_WALL || ST_KIND(g_m.t[ST_TH - 1][x]) != ST_WALL;
            for (int y = 0; y < ST_TH; y++) open += ST_KIND(g_m.t[y][0]) != ST_WALL || ST_KIND(g_m.t[y][ST_TW - 1]) != ST_WALL;
            EXPECT_EQ(open, 0);
        }
}

TEST(stealth_gen_counts_per_level) {
    static const int ng[3] = {4, 6, 9}, nc[3] = {2, 3, 5};
    for (int lv = 0; lv < ST_LEVELS; lv++)
        for (int i = 0; i < SEEDS; i++) {
            st_generate_maze(&g_m, seed_of(i), lv);
            EXPECT_EQ(g_m.level, lv);
            EXPECT_EQ(g_m.ng, ng[lv]);
            EXPECT_EQ(g_m.ncam, nc[lv]);
            EXPECT_EQ(count_kind(&g_m, OBJ_CACHE), 1);
            EXPECT_EQ(count_kind(&g_m, OBJ_KEYCARD), lv >= 1);
            int doors = 0;
            for (int y = 0; y < ST_TH; y++)
                for (int x = 0; x < ST_TW; x++) doors += ST_KIND(g_m.t[y][x]) == ST_DOOR_LOCKED;
            EXPECT_EQ(doors, lv >= 1 ? 2 : 0);              /* one door across a 2-wide corridor */
            int exits = 0;
            for (int y = 0; y < ST_TH; y++)
                for (int x = 0; x < ST_TW; x++) exits += ST_KIND(g_m.t[y][x]) == ST_EXIT;
            EXPECT_EQ(exits, 1);
            switch (g_m.mission) {
            case MIS_CODES:
                EXPECT_EQ(count_kind(&g_m, OBJ_TERMINAL), 3); EXPECT_EQ(count_kind(&g_m, OBJ_VAULT), 1);
                EXPECT_EQ(count_kind(&g_m, OBJ_HOSTAGE) + count_kind(&g_m, OBJ_SERVER), 0); break;
            case MIS_RESCUE:
                EXPECT_EQ(count_kind(&g_m, OBJ_HOSTAGE), 1);
                EXPECT_EQ(count_kind(&g_m, OBJ_TERMINAL) + count_kind(&g_m, OBJ_VAULT) + count_kind(&g_m, OBJ_SERVER), 0); break;
            case MIS_DATA:
                EXPECT_EQ(count_kind(&g_m, OBJ_SERVER), 1);
                EXPECT_EQ(count_kind(&g_m, OBJ_TERMINAL) + count_kind(&g_m, OBJ_VAULT) + count_kind(&g_m, OBJ_HOSTAGE), 0); break;
            default: EXPECT(0);
            }
            EXPECT(g_m.nobj <= ST_OBJ_MAX);
        }
}

TEST(stealth_gen_all_three_missions_appear) {
    int seen[3] = {0, 0, 0};
    for (int i = 0; i < SEEDS; i++) {
        st_generate(&g_m, seed_of(i), i % 3);
        if ((unsigned)g_m.mission < 3) seen[g_m.mission]++;
    }
    EXPECT(seen[0] >= 5 && seen[1] >= 5 && seen[2] >= 5);
}

TEST(stealth_gen_nothing_spawns_in_walls) {
    int bad = 0;
    for (int lv = 0; lv < ST_LEVELS; lv++)
        for (int i = 0; i < SEEDS; i++) {
            st_generate(&g_m, seed_of(i), lv);
            bad += st_blocked(&g_m, g_m.start_x, g_m.start_y) + st_blocked(&g_m, g_m.exit_x, g_m.exit_y);
            for (int k = 0; k < g_m.ng; k++) {
                bad += !box_free(&g_m, g_m.g[k].x, g_m.g[k].y, 6);
                EXPECT(g_m.g[k].nwp >= 2 && g_m.g[k].nwp <= ST_WAYPTS);
                EXPECT(g_m.g[k].kind == AI_STREET_PUNK || g_m.g[k].kind == AI_GUNSLINGER);
                for (int w = 0; w < g_m.g[k].nwp; w++) bad += !box_free(&g_m, g_m.g[k].wx[w], g_m.g[k].wy[w], 6);
            }
            for (int k = 0; k < g_m.ncam; k++) bad += st_blocked(&g_m, g_m.cam[k].x, g_m.cam[k].y);
            for (int k = 0; k < g_m.nobj; k++) bad += st_blocked(&g_m, g_m.obj[k].x, g_m.obj[k].y);
        }
    EXPECT_EQ(bad, 0);
}

TEST(stealth_gen_objects_do_not_overlap) {
    int bad = 0;
    for (int lv = 0; lv < ST_LEVELS; lv++)
        for (int i = 0; i < SEEDS; i++) {
            st_generate(&g_m, seed_of(i), lv);
            for (int a = 0; a < g_m.nobj; a++) {
                bad += su_d(g_m.obj[a].x, g_m.obj[a].y, g_m.start_x, g_m.start_y) < 48;
                bad += su_d(g_m.obj[a].x, g_m.obj[a].y, g_m.exit_x, g_m.exit_y) < 24;
                for (int b = a + 1; b < g_m.nobj; b++)
                    bad += su_d(g_m.obj[a].x, g_m.obj[a].y, g_m.obj[b].x, g_m.obj[b].y) < 40;  /* S17: 24 E reach */
            }
        }
    EXPECT_EQ(bad, 0);
}

TEST(stealth_gen_solvable_key_before_door) {
    int bad = 0, gated = 0, total = 0;
    for (int lv = 1; lv < ST_LEVELS; lv++)
        for (int i = 0; i < SEEDS; i++) {
            st_generate(&g_m, seed_of(i), lv);
            start_bfs(&g_m, 0, g_dist);                    /* door closed */
            start_bfs(&g_m, 1, g_dist2);
            int key = find_obj(&g_m, OBJ_KEYCARD), mo = main_obj(&g_m);
            if (key < 0 || mo < 0) { bad++; continue; }
            if (su_dist_at(g_dist, g_m.obj[key].x, g_m.obj[key].y) == 0xFFFF) bad++;
            for (int k = 0; k < g_m.nobj; k++)
                if (su_dist_at(g_dist2, g_m.obj[k].x, g_m.obj[k].y) == 0xFFFF) bad++;
            if (su_dist_at(g_dist2, g_m.exit_x, g_m.exit_y) == 0xFFFF) bad++;
            total++;
            gated += su_dist_at(g_dist, g_m.obj[mo].x, g_m.obj[mo].y) == 0xFFFF;   /* the door matters */
        }
    EXPECT_EQ(bad, 0);
    EXPECT_EQ(gated, total);
}

TEST(stealth_gen_level0_everything_reachable_without_key) {
    for (int i = 0; i < SEEDS; i++) {
        st_generate(&g_m, seed_of(i), 0);
        start_bfs(&g_m, 0, g_dist);
        for (int k = 0; k < g_m.nobj; k++) EXPECT(su_dist_at(g_dist, g_m.obj[k].x, g_m.obj[k].y) != 0xFFFF);
        EXPECT(su_dist_at(g_dist, g_m.exit_x, g_m.exit_y) != 0xFFFF);
    }
}

TEST(stealth_gen_exit_far_from_start) {
    for (int lv = 0; lv < ST_LEVELS; lv++)
        for (int i = 0; i < SEEDS; i++) {
            st_generate(&g_m, seed_of(i), lv);
            start_bfs(&g_m, 1, g_dist);
            int mx = 0;
            for (int k = 0; k < ST_TW * ST_TH; k++) if (g_dist[k] != 0xFFFF && g_dist[k] > mx) mx = g_dist[k];
            int tx, ty;
            st_tile_of(g_m.exit_x, g_m.exit_y, &tx, &ty);
            EXPECT_EQ(ST_KIND(g_m.t[ty][tx]), ST_EXIT);
            EXPECT(g_dist[ty * ST_TW + tx] * 10 >= mx * 7);
        }
}

TEST(stealth_gen_guards_and_cameras_do_not_see_the_start) {
    int bad = 0;
    for (int lv = 0; lv < ST_LEVELS; lv++)
        for (int i = 0; i < SEEDS; i++) {
            st_generate(&g_m, seed_of(i), lv);
            float sx = g_m.start_x, sy = g_m.start_y;
            for (int k = 0; k < g_m.ng; k++) {
                const StGuardSpawn *g = &g_m.g[k];
                for (int w = 0; w < g->nwp; w++) {         /* every point of the patrol loop */
                    float ax = g->wx[w], ay = g->wy[w], bx = g->wx[(w + 1) % g->nwp], by = g->wy[(w + 1) % g->nwp];
                    float L = su_d(ax, ay, bx, by);
                    int n = (int)(L / 4) + 1;
                    for (int j = 0; j <= n; j++) {
                        float px = ax + (bx - ax) * (float)j / (float)n, py = ay + (by - ay) * (float)j / (float)n;
                        if (su_d(px, py, sx, sy) <= 140 && st_los(&g_m, px, py, sx, sy)) bad++;
                    }
                }
            }
            for (int k = 0; k < g_m.ncam; k++)                /* the whole sweep: 25 + 40 deg */
                bad += st_sees(&g_m, g_m.cam[k].x, g_m.cam[k].y, g_m.cam[k].base, 65 * SU_DEG, 150, sx, sy);
        }
    EXPECT_EQ(bad, 0);
}

TEST(stealth_gen_patrol_waypoints_see_each_other) {
    int bad = 0, far = 0, n = 0;
    for (int lv = 0; lv < ST_LEVELS; lv++)
        for (int i = 0; i < SEEDS; i++) {
            st_generate(&g_m, seed_of(i), lv);
            for (int k = 0; k < g_m.ng; k++) {
                const StGuardSpawn *g = &g_m.g[k];
                EXPECT(fabsf(g->x - g->wx[0]) < 0.01f && fabsf(g->y - g->wy[0]) < 0.01f);
                float len = 0;
                for (int w = 0; w < g->nwp; w++) {
                    int v = (w + 1) % g->nwp;
                    bad += !st_los(&g_m, g->wx[w], g->wy[w], g->wx[v], g->wy[v]);
                    len += su_d(g->wx[w], g->wy[w], g->wx[v], g->wy[v]);
                }
                far += len >= 120; n++;
            }
        }
    EXPECT_EQ(bad, 0);
    EXPECT(far * 10 >= n * 9);                             /* patrols actually walk somewhere */
}

TEST(stealth_gen_cameras_hang_on_walls_and_look_into_floor) {
    int bad = 0;
    for (int lv = 0; lv < ST_LEVELS; lv++)
        for (int i = 0; i < SEEDS; i++) {
            st_generate(&g_m, seed_of(i), lv);
            for (int k = 0; k < g_m.ncam; k++) {
                const StCamSpawn *c = &g_m.cam[k];
                float fx = cosf(c->base), fy = sinf(c->base);
                bad += !st_blocked(&g_m, c->x - fx * 6, c->y - fy * 6);   /* wall right behind */
                bad += st_blocked(&g_m, c->x + fx * 24, c->y + fy * 24);  /* floor in front */
                bad += st_blocked(&g_m, c->x, c->y);
                for (int j = k + 1; j < g_m.ncam; j++) bad += su_d(c->x, c->y, g_m.cam[j].x, g_m.cam[j].y) < 40;
            }
        }
    EXPECT_EQ(bad, 0);
}

TEST(stealth_gen_dark_patches_on_floor_never_at_start) {
    for (int lv = 0; lv < ST_LEVELS; lv++)
        for (int i = 0; i < SEEDS; i++) {
            st_generate(&g_m, seed_of(i), lv);
            int dark = 0, bad = 0, seen = 0;
            for (int y = 0; y < ST_TH; y++)
                for (int x = 0; x < ST_TW; x++) {
                    uint8_t t = g_m.t[y][x];
                    if (t & ST_DARK) { dark++; bad += ST_KIND(t) == ST_WALL; }
                    seen += (t & ST_SEEN) != 0;
                }
            int tx, ty;
            st_tile_of(g_m.start_x, g_m.start_y, &tx, &ty);
            EXPECT(dark >= 8);
            EXPECT_EQ(bad, 0);
            EXPECT_EQ(seen, 0);                            /* fog everywhere at the start */
            EXPECT(!(g_m.t[ty][tx] & ST_DARK));
        }
}

static int count_floor(const StMap *m) {
    int n = 0;
    for (int y = 0; y < ST_TH; y++)
        for (int x = 0; x < ST_TW; x++) n += ST_KIND(m->t[y][x]) != ST_WALL;
    return n;
}

TEST(stealth_gen_area_grows_with_level) {
    long sum[3] = {0, 0, 0};
    for (int lv = 0; lv < ST_LEVELS; lv++)
        for (int i = 0; i < 20; i++) { st_generate_maze(&g_m, seed_of(i), lv); sum[lv] += count_floor(&g_m); }
    EXPECT(sum[0] * 5 < sum[1] * 4);
    EXPECT(sum[1] * 5 < sum[2] * 4);
}

/* the maze lives on 3-tile cells (2 floor + 1 wall): count cells and open passages between them */
TEST(stealth_gen_has_loops_and_two_wide_corridors) {
    for (int lv = 0; lv < ST_LEVELS; lv++)
        for (int i = 0; i < SEEDS; i++) {
            st_generate_maze(&g_m, seed_of(i), lv);
            int cells = 0, edges = 0, narrow = 0;
            for (int cy = 0; cy < 13; cy++)
                for (int cx = 0; cx < 15; cx++) {
                    int x = 1 + 3 * cx, y = 1 + 3 * cy;
                    if (ST_KIND(g_m.t[y][x]) == ST_WALL) continue;
                    cells++;
                    narrow += ST_KIND(g_m.t[y][x + 1]) == ST_WALL || ST_KIND(g_m.t[y + 1][x]) == ST_WALL ||
                              ST_KIND(g_m.t[y + 1][x + 1]) == ST_WALL;
                    if (x + 3 < ST_TW && ST_KIND(g_m.t[y][x + 2]) != ST_WALL) edges++;
                    if (y + 3 < ST_TH && ST_KIND(g_m.t[y + 2][x]) != ST_WALL) edges++;
                }
            EXPECT_EQ(narrow, 0);
            EXPECT(edges >= cells - 1 + 3 + lv);
        }
}

TEST(stealth_gen_deterministic_per_seed) {
    static StMap b;
    for (int lv = 0; lv < ST_LEVELS; lv++) {
        st_generate_maze(&g_m, 777u, lv);
        st_generate_maze(&b, 777u, lv);
        EXPECT(memcmp(&g_m, &b, sizeof(b)) == 0);
        st_generate_maze(&b, 778u, lv);
        EXPECT(memcmp(g_m.t, b.t, sizeof(b.t)) != 0);
    }
}

TEST(stealth_gen_guards_start_apart) {
    int bad = 0;
    for (int lv = 0; lv < ST_LEVELS; lv++)
        for (int i = 0; i < SEEDS; i++) {
            st_generate(&g_m, seed_of(i), lv);
            for (int a = 0; a < g_m.ng; a++) {
                bad += su_d(g_m.g[a].x, g_m.g[a].y, g_m.start_x, g_m.start_y) < 120;
                for (int b = a + 1; b < g_m.ng; b++) bad += su_d(g_m.g[a].x, g_m.g[a].y, g_m.g[b].x, g_m.g[b].y) < 32;
            }
        }
    EXPECT_EQ(bad, 0);
}
