/* The city picture's pure helpers (city_view.h, CITY_SPEC C33-C37). No PSP calls, no doubles. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "core/pak.h"
#include "game/anim.h"
#include "game/city_view.h"

/* ------------------------------------------------------------------ camera */

void cv_camera(CvCam *c, float cx, float cy, float zoom, float yaw_deg, float pitch_deg) {
    float ya = yaw_deg * 3.14159265f / 180.0f, pa = pitch_deg * 3.14159265f / 180.0f;
    float cyw = cosf(ya), syw = sinf(ya), cp = cosf(pa), sp = sinf(pa);
    /* gfx_camera's rows: eye = M * (x, h, y, 1) */
    float m[3][3] = {
        { zoom * cyw,       0,         -zoom * syw },
        { -zoom * sp * syw, zoom * cp, -zoom * sp * cyw },
        { cp * syw,         sp,        cp * cyw },
    };
    c->zoom = zoom;
    for (int r = 0; r < 3; r++) {
        c->m[r][0] = m[r][0]; c->m[r][1] = m[r][1]; c->m[r][2] = m[r][2];
        c->m[r][3] = -(m[r][0] * cx + m[r][2] * cy);
    }
}

void cv_project(const CvCam *c, float x, float y, float h, float *sx, float *sy) {
    float ex = c->m[0][0] * x + c->m[0][1] * h + c->m[0][2] * y + c->m[0][3];
    float ey = c->m[1][0] * x + c->m[1][1] * h + c->m[1][2] * y + c->m[1][3];
    *sx = CV_SCR_W / 2 + ex;
    *sy = CV_SCR_H / 2 - ey;
}

float cv_depth(const CvCam *c, float x, float y, float h) {
    return c->m[2][0] * x + c->m[2][1] * h + c->m[2][2] * y + c->m[2][3];
}

void cv_screen_dir(const CvCam *c, float fx, float fy, float *sx, float *sy) {
    *sx = c->m[0][0] * fx + c->m[0][2] * fy;
    *sy = -(c->m[1][0] * fx + c->m[1][2] * fy);
}

/* ------------------------------------------------------------------ culling */

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

void cv_tile_window(const CvCam *c, int *tx0, int *ty0, int *tx1, int *ty1) {
    /* the ground points under the four screen corners; the window is their bounding box plus a tile */
    float a = c->m[0][0], b = c->m[0][2], d = c->m[1][0], e = c->m[1][2];
    float det = a * e - b * d;
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    if (det == 0) { *tx0 = *ty0 = 0; *tx1 = CITY_TW - 1; *ty1 = CITY_TH - 1; return; }
    for (int k = 0; k < 4; k++) {
        float sx = (k & 1) ? CV_SCR_W : 0, sy = (k & 2) ? CV_SCR_H : 0;
        float ex = sx - CV_SCR_W / 2 - c->m[0][3], ey = CV_SCR_H / 2 - sy - c->m[1][3];
        float x = (ex * e - b * ey) / det, y = (a * ey - d * ex) / det;
        if (x < x0) x0 = x;
        if (x > x1) x1 = x;
        if (y < y0) y0 = y;
        if (y > y1) y1 = y;
    }
    *tx0 = clampi((int)floorf(x0 / CITY_TILE) - 1, 0, CITY_TW - 1);
    *ty0 = clampi((int)floorf(y0 / CITY_TILE) - 1, 0, CITY_TH - 1);
    *tx1 = clampi((int)floorf(x1 / CITY_TILE) + 1, 0, CITY_TW - 1);
    *ty1 = clampi((int)floorf(y1 / CITY_TILE) + 1, 0, CITY_TH - 1);
}

int cv_tile_visible(const CvCam *c, int tx, int ty) {
    float sx, sy, half = CITY_TILE * 0.5f;
    cv_project(c, ((float)tx + 0.5f) * CITY_TILE, ((float)ty + 0.5f) * CITY_TILE, 0, &sx, &sy);
    float mx = (fabsf(c->m[0][0]) + fabsf(c->m[0][2])) * half, my = (fabsf(c->m[1][0]) + fabsf(c->m[1][2])) * half;
    return sx > -mx && sx < CV_SCR_W + mx && sy > -my && sy < CV_SCR_H + my;
}

