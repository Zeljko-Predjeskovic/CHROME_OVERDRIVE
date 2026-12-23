/* Infiltration map (docs/STEALTH_SPEC.md S3-S7, S20): generation and geometry.
 *
 * The maze lives on cells of 3 tiles: 2 x 2 floor plus one wall row/column, so every corridor is
 * 2 tiles (32 E) wide. Cell (cx,cy) covers tiles 1+3cx..2+3cx, 1+3cy..2+3cy; an open edge turns
 * the 2 wall tiles between two cells into floor. Level 0..2 uses 9x8, 12x10, 15x13 cells.
 * Steps: a random spanning tree (depth-first), the locked door on one tree edge that cuts off
 * 15-40 % of the cells (level 1+), rooms (2x2 cells, walls and pillar removed) and extra loops,
 * each only inside one side of the door, then exit, objectives, dark patches, guards, cameras.
 * st_generate first asks the hand-drawn templates (src/gen/infil_gen.c, EDITOR_SPEC D11): with
 * ST_TPL_PCT % per floor it takes a fitting one instead; st_generate_maze is the maze alone.
 * Pure C, no allocations, float only. */
#include <math.h>
#include <string.h>
#include "stealth/stealth.h"
#include "combat/ai.h"
#include "gen/infil_gen.h"

#define CW_MAX 15
#define CH_MAX 13
#define NCELL  (CW_MAX * CH_MAX)
#define PI     3.14159265f
#define DEG    (PI / 180.0f)

/* ------------------------------------------------------------------ geometry */

static int tile_blocked(const StMap *m, int tx, int ty) {
    if (tx < 0 || ty < 0 || tx >= ST_TW || ty >= ST_TH) return 1;
    int k = ST_KIND(m->t[ty][tx]);
    return k == ST_WALL || k == ST_DOOR_LOCKED;
}

void st_tile_center(int tx, int ty, float *x, float *y) {
    *x = (float)tx * ST_TILE + ST_TILE * 0.5f;
    *y = (float)ty * ST_TILE + ST_TILE * 0.5f;
}

int st_tile_of(float x, float y, int *tx, int *ty) {
    if (!(x >= 0) || !(y >= 0)) { *tx = *ty = -1; return 0; }
    *tx = (int)(x / ST_TILE);
    *ty = (int)(y / ST_TILE);
    return *tx < ST_TW && *ty < ST_TH;
}

int st_blocked(const StMap *m, float x, float y) {
    int tx, ty;
    if (!st_tile_of(x, y, &tx, &ty)) return 1;
    return tile_blocked(m, tx, ty);
}

static int box_blocked(const StMap *m, float x, float y, float r) {
    if (x - r < 0 || y - r < 0) return 1;
    int x0 = (int)((x - r) / ST_TILE), x1 = (int)((x + r) / ST_TILE);
    int y0 = (int)((y - r) / ST_TILE), y1 = (int)((y + r) / ST_TILE);
    for (int ty = y0; ty <= y1; ty++)
        for (int tx = x0; tx <= x1; tx++)
            if (tile_blocked(m, tx, ty)) return 1;
    return 0;
}

/* one axis of a step: free, or up to the face of the tile it runs into */
static float slide_axis(const StMap *m, float pos, float other, float d, float r, int is_x) {
    float n = pos + d;
    if (!(is_x ? box_blocked(m, n, other, r) : box_blocked(m, other, n, r))) return n;
    float c;
    if (d > 0) c = floorf((n + r) / ST_TILE) * ST_TILE - r - 0.01f;
    else       c = (floorf((n - r) / ST_TILE) + 1) * ST_TILE + r + 0.01f;
    if ((d > 0 && (c <= pos || c > n)) || (d < 0 && (c >= pos || c < n))) return pos;
    if (is_x ? box_blocked(m, c, other, r) : box_blocked(m, other, c, r)) return pos;
    return c;
}

void st_move(const StMap *m, float *x, float *y, float dx, float dy, float r) {
    float big = fabsf(dx) > fabsf(dy) ? fabsf(dx) : fabsf(dy);
    int n = (int)(big / 4.0f) + 1;             /* steps of at most 4 E: never through a tile */
    float sx = dx / (float)n, sy = dy / (float)n;
    for (int i = 0; i < n; i++) {
        if (sx != 0) *x = slide_axis(m, *x, *y, sx, r, 1);
        if (sy != 0) *y = slide_axis(m, *y, *x, sy, r, 0);
    }
}

/* grid walk (Amanatides-Woo) over every tile the segment touches; check_end 0 = the last tile may
 * be blocked (fog: the wall face you look at is seen). A ray exactly through a corner needs both
 * side tiles free. */
