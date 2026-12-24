/* TIME_SPEC Z1 (T36): the PSP self-test, run on the Mac. Its final hash is TIME_GOLDEN; when the
 * game's simulation changes on purpose, the new hash printed here goes into selftest.h. */
#include <string.h>
#include <time.h>
#include "test.h"
#include "time/selftest.h"
#include "time/determinism.h"
#include "game/bot.h"
#include "game/run_flow.h"
#include "combat/combat.h"

static unsigned host_us(void) { return (unsigned)((double)clock() * 1e6 / CLOCKS_PER_SEC); }

TEST(selftest_passes_and_matches_the_golden_hash) {
    TimeSelftest r;
    time_selftest(&r, host_us);
    printf("  selftest: ok %d, hash 0x%08x (golden 0x%08x)\n", r.ok, (unsigned)r.hash, (unsigned)TIME_GOLDEN);
    EXPECT(r.ok);
    EXPECT_EQ(r.bad_frame, -1);
    EXPECT(r.hash != 0);
    printf("  selftest recorder: %d frames, %u bytes, 3 figures backwards %u ns a frame (host)\n", r.rec_frames,
           (unsigned)r.rec_bytes, r.back3_ns);
    EXPECT_EQ(r.rec_frames, TIME_SELFTEST_FRAMES);
    EXPECT(r.rec_bytes > 0 && r.rec_bytes <= 6u * TIME_SELFTEST_FRAMES);
#ifdef __APPLE__
    EXPECT_EQ(r.hash, TIME_GOLDEN);   /* libm differs elsewhere (see selftest.h) */
    EXPECT(r.same_as_mac);
#endif
}

TEST(selftest_keeps_the_tuning) {
    combat_tuning_reset();
    g_tune.walk_x10 = 25;
    g_tune.hitstop_pct = 150;
    TimeSelftest r;
    time_selftest(&r, 0);
    EXPECT_EQ(r.back3_ns, 0u);
    EXPECT_EQ(g_tune.walk_x10, 25);
    EXPECT_EQ(g_tune.hitstop_pct, 150);
    combat_tuning_reset();
}

static Game s_g;
static void start_run(Game *g, uint32_t seed) { run_start(g, seed); }
static unsigned in_bot(void *st, const Game *g, int *lx, int *ly) { return bot_play((Bot *)st, g, lx, ly); }

TEST(det_hashes_agree_and_catch_a_change) {
    static DetInput in[1200];
    static uint32_t h[1200 / 60 + 1];
    Bot b;
    memset(&b, 0, sizeof(b));
    b.target = -1;
    uint32_t fin = det_record_hashes(&s_g, start_run, 9, in_bot, &b, 1200, 60, in, h);
    DetResult ok = det_replay_hashes(&s_g, start_run, 9, in, 1200, 60, h);
    EXPECT(fin != 0);
    EXPECT_EQ(ok.first_bad_frame, -1);
    EXPECT_EQ(ok.hash, fin);
    EXPECT_EQ(ok.checkpoints, 21);
    for (int f = 300; f < 1200; f++) { in[f].lx = in[f].lx < 128 ? 255 : 0; in[f].ly = 128; }
    DetResult bad = det_replay_hashes(&s_g, start_run, 9, in, 1200, 60, h);
    EXPECT(bad.first_bad_frame > 300 && bad.first_bad_frame <= 420);
}

TEST(det_digest_ignores_pointers_but_sees_the_play) {
    combat_tuning_reset();
    game_init(&s_g);
    run_start(&s_g, 3);
    static Game c;
    c = s_g;
    c.banner = "another text";                       /* a pointer: other value, same game */
    c.cb.a[c.player].gun = 0;
    c.cb.a[c.player].gun = s_g.cb.a[s_g.player].gun;
    EXPECT(det_hash(&c) != det_hash(&s_g));
    EXPECT_EQ(det_digest(&c), det_digest(&s_g));
    c = s_g;
    c.cb.a[c.player].x += 0.25f;                     /* the play: other value, other digest */
    EXPECT(det_digest(&c) != det_digest(&s_g));
    c = s_g;
    c.cb.a[c.player].hp -= 1;
    EXPECT(det_digest(&c) != det_digest(&s_g));
    c = s_g;
    c.cb.rng ^= 1;
    EXPECT(det_digest(&c) != det_digest(&s_g));
}