int cv_box_screen(const CvCam *c, float x0, float y0, float x1, float y1, float h, float out[4]) {
    out[0] = out[1] = 1e9f;
    out[2] = out[3] = -1e9f;
    for (int k = 0; k < 8; k++) {
        float sx, sy;
        cv_project(c, (k & 1) ? x1 : x0, (k & 2) ? y1 : y0, (k & 4) ? h : 0, &sx, &sy);
        if (sx < out[0]) out[0] = sx;
        if (sy < out[1]) out[1] = sy;
        if (sx > out[2]) out[2] = sx;
        if (sy > out[3]) out[3] = sy;
    }
    return out[2] > 0 && out[0] < CV_SCR_W && out[3] > 0 && out[1] < CV_SCR_H;
}

/* ------------------------------------------------------------------ ground */

static const char *const k_ground_tex[CV_TEX_COUNT] = {
    "tex_city_road", "tex_city_road_line", "tex_city_sidewalk", "tex_city_crosswalk",
    "tex_city_plaza", "tex_city_alley", "tex_city_park", "tex_city_water",
};

const char *cv_ground_tex_name(int t) { return t >= 0 && t < CV_TEX_COUNT ? k_ground_tex[t] : NULL; }

static int gat(const CityMap *m, int x, int y) {
    return x < 0 || y < 0 || x >= CITY_TW || y >= CITY_TH ? -1 : m->g[y][x];
}
/* the road goes on there: road, crosswalk, or off the map */
static int road_on(int g) { return g == CG_ROAD || g == CG_CROSSWALK || g < 0; }

int cv_ground_variant(const CityMap *m, int tx, int ty, int *rot) {
    static const int8_t side[4][2] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };   /* rot 0..3: -y, +x, +y, -x */
    *rot = 0;
    if (!m) return CV_TEX_NONE;
    int g = gat(m, tx, ty);
    switch (g) {
    case CG_ROAD:
        for (int r = 0; r < 4; r++) {
            int dx = side[r][0], dy = side[r][1], px = dy < 0 ? -dy : dy, py = dx < 0 ? -dx : dx;
            if (gat(m, tx + dx, ty + dy) == CG_SIDEWALK && road_on(gat(m, tx + px, ty + py)) && road_on(gat(m, tx - px, ty - py))) {
                *rot = r;
                return CV_TEX_ROAD_LINE;
            }
        }
        return CV_TEX_ROAD;
    case CG_CROSSWALK: {
        int ax = (gat(m, tx - 1, ty) == CG_ROAD) + (gat(m, tx + 1, ty) == CG_ROAD);
        int ay = (gat(m, tx, ty - 1) == CG_ROAD) + (gat(m, tx, ty + 1) == CG_ROAD);
        *rot = ax > ay ? 1 : 0;
        return CV_TEX_CROSSWALK;
    }
    case CG_SIDEWALK: return CV_TEX_SIDEWALK;
    case CG_PLAZA: return CV_TEX_PLAZA;
    case CG_ALLEY: return CV_TEX_ALLEY;
    case CG_PARK: return CV_TEX_PARK;
    case CG_WATER: return CV_TEX_WATER;
    default: return CV_TEX_NONE;
    }
}

void cv_rot_uv(int rot, int k, int *u, int *v) {
    static const uint8_t base[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };
    int i = (k - rot) & 3;
    *u = base[i][0];
    *v = base[i][1];
}

/* ------------------------------------------------------------------ day and night */

typedef struct { int16_t minute; uint8_t r, g, b; } TintKey;
static const TintKey k_tint[] = {
    { 0, 96, 110, 190 },      /* deep blue night */
    { 270, 96, 110, 190 },
    { 360, 220, 165, 150 },   /* dawn */
    { 450, 255, 250, 240 },   /* warm day */
    { 990, 255, 250, 240 },
    { 1110, 255, 165, 105 },  /* orange dusk */
    { 1200, 120, 116, 196 },  /* night falls at 20:00 */
    { 1440, 96, 110, 190 },
};

uint32_t cv_tint(int minute) {
    int m = ((minute % 1440) + 1440) % 1440;
    int k = 0;
    while (k + 2 < (int)(sizeof(k_tint) / sizeof(k_tint[0])) && m >= k_tint[k + 1].minute) k++;
    const TintKey *a = &k_tint[k], *b = &k_tint[k + 1];
    float t = (float)(m - a->minute) / (float)(b->minute - a->minute);
    int r = (int)((float)a->r + ((float)b->r - (float)a->r) * t + 0.5f);
    int g = (int)((float)a->g + ((float)b->g - (float)a->g) * t + 0.5f);
    int bl = (int)((float)a->b + ((float)b->b - (float)a->b) * t + 0.5f);
    return (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)bl << 16) | 0xFF000000u;
}

