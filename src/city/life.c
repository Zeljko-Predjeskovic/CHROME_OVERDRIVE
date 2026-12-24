/* City life (CITY_SPEC C35, C36, C30 RAM refill): pedestrians and cars on the map's lanes.
 *
 * Movers live on a lane as (segment, distance along it). Pedestrians walk `walk` lanes (loop or
 * ping-pong) at 0.45-0.80 E per frame with short pauses at the points and step aside around the
 * player; cars drive `drive` lanes one way at 2.0-2.8 E per frame, keep LIFE_CAR_GAP to the car
 * ahead and stop when the player stands on the road ahead of them. New movers appear on a lane
 * just outside the view (LIFE_SPAWN_R..LIFE_NEAR_R), so nobody pops up on screen; they vanish
 * beyond LIFE_FAR_R, or, when the hour wants fewer of them, as soon as they are out of view.
 * Far movers (beyond LIFE_NEAR_R) only step every LIFE_FAR_EVERY-th frame. Everything comes from
 * the seed and the frames: no allocation, no clock, no libc rand. Pure C, unit-tested. */
#include <math.h>
#include <string.h>
#include "city/life.h"
#include "city/life_int.h"
#include "audio/music.h"
#include "audio/synth.h"
#include "game/city_view.h"

static const char *const k_civ[6] = { "civ_a", "civ_b", "civ_c", "civ_d", "civ_e", "civ_f" };
static const char *const k_car[3] = { "car_a", "car_b", "car_c" };

/* C35 density by the hour: many pedestrians by day, few at night; more cars at night */
static const uint8_t k_peds[24] = { 4, 4, 4, 4, 4, 6, 12, 18, 24, 24, 24, 24,
                                    24, 24, 24, 24, 24, 24, 20, 14, 8, 6, 5, 4 };
static const uint8_t k_cars[24] = { 8, 7, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
                                    6, 6, 6, 6, 6, 6, 7, 8, 8, 8, 8, 8 };

#define PED_V_MIN    0.45f
#define PED_V_RANGE  0.35f
#define CAR_V_MIN    2.0f
#define CAR_V_RANGE  0.8f
#define CAR_ACCEL    0.05f
#define CAR_BRAKE    0.3f
#define CAR_LANE_W   16.0f          /* the player blocks a car within this distance of its lane */
#define PED_AVOID_R  28.0f          /* pedestrians step aside within this distance */
#define PED_AVOID_K  0.2f
#define PED_OFF_MAX  20.0f
#define SPAWN_SCAN   64             /* segments looked at per spawn try */

int life_target_peds(int hour) { return k_peds[((hour % 24) + 24) % 24]; }
int life_target_cars(int hour) { return k_cars[((hour % 24) + 24) % 24]; }

void life_sfx(Game *g, int id) {
    for (int i = 0; i < g->nsfx; i++) if (g->sfx[i] == id) return;
    if (g->nsfx < GAME_SFX_MAX) g->sfx[g->nsfx++] = id;
}
void life_msg(Game *g, const char *text) { g->city.msg = text; g->city.msg_frames = LIFE_MSG_FRAMES; }

static uint32_t rnd(LifeState *L) {
    uint32_t x = L->rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return L->rng = x;
}
static float rndf(LifeState *L) { return (float)(rnd(L) >> 8) * (1.0f / 16777216.0f); }

/* ------------------------------------------------------------------ lanes */

static int nseg_of(const CityLane *l) { return l->n < 2 ? 0 : l->loop ? l->n : l->n - 1; }
static float seg_len(const LifeState *L, int lane, int s) { return L->cum[lane][s + 1] - L->cum[lane][s]; }
static void seg_ends(const CityLane *l, int s, float *ax, float *ay, float *bx, float *by) {
    int b = s + 1 >= l->n ? 0 : s + 1;
    *ax = l->x[s]; *ay = l->y[s]; *bx = l->x[b]; *by = l->y[b];
}

static void prepare_lanes(LifeState *L, const CityMap *m) {
    L->nsegs[0] = L->nsegs[1] = 0;
    int nl = m->nlanes < CITY_LANES_MAX ? m->nlanes : CITY_LANES_MAX;
    for (int i = 0; i < nl; i++) {
        const CityLane *l = &m->lane[i];
        int ns = nseg_of(l), k = l->kind == CL_DRIVE ? 1 : 0;
        L->cum[i][0] = 0;
        for (int s = 0; s < ns && s < CITY_LANE_PTS; s++) {
            float ax, ay, bx, by;
            seg_ends(l, s, &ax, &ay, &bx, &by);
            float len = sqrtf((bx - ax) * (bx - ax) + (by - ay) * (by - ay));
            if (len < 1.0f) len = 1.0f;
            L->cum[i][s + 1] = L->cum[i][s] + len;
            L->segs[k][L->nsegs[k]][0] = (uint8_t)i;
            L->segs[k][L->nsegs[k]][1] = (uint8_t)s;
            L->nsegs[k]++;
        }
    }
}

