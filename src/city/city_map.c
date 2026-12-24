/* The district's geometry (city.h, CITY_SPEC C5-C11). Pure C, no PSP calls.
 * Collision is st_move's (stealth_map.c): a body box of radius r against blocked ground tiles and
 * buildings, moved in steps of at most 4 E, each axis on its own so the body slides along a face.
 * Buildings are whole tiles, so both kinds of wall have their faces on tile edges. */
#include <math.h>
#include <string.h>
#include "city/city.h"

const CityMap *city_map(int i) { return i >= 0 && i < g_city_map_count ? g_city_maps[i] : NULL; }

int city_ground_at(const CityMap *m, float x, float y) {
    if (!m || !(x >= 0) || !(y >= 0)) return CG_VOID;
    int tx = (int)(x / CITY_TILE), ty = (int)(y / CITY_TILE);
    if (tx >= CITY_TW || ty >= CITY_TH) return CG_VOID;
    return m->g[ty][tx];
}

int city_block_at(const CityMap *m, float x, float y) {
    if (!m || !(x >= 0) || !(y >= 0)) return -1;
    int tx = (int)(x / CITY_TILE), ty = (int)(y / CITY_TILE);
    for (int i = 0; i < m->nblocks; i++) {
        const CityBlock *b = &m->block[i];
        if (tx >= b->x && tx < b->x + b->w && ty >= b->y && ty < b->y + b->h) return i;
    }
    return -1;
}

/* the tiles x0..x1, y0..y1 hold blocked ground or a building */
static int tiles_blocked(const CityMap *m, int x0, int y0, int x1, int y1) {
    for (int ty = y0; ty <= y1; ty++)
        for (int tx = x0; tx <= x1; tx++)
            if (city_ground_blocked(m->g[ty][tx])) return 1;
    for (int i = 0; i < m->nblocks; i++) {
        const CityBlock *b = &m->block[i];
        if (x0 < b->x + b->w && x1 >= b->x && y0 < b->y + b->h && y1 >= b->y) return 1;
    }
    return 0;
}

int city_blocked(const CityMap *m, float x, float y, float r) {
    if (!m || !(x - r >= 0) || !(y - r >= 0)) return 1;
    int x0 = (int)((x - r) / CITY_TILE), x1 = (int)((x + r) / CITY_TILE);
    int y0 = (int)((y - r) / CITY_TILE), y1 = (int)((y + r) / CITY_TILE);
    if (x1 >= CITY_TW || y1 >= CITY_TH) return 1;
    return tiles_blocked(m, x0, y0, x1, y1);
}

/* one axis of a step: free, or up to the tile edge it runs into (st_move's slide_axis) */
static float slide_axis(const CityMap *m, float pos, float other, float d, float r, int is_x) {
    float n = pos + d;
    if (!(is_x ? city_blocked(m, n, other, r) : city_blocked(m, other, n, r))) return n;
    float c;
    if (d > 0) c = floorf((n + r) / CITY_TILE) * CITY_TILE - r - 0.01f;
    else       c = (floorf((n - r) / CITY_TILE) + 1) * CITY_TILE + r + 0.01f;
    if ((d > 0 && (c <= pos || c > n)) || (d < 0 && (c >= pos || c < n))) return pos;
    if (is_x ? city_blocked(m, c, other, r) : city_blocked(m, other, c, r)) return pos;
    return c;
}

void city_move(const CityMap *m, float *x, float *y, float dx, float dy, float r) {
    if (!m) return;
    float big = fabsf(dx) > fabsf(dy) ? fabsf(dx) : fabsf(dy);
    int n = (int)(big / 4.0f) + 1;             /* steps of at most 4 E: never through a tile */
    float sx = dx / (float)n, sy = dy / (float)n;
    for (int i = 0; i < n; i++) {
        if (sx != 0) *x = slide_axis(m, *x, *y, sx, r, 1);
        if (sy != 0) *y = slide_axis(m, *y, *x, sy, r, 0);
    }
}

int city_ent_find(const CityMap *m, const char *id) {
    if (!m || !id) return -1;
    for (int i = 0; i < m->nents; i++)
        if (m->ent[i].id && strcmp(m->ent[i].id, id) == 0) return i;
    return -1;
}

int city_ent_present(const CityEnt *e, int hour, int (*flag)(void *ctx, const char *name), void *ctx) {
    int from = e->hour_from, to = e->hour_to;
    if (from != to && !(from == 0 && to >= 24)) {
        int in = from < to ? hour >= from && hour < to : hour >= from || hour < to;   /* from > to wraps midnight */
        if (!in) return 0;
    }
    if (e->flag && e->flag[0]) {
        int neg = e->flag[0] == '!';
        int set = flag ? flag(ctx, e->flag + neg) != 0 : 0;
        if (set == neg) return 0;
    }
    return 1;
}

void city_spawn_point(const CityMap *m, float *x, float *y) {
    *x = *y = (float)(CITY_TW * CITY_TILE / 2);
    if (!m) return;
    for (int i = 0; i < m->nents; i++)
        if (m->ent[i].kind == CE_SPAWN) { *x = m->ent[i].x; *y = m->ent[i].y; return; }
    if (m->nents > 0) { *x = m->ent[0].x; *y = m->ent[0].y; }
}

int city_door_index(const CityMap *m, int ent) {
    if (!m || ent < 0 || ent >= m->nents || m->ent[ent].kind != CE_DOOR) return -1;
    int k = 0;
    for (int i = 0; i < ent; i++) k += m->ent[i].kind == CE_DOOR;
    return k;
}

void city_front_of(const CityMap *m, int ent, float dist, float r, float *x, float *y) {
    if (!m || ent < 0 || ent >= m->nents) { city_spawn_point(m, x, y); return; }
    const CityEnt *e = &m->ent[ent];
    static const float k_dx[8] = { 1, 0.7071068f, 0, -0.7071068f, -1, -0.7071068f, 0, 0.7071068f };
    float dx = k_dx[e->dir & 7], dy = k_dx[(e->dir + 6) & 7];      /* sin = cos 90 degrees earlier */
    for (float d = dist; d > 0; d -= 4) {
        float fx = (float)e->x + dx * d, fy = (float)e->y + dy * d;
        if (!city_blocked(m, fx, fy, r)) { *x = fx; *y = fy; return; }
    }
    *x = e->x; *y = e->y;
    if (!city_blocked(m, *x, *y, r)) return;
    for (float d = 4; d <= 32; d += 4)                         /* squeezed: the nearest free spot around it */
        for (int k = 0; k < 8; k++) {
            float fx = (float)e->x + k_dx[k] * d, fy = (float)e->y + k_dx[(k + 6) & 7] * d;
            if (!city_blocked(m, fx, fy, r)) { *x = fx; *y = fy; return; }
        }
}
