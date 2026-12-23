/* THROWAWAY STUB of src/stealth/stealth.h - only so the game integration (stealth_flow.c,
 * draw_stealth.c) builds and runs before the real simulation is merged. Drop this file (its own
 * "STUB:" commit) at the merge. A fixed map, trivial behaviour, no spec logic worth keeping. */
#include <math.h>
#include <string.h>
#include "stealth/stealth.h"

static void carve(StMap *m, int x0, int y0, int x1, int y1, uint8_t t) {
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++)
            if (x >= 0 && y >= 0 && x < ST_TW && y < ST_TH) m->t[y][x] = t;
}

void st_tile_center(int tx, int ty, float *x, float *y) {
    *x = (float)tx * ST_TILE + ST_TILE / 2;
    *y = (float)ty * ST_TILE + ST_TILE / 2;
}

int st_tile_of(float x, float y, int *tx, int *ty) {
    if (x < 0 || y < 0) return 0;
    *tx = (int)(x / ST_TILE);
    *ty = (int)(y / ST_TILE);
    return *tx < ST_TW && *ty < ST_TH;
}

void st_generate(StMap *m, uint32_t seed, int level) {
    memset(m, 0, sizeof(*m));
    memset(m->t, ST_WALL, sizeof(m->t));
    m->level = level;
    m->mission = (StMission)(seed % 3);
    carve(m, 2, 2, 45, 3, ST_FLOOR);     /* ring of corridors and a cross */
    carve(m, 2, 36, 45, 37, ST_FLOOR);
    carve(m, 2, 2, 3, 37, ST_FLOOR);
    carve(m, 44, 2, 45, 37, ST_FLOOR);
    carve(m, 22, 2, 23, 37, ST_FLOOR);
    carve(m, 2, 18, 45, 19, ST_FLOOR);
    carve(m, 7, 7, 14, 13, ST_FLOOR);    /* rooms */
    carve(m, 10, 4, 11, 6, ST_FLOOR);
    carve(m, 28, 7, 37, 13, ST_FLOOR);
    carve(m, 32, 14, 33, 17, ST_FLOOR);
    carve(m, 7, 24, 15, 31, ST_FLOOR | ST_DARK);
    carve(m, 10, 20, 11, 23, ST_FLOOR);
    carve(m, 30, 24, 40, 32, ST_FLOOR);
    carve(m, 34, 33, 35, 35, ST_FLOOR);
    if (level > 0) carve(m, 34, 33, 35, 33, ST_DOOR_LOCKED);
    carve(m, 44, 2, 45, 3, ST_EXIT);
    st_tile_center(3, 36, &m->start_x, &m->start_y);
    st_tile_center(44, 2, &m->exit_x, &m->exit_y);
    m->ng = 3 + level;
    static const int k_g[6][4] = { { 4, 18, 40, 18 }, { 22, 6, 22, 34 }, { 30, 10, 36, 10 },
                                   { 10, 28, 14, 28 }, { 44, 10, 44, 30 }, { 34, 28, 38, 26 } };
    for (int i = 0; i < m->ng; i++) {
        StGuardSpawn *g = &m->g[i];
        st_tile_center(k_g[i][0], k_g[i][1], &g->x, &g->y);
        g->kind = i == 2 ? 2 : 1;        /* AI_GUNSLINGER / AI_STREET_PUNK */
        g->nwp = 2;
        st_tile_center(k_g[i][0], k_g[i][1], &g->wx[0], &g->wy[0]);
        st_tile_center(k_g[i][2], k_g[i][3], &g->wx[1], &g->wy[1]);
    }
    m->ncam = 2;
    m->cam[0] = (StCamSpawn){ 24 * ST_TILE, 10 * ST_TILE, 0.0f };
    m->cam[1] = (StCamSpawn){ 30 * ST_TILE, 24 * ST_TILE + 1, 1.5707963f };
    m->nobj = 2;
    m->obj[0].kind = m->mission == MIS_RESCUE ? OBJ_HOSTAGE : m->mission == MIS_DATA ? OBJ_SERVER : OBJ_TERMINAL;
    st_tile_center(33, 10, &m->obj[0].x, &m->obj[0].y);
    m->obj[1].kind = OBJ_CACHE;
    st_tile_center(8, 26, &m->obj[1].x, &m->obj[1].y);
}

