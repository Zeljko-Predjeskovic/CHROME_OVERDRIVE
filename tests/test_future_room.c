/* K1 (TIME_SPEC 8.2): the future room - first see your future self, then become it. */
#include <math.h>
#include <string.h>
#include "test.h"
#include "time/room.h"
#include "time/determinism.h"
#include "game/bot.h"

static Game s_g;
static unsigned s_prev;
static void step(unsigned held, int lx, int ly) {
    game_update(&s_g, held, held & ~s_prev, lx, ly);
    s_prev = held;
}
static int enemies_alive(void) {
    int n = 0;
    for (int i = 0; i < s_g.cb.n; i++) n += i != s_g.player && s_g.cb.a[i].alive;
    return n;
}
static void start(void) {
    combat_tuning_reset();
    game_init(&s_g);
    s_prev = 0;
    troom_start_future(&s_g);
}
/* the preview, the player walking right the whole time; returns where the inverted player was at t = 0 */
static float preview(float *y) {
    float x = 0;
    for (int guard = 0; s_g.tr.phase == TR_INV && guard < 2 * TR_FRAMES; guard++) {
        x = s_g.cb.a[s_g.player].x;
        *y = s_g.cb.a[s_g.player].y;
        step(0, 255, 128);
    }
    return x;
}

TEST(future_room_starts_with_the_future_running_backwards) {
    start();
    EXPECT_EQ(s_g.tr.kind, TR_KIND_FUTURE);
    EXPECT_EQ(s_g.tr.phase, TR_INV);
    EXPECT(s_g.tr.len > 600);
    EXPECT_EQ(s_g.tr.t, s_g.tr.len - 1);
    EXPECT_EQ(enemies_alive(), 0);                     /* the fight is the recording now */
    EXPECT(s_g.tr.nfix >= 1 && s_g.tr.nfix <= TR_FIX_MAX);
    for (int k = 0; k < s_g.tr.nfix; k++) {
        EXPECT(s_g.tr.fix_t[k] >= 0 && s_g.tr.fix_t[k] < s_g.tr.len);
        EXPECT_EQ(s_g.tr.fix_done[k], -1);
    }
    Actor a;
    AnimCtx c;
    int fl;
    EXPECT(troom_ghost(&s_g, s_g.player, &a, &c, &fl));   /* the future self */
    EXPECT_EQ(c.set, ANIM_SET_PLAYER);
    char hud[32];
    troom_hud(&s_g, hud, sizeof(hud));
    EXPECT(strncmp(hud, "FUTURE", 6) == 0);
}

TEST(future_room_turns_to_the_real_fight_with_the_preview_as_a_ghost) {
    start();
    int n0 = 0;
    float y0, x0 = preview(&y0);
    (void)n0;
    EXPECT_EQ(s_g.tr.phase, TR_FWD);
    EXPECT_EQ(s_g.tr.t, 0);
    EXPECT(enemies_alive() >= 1);                      /* the room as it was at the start */
    EXPECT(s_g.cb.a[s_g.player].alive);
    Actor a;
    AnimCtx c;
    int fl;
    EXPECT(troom_ghost(&s_g, 0, &a, &c, &fl));         /* the preview self at t = 0: where it ended */
    EXPECT(fabsf(a.x - x0) <= 0.25f && fabsf(a.y - y0) <= 0.25f);
    EXPECT(!troom_ghost(&s_g, 1, &a, &c, &fl));        /* nothing else is a ghost now */
    char hud[32];
    troom_hud(&s_g, hud, sizeof(hud));
    EXPECT(strncmp(hud, "FIX 0/", 6) == 0);
}