/* the mover's point on its lane, and its facing when it entered a new segment */
static void place(const CityMap *m, const LifeState *L, LifeMover *mv, int newseg) {
    const CityLane *l = &m->lane[mv->lane];
    float ax, ay, bx, by;
    seg_ends(l, mv->seg, &ax, &ay, &bx, &by);
    float t = mv->u / seg_len(L, mv->lane, mv->seg);
    mv->x = ax + (bx - ax) * t;
    mv->y = ay + (by - ay) * t;
    if (newseg) mv->face = mv->dir > 0 ? atan2f(by - ay, bx - ax) : atan2f(ay - by, ax - bx);
}

/* moves d E along the lane; 0 = a car ran off the end of a one-way lane */
static int advance(Game *g, LifeState *L, LifeMover *mv, float d, int car) {
    const CityMap *m = g->city.map;
    const CityLane *l = &m->lane[mv->lane];
    int ns = nseg_of(l), turned = 0;
    float len = seg_len(L, mv->lane, mv->seg);
    mv->u += (float)mv->dir * d;
    for (int guard = 0; guard < 4; guard++) {
        if (mv->u > len) {
            float over = mv->u - len;
            if (mv->seg + 1 < ns) { mv->seg++; mv->u = over; }
            else if (l->loop) { mv->seg = 0; mv->u = over; }
            else if (car) return 0;
            else { mv->u = len - over; mv->dir = -1; }
        } else if (mv->u < 0) {
            float over = -mv->u;
            if (mv->seg > 0) { mv->seg--; mv->u = seg_len(L, mv->lane, mv->seg) - over; }
            else if (l->loop) { mv->seg = (uint8_t)(ns - 1); mv->u = seg_len(L, mv->lane, mv->seg) - over; }
            else { mv->u = over; mv->dir = 1; }
        } else break;
        turned = 1;
        len = seg_len(L, mv->lane, mv->seg);
    }
    if (mv->u < 0) mv->u = 0;
    if (mv->u > len) mv->u = len;
    if (turned && !car && rnd(L) % 5 == 0) mv->pause = (int16_t)(20 + rnd(L) % 60);   /* a short stop */
    place(m, L, mv, turned);
    return 1;
}

/* ------------------------------------------------------------------ spawning */

static float arc(const LifeState *L, const LifeMover *mv) { return L->cum[mv->lane][mv->seg] + mv->u; }

/* a point on a lane of this kind at distance R (rmin..rmax) from the player, else 0 */
static int spawn(Game *g, LifeState *L, int car, float rmin, float rmax) {
    const CityMap *m = g->city.map;
    int k = car ? 1 : 0, n = L->nsegs[k];
    if (n == 0) return 0;
    LifeMover *arr = car ? L->car : L->ped;
    int cap = car ? LIFE_CARS_MAX : LIFE_PEDS_MAX, slot = -1;
    for (int i = 0; i < cap && slot < 0; i++) if (!arr[i].on) slot = i;
    if (slot < 0) return 0;
    const Actor *p = &g->cb.a[g->player];
    float R = rmin + (rmax - rmin) * rndf(L);
    int start = (int)(rnd(L) % (uint32_t)n), scan = n < SPAWN_SCAN ? n : SPAWN_SCAN;
    uint32_t pick = rnd(L);
    for (int j = 0; j < scan; j++) {
        int lane = L->segs[k][(start + j) % n][0], s = L->segs[k][(start + j) % n][1];
        float ax, ay, bx, by;
        seg_ends(&m->lane[lane], s, &ax, &ay, &bx, &by);
        float dx = bx - ax, dy = by - ay, fx = ax - p->x, fy = ay - p->y;
        float a = dx * dx + dy * dy, b = 2 * (fx * dx + fy * dy), c = fx * fx + fy * fy - R * R;
        float disc = b * b - 4 * a * c;
        if (a < 1.0f || disc < 0) continue;
        float sq = sqrtf(disc), t1 = (-b - sq) / (2 * a), t2 = (-b + sq) / (2 * a);
        int ok1 = t1 >= 0 && t1 <= 1, ok2 = t2 >= 0 && t2 <= 1;
        if (!ok1 && !ok2) continue;
        float t = ok1 && ok2 ? ((pick & 1) ? t2 : t1) : ok1 ? t1 : t2;
        LifeMover nm = { 0 };
        nm.on = 1; nm.lane = (uint8_t)lane; nm.seg = (uint8_t)s; nm.dir = 1;
        nm.u = t * seg_len(L, lane, s);
        if (car) {
            float at = L->cum[lane][s] + nm.u;
            int clash = 0;
            for (int i = 0; i < LIFE_CARS_MAX; i++)
                if (L->car[i].on && L->car[i].lane == lane && fabsf(arc(L, &L->car[i]) - at) < 2 * LIFE_CAR_GAP) clash = 1;
            if (clash) continue;
            nm.vmax = nm.v = CAR_V_MIN + CAR_V_RANGE * rndf(L);
            nm.sprite = (uint8_t)(rnd(L) % 3);
        } else {
            nm.dir = (rnd(L) & 1) ? 1 : -1;
            nm.vmax = nm.v = PED_V_MIN + PED_V_RANGE * rndf(L);
            nm.sprite = (uint8_t)(rnd(L) % 6);
        }
        place(m, L, &nm, 1);
        arr[slot] = nm;
        if (car) L->ncar++; else L->nped++;
        return 1;
    }
    return 0;
}

