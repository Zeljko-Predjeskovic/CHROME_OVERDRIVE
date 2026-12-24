/* The open city's map (B23, docs/CITY_SPEC.md C5-C11, C38, C39): ground and building collision with
 * sliding, presence by hour and flag, lookups, and the generated district Neon Row checked again in C
 * (C11, reachability with a flood fill on the 8 E grid with a 10 E body, through warps and doors). */
#include <math.h>
#include <string.h>
#include "test.h"
#include "city/city.h"

static CityMap s_m;                 /* a small test map: sidewalk 2..29 x 2..29, a building, water */

static void small_map(void) {
    memset(&s_m, 0, sizeof(s_m));
    s_m.name = "small";
    for (int y = 2; y < 30; y++)
        for (int x = 2; x < 30; x++) s_m.g[y][x] = CG_SIDEWALK;
    for (int y = 20; y < 24; y++)
        for (int x = 2; x < 10; x++) s_m.g[y][x] = CG_WATER;
    s_m.nblocks = 1;
    s_m.block[0] = (CityBlock){ 10, 10, 4, 3, 64, 1, 0, NULL };        /* tiles 10..13 x 10..12 = E 160..224 x 160..208 */
    s_m.nents = 4;
    s_m.ent[0] = (CityEnt){ .kind = CE_SPAWN, .x = 100, .y = 100, .id = "spawn", .hour_to = 24 };
    s_m.ent[1] = (CityEnt){ .kind = CE_NPC, .x = 300, .y = 100, .id = "vex", .dialogue = "vex", .hour_from = 8, .hour_to = 20 };
    s_m.ent[2] = (CityEnt){ .kind = CE_DOOR, .x = 120, .y = 100, .dir = 2, .id = "door_a", .target = CT_WARP, .target_id = "vex", .hour_to = 24 };
    s_m.ent[3] = (CityEnt){ .kind = CE_DOOR, .x = 140, .y = 180, .dir = 0, .id = "door_b", .target = CT_WARP, .target_id = "spawn", .hour_to = 24 };
}

static int s_flag_x;
static int fake_flag(void *ctx, const char *name) { (void)ctx; return s_flag_x && strcmp(name, "x") == 0; }

TEST(city_ground_and_buildings_block) {
    small_map();
    EXPECT_EQ(city_ground_at(&s_m, 40, 40), CG_SIDEWALK);
    EXPECT_EQ(city_ground_at(&s_m, 5, 5), CG_VOID);
    EXPECT_EQ(city_ground_at(&s_m, -1, 40), CG_VOID);
    EXPECT_EQ(city_ground_at(&s_m, 40, 99999), CG_VOID);
    EXPECT_EQ(city_ground_at(&s_m, 3 * 16 + 1, 21 * 16), CG_WATER);
    EXPECT_EQ(city_block_at(&s_m, 170, 170), 0);
    EXPECT_EQ(city_block_at(&s_m, 224, 170), -1);              /* the far edge belongs to the next tile */
    EXPECT_EQ(city_block_at(&s_m, 100, 100), -1);
    EXPECT(!city_blocked(&s_m, 100, 100, 6));
    EXPECT(city_blocked(&s_m, 170, 170, 6));                    /* in the building */
    EXPECT(city_blocked(&s_m, 155, 170, 6));                    /* the body touches its face (160) */
    EXPECT(!city_blocked(&s_m, 153, 170, 6));
    EXPECT(city_blocked(&s_m, 40, 330, 6));                     /* water */
    EXPECT(city_blocked(&s_m, 36, 100, 6));                     /* void at x < 32 */
    EXPECT(city_blocked(&s_m, 3, 3, 1));                        /* outside the map */
    EXPECT(city_blocked(&s_m, 100, -4, 6));
    EXPECT(city_blocked(NULL, 100, 100, 6));
}

TEST(city_move_slides_along_walls_and_never_tunnels) {
    small_map();
    float x = 140, y = 180;                                     /* left of the building */
    city_move(&s_m, &x, &y, 40, 0, 6);                          /* into its -x face: stops at the face */
    EXPECT(x <= 160 - 6 && x > 150);
    EXPECT(fabsf(y - 180) < 0.001f);
    x = 150; y = 180;
    city_move(&s_m, &x, &y, 10, 6, 6);                          /* diagonal into the face: slides along y */
    EXPECT(x <= 154.0f);
    EXPECT(fabsf(y - 186) < 0.001f);
    EXPECT(!city_blocked(&s_m, x, y, 6));
    x = 100; y = 100;
    city_move(&s_m, &x, &y, 0, -200, 6);                        /* a huge step up: stops before the void row */
    EXPECT(y >= 32 + 6 && y < 40);
    EXPECT(!city_blocked(&s_m, x, y, 6));
    x = 150; y = 180;
    city_move(&s_m, &x, &y, 120, 0, 6);                         /* never through the 64 E building */
    EXPECT(x < 160);
    /* a random walk never ends inside something */
    x = 100; y = 100;
    uint32_t r = 7;
    for (int i = 0; i < 4000; i++) {
        r = r * 1103515245u + 12345u;
        float dx = (float)((int)((r >> 8) & 15) - 7), dy = (float)((int)((r >> 16) & 15) - 7);
        city_move(&s_m, &x, &y, dx, dy, 6);
        if (city_blocked(&s_m, x, y, 6)) { EXPECT(!"walked into a wall"); break; }
    }
}