/* the gate: playing exactly what the future self played meets every fixpoint in its frame: SYNC 100 */
TEST(future_room_the_future_selfs_own_input_closes_the_loop_at_sync_100) {
    start();
    float y0;
    preview(&y0);
    s_prev = 0;
    for (int guard = 0; s_g.tr.phase == TR_FWD && guard < 4 * TR_FRAMES; guard++) {
        unsigned h;
        int lx, ly;
        EXPECT(troom_future_input(s_g.tr.t, &h, &lx, &ly));
        step(h, lx, ly);
    }
    EXPECT_EQ(s_g.tr.phase, TR_DONE);
    EXPECT(s_g.tr.closed);
    EXPECT_EQ(s_g.tr.paradoxes, 0);
    EXPECT_EQ(s_g.tr.fix_done_n, s_g.tr.nfix);
    for (int k = 0; k < s_g.tr.nfix; k++) EXPECT_EQ(s_g.tr.fix_done[k], s_g.tr.fix_t[k]);
    EXPECT_EQ(s_g.tr.sync, 100);
    char hud[32];
    troom_hud(&s_g, hud, sizeof(hud));
    EXPECT(strcmp(hud, "LOOP CLOSED SYNC 100%") == 0);
}

TEST(future_room_a_missed_fixpoint_is_a_paradox_and_part_two_starts_again) {
    start();
    float y0;
    preview(&y0);
    int first = s_g.tr.fix_t[0];
    for (int k = 1; k < s_g.tr.nfix; k++) if (s_g.tr.fix_t[k] < first) first = s_g.tr.fix_t[k];
    int alive0 = enemies_alive();
    int frames = 0;
    while (s_g.tr.phase == TR_FWD && s_g.tr.paradoxes == 0 && frames < 4000) { step(0, 128, 128); frames++; }
    EXPECT_EQ(s_g.tr.paradoxes, 1);
    EXPECT_EQ(s_g.tr.phase, TR_FWD);
    EXPECT_EQ(s_g.tr.t, 0);
    EXPECT(frames >= first + TR_FIX_SLACK && frames <= first + TR_FIX_SLACK + 2);
    EXPECT_EQ(enemies_alive(), alive0);                /* the room from the start again */
    EXPECT_EQ(s_g.tr.fix_done_n, 0);
    EXPECT(s_g.banner && strcmp(s_g.banner, "PARADOX") == 0);
}

TEST(future_room_sync_drops_a_point_for_each_tenth_of_a_second) {
    start();
    float y0;
    preview(&y0);
    /* the future self's input, but 30 frames late: every kill comes later */
    s_prev = 0;
    for (int guard = 0; s_g.tr.phase == TR_FWD && s_g.tr.paradoxes == 0 && guard < 4 * TR_FRAMES; guard++) {
        unsigned h = 0;
        int lx = 128, ly = 128;
        if (s_g.tr.t >= 30) troom_future_input(s_g.tr.t - 30, &h, &lx, &ly);
        step(h, lx, ly);
    }
    if (s_g.tr.closed) {
        EXPECT(s_g.tr.sync < 100 && s_g.tr.sync >= 90);
    } else {
        EXPECT(s_g.tr.paradoxes >= 1);                 /* a different fight is a different future too */
    }
}

static void start_fr(Game *g, uint32_t seed) { (void)seed; troom_start_future(g); }
static unsigned in_bot(void *st, const Game *g, int *lx, int *ly) { return bot_play((Bot *)st, g, lx, ly); }

TEST(future_room_is_deterministic) {
    static DetInput in[3000];
    static Game snaps[3000 / 150 + 1];
    Bot b;
    memset(&b, 0, sizeof(b));
    b.target = -1;
    uint32_t h = det_record(&s_g, start_fr, 1, in_bot, &b, 3000, 150, in, snaps);
    DetResult r = det_replay(&s_g, start_fr, 1, in, 3000, 150, snaps);
    if (r.first_bad_frame >= 0) printf("  future room: first difference at frame %d (%s)\n", r.first_bad_frame, r.first_bad_field);
    EXPECT_EQ(r.first_bad_frame, -1);
    EXPECT_EQ(r.hash, h);
}