/* ------------------------------------------------------------------ stepping */

static void step_ped(Game *g, LifeState *L, LifeMover *mv, int k, float px, float py) {
    const CityMap *m = g->city.map;
    float slow = 1.0f;
    /* step aside: push sideways off the lane, away from the player; fade back when clear */
    float dx = mv->x + mv->ox - px, dy = mv->y + mv->oy - py, d2 = dx * dx + dy * dy;
    if (d2 < PED_AVOID_R * PED_AVOID_R) {
        float ax, ay, bx, by;
        seg_ends(&m->lane[mv->lane], mv->seg, &ax, &ay, &bx, &by);
        float sl = seg_len(L, mv->lane, mv->seg), nx = -(by - ay) / sl, ny = (bx - ax) / sl;
        float side = dx * nx + dy * ny >= 0 ? 1.0f : -1.0f;
        float push = (PED_AVOID_R - sqrtf(d2)) * PED_AVOID_K * (float)k;
        mv->ox += nx * side * push;
        mv->oy += ny * side * push;
        float o2 = mv->ox * mv->ox + mv->oy * mv->oy;
        if (o2 > PED_OFF_MAX * PED_OFF_MAX) { float s = PED_OFF_MAX / sqrtf(o2); mv->ox *= s; mv->oy *= s; }
        slow = 0.5f;
    } else if (mv->ox != 0 || mv->oy != 0) {
        float f = k == 1 ? 0.94f : 0.78f;
        mv->ox *= f; mv->oy *= f;
        if (fabsf(mv->ox) + fabsf(mv->oy) < 0.05f) mv->ox = mv->oy = 0;
    }
    if (mv->pause > 0) { mv->pause = (int16_t)(mv->pause - k); if (mv->pause < 0) mv->pause = 0; return; }
    mv->v = mv->vmax * slow;
    advance(g, L, mv, mv->v * (float)k, 0);
}

static int on_road(const CityMap *m, float x, float y) {
    int tx = (int)floorf(x / CITY_TILE), ty = (int)floorf(y / CITY_TILE);
    if (tx < 0 || ty < 0 || tx >= CITY_TW || ty >= CITY_TH) return 0;
    return m->g[ty][tx] == CG_ROAD || m->g[ty][tx] == CG_CROSSWALK;
}

/* the point is inside the 480 x 272 picture of the city camera (draw_city's camera, g->cam_x / cam_y) */
static int on_screen(const Game *g, float x, float y) {
    CvCam cam;
    float sx, sy;
    cv_camera(&cam, g->cam_x, g->cam_y, CV_ZOOM, CAM_YAW_DEG, CV_PITCH_DEG);
    cv_project(&cam, x, y, 8.0f, &sx, &sy);
    return sx >= 0 && sx < CV_SCR_W && sy >= 0 && sy < CV_SCR_H;
}