TEST(city_presence_follows_hours_and_flags) {
    CityEnt e = { .kind = CE_NPC, .hour_from = 0, .hour_to = 24 };
    for (int h = 0; h < 24; h++) EXPECT(city_ent_present(&e, h, NULL, NULL));
    e.hour_from = 8; e.hour_to = 20;
    EXPECT(!city_ent_present(&e, 7, NULL, NULL));
    EXPECT(city_ent_present(&e, 8, NULL, NULL));
    EXPECT(city_ent_present(&e, 19, NULL, NULL));
    EXPECT(!city_ent_present(&e, 20, NULL, NULL));
    e.hour_from = 20; e.hour_to = 6;                            /* wraps midnight */
    EXPECT(city_ent_present(&e, 20, NULL, NULL));
    EXPECT(city_ent_present(&e, 23, NULL, NULL));
    EXPECT(city_ent_present(&e, 0, NULL, NULL));
    EXPECT(city_ent_present(&e, 5, NULL, NULL));
    EXPECT(!city_ent_present(&e, 6, NULL, NULL));
    EXPECT(!city_ent_present(&e, 12, NULL, NULL));
    e.hour_from = 0; e.hour_to = 0;                             /* zeroed entity: always */
    EXPECT(city_ent_present(&e, 13, NULL, NULL));
    e.hour_to = 24;
    e.flag = "x";
    s_flag_x = 0;
    EXPECT(!city_ent_present(&e, 12, fake_flag, NULL));
    EXPECT(!city_ent_present(&e, 12, NULL, NULL));              /* no callback: every flag unset */
    s_flag_x = 1;
    EXPECT(city_ent_present(&e, 12, fake_flag, NULL));
    e.flag = "!x";
    EXPECT(!city_ent_present(&e, 12, fake_flag, NULL));
    s_flag_x = 0;
    EXPECT(city_ent_present(&e, 12, fake_flag, NULL));
    EXPECT(city_ent_present(&e, 12, NULL, NULL));
    e.hour_from = 8; e.hour_to = 20;                            /* both must hold */
    EXPECT(!city_ent_present(&e, 22, fake_flag, NULL));
}

TEST(city_lookups) {
    small_map();
    EXPECT_EQ(city_ent_find(&s_m, "vex"), 1);
    EXPECT_EQ(city_ent_find(&s_m, "nobody"), -1);
    EXPECT_EQ(city_ent_find(NULL, "vex"), -1);
    EXPECT_EQ(city_door_index(&s_m, 2), 0);
    EXPECT_EQ(city_door_index(&s_m, 3), 1);
    EXPECT_EQ(city_door_index(&s_m, 1), -1);
    float x, y;
    city_spawn_point(&s_m, &x, &y);
    EXPECT(x == 100 && y == 100);
    city_front_of(&s_m, 2, 20, 6, &x, &y);                      /* dir 2 = +y */
    EXPECT(fabsf(x - 120) < 0.01f && fabsf(y - 120) < 0.01f);
    city_front_of(&s_m, 3, 20, 6, &x, &y);                      /* dir 0 = +x: 160 is the building, so less */
    EXPECT(!city_blocked(&s_m, x, y, 6));
    EXPECT(x >= 140 && x < 160 && fabsf(y - 180) < 0.01f);
    EXPECT(city_map(-1) == NULL);
    EXPECT(city_map(g_city_map_count) == NULL);
}

/* ------------------------------------------------------------------ the generated district */

#define GN (CITY_TW * CITY_TILE / CITY_CHECK_GRID)
static uint8_t s_seen[GN][GN];
static int s_stack[GN * GN][2];

static int gfree(const CityMap *m, int gx, int gy) {
    return gx >= 0 && gy >= 0 && gx < GN && gy < GN &&
           !city_blocked(m, (float)(gx * CITY_CHECK_GRID), (float)(gy * CITY_CHECK_GRID), CITY_CHECK_BODY);
}