static int walk(const StMap *m, float x0, float y0, float x1, float y1, int check_end) {
    int tx, ty, ex, ey;
    if (!st_tile_of(x0, y0, &tx, &ty)) return 0;
    if (!st_tile_of(x1, y1, &ex, &ey)) return 0;
    if (tx == ex && ty == ey) return !check_end || !tile_blocked(m, tx, ty);
    if (tile_blocked(m, tx, ty)) return 0;
    float dx = x1 - x0, dy = y1 - y0;
    int stx = dx > 0 ? 1 : -1, sty = dy > 0 ? 1 : -1;
    float tdx = dx != 0 ? ST_TILE / fabsf(dx) : 1e30f, tdy = dy != 0 ? ST_TILE / fabsf(dy) : 1e30f;
    float tmx = dx > 0 ? ((float)(tx + 1) * ST_TILE - x0) / dx : dx < 0 ? ((float)tx * ST_TILE - x0) / dx : 1e30f;
    float tmy = dy > 0 ? ((float)(ty + 1) * ST_TILE - y0) / dy : dy < 0 ? ((float)ty * ST_TILE - y0) / dy : 1e30f;
    int nx = ex > tx ? ex - tx : tx - ex, ny = ey > ty ? ey - ty : ty - ey;
    while (nx > 0 || ny > 0) {
        if (nx > 0 && ny > 0 && fabsf(tmx - tmy) < 1e-5f) {
            if (tile_blocked(m, tx + stx, ty) || tile_blocked(m, tx, ty + sty)) return 0;
            tx += stx; ty += sty; tmx += tdx; tmy += tdy; nx--; ny--;
        } else if (ny == 0 || (nx > 0 && tmx < tmy)) {
            tx += stx; tmx += tdx; nx--;
        } else {
            ty += sty; tmy += tdy; ny--;
        }
        if (nx == 0 && ny == 0 && !check_end) return 1;
        if (tile_blocked(m, tx, ty)) return 0;
    }
    return 1;
}

int st_los(const StMap *m, float x0, float y0, float x1, float y1) {
    return walk(m, x0, y0, x1, y1, 1);
}

int st_sees(const StMap *m, float cx, float cy, float face, float half, float range, float x, float y) {
    float dx = x - cx, dy = y - cy, d2 = dx * dx + dy * dy;
    if (d2 > range * range) return 0;
    if (d2 > 1e-6f) {
        float c = (dx * cosf(face) + dy * sinf(face)) / sqrtf(d2);
        if (c < cosf(half)) return 0;
    }
    return st_los(m, cx, cy, x, y);
}

void st_fog(StMap *m, float px, float py) {
    int cx, cy;
    if (!st_tile_of(px, py, &cx, &cy)) return;
    const int R = 8;                            /* 8 tiles = 128 E >= the 120 E view */
    for (int ty = cy - R; ty <= cy + R; ty++) {
        if (ty < 0 || ty >= ST_TH) continue;
        for (int tx = cx - R; tx <= cx + R; tx++) {
            if (tx < 0 || tx >= ST_TW) continue;
            uint8_t *t = &m->t[ty][tx];
            if (*t & ST_SEEN) continue;
            float x, y;
            st_tile_center(tx, ty, &x, &y);
            float dx = x - px, dy = y - py;
            if (dx * dx + dy * dy > 120.0f * 120.0f) continue;
            if (walk(m, px, py, x, y, 0)) *t |= ST_SEEN;
        }
    }
}

/* a body of radius ~6 can walk straight: the centre line and both edges see through */
static int clear(const StMap *m, float x0, float y0, float x1, float y1) {
    if (!st_los(m, x0, y0, x1, y1)) return 0;
    float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
    if (l < 1) return 1;
    float ox = -dy / l * 5.0f, oy = dx / l * 5.0f;
    return st_los(m, x0 + ox, y0 + oy, x1 + ox, y1 + oy) && st_los(m, x0 - ox, y0 - oy, x1 - ox, y1 - oy);
}

static uint16_t s_dist[ST_TW * ST_TH];
static uint16_t s_q[ST_TW * ST_TH];

