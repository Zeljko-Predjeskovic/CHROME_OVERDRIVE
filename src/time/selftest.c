/* TIME_SPEC Z1 (T36): see selftest.h */
#include <string.h>
#include "time/selftest.h"
#include "time/determinism.h"
#include "time/recorder.h"
#include "game/bot.h"
#include "game/run_flow.h"
#include "combat/combat.h"

#define EVERY 60

static Game s_g;                                   /* 30 KB: its own, the game's stays untouched */
static DetInput s_in[TIME_SELFTEST_FRAMES];        /* 14 KB */
static uint32_t s_hash[TIME_SELFTEST_FRAMES / EVERY + 1];
static uint8_t s_rec_buf[TIME_SELFTEST_FRAMES * 8];   /* 28 KB, plenty for ~2.5 bytes a frame */
static uint32_t s_rec_key[TIME_SELFTEST_FRAMES / TIME_KEY_EVERY + 1];
static TimeRec s_rec;

/* T31: a third pass on the recorded input keeps the player in a recording; then three figures are
 * read backwards, each from its own place in it, as three inverted layers would be */
static void recorder_cost(TimeSelftest *out, unsigned (*now_us)(void)) {
    combat_tuning_reset();
    game_init(&s_g);
    run_start(&s_g, TIME_SELFTEST_SEED);
    time_rec_init(&s_rec, s_rec_buf, sizeof(s_rec_buf), s_rec_key, (int)(sizeof(s_rec_key) / sizeof(s_rec_key[0])));
    unsigned prev = 0;
    for (int f = 0; f < TIME_SELFTEST_FRAMES; f++) {
        unsigned h = s_in[f].held;
        game_update(&s_g, h, h & ~prev, s_in[f].lx, s_in[f].ly);
        prev = h;
        const Actor *a = &s_g.cb.a[s_g.player];
        TimeFrame tf;
        time_frame_of(a, a->mx * a->mx + a->my * a->my > 0.04f, s_g.parry_t[s_g.player], &tf);
        if (!time_rec_push(&s_rec, &tf)) break;
    }
    out->rec_frames = s_rec.frames;
    out->rec_bytes = s_rec.used;
    if (!now_us || s_rec.frames < 3) return;
    int n = s_rec.frames, third = n / 3;
    TimeFrame tf;
    unsigned t0 = now_us();
    for (int t = n - 1; t >= 0; t--) {
        time_rec_get(&s_rec, t, &tf);
        time_rec_get(&s_rec, (t + third) % n, &tf);
        time_rec_get(&s_rec, (t + 2 * third) % n, &tf);
    }
    unsigned us = now_us() - t0;
    out->back3_ns = (unsigned)((unsigned long long)us * 1000u / (unsigned)n);
    if (out->back3_ns == 0) out->back3_ns = 1;
}

static void start_run(Game *g, uint32_t seed) { run_start(g, seed); }
static unsigned in_bot(void *st, const Game *g, int *lx, int *ly) { return bot_play((Bot *)st, g, lx, ly); }

void time_selftest(TimeSelftest *out, unsigned (*now_us)(void)) {
    CombatTuning keep = g_tune;
    Bot b;
    memset(&b, 0, sizeof(b));
    b.target = -1;
    b.policy = BOT_MELEE;
    det_record_hashes(&s_g, start_run, TIME_SELFTEST_SEED, in_bot, &b, TIME_SELFTEST_FRAMES, EVERY,
                                   s_in, s_hash);
    DetResult r = det_replay_hashes(&s_g, start_run, TIME_SELFTEST_SEED, s_in, TIME_SELFTEST_FRAMES, EVERY, s_hash);
    uint32_t h = det_digest(&s_g);   /* after the replay: the same game, when ok */
    memset(out, 0, sizeof(*out));
    recorder_cost(out, now_us);
    g_tune = keep;
    out->ok = r.first_bad_frame < 0;
    out->bad_frame = r.first_bad_frame;
    out->bad_field = r.first_bad_field;
    out->hash = h;
    out->same_as_mac = h == TIME_GOLDEN;
}