static void flood_from(const CityMap *m, float x, float y) {
    int n = 0;
    for (int gy = (int)(y / CITY_CHECK_GRID) - 4; gy <= (int)(y / CITY_CHECK_GRID) + 4; gy++)
        for (int gx = (int)(x / CITY_CHECK_GRID) - 4; gx <= (int)(x / CITY_CHECK_GRID) + 4; gx++) {
            float dx = (float)(gx * CITY_CHECK_GRID) - x, dy = (float)(gy * CITY_CHECK_GRID) - y;
            if (dx * dx + dy * dy <= 28 * 28 && gfree(m, gx, gy) && !s_seen[gy][gx]) {
                s_seen[gy][gx] = 1;
                s_stack[n][0] = gx; s_stack[n][1] = gy; n++;
            }
        }
    while (n > 0) {
        n--;
        int gx = s_stack[n][0], gy = s_stack[n][1];
        static const int d[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
        for (int k = 0; k < 4; k++) {
            int nx = gx + d[k][0], ny = gy + d[k][1];
            if (gfree(m, nx, ny) && !s_seen[ny][nx]) { s_seen[ny][nx] = 1; s_stack[n][0] = nx; s_stack[n][1] = ny; n++; }
        }
    }
}

static int reached(const CityEnt *e) {
    for (int gy = e->y / CITY_CHECK_GRID - 4; gy <= e->y / CITY_CHECK_GRID + 4; gy++)
        for (int gx = e->x / CITY_CHECK_GRID - 4; gx <= e->x / CITY_CHECK_GRID + 4; gx++) {
            if (gx < 0 || gy < 0 || gx >= GN || gy >= GN || !s_seen[gy][gx]) continue;
            float dx = (float)(gx * CITY_CHECK_GRID - e->x), dy = (float)(gy * CITY_CHECK_GRID - e->y);
            if (dx * dx + dy * dy <= 28 * 28) return 1;
        }
    return 0;
}

TEST(city_neon_row_is_generated_with_the_c39_places) {
    const CityMap *m = city_map(0);
    EXPECT(m != NULL);
    if (!m) return;
    EXPECT(g_city_map_count >= 1);
    EXPECT(strcmp(m->name, "neon_row") == 0);
    static const char *const k_ids[] = { "hideout_door", "spawn", "board_plaza", "alley_gate", "scrapyard_gate",
                                         "warehouse_dock", "tower_lobby", "metro_stairs", "metro_platform", "roof_door",
                                         "roof_glitch", "vex", "rook", "glitch", "unit7", "han", "mara", "brick", "moth" };
    for (unsigned k = 0; k < sizeof(k_ids) / sizeof(k_ids[0]); k++) {
        int i = city_ent_find(m, k_ids[k]);
        if (i < 0) printf("  missing %s\n", k_ids[k]);
        EXPECT(i >= 0);
    }
    int nterm = 0, ncam = 0, nshard = 0;
    for (int i = 0; i < m->nents; i++) {
        nterm += m->ent[i].kind == CE_TERMINAL;
        ncam += m->ent[i].kind == CE_CAMERA;
        nshard += m->ent[i].kind == CE_SHARD;
    }
    EXPECT_EQ(nterm, 4);
    EXPECT_EQ(ncam, 5);
    EXPECT_EQ(nshard, 12);
    EXPECT(m->nblocks >= 60 && m->nblocks <= 120);
    const CityEnt *al = &m->ent[city_ent_find(m, "alley_gate")], *sc = &m->ent[city_ent_find(m, "scrapyard_gate")];
    const CityEnt *wh = &m->ent[city_ent_find(m, "warehouse_dock")], *tw = &m->ent[city_ent_find(m, "tower_lobby")];
    EXPECT(al->target == CT_RUN && al->a == 1);
    EXPECT(sc->target == CT_RUN && sc->a == 3);
    EXPECT(wh->target == CT_INFIL && wh->a == 0);
    EXPECT(tw->target == CT_INFIL && tw->a == 2 && tw->flag && strcmp(tw->flag, "tower_pass") == 0);
    const CityEnt *ms = &m->ent[city_ent_find(m, "metro_stairs")], *rd = &m->ent[city_ent_find(m, "roof_door")];
    EXPECT(ms->target == CT_WARP && strcmp(ms->target_id, "metro_platform") == 0);
    EXPECT(rd->kind == CE_DOOR && rd->target == CT_WARP && strcmp(rd->target_id, "roof_glitch") == 0);
    const CityEnt *u7 = &m->ent[city_ent_find(m, "unit7")];
    EXPECT(u7->hour_from == 20 && u7->hour_to == 6);
    static const char *const k_vend[3][2] = { { "mara", "clinic" }, { "brick", "weapons" }, { "moth", "blackmarket" } };
    for (int k = 0; k < 3; k++) {
        const CityEnt *v = &m->ent[city_ent_find(m, k_vend[k][0])];
        EXPECT(v->kind == CE_VENDOR && v->target == CT_VENDOR && strcmp(v->target_id, k_vend[k][1]) == 0);
    }
    float sx, sy;
    city_spawn_point(m, &sx, &sy);
    const CityEnt *hd = &m->ent[city_ent_find(m, "hideout_door")];
    EXPECT(fabsf(sx - hd->x) + fabsf(sy - hd->y) < 48);         /* C1: right outside the hideout */
}

TEST(city_neon_row_passes_the_c11_checks) {
    const CityMap *m = city_map(0);
    EXPECT(m != NULL);
    if (!m) return;
    EXPECT(m->nblocks <= CITY_BLOCKS_MAX && m->nents <= CITY_ENTS_MAX && m->nlanes <= CITY_LANES_MAX);
    for (int y = 0; y < CITY_TH; y++)
        for (int x = 0; x < CITY_TW; x++) EXPECT(m->g[y][x] < CG_COUNT);
    for (int i = 0; i < m->nblocks; i++) {
        const CityBlock *b = &m->block[i];
        EXPECT(b->x >= 0 && b->y >= 0 && b->x + b->w <= CITY_TW && b->y + b->h <= CITY_TH);
        EXPECT(b->height >= 16 && b->height <= 240 && b->style <= 7 && b->roof <= 3);
        for (int j = 0; j < i; j++) {
            const CityBlock *o = &m->block[j];
            EXPECT(!(b->x < o->x + o->w && o->x < b->x + b->w && b->y < o->y + o->h && o->y < b->y + b->h));
        }
    }
    int spawns = 0, hideouts = 0;
    for (int i = 0; i < m->nents; i++) {
        const CityEnt *e = &m->ent[i];
        EXPECT(e->kind < CE_KIND_COUNT && e->dir <= 7);
        EXPECT(city_ground_at(m, e->x, e->y) != CG_VOID && city_ground_at(m, e->x, e->y) != CG_WATER);
        EXPECT_EQ(city_block_at(m, e->x, e->y), -1);
        for (int j = 0; j < i; j++) EXPECT(strcmp(e->id, m->ent[j].id) != 0);
        if (e->target == CT_WARP) EXPECT(e->target_id && city_ent_find(m, e->target_id) >= 0);
        spawns += e->kind == CE_SPAWN;
        hideouts += e->kind == CE_ENTRANCE && e->target == CT_HIDEOUT;
    }
    EXPECT_EQ(spawns, 1);
    EXPECT_EQ(hideouts, 1);
    for (int l = 0; l < m->nlanes; l++) {
        const CityLane *ln = &m->lane[l];
        EXPECT(ln->n >= 2 && ln->n <= CITY_LANE_PTS);
        for (int k = 0; k < ln->n && ln->kind == CL_DRIVE; k++) {
            int gnd = city_ground_at(m, ln->x[k], ln->y[k]);
            EXPECT(gnd == CG_ROAD || gnd == CG_CROSSWALK);
        }
    }
    /* reachability: from the spawn on foot, then through every warp / door that is reached */
    memset(s_seen, 0, sizeof(s_seen));
    float sx, sy;
    city_spawn_point(m, &sx, &sy);
    flood_from(m, sx, sy);
    uint8_t used[CITY_ENTS_MAX] = { 0 };
    for (int again = 1; again;) {
        again = 0;
        for (int i = 0; i < m->nents; i++) {
            const CityEnt *e = &m->ent[i];
            if (used[i] || e->target != CT_WARP || !reached(e)) continue;
            used[i] = 1;
            const CityEnt *t = &m->ent[city_ent_find(m, e->target_id)];
            flood_from(m, t->x, t->y);
            again = 1;
        }
    }
    int lost = 0;
    for (int i = 0; i < m->nents; i++) {
        const CityEnt *e = &m->ent[i];
        if (e->kind == CE_PROP || e->kind == CE_SPAWN || e->kind == CE_CAMERA) continue;
        if (!reached(e)) { printf("  unreachable: %s\n", e->id); lost++; }
    }
    EXPECT_EQ(lost, 0);
    /* the pockets are not reached on foot: only through their warp */
    memset(s_seen, 0, sizeof(s_seen));
    flood_from(m, sx, sy);
    EXPECT(!reached(&m->ent[city_ent_find(m, "metro_platform")]));
    EXPECT(!reached(&m->ent[city_ent_find(m, "glitch")]));
    EXPECT(reached(&m->ent[city_ent_find(m, "roof_door")]));
}
