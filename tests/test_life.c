/* B23 LIFE (docs/CITY_SPEC.md C35, C37): pedestrians and cars on the lanes. Spawning near the
 * player and density by the hour, stepping aside, cars stopping and keeping their distance,
 * determinism, cost. */
#include <time.h>
#include "test.h"
#include "life_util.h"
#include "audio/synth.h"

static Game s_g, s_h;

static int count_near(const LifeMover *mv, int n, float r) {
    int k = 0;
    for (int i = 0; i < n; i++)
        if (mv[i].on && lu_d(mv[i].x, mv[i].y, LU_CX, LU_CY) < r) k++;
    return k;
}
static int count_on(const LifeMover *mv, int n) { int k = 0; for (int i = 0; i < n; i++) k += mv[i].on != 0; return k; }

TEST(life_density_follows_the_hour) {
    for (int h = 0; h < 24; h++) {
        EXPECT(life_target_peds(h) >= 1 && life_target_peds(h) <= LIFE_PEDS_NEAR);
        EXPECT(life_target_cars(h) >= 1 && life_target_cars(h) <= LIFE_CARS_NEAR);
    }
    EXPECT_EQ(life_target_peds(12), LIFE_PEDS_NEAR);                  /* day: many pedestrians */
    EXPECT(life_target_peds(2) * 3 <= life_target_peds(12));           /* night: few */
    EXPECT(life_target_cars(23) > life_target_cars(12));               /* night: more cars, with lights */
    EXPECT_EQ(life_target_cars(23), LIFE_CARS_NEAR);
}

TEST(life_spawns_near_the_player_within_the_limits_by_hour) {
    CityMap *m = lu_map(1);
    lu_game(&s_g, m, 11, 12);
    LifeState *L = &s_g.city.life;
    EXPECT(count_on(L->ped, LIFE_PEDS_MAX) > 0);                     /* the street is alive at once */
    int spawned_far = 0, spawned_close = 0, worst_p = 0, worst_c = 0;
    for (int f = 0; f < 900; f++) {
        uint8_t was[LIFE_PEDS_MAX];
        for (int i = 0; i < LIFE_PEDS_MAX; i++) was[i] = L->ped[i].on;
        lu_step(&s_g);
        for (int i = 0; i < LIFE_PEDS_MAX; i++)
            if (!was[i] && L->ped[i].on) {                             /* new: just outside the view */
                float d = lu_d(L->ped[i].x, L->ped[i].y, LU_CX, LU_CY);
                if (d >= LIFE_SPAWN_R - 1 && d <= LIFE_NEAR_R + 1) spawned_far++; else spawned_close++;
            }
        int np = count_near(L->ped, LIFE_PEDS_MAX, LIFE_NEAR_R), nc = count_near(L->car, LIFE_CARS_MAX, LIFE_NEAR_R);
        if (np > worst_p) worst_p = np;
        if (nc > worst_c) worst_c = nc;
        EXPECT(count_on(L->ped, LIFE_PEDS_MAX) <= LIFE_PEDS_MAX);
        EXPECT_EQ(L->nped, count_on(L->ped, LIFE_PEDS_MAX));
        EXPECT_EQ(L->ncar, count_on(L->car, LIFE_CARS_MAX));
    }
    EXPECT(spawned_far > 0);
    EXPECT_EQ(spawned_close, 0);
    EXPECT(worst_p <= LIFE_PEDS_NEAR);
    EXPECT(worst_c <= LIFE_CARS_NEAR);
    int day_p = count_near(L->ped, LIFE_PEDS_MAX, LIFE_NEAR_R), day_c = count_near(L->car, LIFE_CARS_MAX, LIFE_NEAR_R);
    printf("  day: %d pedestrians, %d cars near\n", day_p, day_c);
    EXPECT(day_p >= life_target_peds(12) - 2);
    for (int i = 0; i < LIFE_PEDS_MAX; i++)
        if (L->ped[i].on) EXPECT(lu_d(L->ped[i].x, L->ped[i].y, LU_CX, LU_CY) <= LIFE_FAR_R);
    /* night: the surplus leaves out of view, few pedestrians stay, cars fill up */
    s_g.run.meta.city.minute = 2 * 60;
    for (int f = 0; f < 3000; f++) {
        lu_step(&s_g);
        Actor *p = lu_player(&s_g);                                    /* walk around: the view moves */
        p->x = LU_CX + 300.0f * sinf((float)f * 0.002f);
    }
    lu_player(&s_g)->x = LU_CX;
    for (int f = 0; f < 600; f++) lu_step(&s_g);
    int night_p = count_near(L->ped, LIFE_PEDS_MAX, LIFE_NEAR_R), night_c = count_near(L->car, LIFE_CARS_MAX, LIFE_NEAR_R);
    printf("  night: %d pedestrians, %d cars near\n", night_p, night_c);
    EXPECT(night_p <= life_target_peds(2));
    EXPECT(night_p < day_p);
    EXPECT(night_c >= day_c);
    free(m);
}