static int step_car(Game *g, LifeState *L, int i, int k, float px, float py, int player_road) {
    const CityMap *m = g->city.map;
    LifeMover *mv = &L->car[i];
    float want = mv->vmax, gap = 1e9f, s0 = arc(L, mv);
    float total = L->cum[mv->lane][nseg_of(&m->lane[mv->lane])];
    for (int j = 0; j < LIFE_CARS_MAX; j++) {       /* the car ahead on the same lane */
        const LifeMover *o = &L->car[j];
        if (j == i || !o->on || o->lane != mv->lane) continue;
        float d = arc(L, o) - s0;
        if (d <= 0 && m->lane[mv->lane].loop) d += total;
        if (d > 0 && d < gap) gap = d;
    }
    if (gap < 1e8f) {
        float w = (gap - LIFE_CAR_GAP) * 0.08f;
        if (w < want) want = w < 0 ? 0 : w;
    }
    int block = 0;
    if (player_road) {                              /* the player on the road ahead: stop */
        float ax, ay, bx, by;
        seg_ends(&m->lane[mv->lane], mv->seg, &ax, &ay, &bx, &by);
        float sl = seg_len(L, mv->lane, mv->seg), fx = (bx - ax) / sl, fy = (by - ay) / sl;
        float rx = px - mv->x, ry = py - mv->y, along = rx * fx + ry * fy, lat = rx * fy - ry * fx;
        if (along > 0 && along <= LIFE_CAR_STOP && fabsf(lat) < CAR_LANE_W) {
            block = 1;
            want = 0;
            if (mv->v > along - 24.0f) mv->v = along - 24.0f > 0 ? along - 24.0f : 0;
        }
    }
    if (block && !mv->blocked) {                    /* one honk per stop, heard only when the car is on screen (C77) */
        L->honks++;
        if (on_screen(g, mv->x, mv->y)) life_sfx(g, SFX_HORN);
    }
    mv->blocked = (uint8_t)block;
    if (want < mv->v) { mv->v -= CAR_BRAKE * (float)k; if (mv->v < want) mv->v = want; }
    else { mv->v += CAR_ACCEL * (float)k; if (mv->v > want) mv->v = want; }
    float d = mv->v * (float)k;
    if (gap < 1e8f && d > gap - LIFE_CAR_GAP) d = gap - LIFE_CAR_GAP > 0 ? gap - LIFE_CAR_GAP : 0;
    if (d <= 0) return 1;
    return advance(g, L, mv, d, 1);
}

/* ------------------------------------------------------------------ the API */

void life_force_density(Game *g, int peds, int cars) {
    g->city.life.force_peds = peds > LIFE_PEDS_MAX ? LIFE_PEDS_MAX : peds;
    g->city.life.force_cars = cars > LIFE_CARS_MAX ? LIFE_CARS_MAX : cars;
}

static int target(const Game *g, int car) {
    const LifeState *L = &g->city.life;
    int f = car ? L->force_cars : L->force_peds;
    if (f >= 0) return f;
    int h = world_hour(&g->run.meta.city);
    return car ? life_target_cars(h) : life_target_peds(h);
}

static float dist2p(const LifeMover *mv, float px, float py) { float dx = mv->x - px, dy = mv->y - py; return dx * dx + dy * dy; }

static int near_count(const LifeMover *arr, int n, float px, float py) {
    int c = 0;
    for (int i = 0; i < n; i++) if (arr[i].on && dist2p(&arr[i], px, py) < LIFE_NEAR_R * LIFE_NEAR_R) c++;
    return c;
}

void life_init(Game *g, uint32_t seed) {
    LifeState *L = &g->city.life;
    /* kept across visits: terminals paid today, billboards that paid their rep */
    uint16_t term_day = L->term_day;
    uint32_t term_bits = L->term_bits, bb_rep = L->bb_rep;
    memset(L, 0, sizeof(*L));
    L->term_day = term_day; L->term_bits = term_bits; L->bb_rep = bb_rep;
    L->rng = (seed ^ 0x9E3779B9u) * 2654435761u;
    if (!L->rng) L->rng = 0x1234567u;
    L->hack_ent = L->hack_sel = -1;
    L->force_peds = L->force_cars = -1;
    cityhack_init(g);
    const CityMap *m = g->city.map;
    if (!m) return;
    prepare_lanes(L, m);
    /* the street is alive at once: fill the wanted numbers anywhere near (not only outside the view) */
    for (int car = 0; car < 2; car++) {
        int want = target(g, car);
        for (int t = 0; t < 4 * want + 8 && (car ? L->ncar : L->nped) < want; t++) spawn(g, L, car, 32.0f, LIFE_NEAR_R);
    }
}

