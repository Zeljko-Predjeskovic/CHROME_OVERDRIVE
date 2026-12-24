/* TIME_SPEC Z1 (T25-T27): the recorder. A figure recorded over 10 minutes comes back exactly, read
 * forwards, backwards and by seeking; it is small; and a figure rebuilt from it draws like the live
 * one (same animation and frame, facing within one step). */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "test.h"
#include "time/recorder.h"
#include "game/bot.h"
#include "game/run_flow.h"
#include "game/stealth_flow.h"
#include "game/city_flow.h"

#define FRAMES (10 * 60 * 60)

static Game s_g;
static TimeFrame *s_raw;           /* what went in, per frame */
static AnimTiming *s_tim;          /* the live figure's animation, per frame */
static float *s_face;              /* the live facing angle, per frame (radians) */
static uint8_t s_buf[FRAMES * 8];
static uint32_t s_key[FRAMES / TIME_KEY_EVERY + 2];
static TimeRec s_rec;

typedef struct { uint32_t rng; int dir_t, lx, ly, hold_t; unsigned hold; } Walker;
static uint32_t wrand(Walker *w) { w->rng ^= w->rng << 13; w->rng ^= w->rng >> 17; w->rng ^= w->rng << 5; return w->rng; }
static unsigned walker(Walker *w, int *lx, int *ly) {
    if (--w->dir_t <= 0) {
        w->dir_t = 20 + (int)(wrand(w) % 70);
        int r = (int)(wrand(w) % 9);
        w->lx = r == 8 ? 128 : (int)(wrand(w) % 256);
        w->ly = r == 8 ? 128 : (int)(wrand(w) % 256);
    }
    if (--w->hold_t <= 0) {
        static const unsigned k_btn[] = { 0, 0, 0, PAD_CROSS, PAD_SQUARE, PAD_CIRCLE, PAD_UP, PAD_R, PAD_L, PAD_DOWN };
        w->hold = k_btn[wrand(w) % (sizeof(k_btn) / sizeof(k_btn[0]))];
        w->hold_t = w->hold == PAD_UP ? 4 + (int)(wrand(w) % 40) : 2 + (int)(wrand(w) % 8);
    }
    *lx = w->lx;
    *ly = w->ly;
    return w->hold;
}

static void ctx_of(const Game *g, AnimCtx *c) {
    const Actor *a = &g->cb.a[g->player];
    memset(c, 0, sizeof(*c));
    c->set = 0;
    c->moving = a->mx * a->mx + a->my * a->my > 0.04f;
    c->parry_t = g->parry_t[g->player];
    c->dead_t = -1;
}

/* plays a section and records the player; mode 0 run (bot), 1 infiltration, 2 city (walker) */
static int record(int mode, uint32_t seed) {
    if (!s_raw) {
        s_raw = (TimeFrame *)malloc(sizeof(TimeFrame) * FRAMES);
        s_tim = (AnimTiming *)malloc(sizeof(AnimTiming) * FRAMES);
        s_face = (float *)malloc(sizeof(float) * FRAMES);
    }
    combat_tuning_reset();
    game_init(&s_g);
    if (mode == 0) run_start(&s_g, seed);
    else if (mode == 1) sf_start(&s_g, seed);
    else city_from_title(&s_g, seed);
    time_rec_init(&s_rec, s_buf, sizeof(s_buf), s_key, (int)(sizeof(s_key) / sizeof(s_key[0])));
    Bot b;
    memset(&b, 0, sizeof(b));
    b.target = -1;
    b.policy = BOT_MELEE;
    Walker w = { seed * 2654435761u | 1u, 0, 128, 128, 0, 0 };
    unsigned prev = 0;
    int n = 0;
    for (int f = 0; f < FRAMES; f++) {
        int lx = 128, ly = 128;
        unsigned h = mode == 0 ? bot_play(&b, &s_g, &lx, &ly) : walker(&w, &lx, &ly);
        game_update(&s_g, h, h & ~prev, lx, ly);
        prev = h;
        const Actor *a = &s_g.cb.a[s_g.player];
        if (!a->alive) break;   /* the dead player is a different story (dead_t): Z3 */
        AnimCtx c;
        ctx_of(&s_g, &c);
        time_frame_of(a, c.moving, c.parry_t, &s_raw[n]);
        anim_timing(a, &c, &s_tim[n]);
        s_face[n] = atan2f(a->face_y, a->face_x);
        if (!time_rec_push(&s_rec, &s_raw[n])) break;
        n++;
    }
    return n;
}

static int same(const TimeFrame *a, const TimeFrame *b) { return !memcmp(a, b, sizeof(*a)); }