int st_path_point(const StMap *m, float x, float y, float tx, float ty, float *px, float *py) {
    if (clear(m, x, y, tx, ty)) { *px = tx; *py = ty; return 1; }
    int sx, sy, gx, gy;
    if (!st_tile_of(x, y, &sx, &sy) || !st_tile_of(tx, ty, &gx, &gy)) return 0;
    if (tile_blocked(m, gx, gy)) return 0;
    memset(s_dist, 0xFF, sizeof(s_dist));
    int start = sy * ST_TW + sx, goal = gy * ST_TW + gx, h = 0, n = 0, found = start == goal;
    s_dist[goal] = 0; s_q[n++] = (uint16_t)goal;
    static const int d4[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    while (h < n && !found) {                   /* from the target back to us: stop when we are reached */
        int c = s_q[h++], cx = c % ST_TW, cy = c / ST_TW;
        for (int k = 0; k < 4; k++) {
            int nx = cx + d4[k][0], ny = cy + d4[k][1], ni = ny * ST_TW + nx;
            if (nx < 0 || ny < 0 || nx >= ST_TW || ny >= ST_TH || s_dist[ni] != 0xFFFF) continue;
            if (ni != start && tile_blocked(m, nx, ny)) continue;
            s_dist[ni] = (uint16_t)(s_dist[c] + 1);
            if (ni == start) { found = 1; break; }
            s_q[n++] = (uint16_t)ni;
        }
    }
    if (!found) return 0;
    /* walk down the distances; aim at the farthest tile still in clear sight (string pulling) */
    int cx = sx, cy = sy, have = 0;
    for (int step = 0; step < 24; step++) {
        int cur = cy * ST_TW + cx, nxt = -1;
        if (s_dist[cur] == 0) break;
        for (int k = 0; k < 4 && nxt < 0; k++) {
            int nx = cx + d4[k][0], ny = cy + d4[k][1];
            if (nx < 0 || ny < 0 || nx >= ST_TW || ny >= ST_TH) continue;
            if (s_dist[ny * ST_TW + nx] == s_dist[cur] - 1) nxt = ny * ST_TW + nx;
        }
        if (nxt < 0) break;
        cx = nxt % ST_TW; cy = nxt / ST_TW;
        float wx, wy;
        st_tile_center(cx, cy, &wx, &wy);
        if (s_dist[nxt] == 0) { wx = tx; wy = ty; }
        if (have && !clear(m, x, y, wx, wy)) break;
        *px = wx; *py = wy; have = 1;
    }
    return have;
}

int st_path_dir(const StMap *m, float x, float y, float tx, float ty, float *dx, float *dy) {
    float px, py;
    *dx = *dy = 0;
    if (!st_path_point(m, x, y, tx, ty, &px, &py)) return 0;
    float ux = px - x, uy = py - y, l = sqrtf(ux * ux + uy * uy);
    if (l < 0.5f) return 0;
    *dx = ux / l; *dy = uy / l;
    return 1;
}

/* ------------------------------------------------------------------ generation */

typedef struct {
    int cw, ch, n;
    uint8_t e[CH_MAX][CW_MAX], s[CH_MAX][CW_MAX];   /* edge to the east / south is open */
    uint8_t room[CH_MAX][CW_MAX];                    /* room id, 0 = corridor */
    uint8_t side[CH_MAX][CW_MAX];                    /* 1: reachable from the start with the door shut */
    uint8_t used[CH_MAX][CW_MAX];                    /* start, exit, objectives */
    int door_cx, door_cy, door_dir;                  /* door edge (dir 0 east, 1 south), -1 none */
    int16_t dist[CH_MAX][CW_MAX];                    /* cell steps from the start, door open */
    uint32_t r;
} Cells;

static Cells K;                                       /* generation scratch: no stack, no heap */
static int16_t s_cd[CH_MAX][CW_MAX];
static int16_t s_par[NCELL];
static int s_cq[NCELL], s_cand[NCELL * 4];

static uint32_t rnd(uint32_t *r) {
    uint32_t x = *r;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return *r = x;
}
static int rndn(uint32_t *r, int n) { return n > 0 ? (int)(rnd(r) % (uint32_t)n) : 0; }

static const int D4[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};   /* E S W N */

static int in_area(const Cells *k, int cx, int cy) { return cx >= 0 && cy >= 0 && cx < k->cw && cy < k->ch; }

static int is_door(const Cells *k, int cx, int cy, int d) {
    if (k->door_dir < 0) return 0;
    if (d == 0) return k->door_dir == 0 && k->door_cx == cx && k->door_cy == cy;
    if (d == 1) return k->door_dir == 1 && k->door_cx == cx && k->door_cy == cy;
    if (d == 2) return k->door_dir == 0 && k->door_cx == cx - 1 && k->door_cy == cy;
    return k->door_dir == 1 && k->door_cx == cx && k->door_cy == cy - 1;
}

static int edge_open(const Cells *k, int cx, int cy, int d) {
    int nx = cx + D4[d][0], ny = cy + D4[d][1];
    if (!in_area(k, nx, ny)) return 0;
    switch (d) {
    case 0: return k->e[cy][cx];
    case 1: return k->s[cy][cx];
    case 2: return k->e[cy][cx - 1];
    default: return k->s[cy - 1][cx];
    }
}

static void set_edge(Cells *k, int cx, int cy, int d, int v) {
    switch (d) {
    case 0: k->e[cy][cx] = (uint8_t)v; break;
    case 1: k->s[cy][cx] = (uint8_t)v; break;
    case 2: k->e[cy][cx - 1] = (uint8_t)v; break;
    default: k->s[cy - 1][cx] = (uint8_t)v; break;
    }
}

/* cell BFS from (sx,sy); door_shut: the door edge is closed. Fills s_cd / s_par, returns reached */
static int cell_bfs(const Cells *k, int sx, int sy, int door_shut) {
    for (int y = 0; y < CH_MAX; y++) for (int x = 0; x < CW_MAX; x++) s_cd[y][x] = -1;
    int h = 0, n = 0;
    s_cd[sy][sx] = 0; s_par[sy * CW_MAX + sx] = -1; s_cq[n++] = sy * CW_MAX + sx;
    while (h < n) {
        int c = s_cq[h++], cx = c % CW_MAX, cy = c / CW_MAX;
        for (int d = 0; d < 4; d++) {
            if (!edge_open(k, cx, cy, d) || (door_shut && is_door(k, cx, cy, d))) continue;
            int nx = cx + D4[d][0], ny = cy + D4[d][1];
            if (s_cd[ny][nx] >= 0) continue;
            s_cd[ny][nx] = (int16_t)(s_cd[cy][cx] + 1);
            s_par[ny * CW_MAX + nx] = (int16_t)c;
            s_cq[n++] = ny * CW_MAX + nx;
        }
    }
    return n;
}

static void carve_tree(Cells *k) {
    static uint8_t vis[CH_MAX][CW_MAX];
    static int stk[NCELL];
    memset(vis, 0, sizeof(vis));
    int n = 0;
    stk[n++] = 0; vis[0][0] = 1;
    while (n) {
        int c = stk[n - 1], cx = c % CW_MAX, cy = c / CW_MAX, opts[4], no = 0;
        for (int d = 0; d < 4; d++) {
            int nx = cx + D4[d][0], ny = cy + D4[d][1];
            if (in_area(k, nx, ny) && !vis[ny][nx]) opts[no++] = d;
        }
        if (!no) { n--; continue; }
        int d = opts[rndn(&k->r, no)], nx = cx + D4[d][0], ny = cy + D4[d][1];
        set_edge(k, cx, cy, d, 1);
        vis[ny][nx] = 1;
        stk[n++] = ny * CW_MAX + nx;
    }
}

/* S6: a tree edge whose far side holds 15-40 % of the cells */
static void choose_door(Cells *k) {
    int nc = 0, best = -1, bestd = 1 << 30;
    for (int cy = 0; cy < k->ch; cy++)
        for (int cx = 0; cx < k->cw; cx++)
            for (int d = 0; d < 2; d++) {
                if (!edge_open(k, cx, cy, d)) continue;
                k->door_cx = cx; k->door_cy = cy; k->door_dir = d;
                int b = k->n - cell_bfs(k, 0, 0, 1);
                if (b * 100 >= k->n * 15 && b * 100 <= k->n * 40) s_cand[nc++] = (cy * CW_MAX + cx) * 2 + d;
                int dd = b * 4 - k->n; if (dd < 0) dd = -dd;
                if (dd < bestd) { bestd = dd; best = (cy * CW_MAX + cx) * 2 + d; }
            }
    int pick = nc ? s_cand[rndn(&k->r, nc)] : best;
    k->door_dir = pick % 2; k->door_cx = (pick / 2) % CW_MAX; k->door_cy = (pick / 2) / CW_MAX;
}

static void add_rooms(Cells *k, int count) {
    int made = 0;
    for (int t = 0; t < 200 && made < count; t++) {
        int rx = rndn(&k->r, k->cw - 1), ry = rndn(&k->r, k->ch - 1);
        if (rx == 0 && ry == 0) continue;               /* never at the start */
        int side = k->side[ry][rx], ok = 1;
        for (int y = ry; y <= ry + 1; y++)
            for (int x = rx; x <= rx + 1; x++)
                if (k->room[y][x] || k->side[y][x] != side) ok = 0;
        /* the first room on a door level lies behind the door (the vault, the server room) */
        if (made == 0 && k->door_dir >= 0 && side != 0 && t < 150) ok = 0;
        if (!ok) continue;
        made++;
        for (int y = ry; y <= ry + 1; y++)
            for (int x = rx; x <= rx + 1; x++) k->room[y][x] = (uint8_t)made;
        k->e[ry][rx] = k->e[ry + 1][rx] = k->s[ry][rx] = k->s[ry][rx + 1] = 1;
    }
}

static void add_loops(Cells *k, int count) {
    int made = 0;
    for (int t = 0; t < 600 && made < count; t++) {
        int cx = rndn(&k->r, k->cw), cy = rndn(&k->r, k->ch), d = rndn(&k->r, 2);
        int nx = cx + D4[d][0], ny = cy + D4[d][1];
        if (!in_area(k, nx, ny) || edge_open(k, cx, cy, d)) continue;
        if (k->side[cy][cx] != k->side[ny][nx]) continue;   /* never around the door */
        set_edge(k, cx, cy, d, 1);
        made++;
    }
}

static void cell_center(int cx, int cy, float *x, float *y) {
    *x = (float)(2 + 3 * cx) * ST_TILE;
    *y = (float)(2 + 3 * cy) * ST_TILE;
}

static void to_tiles(StMap *m, const Cells *k) {
    memset(m->t, ST_WALL, sizeof(m->t));
    for (int cy = 0; cy < k->ch; cy++)
        for (int cx = 0; cx < k->cw; cx++) {
            int x = 1 + 3 * cx, y = 1 + 3 * cy;
            m->t[y][x] = m->t[y][x + 1] = m->t[y + 1][x] = m->t[y + 1][x + 1] = ST_FLOOR;
            uint8_t de = is_door(k, cx, cy, 0) ? ST_DOOR_LOCKED : ST_FLOOR;
            uint8_t ds = is_door(k, cx, cy, 1) ? ST_DOOR_LOCKED : ST_FLOOR;
            if (edge_open(k, cx, cy, 0)) m->t[y][x + 2] = m->t[y + 1][x + 2] = de;
            if (edge_open(k, cx, cy, 1)) m->t[y + 2][x] = m->t[y + 2][x + 1] = ds;
            if (k->room[cy][cx] && cx + 1 < k->cw && cy + 1 < k->ch && k->room[cy][cx + 1] == k->room[cy][cx] &&
                k->room[cy + 1][cx] == k->room[cy][cx] && k->room[cy + 1][cx + 1] == k->room[cy][cx])
                m->t[y + 2][x + 2] = ST_FLOOR;          /* the pillar inside a room */
        }
}

static int degree(const Cells *k, int cx, int cy) {
    int n = 0;
    for (int d = 0; d < 4; d++) n += edge_open(k, cx, cy, d);
    return n;
}

static float dist2(float ax, float ay, float bx, float by) { return (ax - bx) * (ax - bx) + (ay - by) * (ay - by); }

enum { F_ROOM = 1, F_BEHIND = 2, F_FRONT = 4, F_DEADEND = 8 };

static int cell_ok(const Cells *k, int cx, int cy, int flags, int mind) {
    if (k->used[cy][cx] || k->dist[cy][cx] < mind) return 0;
    if ((flags & F_ROOM) && !k->room[cy][cx]) return 0;
    if ((flags & F_BEHIND) && k->side[cy][cx]) return 0;
    if ((flags & F_FRONT) && !k->side[cy][cx]) return 0;
    if ((flags & F_DEADEND) && degree(k, cx, cy) != 1) return 0;
    return 1;
}

static int place_obj(StMap *m, Cells *k, StObjKind kind, int flags, int mind) {
    /* relax the wishes one by one until a cell is found (F_FRONT for the key is never dropped) */
    static const int relax[4] = {~0, ~F_DEADEND, ~(F_DEADEND | F_ROOM), ~(F_DEADEND | F_ROOM | F_BEHIND)};
    for (int lv = 0; lv < 4; lv++) {
        int f = flags & relax[lv], nc = 0;
        for (int md = mind; md >= 1 && !nc; md--)
            for (int cy = 0; cy < k->ch; cy++)
                for (int cx = 0; cx < k->cw; cx++)
                    if (cell_ok(k, cx, cy, f, md)) s_cand[nc++] = cy * CW_MAX + cx;
        for (int t = 0; t < 40 && nc; t++) {
            int c = s_cand[rndn(&k->r, nc)], cx = c % CW_MAX, cy = c / CW_MAX;
            int tx = 1 + 3 * cx + rndn(&k->r, 2), ty = 1 + 3 * cy + rndn(&k->r, 2);
            float x, y;
            st_tile_center(tx, ty, &x, &y);
            int ok = dist2(x, y, m->start_x, m->start_y) >= 64.0f * 64.0f && dist2(x, y, m->exit_x, m->exit_y) >= 32.0f * 32.0f;
            for (int i = 0; i < m->nobj; i++) {
                float dx = m->obj[i].x - x, dy = m->obj[i].y - y;
                if (dx * dx + dy * dy < 40.0f * 40.0f) ok = 0;
            }
            if (!ok) continue;
            k->used[cy][cx] = 1;
            m->obj[m->nobj].kind = kind; m->obj[m->nobj].x = x; m->obj[m->nobj].y = y;
            return m->nobj++;
        }
    }
    return -1;
}

static void add_dark(StMap *m, Cells *k, int count) {
    for (int t = 0, made = 0; t < 100 && made < count; t++) {
        int cx = rndn(&k->r, k->cw), cy = rndn(&k->r, k->ch);
        if (k->dist[cy][cx] < 3) continue;
        int d = rndn(&k->r, 4);
        if (!edge_open(k, cx, cy, d)) continue;
        int nx = cx + D4[d][0], ny = cy + D4[d][1];
        if (k->dist[ny][nx] < 3) continue;
        int x0 = 1 + 3 * (cx < nx ? cx : nx), y0 = 1 + 3 * (cy < ny ? cy : ny);
        int x1 = 2 + 3 * (cx > nx ? cx : nx), y1 = 2 + 3 * (cy > ny ? cy : ny);
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++)
                if (ST_KIND(m->t[y][x]) == ST_FLOOR) m->t[y][x] |= ST_DARK;
        made++;
    }
}