int cv_lights_on(int minute) {
    int h = (((minute % 1440) + 1440) % 1440) / 60;
    return h >= 20 || h < 6;
}

void cv_clock(int minute, char out[6]) {
    int m = ((minute % 1440) + 1440) % 1440;
    snprintf(out, 6, "%02d:%02d", m / 60, m % 60);
}

/* ------------------------------------------------------------------ order */

void cv_item_block(const CvCam *c, float x0, float y0, float x1, float y1, float h, int page, CvItem *it) {
    float bb[4];
    cv_box_screen(c, x0, y0, x1, y1, h, bb);
    it->x0 = x0; it->y0 = y0; it->x1 = x1; it->y1 = y1;
    it->sx0 = bb[0]; it->sy0 = bb[1]; it->sx1 = bb[2]; it->sy1 = bb[3];
    it->key = cv_depth(c, (x0 + x1) * 0.5f, (y0 + y1) * 0.5f, 0);
    it->page = page;
}

void cv_item_sprite(const CvCam *c, float x, float y, float h, float px, float py, float w, float hh, int page, CvItem *it) {
    float sx, sy;
    cv_project(c, x, y, h, &sx, &sy);
    it->x0 = it->x1 = x;
    it->y0 = it->y1 = y;
    it->sx0 = sx + px; it->sy0 = sy + py; it->sx1 = sx + px + w; it->sy1 = sy + py + hh;
    it->key = cv_depth(c, x, y, 0);
    it->page = page;
}

int cv_in_front(const CvItem *a, const CvItem *b) {
    int fa = a->x0 >= b->x1 || a->y0 >= b->y1;   /* a beyond one of b's near faces */
    int fb = b->x0 >= a->x1 || b->y0 >= a->y1;
    if (fa && !fb) return 1;
    if (fb && !fa) return -1;
    if (a->key != b->key) return a->key > b->key ? 1 : -1;
    return 0;
}

static int overlap(const CvItem *a, const CvItem *b) {
    return a->sx0 < b->sx1 && b->sx0 < a->sx1 && a->sy0 < b->sy1 && b->sy0 < a->sy1;
}

#define CV_WORDS ((CV_ITEMS_MAX + 31) / 32)
static uint32_t s_after[CV_ITEMS_MAX][CV_WORDS];   /* bit j of row i: j is drawn after i */

int cv_order(const CvItem *it, int n, int *out) {
    int indeg[CV_ITEMS_MAX];
    uint8_t done[CV_ITEMS_MAX];
    if (n > CV_ITEMS_MAX) n = CV_ITEMS_MAX;
    for (int i = 0; i < n; i++) { indeg[i] = 0; done[i] = 0; memset(s_after[i], 0, sizeof(s_after[i])); }
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++) {
            if (!overlap(&it[i], &it[j])) continue;
            int r = cv_in_front(&it[i], &it[j]);
            if (r == 0) r = -1;                              /* no rule: the later index on top */
            if (r > 0) { s_after[j][i >> 5] |= 1u << (i & 31); indeg[i]++; }
            else { s_after[i][j >> 5] |= 1u << (j & 31); indeg[j]++; }
        }
    int cur = -0x7fff, changes = 0;
    for (int step = 0; step < n; step++) {
        int pick = -1, same = 0;
        for (int k = 0; k < n; k++) {   /* ready: everything behind it is drawn; the bound page first, then the back-most */
            if (done[k] || indeg[k] > 0) continue;
            int s = it[k].page == cur;
            if (pick < 0 || s > same || (s == same && it[k].key < it[pick].key)) { pick = k; same = s; }
        }
        if (pick < 0)                   /* a cycle: break it at the back-most, least blocked item */
            for (int k = 0; k < n; k++) {
                if (done[k]) continue;
                if (pick < 0 || indeg[k] < indeg[pick] || (indeg[k] == indeg[pick] && it[k].key < it[pick].key)) pick = k;
            }
        done[pick] = 1;
        out[step] = pick;
        for (int j = 0; j < n; j++)
            if (!done[j] && (s_after[pick][j >> 5] & (1u << (j & 31)))) indeg[j]--;
        if (it[pick].page != cur) {
            if (step > 0) changes++;
            cur = it[pick].page;
        }
    }
    return changes;
}

/* ------------------------------------------------------------------ see-through */