TEST(rec_comes_back_exactly_forwards_backwards_and_by_seek) {
    for (int mode = 0; mode < 3; mode++) {
        int n = record(mode, 900 + (uint32_t)mode);
        EXPECT(n > 60 * 60);                      /* at least a minute of play in every mode */
        EXPECT_EQ(s_rec.frames, n);
        int fwd = 1, back = 1, seek = 1;
        TimeFrame f;
        for (int t = 0; t < n; t++) fwd &= time_rec_get(&s_rec, t, &f) && same(&f, &s_raw[t]);
        for (int t = n - 1; t >= 0; t--) back &= time_rec_get(&s_rec, t, &f) && same(&f, &s_raw[t]);
        uint32_t r = 12345;
        for (int k = 0; k < 5000; k++) {
            r = r * 1103515245u + 12345u;
            int t = (int)((r >> 8) % (uint32_t)n);
            seek &= time_rec_get(&s_rec, t, &f) && same(&f, &s_raw[t]);
        }
        EXPECT(fwd);
        EXPECT(back);
        EXPECT(seek);
        EXPECT(!time_rec_get(&s_rec, n, &f));
        EXPECT(!time_rec_get(&s_rec, -1, &f));
    }
}

TEST(rec_a_figure_takes_at_most_6_bytes_a_frame) {
    for (int mode = 0; mode < 3; mode++) {
        int n = record(mode, 900 + (uint32_t)mode);
        double per = (double)s_rec.used / n;
        printf("  recorder mode %d: %d frames, %u bytes, %.2f bytes/frame (raw %u)\n", mode, n,
               (unsigned)s_rec.used, per, (unsigned)sizeof(TimeFrame));
        EXPECT(per <= 6.0);
    }
}

TEST(rec_a_rebuilt_figure_draws_like_the_live_one) {
    for (int mode = 0; mode < 3; mode++) {
        int n = record(mode, 900 + (uint32_t)mode);
        int anim = 1, face = 1, pos = 1;
        for (int t = 0; t < n; t++) {
            Actor a;
            AnimCtx c;
            time_actor_of(&s_raw[t], &a, &c);
            AnimTiming tm;
            anim_timing(&a, &c, &tm);
            anim &= tm.key == s_tim[t].key && tm.frame == s_tim[t].frame && tm.startup == s_tim[t].startup &&
                    tm.active == s_tim[t].active && tm.total == s_tim[t].total;
            float d = fabsf(remainderf(atan2f(a.face_y, a.face_x) - s_face[t], 6.2831853f));
            face &= d <= 6.2831853f / 256.0f;                     /* one of 256 steps */
            pos &= fabsf(a.x * TIME_POS_SCALE - (float)s_raw[t].x) < 0.01f;
        }
        EXPECT(anim);
        EXPECT(face);
        EXPECT(pos);
    }
}

TEST(rec_a_full_buffer_refuses_and_keeps_what_it_has) {
    static uint8_t small[200];
    static uint32_t keys[4];
    TimeRec r;
    time_rec_init(&r, small, sizeof(small), keys, 4);
    TimeFrame f;
    memset(&f, 0, sizeof(f));
    int n = 0;
    while (n < 10000) {
        f.x = (int16_t)(n * n);           /* an awkward path: every frame costs bytes */
        f.y = (int16_t)(-n * 7);
        if (!time_rec_push(&r, &f)) break;
        n++;
    }
    EXPECT(n > 4 && n < 10000);
    EXPECT_EQ(r.frames, n);
    EXPECT(r.used <= sizeof(small));
    TimeFrame g;
    EXPECT(time_rec_get(&r, n - 1, &g));
    EXPECT_EQ(g.x, (int16_t)((n - 1) * (n - 1)));
    EXPECT_EQ(g.y, (int16_t)(-(n - 1) * 7));
}

/* T31: three recorded figures played backwards must cost little. On the Mac each step is timed;
 * the PSP is about 30-50x slower, so 2 us here is about 0.1 ms there for three figures */
TEST(rec_playing_three_figures_backwards_is_cheap) {
    int n = record(2, 902);
    TimeFrame f;
    clock_t c0 = clock();
    /* three figures at three places of the recording: each read may decode a whole block (one cache) */
    int third = n / 3;
    for (int t = n - 1; t >= 0; t--) {
        time_rec_get(&s_rec, t, &f);
        time_rec_get(&s_rec, (t + third) % n, &f);
        time_rec_get(&s_rec, (t + 2 * third) % n, &f);
    }
    double us = (double)(clock() - c0) * 1e6 / CLOCKS_PER_SEC / n;
    printf("  recorder: 3 figures backwards %.3f us a frame (host)\n", us);
    EXPECT(us < 2.0);
}