/* the start must stay safe: no point of a patrol within 140 E with sight of it */
static int route_sees_start(const StMap *m, const StGuardSpawn *g) {
    for (int w = 0; w < g->nwp; w++) {
        int v = (w + 1) % g->nwp;
        float ax = g->wx[w], ay = g->wy[w], bx = g->wx[v], by = g->wy[v];
        float L = sqrtf(dist2(ax, ay, bx, by));
        int n = (int)(L / 4) + 1;
        for (int j = 0; j <= n; j++) {
            float px = ax + (bx - ax) * (float)j / (float)n, py = ay + (by - ay) * (float)j / (float)n;
            if (dist2(px, py, m->start_x, m->start_y) <= 150.0f * 150.0f && st_los(m, px, py, m->start_x, m->start_y))
                return 1;
        }
    }
    return 0;
}

static int make_guard(StMap *m, Cells *k, StGuardSpawn *g, int relaxed) {
    int cx = rndn(&k->r, k->cw), cy = rndn(&k->r, k->ch);
    if (k->dist[cy][cx] < 4) return 0;
    float sx, sy;
    cell_center(cx, cy, &sx, &sy);
    if (dist2(sx, sy, m->start_x, m->start_y) < 130.0f * 130.0f) return 0;
    for (int i = 0; i < m->ng; i++) {
        float d = relaxed ? 40.0f : 90.0f;
        if (dist2(sx, sy, m->g[i].x, m->g[i].y) < d * d) return 0;
    }
    cell_bfs(k, cx, cy, 1);                     /* patrols never cross the locked door */
    int nc = 0;
    for (int y = 0; y < k->ch; y++)
        for (int x = 0; x < k->cw; x++)
            if (s_cd[y][x] >= 2 && s_cd[y][x] <= 6) s_cand[nc++] = y * CW_MAX + x;
    if (!nc) return 0;
    int tgt = s_cand[rndn(&k->r, nc)];
    /* the path, target back to the spawn; keep its corners */
    static int path[NCELL];
    int np = 0;
    for (int c = tgt; c >= 0; c = s_par[c]) path[np++] = c;
    float px[8], py[8];
    int n = 0;
    for (int i = np - 1; i >= 0; i--) {         /* spawn first */
        int keep = i == np - 1 || i == 0;
        if (!keep) {
            int a = path[i + 1], b = path[i], c = path[i - 1];
            keep = (b - a) != (c - b);
        }
        if (!keep) continue;
        if (n >= 5) return 0;                   /* ping-pong of 5 corners = 8 waypoints */
        cell_center(path[i] % CW_MAX, path[i] / CW_MAX, &px[n], &py[n]);
        n++;
    }
    memset(g, 0, sizeof(*g));
    g->nwp = 0;
    for (int i = 0; i < n; i++) { g->wx[g->nwp] = px[i]; g->wy[g->nwp++] = py[i]; }
    for (int i = n - 2; i >= 1; i--) { g->wx[g->nwp] = px[i]; g->wy[g->nwp++] = py[i]; }
    g->x = g->wx[0]; g->y = g->wy[0];
    for (int w = 0; w < g->nwp; w++)
        if (!st_los(m, g->wx[w], g->wy[w], g->wx[(w + 1) % g->nwp], g->wy[(w + 1) % g->nwp])) return 0;
    if (route_sees_start(m, g)) return 0;
    g->kind = rndn(&k->r, 3) == 0 ? AI_GUNSLINGER : AI_STREET_PUNK;
    return 1;
}