int cv_covers(const CvCam *c, const CityBlock *b, float px, float py, float ph) {
    if (!b) return 0;
    float x0 = (float)b->x * CITY_TILE, y0 = (float)b->y * CITY_TILE;
    float x1 = x0 + (float)b->w * CITY_TILE, y1 = y0 + (float)b->h * CITY_TILE, h = (float)b->height;
    int front = x0 >= px || y0 >= py, behind = px >= x1 || py >= y1;
    if (!front || behind) return 0;
    /* the outline seen from the +x +y side: near ground corners, then the far roof corners */
    float pt[6][3] = { { x0, y1, 0 }, { x1, y1, 0 }, { x1, y0, 0 }, { x1, y0, h }, { x0, y0, h }, { x0, y1, h } };
    float sx[6], sy[6], qx, qy;
    for (int k = 0; k < 6; k++) cv_project(c, pt[k][0], pt[k][1], pt[k][2], &sx[k], &sy[k]);
    cv_project(c, px, py, ph, &qx, &qy);
    int pos = 0, neg = 0;
    for (int k = 0; k < 6; k++) {
        int l = (k + 1) % 6;
        float cr = (sx[l] - sx[k]) * (qy - sy[k]) - (sy[l] - sy[k]) * (qx - sx[k]);
        pos += cr > 0;
        neg += cr < 0;
    }
    return !(pos && neg);
}

int cv_see_through(const CvCam *c, const CityBlock *b, float px, float py) {
    if (!b) return 0;
    float sx, sy;
    cv_project(c, px, py, 14, &sx, &sy);
    if (fabsf(sx - CV_SCR_W / 2) > CV_SEE_CX || fabsf(sy - CV_SCR_H / 2) > CV_SEE_CY) return 0;
    return cv_covers(c, b, px, py, 14) || cv_covers(c, b, px, py, 30);   /* the body's middle or its head */
}

/* ------------------------------------------------------------------ HUD */

int cv_edge_arrow(float sx, float sy, float margin, float *ax, float *ay, float *dx, float *dy) {
    if (sx >= 0 && sx <= CV_SCR_W && sy >= 0 && sy <= CV_SCR_H) return 0;
    float vx = sx - CV_SCR_W / 2, vy = sy - CV_SCR_H / 2;
    float l = sqrtf(vx * vx + vy * vy);
    float hw = CV_SCR_W / 2 - margin, hh = CV_SCR_H / 2 - margin;
    float t = 1e9f;
    if (vx != 0) t = hw / fabsf(vx);
    if (vy != 0 && hh / fabsf(vy) < t) t = hh / fabsf(vy);
    *ax = CV_SCR_W / 2 + vx * t;
    *ay = CV_SCR_H / 2 + vy * t;
    *dx = vx / l;
    *dy = vy / l;
    return 1;
}

/* ------------------------------------------------------------------ names */

int cv_life_ref(const CvCam *c, const LifeSprite *s, CvRef *out) {
    memset(out, 0, sizeof(*out));
    if (!s->sprite || !s->sprite[0]) return 0;
    if (!s->car && !s->moving) {
        snprintf(out->name, sizeof(out->name), "%s_idle", s->sprite);
        out->dir = PAK_DIR_S;
        return 1;
    }
    float sx, sy;
    int mirror;
    cv_screen_dir(c, cosf(s->face), sinf(s->face), &sx, &sy);
    out->dir = anim_dir(sx, sy, &mirror);
    out->mirror = mirror && out->dir != PAK_DIR_S && out->dir != PAK_DIR_N;
    if (s->car) snprintf(out->name, sizeof(out->name), "%s", s->sprite);
    else snprintf(out->name, sizeof(out->name), "%s_walk", s->sprite);
    return 1;
}

int cv_split_dir(const char *name, char *base, int n) {
    static const char *const k_suffix[PAK_DIRS] = { "", "s", "se", "e", "ne", "n" };
    if (n <= 0) return PAK_DIR_NONE;
    base[0] = 0;
    if (!name) return PAK_DIR_NONE;
    snprintf(base, (size_t)n, "%s", name);
    const char *u = strrchr(name, '_');
    if (!u || u == name) return PAK_DIR_NONE;
    for (int d = PAK_DIR_S; d < PAK_DIRS; d++)
        if (strcmp(u + 1, k_suffix[d]) == 0) {
            int len = (int)(u - name);
            if (len >= n) len = n - 1;
            memcpy(base, name, (size_t)len);
            base[len] = 0;
            return d;
        }
    return PAK_DIR_NONE;
}