TEST(life_without_lanes_there_is_no_life) {
    CityMap *m = lu_map(0);
    lu_game(&s_g, m, 3, 12);
    for (int f = 0; f < 300; f++) lu_step(&s_g);
    LifeSprite out[64];
    EXPECT_EQ(s_g.city.life.nped, 0);
    EXPECT_EQ(s_g.city.life.ncar, 0);
    EXPECT_EQ(life_drawables(&s_g, out, 64), 0);
    s_g.city.map = NULL;                                                /* no map at all: nothing breaks */
    life_init(&s_g, 3);
    lu_step(&s_g);
    EXPECT_EQ(life_drawables(&s_g, out, 64), 0);
    free(m);
}

TEST(life_drawables_use_the_civ_and_car_sprites) {
    CityMap *m = lu_map(1);
    lu_game(&s_g, m, 5, 12);
    for (int f = 0; f < 600; f++) lu_step(&s_g);
    LifeSprite out[64];
    int n = life_drawables(&s_g, out, 64), peds = 0, cars = 0, kinds = 0;
    unsigned seen = 0;
    EXPECT(n > 0);
    for (int i = 0; i < n; i++) {
        const char *s = out[i].sprite;
        EXPECT(s != NULL);
        if (!s) continue;
        if (out[i].car) { cars++; EXPECT(strlen(s) == 5 && !strncmp(s, "car_", 4) && s[4] >= 'a' && s[4] <= 'c'); }
        else { peds++; EXPECT(strlen(s) == 5 && !strncmp(s, "civ_", 4) && s[4] >= 'a' && s[4] <= 'f');
               if (s[4] >= 'a' && s[4] <= 'f') seen |= 1u << (s[4] - 'a'); }
        EXPECT(isfinite(out[i].face));
    }
    for (int k = 0; k < 6; k++) kinds += (seen >> k) & 1;
    EXPECT(peds > 0 && cars > 0);
    EXPECT(kinds >= 3);                                                 /* a mixed crowd */
    EXPECT_EQ(life_drawables(&s_g, out, 3), 3);                         /* max is respected */
    free(m);
}

/* one pedestrian alone on a straight lane that runs through the player */
static float ped_pass(int player_on_lane) {
    CityMap *m = lu_map(0);
    { int xy[] = { 1000, 1280, 1600, 1280 }; lu_lane(m, CL_WALK, 0, 2, xy); }
    lu_game(&s_g, m, 9, 12);
    life_force_density(&s_g, 0, 0);
    LifeState *L = &s_g.city.life;
    memset(L->ped, 0, sizeof(L->ped));
    LifeMover *p = &L->ped[0];
    p->on = 1; p->lane = 0; p->seg = 0; p->dir = 1; p->u = 100; p->v = p->vmax = 0.6f; p->x = 1100; p->y = 1280;
    L->nped = 1;
    life_force_density(&s_g, 1, 0);
    lu_player(&s_g)->x = player_on_lane ? 1250.0f : 1250.0f;
    lu_player(&s_g)->y = player_on_lane ? 1280.0f : 1500.0f;
    float best = 1e9f;
    for (int f = 0; f < 600; f++) {
        lu_step(&s_g);
        float d = lu_d(p->x + p->ox, p->y + p->oy, 1250.0f, 1280.0f);
        if (d < best) best = d;
    }
    EXPECT(p->on);
    EXPECT(p->x > 1300.0f || p->dir < 0);                               /* it got past */
    free(m);
    return best;
}