static int make_cam(StMap *m, Cells *k, StCamSpawn *c) {
    int cx = rndn(&k->r, k->cw), cy = rndn(&k->r, k->ch), d = rndn(&k->r, 4);
    if (k->dist[cy][cx] < 3) return 0;
    if (edge_open(k, cx, cy, (d + 2) % 4) || !edge_open(k, cx, cy, d)) return 0;   /* wall behind, view ahead */
    float x, y;
    cell_center(cx, cy, &x, &y);
    const float face = 2.0f;                    /* E in front of the wall face */
    if (d == 0) x = (float)(1 + 3 * cx) * ST_TILE + face;
    if (d == 2) x = (float)(3 + 3 * cx) * ST_TILE - face;
    if (d == 1) y = (float)(1 + 3 * cy) * ST_TILE + face;
    if (d == 3) y = (float)(3 + 3 * cy) * ST_TILE - face;
    float base = atan2f((float)D4[d][1], (float)D4[d][0]);
    if (dist2(x, y, m->start_x, m->start_y) < 100.0f * 100.0f) return 0;
    if (st_sees(m, x, y, base, 65 * DEG, 160, m->start_x, m->start_y)) return 0;
    for (int i = 0; i < m->ncam; i++)
        if (dist2(x, y, m->cam[i].x, m->cam[i].y) < 48.0f * 48.0f) return 0;
    c->x = x; c->y = y; c->base = base;
    return 1;
}