int st_blocked(const StMap *m, float x, float y) {
    int tx, ty;
    if (!st_tile_of(x, y, &tx, &ty)) return 1;
    int k = ST_KIND(m->t[ty][tx]);
    return k == ST_WALL || k == ST_DOOR_LOCKED;
}

static int body_blocked(const StMap *m, float x, float y, float r) {
    return st_blocked(m, x - r, y - r) || st_blocked(m, x + r, y - r) || st_blocked(m, x - r, y + r) || st_blocked(m, x + r, y + r);
}

void st_move(const StMap *m, float *x, float *y, float dx, float dy, float r) {
    if (!body_blocked(m, *x + dx, *y, r)) *x += dx;
    if (!body_blocked(m, *x, *y + dy, r)) *y += dy;
}

int st_los(const StMap *m, float x0, float y0, float x1, float y1) {
    float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
    int n = (int)(l / 4.0f) + 1;
    for (int i = 1; i < n; i++)
        if (st_blocked(m, x0 + dx * (float)i / (float)n, y0 + dy * (float)i / (float)n)) return 0;
    return 1;
}

int st_sees(const StMap *m, float cx, float cy, float face, float half, float range, float x, float y) {
    float dx = x - cx, dy = y - cy;
    if (dx * dx + dy * dy > range * range) return 0;
    float a = atan2f(dy, dx) - face;
    while (a > 3.14159265f) a -= 6.2831853f;
    while (a < -3.14159265f) a += 6.2831853f;
    return fabsf(a) <= half && st_los(m, cx, cy, x, y);
}

void st_start(Stealth *s, uint32_t seed, int level) {
    memset(s, 0, sizeof(*s));
    st_generate(&s->map, seed, level);
    for (int i = 0; i < ST_GUARDS_MAX; i++) s->g[i].actor = -1;
    for (int i = 0; i < ST_CAMS_MAX; i++) s->cam[i].actor = -1;
    for (int i = 0; i < s->map.ncam; i++) s->cam[i].face = s->map.cam[i].base;
    s->codes_need = 1;
    s->hx = s->map.obj[0].x; s->hy = s->map.obj[0].y;
}

void st_step(Stealth *s, const Combat *c, int player, float stick01, const StNoise *noise, Intent *out, StEvents *ev) {
    (void)stick01; (void)noise;
    memset(ev, 0, sizeof(*ev));
    s->frame++;
    const Actor *p = &c->a[player];
    int tx, ty;
    if (st_tile_of(p->x, p->y, &tx, &ty))
        for (int y = ty - 6; y <= ty + 6; y++)
            for (int x = tx - 6; x <= tx + 6; x++)
                if (x >= 0 && y >= 0 && x < ST_TW && y < ST_TH) s->map.t[y][x] |= ST_SEEN;
    for (int i = 0; i < s->map.ng; i++) {
        StGuard *g = &s->g[i];
        if (g->actor < 0) continue;
        const Actor *a = &c->a[g->actor];
        if (!a->alive) { g->st = GS_DOWN; continue; }
        if (st_sees(&s->map, a->x, a->y, g->face, 0.61f, 130, p->x, p->y)) {
            g->meter += 1.0f / 45;
            if (g->meter >= 1) { g->meter = 1; if (g->st != GS_ALERT) ev->flags |= STE_SPOTTED; g->st = GS_ALERT; s->seen_ever = 1; }
            else if (g->meter >= 0.35f && g->st == GS_PATROL) { g->st = GS_SUSPICIOUS; ev->flags |= STE_SUSPICIOUS; }
        } else if (g->st != GS_ALERT && g->meter > 0) {
            g->meter -= 1.0f / 240;
        }
        if (g->st == GS_ALERT) { g->face = atan2f(p->y - a->y, p->x - a->x); continue; }
        const StGuardSpawn *sp = &s->map.g[i];
        float dx = sp->wx[g->wp] - a->x, dy = sp->wy[g->wp] - a->y, l = sqrtf(dx * dx + dy * dy);
        if (l < 6) { g->wp = (g->wp + 1) % (sp->nwp > 0 ? sp->nwp : 1); l = 0; }
        Intent *in = &out[g->actor];
        memset(in, 0, sizeof(*in));
        if (l > 0) { in->mx = dx / l * 0.5f; in->my = dy / l * 0.5f; g->face = atan2f(dy, dx); }
    }
    for (int k = 0; k < s->map.ncam; k++) {
        StCam *cm = &s->cam[k];
        cm->phase++;
        if (cm->off > 0) cm->off--;
        cm->face = s->map.cam[k].base + 0.7f * sinf((float)cm->phase * 6.2831853f / 240.0f);
    }
    if (s->alarm > 0 && --s->alarm == 0) ev->flags |= STE_ALARM_END;
    int all = 1;
    for (int k = 0; k < s->map.nobj; k++) if (s->map.obj[k].kind != OBJ_CACHE && !s->obj[k].done) all = 0;
    if (all && !s->exit_open) { s->exit_open = 1; ev->flags |= STE_EXIT_OPEN; }
    float ex = p->x - s->map.exit_x, ey = p->y - s->map.exit_y;
    if (s->exit_open && ex * ex + ey * ey < 20 * 20 && s->phase == ST_PLAYING) { s->phase = ST_WON; ev->flags |= STE_WON; }
    if (s->hostage_free) { s->hx += (p->x - s->hx) * 0.05f; s->hy += (p->y - s->hy) * 0.05f; }
}