void life_ram_tick(Game *g) {
    Actor *a = &g->cb.a[g->player];
    LifeState *L = &g->city.life;
    int combat_regen = a->ram_regen != L->ram_seen_regen;   /* combat_step ran and refills it itself */
    if (a->ram >= a->ram_max || combat_regen) L->ram_frames = 0;
    else if (++L->ram_frames >= LIFE_RAM_FRAMES) { a->ram++; L->ram_frames = 0; }
    L->ram_seen_regen = a->ram_regen;
    L->ram_seen_ram = a->ram;
}

void life_update(Game *g) {
    LifeState *L = &g->city.life;
    L->frame++;
    if (!dlg_active(g))                             /* C36: a dialogue keeps the music */
        L->music = world_is_night(&g->run.meta.city) ? MUS_CITY_NIGHT : MUS_CITY_DAY;
    life_ram_tick(g);
    cityhack_update(g);
    const CityMap *m = g->city.map;
    if (!m) return;
    const Actor *p = &g->cb.a[g->player];
    float px = p->x, py = p->y, near2 = LIFE_NEAR_R * LIFE_NEAR_R, far2 = LIFE_FAR_R * LIFE_FAR_R;
    int road = on_road(m, px, py);
    for (int i = 0; i < LIFE_PEDS_MAX; i++) {
        LifeMover *mv = &L->ped[i];
        if (!mv->on) continue;
        float d2 = dist2p(mv, px, py);
        if (d2 > far2) { mv->on = 0; L->nped--; continue; }
        int k = 1;
        if (d2 > near2) { if ((L->frame + (uint32_t)i) % LIFE_FAR_EVERY) continue; k = LIFE_FAR_EVERY; }
        step_ped(g, L, mv, k, px, py);
    }
    for (int i = 0; i < LIFE_CARS_MAX; i++) {
        LifeMover *mv = &L->car[i];
        if (!mv->on) continue;
        float d2 = dist2p(mv, px, py);
        if (d2 > far2) { mv->on = 0; L->ncar--; continue; }
        int k = 1;
        if (d2 > near2) { if ((L->frame + (uint32_t)i) % LIFE_FAR_EVERY) continue; k = LIFE_FAR_EVERY; }
        if (!step_car(g, L, i, k, px, py, road)) { mv->on = 0; L->ncar--; }
    }
    /* density: surplus leaves out of view, the rest come in just outside it */
    for (int car = 0; car < 2; car++) {
        LifeMover *arr = car ? L->car : L->ped;
        int n = car ? LIFE_CARS_MAX : LIFE_PEDS_MAX, want = target(g, car);
        int lim = car ? LIFE_CARS_NEAR : LIFE_PEDS_NEAR;
        if (want > lim && (car ? L->force_cars : L->force_peds) < 0) want = lim;
        int have = near_count(arr, n, px, py);
        for (int i = 0; i < n && have > want; i++)
            if (arr[i].on && dist2p(&arr[i], px, py) > LIFE_VIEW_R * LIFE_VIEW_R && dist2p(&arr[i], px, py) < near2) {
                arr[i].on = 0; have--;
                if (car) L->ncar--; else L->nped--;
            }
        if (have < want) spawn(g, L, car, LIFE_SPAWN_R, LIFE_NEAR_R);
    }
}

int life_drawables(const Game *g, LifeSprite *out, int max) {
    const LifeState *L = &g->city.life;
    const Actor *p = &g->cb.a[g->player];
    int n = 0;
    if (g->city.map) {
        float near2 = LIFE_NEAR_R * LIFE_NEAR_R;
        for (int i = 0; i < LIFE_PEDS_MAX && n < max; i++) {
            const LifeMover *mv = &L->ped[i];
            if (!mv->on || dist2p(mv, p->x, p->y) > near2) continue;
            out[n++] = (LifeSprite){ k_civ[mv->sprite % 6], mv->x + mv->ox, mv->y + mv->oy, 0, mv->face, (uint8_t)(mv->pause == 0), 0 };
        }
        for (int i = 0; i < LIFE_CARS_MAX && n < max; i++) {
            const LifeMover *mv = &L->car[i];
            if (!mv->on || dist2p(mv, p->x, p->y) > near2) continue;
            out[n++] = (LifeSprite){ k_car[mv->sprite % 3], mv->x, mv->y, 0, mv->face, (uint8_t)(mv->v > 0.05f), 1 };
        }
    }
    if (L->patrol > 0 && n < max) {                 /* C31: the Machine Division drone circles the player */
        float a = L->drone_ang;
        out[n++] = (LifeSprite){ "drone", p->x + 40.0f * cosf(a), p->y + 40.0f * sinf(a), 28.0f, a + 1.5707964f, 1, 0 };
    }
    return n;
}