TEST(life_pedestrians_step_aside_around_the_player) {
    float alone = ped_pass(0), with = ped_pass(1);
    printf("  closest to the spot: %.1f E without the player, %.1f E with\n", (double)alone, (double)with);
    EXPECT(alone < 1.0f);                                               /* the lane runs right through it */
    EXPECT(with >= 10.0f);                                              /* steps aside, never through */
    /* afterwards the offset fades: back on the lane */
    for (int f = 0; f < 600; f++) lu_step(&s_g);
    EXPECT(fabsf(s_g.city.life.ped[0].ox) + fabsf(s_g.city.life.ped[0].oy) < 1.0f);
}

TEST(life_pedestrians_walk_their_lane_with_pauses_and_turn_at_the_end) {
    CityMap *m = lu_map(1);
    lu_game(&s_g, m, 21, 12);
    LifeState *L = &s_g.city.life;
    int paused = 0, turned = 0;
    int8_t dir0[LIFE_PEDS_MAX];
    float vmin = 9, vmax = 0;
    for (int i = 0; i < LIFE_PEDS_MAX; i++) dir0[i] = L->ped[i].dir;
    for (int f = 0; f < 2400; f++) {
        lu_step(&s_g);
        for (int i = 0; i < LIFE_PEDS_MAX; i++) {
            LifeMover *p = &L->ped[i];
            if (!p->on) continue;
            if (p->pause > 0) paused++;
            if (p->dir != dir0[i] && !m->lane[p->lane].loop) turned++;
            dir0[i] = p->dir;
            if (p->vmax < vmin) vmin = p->vmax;
            if (p->vmax > vmax) vmax = p->vmax;
            const CityLane *l = &m->lane[p->lane];                      /* never off its lane's box */
            EXPECT(l->kind == CL_WALK);
            int x0 = 9999, x1 = -1, y0 = 9999, y1 = -1;
            for (int k = 0; k < l->n; k++) {
                if (l->x[k] < x0) x0 = l->x[k];
                if (l->x[k] > x1) x1 = l->x[k];
                if (l->y[k] < y0) y0 = l->y[k];
                if (l->y[k] > y1) y1 = l->y[k];
            }
            EXPECT(p->x >= (float)x0 - 0.5f && p->x <= (float)x1 + 0.5f && p->y >= (float)y0 - 0.5f && p->y <= (float)y1 + 0.5f);
        }
    }
    printf("  pedestrian speeds %.2f..%.2f E/frame\n", (double)vmin, (double)vmax);
    EXPECT(paused > 0);
    EXPECT(turned > 0);
    EXPECT(vmax - vmin > 0.1f);                                         /* varied */
    EXPECT(vmax < 1.8f);                                                /* slower than the player */
    free(m);
}

/* one car on the east lane; returns the closest it came to the player standing at px, py.
 * The camera sits on the player plus s_cam_dx/dy; s_horns counts frames that asked for SFX_HORN. */
static float s_cam_dx, s_cam_dy;
static int s_horns;
static float car_run(float px, float py, int frames, int *honks, float *v_end) {
    CityMap *m = lu_map(1);
    lu_game(&s_g, m, 13, 12);
    life_force_density(&s_g, 0, 1);
    LifeState *L = &s_g.city.life;
    memset(L->car, 0, sizeof(L->car));
    memset(L->ped, 0, sizeof(L->ped));
    L->nped = L->ncar = 0;
    int east = 14;                                                      /* 8 walk lines + 6 loops come first */
    EXPECT(m->lane[east].kind == CL_DRIVE);
    LifeMover *c = &L->car[0];
    c->on = 1; c->lane = (uint8_t)east; c->seg = 0; c->dir = 1; c->u = 1000; c->v = c->vmax = 2.4f;
    c->x = 1060; c->y = (float)(LU_ROAD_Y - 16);
    L->ncar = 1;
    lu_player(&s_g)->x = px; lu_player(&s_g)->y = py;
    float best = 1e9f;
    s_horns = 0;
    for (int f = 0; f < frames; f++) {
        s_g.cam_x = px + s_cam_dx; s_g.cam_y = py + s_cam_dy;
        lu_step(&s_g);
        s_horns += lu_has_sfx(&s_g, SFX_HORN);
        if (!c->on) break;
        float d = lu_d(c->x, c->y, px, py);
        if (d < best) best = d;
    }
    *honks = L->honks;
    *v_end = c->v;
    free(m);
    return best;
}