void st_generate_maze(StMap *m, uint32_t seed, int level) {
    static const int CWS[ST_LEVELS] = {9, 12, 15}, CHS[ST_LEVELS] = {8, 10, 13};
    static const int NG[ST_LEVELS] = {4, 6, 9}, NC[ST_LEVELS] = {2, 3, 5};
    static const int ROOMS[ST_LEVELS] = {2, 3, 4}, DARK[ST_LEVELS] = {3, 4, 6};
    if (level < 0) level = 0;
    if (level >= ST_LEVELS) level = ST_LEVELS - 1;
    memset(m, 0, sizeof(*m));
    memset(&K, 0, sizeof(K));
    Cells *k = &K;
    k->r = seed * 2654435761u ^ (uint32_t)(level + 1) * 0x85EBCA6Bu;
    if (!k->r) k->r = 0x1234567u;
    for (int i = 0; i < 4; i++) rnd(&k->r);
    k->cw = CWS[level]; k->ch = CHS[level]; k->n = k->cw * k->ch;
    k->door_dir = -1;
    m->level = level;
    m->mission = (StMission)rndn(&k->r, 3);

    carve_tree(k);
    if (level >= 1) choose_door(k);
    cell_bfs(k, 0, 0, 1);
    for (int y = 0; y < k->ch; y++)
        for (int x = 0; x < k->cw; x++) k->side[y][x] = s_cd[y][x] >= 0;
    add_rooms(k, ROOMS[level]);
    add_loops(k, k->n / 10 + 2);
    cell_bfs(k, 0, 0, 0);
    memcpy(k->dist, s_cd, sizeof(k->dist));
    to_tiles(m, k);

    cell_center(0, 0, &m->start_x, &m->start_y);
    k->used[0][0] = 1;
    /* exit: the cell farthest from the start (door open) */
    int ex = 0, ey = 0;
    for (int y = 0; y < k->ch; y++)
        for (int x = 0; x < k->cw; x++)
            if (k->dist[y][x] > k->dist[ey][ex]) { ex = x; ey = y; }
    k->used[ey][ex] = 1;
    {
        int tx = 1 + 3 * ex + rndn(&k->r, 2), ty = 1 + 3 * ey + rndn(&k->r, 2);
        m->t[ty][tx] = ST_EXIT;
        st_tile_center(tx, ty, &m->exit_x, &m->exit_y);
    }

    /* S4 objectives: the main one in a room behind the door when there is one */
    int door = k->door_dir >= 0;
    int main_f = F_ROOM | (door ? F_BEHIND : 0);
    switch (m->mission) {
    case MIS_CODES:
        for (int i = 0; i < 3; i++) place_obj(m, k, OBJ_TERMINAL, i == 0 ? F_DEADEND : 0, 3);
        place_obj(m, k, OBJ_VAULT, main_f, 3);
        break;
    case MIS_RESCUE: place_obj(m, k, OBJ_HOSTAGE, main_f, 4); break;
    default:         place_obj(m, k, OBJ_SERVER, main_f, 4); break;
    }
    place_obj(m, k, OBJ_CACHE, F_DEADEND, 3);                    /* S5 */
    if (door) place_obj(m, k, OBJ_KEYCARD, F_FRONT | F_DEADEND, 3);   /* S6: never behind its door */
    add_dark(m, k, DARK[level]);

    for (int i = 0, t = 0; i < NG[level] && t < 4000; t++)
        if (make_guard(m, k, &m->g[m->ng], t > 2000)) { m->ng++; i++; }
    for (int i = 0, t = 0; i < NC[level] && t < 4000; t++)
        if (make_cam(m, k, &m->cam[m->ncam])) { m->ncam++; i++; }
}

