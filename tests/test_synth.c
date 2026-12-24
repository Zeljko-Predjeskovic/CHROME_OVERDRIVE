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

/* ------------------------------------------------------------------ B21 effects pass (E1-E8) */

static int render_one(int id, int n) {
    synth_init(&s_a);
    synth_play(&s_a, id);
    synth_render(&s_a, s_buf, n);
    return peak(s_buf, n);
}
static int frames_max(int id) { int n = frames_of(id) + 64; return n > 44100 ? 44100 : n; }

TEST(sfx_extended_fields_are_valid) {
    int bad = 0;
    for (int i = SFX_NONE + 1; i < SFX_COUNT; i++) {
        const SfxDef *d = &g_sfx[i];
        if (d->curve < 0 || d->curve > 4) bad++;
        if (d->att < 0 || d->att > d->dur / 2) bad++;
        if (d->jump < 0 || d->jump > 4 || d->jump_t < 0 || d->jump_t >= 1) bad++;
        if (d->vib < 0 || d->vib > 0.5f || d->vib_hz < 0 || d->vib_hz > 40) bad++;
        if (d->lp < 0 || d->lp > 1) bad++;
        if (d->vol2 < 0 || d->vol2 > 0.6f) bad++;
        if (d->vol2 > 0 && (d->g0 <= 0 || d->dur2 < 0 || d->dur2 > d->dur)) bad++;
        if (d->vol + d->vol2 > 0.8f) bad++;
        if (bad) { printf("  bad effect %d\n", i); break; }
    }
    EXPECT_EQ(bad, 0);
}

TEST(sfx_every_effect_sounds_alone_and_stays_under_the_peak) {
    for (int i = SFX_NONE + 1; i < SFX_COUNT; i++) {
        int p = render_one(i, frames_max(i));
        EXPECT(p > 1500);
        EXPECT(p <= SYNTH_PEAK);
        for (int k = 0; k < 4 && synth_active(&s_a); k++) synth_render(&s_a, s_buf, 22050);
        EXPECT_EQ(synth_active(&s_a), 0);
    }
}

/* the moment (in samples) the effect is loudest, and the level at half its length */
static void contour(int id, int *at, int *half) {
    int n = frames_max(id), pk = 0;
    render_one(id, n);
    *at = 0;
    for (int i = 0; i < n; i++) { int v = abs(s_buf[2 * i]); if (v > pk) { pk = v; *at = i; } }
    int mid = frames_of(id) / 2, h = 0;
    for (int i = mid; i < mid + 200 && i < n; i++) { int v = abs(s_buf[2 * i]); if (v > h) h = v; }
    *half = pk ? h * 100 / pk : 0;
}

TEST(sfx_hits_and_shots_are_punchy) {
    static const int punch[] = { SFX_HIT_LIGHT, SFX_HIT_HEAVY, SFX_SHOT, SFX_BLOCK, SFX_TAKEDOWN };
    for (int k = 0; k < 5; k++) {
        int at, half;
        contour(punch[k], &at, &half);
        EXPECT(at < 44100 * 6 / 1000);       /* loudest in the first 6 ms */
        EXPECT(half < 30);                   /* and mostly gone at half its length */
        EXPECT(g_sfx[punch[k]].curve >= 3);
    }
    EXPECT(g_sfx[SFX_HIT_HEAVY].vol2 > 0);   /* a body layer under the crack */
    EXPECT(g_sfx[SFX_SHOT].vol2 > 0);
}

TEST(sfx_new_ids_have_their_designed_shape) {
    const SfxDef *al = &g_sfx[SFX_ALARM];
    EXPECT(al->vib_hz > 0 && al->vib >= 0.1f && al->dur >= 0.6f);           /* siren */
    EXPECT(g_sfx[SFX_CAM_OFF].f1 < g_sfx[SFX_CAM_OFF].f0 / 3);              /* powers down */
    EXPECT(g_sfx[SFX_BUY].jump > 1.2f);                                      /* two-tone chime up */
    EXPECT(g_sfx[SFX_MENU_OK].jump > 1.2f);
    EXPECT(g_sfx[SFX_MENU_MOVE].dur <= 0.05f);                               /* a short tick */
    EXPECT(g_sfx[SFX_DOOR].dur >= 0.3f && g_sfx[SFX_DOOR].vol2 > 0);         /* hiss + low thunk */
    EXPECT(g_sfx[SFX_BOSS_ROAR].dur >= 0.6f && g_sfx[SFX_BOSS_ROAR].vol2 > 0 && g_sfx[SFX_BOSS_ROAR].g0 < 200);
    EXPECT(g_sfx[SFX_BOSS_PHASE].dur >= 0.8f && g_sfx[SFX_BOSS_PHASE].vol2 > 0);
    /* a takedown is quiet next to a finisher */
    int td = render_one(SFX_TAKEDOWN, frames_max(SFX_TAKEDOWN));
    int fi = render_one(SFX_FINISHER, frames_max(SFX_FINISHER));
    EXPECT(td * 10 < fi * 8);
    /* the menu sounds are softer than combat */
    EXPECT(render_one(SFX_MENU_MOVE, 2000) * 2 < render_one(SFX_HIT_HEAVY, 8000));
}

TEST(sfx_new_ids_sound_different_from_each_other) {
    static short a[2 * 22050], b[2 * 22050];
    for (int i = SFX_BOSS_PHASE; i < SFX_COUNT; i++)
        for (int j = i + 1; j < SFX_COUNT; j++) {
            render_one(i, 22050); memcpy(a, s_buf, sizeof(a));
            render_one(j, 22050); memcpy(b, s_buf, sizeof(b));
            long d = 0, e = 0;                      /* unlike = the difference is most of the energy */
            for (int k = 0; k < 2 * 22050; k += 2) { d += labs((long)a[k] - b[k]); e += labs(a[k]) + labs(b[k]); }
            if (d * 10 <= e * 6) printf("  effects %d and %d sound alike (%ld of %ld)\n", i, j, d, e);
            EXPECT(d * 10 > e * 6);
        }
}

/* C77: the city's car horn is a short two-tone square chord, steady in pitch, and it sounds */
TEST(sfx_horn_is_a_short_two_tone_square) {
    const SfxDef *h = &g_sfx[SFX_HORN];
    EXPECT(h->wave == W_SQUARE && h->vol2 > 0 && h->wave2 == W_SQUARE);   /* two layers, two tones */
    EXPECT(h->dur >= 0.15f && h->dur <= 0.5f);                            /* short */
    EXPECT(h->f1 >= h->f0 * 0.9f && h->f1 <= h->f0 * 1.1f);               /* no sweep: a horn holds its note */
    float r = h->g0 / h->f0;
    EXPECT(r > 1.15f && r < 1.35f);                                       /* a third apart, like a car horn */
    EXPECT(h->f0 >= 250 && h->f0 <= 600);
    EXPECT(render_one(SFX_HORN, frames_max(SFX_HORN)) > 2000);
}
