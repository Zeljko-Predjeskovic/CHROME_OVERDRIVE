/* Placeholder synth: queue, voices, mixer. */
#include <stdlib.h>
#include <string.h>
#include "test.h"
#include "audio/synth.h"

static Synth s_a, s_b;
static short s_buf[2 * 44100];

static int peak(const short *b, int n) {
    int m = 0;
    for (int i = 0; i < 2 * n; i++) { int v = abs(b[i]); if (v > m) m = v; }
    return m;
}
static int frames_of(int id) { return (int)(g_sfx[id].dur * SYNTH_RATE); }

TEST(synth_is_silent_without_effects) {
    synth_init(&s_a);
    synth_render(&s_a, s_buf, 1024);
    EXPECT_EQ(peak(s_buf, 1024), 0);
}

TEST(synth_effect_sounds_then_ends) {
    synth_init(&s_a);
    EXPECT(synth_play(&s_a, SFX_PARRY));
    synth_render(&s_a, s_buf, 512);
    EXPECT(peak(s_buf, 512) > 2000);
    EXPECT_EQ(synth_active(&s_a), 1);
    synth_render(&s_a, s_buf, frames_of(SFX_PARRY));
    EXPECT_EQ(synth_active(&s_a), 0);
    synth_render(&s_a, s_buf, 256);
    EXPECT_EQ(peak(s_buf, 256), 0);
}

TEST(synth_left_and_right_are_the_same) {
    synth_init(&s_a);
    synth_play(&s_a, SFX_HIT_HEAVY);
    synth_render(&s_a, s_buf, 2000);
    int same = 1;
    for (int i = 0; i < 2000; i++) if (s_buf[2 * i] != s_buf[2 * i + 1]) same = 0;
    EXPECT(same);
}

TEST(synth_is_deterministic) {
    static short b2[2 * 4096];
    synth_init(&s_a); synth_init(&s_b);
    synth_play(&s_a, SFX_STAGGER); synth_play(&s_b, SFX_STAGGER);
    synth_render(&s_a, s_buf, 4096); synth_render(&s_b, b2, 4096);
    EXPECT(memcmp(s_buf, b2, sizeof(b2)) == 0);
}

TEST(synth_never_clips_past_the_peak) {
    synth_init(&s_a);
    for (int i = 0; i < SYNTH_VOICES; i++) synth_play(&s_a, i % 2 ? SFX_DEATH : SFX_FINISHER_LOW);
    synth_render(&s_a, s_buf, 4096);
    EXPECT(peak(s_buf, 4096) <= SYNTH_PEAK);
    EXPECT(peak(s_buf, 4096) > 10000);
}

TEST(synth_steals_the_oldest_voice) {
    synth_init(&s_a);
    for (int i = 0; i < SYNTH_VOICES; i++) synth_play(&s_a, SFX_DEATH);
    synth_render(&s_a, s_buf, 100);
    synth_play(&s_a, SFX_PERFECT_RING);
    synth_render(&s_a, s_buf, 1);
    EXPECT_EQ(synth_active(&s_a), SYNTH_VOICES);
    int found = 0;
    for (int i = 0; i < SYNTH_VOICES; i++) if (s_a.v[i].on && s_a.v[i].id == SFX_PERFECT_RING) found = 1;
    EXPECT(found);
}

TEST(synth_queue_full_drops_instead_of_overwriting) {
    synth_init(&s_a);
    int ok = 0;
    for (int i = 0; i < SYNTH_QUEUE + 10; i++) ok += synth_play(&s_a, SFX_BLOCK);
    EXPECT_EQ(ok, SYNTH_QUEUE - 1);
    EXPECT_EQ(synth_play(&s_a, SFX_NONE), 0);
    EXPECT_EQ(synth_play(&s_a, SFX_COUNT), 0);
}

static int crossings(const short *b, int n) {
    int c = 0;
    for (int i = 1; i < n; i++) if ((b[2 * (i - 1)] < 0) != (b[2 * i] < 0)) c++;
    return c;
}

TEST(synth_overdrive_pitch_is_an_octave_lower) {
    synth_init(&s_a);
    synth_play(&s_a, SFX_PERFECT_RING);
    synth_render(&s_a, s_buf, 4000);
    int normal = crossings(s_buf, 4000);
    synth_init(&s_a);
    s_a.pitch_pct = 50;
    synth_play(&s_a, SFX_PERFECT_RING);
    synth_render(&s_a, s_buf, 4000);
    int low = crossings(s_buf, 4000);
    EXPECT(normal > 100);
    EXPECT(low * 2 >= normal - 4 && low * 2 <= normal + 4);
}

TEST(synth_od_on_falls_an_octave) {
    EXPECT(g_sfx[SFX_OD_ON].f0 > 0);
    EXPECT(g_sfx[SFX_OD_ON].f1 * 2 == g_sfx[SFX_OD_ON].f0);
}

TEST(synth_every_effect_is_defined) {
    int bad = 0;
    for (int i = SFX_NONE + 1; i < SFX_COUNT; i++)
        if (g_sfx[i].dur <= 0 || g_sfx[i].dur > 1.5f || g_sfx[i].vol <= 0 || g_sfx[i].vol > 0.6f || g_sfx[i].f0 <= 0) bad++;
    EXPECT_EQ(bad, 0);
}
