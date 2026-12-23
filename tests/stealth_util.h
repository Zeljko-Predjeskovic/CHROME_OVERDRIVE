/* Shared helpers of the Infiltration tests (test_stealth*.c): hand-made maps, tile BFS and a tiny
 * stand-in for the game (actors walk their Intents with st_move, no combat_step). */
#ifndef STEALTH_UTIL_H
#define STEALTH_UTIL_H
#include <math.h>
#include <string.h>
#include "stealth/stealth.h"
#include "combat/ai.h"

#define SU_DEG (3.14159265f / 180.0f)

/* walls around, floor inside, nothing on it; start top left, exit bottom right */
static inline void su_open_map(StMap *m) {
    memset(m, 0, sizeof(*m));
    for (int y = 0; y < ST_TH; y++)
        for (int x = 0; x < ST_TW; x++)
            m->t[y][x] = (x == 0 || y == 0 || x == ST_TW - 1 || y == ST_TH - 1) ? ST_WALL : ST_FLOOR;
    m->start_x = 40; m->start_y = 40;
    st_tile_center(44, 36, &m->exit_x, &m->exit_y);
    m->t[36][44] = ST_EXIT;
    m->mission = MIS_DATA;
}

static inline void su_wall_rect(StMap *m, int x0, int y0, int x1, int y1, int kind) {
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) m->t[y][x] = (uint8_t)((m->t[y][x] & ~15) | kind);
}

static inline int su_passable(uint8_t t, int door_open) {
    int k = ST_KIND(t);
    return k == ST_FLOOR || k == ST_EXIT || (door_open && k == ST_DOOR_LOCKED);
}

/* tile distances from (sx,sy), 0xFFFF = unreachable */
static inline void su_bfs(const StMap *m, int sx, int sy, int door_open, uint16_t *dist) {
    static uint16_t q[ST_TW * ST_TH];
    for (int i = 0; i < ST_TW * ST_TH; i++) dist[i] = 0xFFFF;
    int h = 0, n = 0;
    dist[sy * ST_TW + sx] = 0; q[n++] = (uint16_t)(sy * ST_TW + sx);
    while (h < n) {
        int c = q[h++], cx = c % ST_TW, cy = c / ST_TW;
        static const int d4[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (int k = 0; k < 4; k++) {
            int x = cx + d4[k][0], y = cy + d4[k][1];
            if (x < 0 || y < 0 || x >= ST_TW || y >= ST_TH) continue;
            if (!su_passable(m->t[y][x], door_open) || dist[y * ST_TW + x] != 0xFFFF) continue;
            dist[y * ST_TW + x] = (uint16_t)(dist[c] + 1);
            q[n++] = (uint16_t)(y * ST_TW + x);
        }
    }
}

static inline uint16_t su_dist_at(const uint16_t *dist, float x, float y) {
    int tx, ty;
    if (!st_tile_of(x, y, &tx, &ty)) return 0xFFFF;
    return dist[ty * ST_TW + tx];
}

/* ---- the game stand-in */
typedef struct {
    Stealth s;
    Combat c;
    Intent in[CB_MAX_ACTORS];
    int player;
    StEvents ev;
    unsigned all;          /* every STE flag since the last su_clear */
} Sim;

/* combat actors for the player, every guard (at its spawn) and every camera; then st_begin */
static inline void su_setup(Sim *S, uint32_t seed) {
    st_begin(&S->s, seed);
    combat_init(&S->c);
    S->player = combat_add(&S->c, &g_katana, 0, 100, 100, S->s.map.start_x, S->s.map.start_y);
    S->c.a[S->player].is_player = 1;
    for (int i = 0; i < S->s.map.ng; i++)
        S->s.g[i].actor = combat_add(&S->c, &g_punk_knife, 1, 40, 40, S->s.map.g[i].x, S->s.map.g[i].y);
    for (int i = 0; i < S->s.map.ncam; i++) {
        S->s.cam[i].actor = combat_add(&S->c, &g_punk_knife, 1, 10, 10, S->s.map.cam[i].x, S->s.map.cam[i].y);
        S->c.a[S->s.cam[i].actor].machine = 1;
    }
    S->all = 0;
}

static inline void su_place(Sim *S, float x, float y) {
    S->c.a[S->player].x = x; S->c.a[S->player].y = y;
}

/* one frame: st_step on blank intents (the AI's would be here), then every non-player actor walks */
static inline void su_frame(Sim *S, float stick, const StNoise *noise) {
    memset(S->in, 0, sizeof(S->in));
    st_step(&S->s, &S->c, S->player, stick, noise, S->in, &S->ev);
    S->all |= S->ev.flags;
    for (int i = 0; i < S->c.n; i++) {
        Actor *a = &S->c.a[i];
        if (i == S->player || !a->alive) continue;
        float mx = S->in[i].mx, my = S->in[i].my;
        if (mx == 0 && my == 0) continue;
        st_move(&S->s.map, &a->x, &a->y, mx * 1.8f, my * 1.8f, 6.0f);
        float l = sqrtf(mx * mx + my * my);
        a->face_x = mx / l; a->face_y = my / l;
    }
}

static inline void su_frames(Sim *S, int n, float stick) {
    for (int i = 0; i < n; i++) su_frame(S, stick, 0);
}

static inline float su_d(float x0, float y0, float x1, float y1) {
    return sqrtf((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0));
}

/* a hand-made floor: open map, guards at (x,y) standing (one waypoint) facing `face` */
static inline void su_guard(StMap *m, float x, float y) {
    StGuardSpawn *g = &m->g[m->ng++];
    memset(g, 0, sizeof(*g));
    g->x = x; g->y = y; g->kind = AI_STREET_PUNK;
    g->nwp = 1; g->wx[0] = x; g->wy[0] = y;
}

static inline void su_cam(StMap *m, float x, float y, float base) {
    StCamSpawn *c = &m->cam[m->ncam++];
    c->x = x; c->y = y; c->base = base;
}

static inline int su_obj(StMap *m, StObjKind k, float x, float y) {
    m->obj[m->nobj].kind = k; m->obj[m->nobj].x = x; m->obj[m->nobj].y = y;
    return m->nobj++;
}

#endif