TEST(life_cars_stop_for_the_player_on_the_road_and_honk_once) {
    int honks;
    float v;
    float best = car_run(1300, LU_ROAD_Y - 14, 600, &honks, &v);         /* on the road, in its way */
    printf("  car stopped %.1f E before the player\n", (double)best);
    EXPECT(best >= 20.0f && best <= LIFE_CAR_STOP);
    EXPECT_EQ(v, 0.0f);
    EXPECT_EQ(honks, 1);
    /* the player steps off the road: it drives on */
    lu_player(&s_g)->y = 1100;
    for (int f = 0; f < 200; f++) lu_step(&s_g);
    EXPECT(s_g.city.life.car[0].v > 1.0f);
    /* beside the road (on the sidewalk next to the lane): no stop, no honk */
    best = car_run(1300, 1246, 400, &honks, &v);
    EXPECT(best < 20.0f);                                               /* it drove right past */
    EXPECT_EQ(honks, 0);
    /* on the road but behind the car: it drives away */
    best = car_run(900, LU_ROAD_Y - 14, 200, &honks, &v);
    EXPECT_EQ(honks, 0);
    EXPECT(v > 1.0f);
}

TEST(life_cars_keep_their_distance) {
    CityMap *m = lu_map(1);
    lu_game(&s_g, m, 17, 12);
    life_force_density(&s_g, 0, 2);
    LifeState *L = &s_g.city.life;
    memset(L->car, 0, sizeof(L->car));
    memset(L->ped, 0, sizeof(L->ped));
    L->nped = 0; L->ncar = 2;
    int east = 14;
    LifeMover *a = &L->car[0], *b = &L->car[1];
    a->on = 1; a->lane = (uint8_t)east; a->dir = 1; a->u = 900; a->v = a->vmax = 0.6f;        /* slow in front */
    b->on = 1; b->lane = (uint8_t)east; b->dir = 1; b->u = 700; b->v = b->vmax = 2.8f;        /* fast behind */
    lu_player(&s_g)->y = 1150;                                          /* beside the road */
    lu_player(&s_g)->x = 1100;
    float gap_min = 1e9f;
    for (int f = 0; f < 600 && a->on && b->on; f++) {
        lu_step(&s_g);
        float gap = (a->u + L->cum[east][a->seg]) - (b->u + L->cum[east][b->seg]);
        if (gap < gap_min) gap_min = gap;
    }
    printf("  smallest gap %.1f E\n", (double)gap_min);
    EXPECT(gap_min >= LIFE_CAR_GAP - 0.01f);
    EXPECT(gap_min <= LIFE_CAR_GAP + 40.0f);                            /* it did catch up */
    free(m);
}

TEST(life_is_deterministic_from_the_seed) {
    CityMap *m = lu_map(1);
    lu_game(&s_g, m, 77, 9);
    lu_game(&s_h, m, 77, 9);
    for (int f = 0; f < 1500; f++) {
        float x = LU_CX + 200.0f * sinf((float)f * 0.01f);
        lu_player(&s_g)->x = x; lu_player(&s_h)->x = x;
        lu_step(&s_g); lu_step(&s_h);
    }
    EXPECT(memcmp(&s_g.city.life, &s_h.city.life, sizeof(LifeState)) == 0);
    lu_game(&s_h, m, 78, 9);
    for (int f = 0; f < 1500; f++) {
        lu_player(&s_h)->x = LU_CX + 200.0f * sinf((float)f * 0.01f);
        lu_step(&s_h);
    }
    EXPECT(memcmp(s_g.city.life.ped, s_h.city.life.ped, sizeof(s_g.city.life.ped)) != 0);
    free(m);
}