int st_interact(Stealth *s, float px, float py, int held, StEvents *ev) {
    for (int k = 0; k < s->map.nobj; k++) {
        float dx = s->map.obj[k].x - px, dy = s->map.obj[k].y - py;
        if (s->obj[k].done || dx * dx + dy * dy > 24 * 24) continue;
        if (!held) return -1;
        if (++s->obj[k].progress >= 60) {
            s->obj[k].done = 1;
            ev->flags |= STE_OBJ;
            ev->obj = k;
            if (s->map.obj[k].kind == OBJ_CACHE) s->credits += 40;
            if (s->map.obj[k].kind == OBJ_HOSTAGE) s->hostage_free = 1;
            if (s->map.obj[k].kind == OBJ_TERMINAL) s->codes++;
        }
        return k;
    }
    return -1;
}

int st_guard_of(const Stealth *s, int actor) {
    for (int i = 0; i < s->map.ng; i++) if (s->g[i].actor == actor && actor >= 0) return i;
    return -1;
}
int st_cam_of(const Stealth *s, int actor) {
    for (int i = 0; i < s->map.ncam; i++) if (s->cam[i].actor == actor && actor >= 0) return i;
    return -1;
}
int st_aggressive(const Stealth *s, int actor) {
    int i = st_guard_of(s, actor);
    return i < 0 || s->g[i].st == GS_ALERT;
}

int st_takedown_ok(const Stealth *s, const Combat *c, int player, int target) {
    int i = st_guard_of(s, target);
    if (i < 0 || s->g[i].st == GS_ALERT || s->g[i].st == GS_DOWN || !c->a[target].alive) return 0;
    float dx = c->a[player].x - c->a[target].x, dy = c->a[player].y - c->a[target].y;
    if (dx * dx + dy * dy > 28 * 28) return 0;
    float a = atan2f(dy, dx) - s->g[i].face;
    while (a > 3.14159265f) a -= 6.2831853f;
    while (a < -3.14159265f) a += 6.2831853f;
    return fabsf(a) > 110.0f * 3.14159265f / 180.0f;
}

void st_on_takedown(Stealth *s, int guard) { s->g[guard].st = GS_DOWN; s->takedowns++; }
void st_on_hit(Stealth *s, int actor) {
    int i = st_guard_of(s, actor);
    if (i >= 0 && s->g[i].st != GS_DOWN) { s->g[i].st = GS_ALERT; s->g[i].meter = 1; s->seen_ever = 1; }
}
void st_cam_hack(Stealth *s, int cam, int32_t frames) { if (cam >= 0 && cam < ST_CAMS_MAX) s->cam[cam].off = frames; }
StRating st_rating(const Stealth *s) { return s->alarm_ever ? RATE_LOUD : s->seen_ever || s->kills ? RATE_SILENT : RATE_GHOST; }
