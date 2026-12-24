/* TIME_SPEC Z0 (T28): the determinism gate. A section is played once with the bot or a scripted
 * walker, then started again from the same seed with the recorded pad input; the whole Game must
 * be byte-identical at every checkpoint (every second) for 10 minutes. */
#include <stdlib.h>
#include <string.h>
#include "test.h"
#include "time/determinism.h"
#include "game/bot.h"
#include "game/run_flow.h"
#include "game/stealth_flow.h"
#include "game/city_flow.h"
#include "combat/combat.h"

#define GATE_FRAMES (10 * 60 * 60)
#define EVERY 60

static Game s_g;

/* ---- sections */
static void start_run(Game *g, uint32_t seed) { run_start(g, seed); }
static void start_infil(Game *g, uint32_t seed) { sf_start(g, seed); }
static void start_city(Game *g, uint32_t seed) { city_from_title(g, seed); }

/* ---- input sources */
static unsigned in_bot(void *st, const Game *g, int *lx, int *ly) { return bot_play((Bot *)st, g, lx, ly); }

/* a person wandering about: the stick turns now and then, buttons are tapped or held. No START
 * (pause) and no TRIANGLE (back to the title): the section must keep running for the whole gate */
typedef struct { uint32_t rng; int dir_t, lx, ly, hold_t; unsigned hold; } Walker;
static uint32_t wrand(Walker *w) { w->rng ^= w->rng << 13; w->rng ^= w->rng >> 17; w->rng ^= w->rng << 5; return w->rng; }
static unsigned in_walker(void *st, const Game *g, int *lx, int *ly) {
    (void)g;
    Walker *w = (Walker *)st;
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

static DetInput *s_in;
static Game *s_snaps;
static void buffers(int frames) {
    if (!s_in) s_in = (DetInput *)malloc(sizeof(DetInput) * GATE_FRAMES);
    if (!s_snaps) s_snaps = (Game *)malloc(sizeof(Game) * (size_t)det_snap_count(GATE_FRAMES, EVERY));
    (void)frames;
}

static DetResult gate(DetStartFn start, uint32_t seed, DetInputFn in, void *st, int frames, uint32_t *h1) {
    buffers(frames);
    *h1 = det_record(&s_g, start, seed, in, st, frames, EVERY, s_in, s_snaps);
    DetResult r = det_replay(&s_g, start, seed, s_in, frames, EVERY, s_snaps);
    if (r.first_bad_frame >= 0)
        printf("  determinism: first difference at frame %d, byte %u (%s)\n", r.first_bad_frame,
               (unsigned)r.first_bad_offset, r.first_bad_field);
    return r;
}

/* the gate must see a difference: a changed input shows at the next checkpoint */
TEST(det_a_changed_input_shows_within_two_checkpoints) {
    Bot b;
    memset(&b, 0, sizeof(b));
    b.target = -1;
    uint32_t h1;
    DetResult ok = gate(start_run, 77, in_bot, &b, 1200, &h1);
    EXPECT_EQ(ok.first_bad_frame, -1);
    EXPECT_EQ(ok.checkpoints, det_snap_count(1200, EVERY));
    EXPECT_EQ(ok.hash, h1);
    EXPECT(h1 != 0);
    /* from frame 300 on, the stick pushed fully to the side it did not point to. (One frame or half
     * a second is not a fair test: the player can be locked in an attack or a hit right then - at
     * frames 600-660 of this seed they are - and a locked player rightly ignores the stick.) */
    for (int f = 300; f < 1200; f++) {
        s_in[f].lx = s_in[f].lx < 128 ? 255 : 0;
        s_in[f].ly = 128;
    }
    DetResult bad = det_replay(&s_g, start_run, 77, s_in, 1200, EVERY, s_snaps);
    EXPECT(bad.first_bad_frame > 300 && bad.first_bad_frame <= 420);
    EXPECT(bad.first_bad_field && strcmp(bad.first_bad_field, "?") != 0);
}

/* the gate must see state outside the Game that changes the play: a start that reads a counter */
static int s_starts;
static void start_leaky(Game *g, uint32_t seed) { run_start(g, seed + (uint32_t)(s_starts++)); }
TEST(det_state_outside_the_game_is_caught_at_frame_0) {
    Bot b;
    memset(&b, 0, sizeof(b));
    b.target = -1;
    uint32_t h1;
    s_starts = 0;
    DetResult r = gate(start_leaky, 5, in_bot, &b, 120, &h1);
    EXPECT_EQ(r.first_bad_frame, 0);
}

TEST(det_field_names_cover_the_game) {
    EXPECT(strcmp(det_field_at(0), "cb") == 0);
    EXPECT(strcmp(det_field_at(offsetof(Game, city)), "city") == 0);
    EXPECT(strcmp(det_field_at(offsetof(Game, run) + 1), "run") == 0);
    EXPECT(strcmp(det_field_at(sizeof(Game) - 1), "?") != 0);
}

TEST(gate_z0_run_is_deterministic_for_10_minutes_melee_and_gun) {
    for (int policy = 0; policy < 2; policy++) {
        Bot b;
        memset(&b, 0, sizeof(b));
        b.target = -1;
        b.policy = policy ? BOT_GUN : BOT_MELEE;
        uint32_t h1;
        DetResult r = gate(start_run, 1000 + (uint32_t)policy, in_bot, &b, GATE_FRAMES, &h1);
        EXPECT_EQ(r.first_bad_frame, -1);
        EXPECT_EQ(r.frames, GATE_FRAMES);
        EXPECT_EQ(r.hash, h1);
    }
}

TEST(gate_z0_infiltration_is_deterministic_for_10_minutes) {
    Walker w = { 0x1234567u, 0, 128, 128, 0, 0 };
    uint32_t h1;
    DetResult r = gate(start_infil, 4242, in_walker, &w, GATE_FRAMES, &h1);
    EXPECT_EQ(r.first_bad_frame, -1);
    EXPECT_EQ(r.hash, h1);
}

TEST(gate_z0_city_is_deterministic_for_10_minutes) {
    Walker w = { 0x9e3779b9u, 0, 128, 128, 0, 0 };
    uint32_t h1;
    DetResult r = gate(start_city, 31337, in_walker, &w, GATE_FRAMES, &h1);
    EXPECT_EQ(r.first_bad_frame, -1);
    EXPECT_EQ(r.hash, h1);
}
