/* B23 LIFE tests: a tiny city on the heap (CORE's district comes in parallel), a Game in the
 * city with the player at the centre. Shared by test_life.c and test_cityhack.c. */
#ifndef TESTS_LIFE_UTIL_H
#define TESTS_LIFE_UTIL_H
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "game/game.h"

#define LU_CX 1280.0f                  /* the player's start */
#define LU_CY 1280.0f
#define LU_ROAD_Y 1280                 /* the road: tiles 78..81 (y 1248..1311) */

static inline void lu_lane(CityMap *m, int kind, int loop, int n, const int *xy) {
    CityLane *l = &m->lane[m->nlanes++];
    l->kind = (uint8_t)kind; l->loop = (uint8_t)loop; l->n = (uint8_t)n;
    for (int i = 0; i < n; i++) { l->x[i] = (int16_t)xy[2 * i]; l->y[i] = (int16_t)xy[2 * i + 1]; }
}

/* sidewalk everywhere, one east-west road through the centre, an alley strip at x 160..191;
 * lanes: walk lines and loops spread over the district, two drive lanes on the road */
static inline CityMap *lu_map(int lanes) {
    CityMap *m = calloc(1, sizeof(CityMap));
    m->name = "test";
    for (int y = 0; y < CITY_TH; y++)
        for (int x = 0; x < CITY_TW; x++) {
            uint8_t g = CG_SIDEWALK;
            if (y >= 78 && y <= 81) g = CG_ROAD;
            if (x >= 10 && x <= 11) g = CG_ALLEY;
            m->g[y][x] = g;
        }
    if (!lanes) return m;
    for (int k = 0; k < 8; k++) {      /* horizontal walk lines every 300 E, ping-pong */
        int y = 200 + 300 * k + (k >= 4 ? 40 : 0);
        int xy[] = { 100, y, 1300, y + 20, 2450, y };
        lu_lane(m, CL_WALK, 0, 3, xy);
    }
    for (int k = 0; k < 6; k++) {      /* vertical walk loops */
        int x = 300 + 380 * k;
        int xy[] = { x, 120, x + 60, 120, x + 60, 2440, x, 2440 };
        lu_lane(m, CL_WALK, 1, 4, xy);
    }
    { int xy[] = { 60, LU_ROAD_Y - 16, 2500, LU_ROAD_Y - 16 }; lu_lane(m, CL_DRIVE, 0, 2, xy); }   /* east */
    { int xy[] = { 2500, LU_ROAD_Y + 16, 60, LU_ROAD_Y + 16 }; lu_lane(m, CL_DRIVE, 0, 2, xy); }   /* west */
    { int xy[] = { 200, 600, 2300, 600, 2300, 2000, 200, 2000 }; lu_lane(m, CL_DRIVE, 1, 4, xy); } /* a ring */
    return m;
}

static inline int lu_ent(CityMap *m, int kind, const char *id, int x, int y, int dir, int a, int b) {
    CityEnt *e = &m->ent[m->nents];
    memset(e, 0, sizeof(*e));
    e->kind = (uint8_t)kind; e->id = id; e->x = (int16_t)x; e->y = (int16_t)y; e->dir = (uint8_t)dir;
    e->a = (int16_t)a; e->b = (int16_t)b; e->hour_to = 24;
    return m->nents++;
}

static inline void lu_block(CityMap *m, int tx, int ty, int tw, int th) {
    CityBlock *b = &m->block[m->nblocks++];
    b->x = (int16_t)tx; b->y = (int16_t)ty; b->w = (int16_t)tw; b->h = (int16_t)th; b->height = 64;
}

static inline Actor *lu_player(Game *g) { return &g->cb.a[g->player]; }

static inline void lu_game(Game *g, CityMap *m, uint32_t seed, int hour) {
    combat_tuning_reset();
    game_init(g);
    g->mode = GAME_MODE_CITY;
    world_fresh(&g->run.meta.city);
    g->run.meta.city.minute = (uint16_t)(hour * 60);
    g->city.map = m;
    g->city.near = -1;
    Actor *p = lu_player(g);
    p->x = LU_CX; p->y = LU_CY;
    p->ram = p->ram_max = 10;
    life_init(g, seed);
}

static inline float lu_d(float ax, float ay, float bx, float by) { return sqrtf((ax - bx) * (ax - bx) + (ay - by) * (ay - by)); }

static inline int lu_has_sfx(const Game *g, int id) { for (int i = 0; i < g->nsfx; i++) if (g->sfx[i] == id) return 1; return 0; }
/* one city frame of life alone (CORE clears the sounds each frame) */
static inline void lu_step(Game *g) { g->nsfx = 0; g->frame++; life_update(g); }

#endif