TEST(life_far_movers_step_every_fourth_frame) {
    CityMap *m = lu_map(1);
    lu_game(&s_g, m, 31, 12);
    LifeState *L = &s_g.city.life;
    lu_step(&s_g);
    int far = -1;
    for (int i = 0; i < LIFE_PEDS_MAX; i++)
        if (L->ped[i].on && L->ped[i].pause == 0 && lu_d(L->ped[i].x, L->ped[i].y, LU_CX, LU_CY) > LIFE_NEAR_R + 40) far = i;
    if (far < 0) {                                                      /* make one: walk the player off */
        lu_player(&s_g)->x = LU_CX + 420.0f;
        for (int f = 0; f < 4; f++) lu_step(&s_g);
        for (int i = 0; i < LIFE_PEDS_MAX; i++)
            if (L->ped[i].on && L->ped[i].pause == 0 && lu_d(L->ped[i].x, L->ped[i].y, lu_player(&s_g)->x, LU_CY) > LIFE_NEAR_R + 40) far = i;
    }
    EXPECT(far >= 0);
    if (far >= 0) {
        int moves = 0;
        L->ped[far].pause = 0;
        for (int f = 0; f < 8; f++) {
            float x = L->ped[far].x, y = L->ped[far].y;
            L->ped[far].pause = 0;
            lu_step(&s_g);
            if (L->ped[far].x != x || L->ped[far].y != y) moves++;
        }
        EXPECT_EQ(moves, 2);
    }
    free(m);
}

/* C37: life_update under 0.3 ms on the PSP-3000. The host is ~30-50x faster per frame of this
 * kind of float code; 32 pedestrians + 10 cars must stay well under 10 us here. */
TEST(life_update_cost_with_32_pedestrians_and_10_cars) {
    CityMap *m = lu_map(1);
    lu_game(&s_g, m, 99, 12);
    life_force_density(&s_g, LIFE_PEDS_MAX, LIFE_CARS_MAX);
    for (int f = 0; f < 600; f++) lu_step(&s_g);
    LifeState *L = &s_g.city.life;
    printf("  movers: %d pedestrians, %d cars\n", L->nped, L->ncar);
    EXPECT(L->nped >= 30);
    EXPECT(L->ncar >= 8);
    int frames = 20000;
    clock_t a = clock();
    for (int f = 0; f < frames; f++) {
        lu_player(&s_g)->x = LU_CX + 60.0f * sinf((float)f * 0.01f);
        lu_step(&s_g);
    }
    double us = (double)(clock() - a) / CLOCKS_PER_SEC * 1e6 / frames;
    printf("  life_update %.2f us per frame on the host (%d + %d movers)\n", us, L->nped, L->ncar);
    double slack = getenv("CI") ? 4.0 : 1.0;
    EXPECT(us < 10.0 * slack);
    free(m);
}

/* C77: a car that stops for the player honks (SFX_HORN) once, but only when it is on screen */
TEST(life_horn_only_when_the_car_is_on_screen) {
    int honks;
    float v;
    s_cam_dx = s_cam_dy = 0;                                            /* the camera on the player */
    car_run(1300, LU_ROAD_Y - 14, 600, &honks, &v);
    EXPECT_EQ(honks, 1);
    EXPECT_EQ(s_horns, 1);
    s_cam_dx = 0; s_cam_dy = 900;                                       /* the camera far away */
    car_run(1300, LU_ROAD_Y - 14, 600, &honks, &v);
    EXPECT_EQ(honks, 1);                                                /* it still stops and counts */
    EXPECT_EQ(s_horns, 0);                                              /* but nobody hears it */
    s_cam_dx = s_cam_dy = 0;
    car_run(1300, 1246, 400, &honks, &v);                               /* no stop: no horn */
    EXPECT_EQ(s_horns, 0);
}