/* ------------------------------------------------------------------ hand-drawn floors (D11, D41-D46) */

static const StTpl *s_tpl = 0;
static int s_ntpl = -1;                       /* -1: not chosen yet, use the generated table */

void st_tpl_use(const StTpl *t, int n) { s_tpl = t; s_ntpl = t ? n : 0; }

const StTpl *st_tpl_table(int *n) {
    if (s_ntpl < 0) { s_tpl = st_tpl_gen; s_ntpl = st_tpl_gen ? st_tpl_gen_count : 0; }
    *n = s_ntpl;
    return s_tpl;
}

/* the maze's own first draw (st_generate_maze: seed mix, 4 warm-up steps, then the mission) */
StMission st_mission_of(uint32_t seed, int level) {
    if (level < 0) level = 0;
    if (level >= ST_LEVELS) level = ST_LEVELS - 1;
    uint32_t r = seed * 2654435761u ^ (uint32_t)(level + 1) * 0x85EBCA6Bu;
    if (!r) r = 0x1234567u;
    for (int i = 0; i < 4; i++) rnd(&r);
    return (StMission)rndn(&r, 3);
}

/* its own hash of the seed: the maze's random stream stays untouched */
static uint32_t tpl_hash(uint32_t seed, int level, uint32_t salt) {
    uint32_t x = seed ^ (uint32_t)(level + 1) * 0x9E3779B9u ^ salt;
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

int st_tpl_pick(uint32_t seed, int level, StMission mission) {
    int n;
    const StTpl *t = st_tpl_table(&n);
    if (!t || n <= 0 || level < 0 || level >= ST_LEVELS) return -1;
    if (tpl_hash(seed, level, 0x51A7E5u) % 100u >= (uint32_t)ST_TPL_PCT) return -1;
    uint32_t total = 0;
    for (int i = 0; i < n; i++)
        if ((t[i].levels >> level & 1) && (t[i].missions >> mission & 1)) total += t[i].weight;
    if (!total) return -1;
    uint32_t r = tpl_hash(seed, level, 0xC0FFEEu) % total;
    for (int i = 0; i < n; i++) {
        if (!((t[i].levels >> level & 1) && (t[i].missions >> mission & 1))) continue;
        if (r < t[i].weight) return i;
        r -= t[i].weight;
    }
    return -1;
}

static int obj_for(StObjKind k, StMission mission) {
    switch (k) {
    case OBJ_TERMINAL: case OBJ_VAULT: return mission == MIS_CODES;
    case OBJ_HOSTAGE: return mission == MIS_RESCUE;
    case OBJ_SERVER:  return mission == MIS_DATA;
    default:          return 1;               /* keycard and cache on every floor */
    }
}

void st_tpl_fill(StMap *m, const StTpl *t, int level, StMission mission) {
    memset(m, 0, sizeof(*m));
    m->level = level;
    m->mission = mission;
    for (int y = 0; y < ST_TH; y++)
        for (int x = 0; x < ST_TW; x++) {
            char c = t->rows[y] ? t->rows[y][x] : '#';
            m->t[y][x] = c == '.' ? ST_FLOOR : c == ',' ? (uint8_t)(ST_FLOOR | ST_DARK) :
                         c == 'D' ? ST_DOOR_LOCKED : c == 'E' ? ST_EXIT : ST_WALL;
        }
    m->start_x = t->start_x; m->start_y = t->start_y;
    m->exit_x = t->exit_x; m->exit_y = t->exit_y;
    m->ng = t->ng < ST_GUARDS_MAX ? t->ng : ST_GUARDS_MAX;
    memcpy(m->g, t->g, sizeof(m->g[0]) * (size_t)m->ng);
    m->ncam = t->ncam < ST_CAMS_MAX ? t->ncam : ST_CAMS_MAX;
    memcpy(m->cam, t->cam, sizeof(m->cam[0]) * (size_t)m->ncam);
    for (int i = 0; i < t->nobj && i < ST_OBJ_MAX; i++)
        if (obj_for(t->obj[i].kind, mission)) m->obj[m->nobj++] = t->obj[i];
}

void st_generate(StMap *m, uint32_t seed, int level) {
    if (level < 0) level = 0;
    if (level >= ST_LEVELS) level = ST_LEVELS - 1;
    StMission mission = st_mission_of(seed, level);
    int p = st_tpl_pick(seed, level, mission);
    int n;
    const StTpl *t = st_tpl_table(&n);
    if (p >= 0) st_tpl_fill(m, &t[p], level, mission);
    else st_generate_maze(m, seed, level);
}
