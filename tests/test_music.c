/* B21 music engine (docs/AUDIO_SPEC.md M1-M12): song data, sequencer timing, loop points,
 * crossfade, levels under the effects, no clipping, distinct tracks, cost. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "test.h"
#include "audio/synth.h"

static Music s_m;
static Synth s_syn;
static float s_f[MUSIC_RATE];
static short s_pcm[2 * MUSIC_RATE];

/* n samples of music alone, in chunks like the synth does */
static void render(Music *m, int n) {
    while (n > 0) {
        int c = n < MUSIC_RATE ? n : MUSIC_RATE;
        memset(s_f, 0, sizeof(float) * (size_t)c);
        music_render(m, s_f, c);
        n -= c;
    }
}
static float fpeak(const float *b, int n) { float p = 0; for (int i = 0; i < n; i++) if (fabsf(b[i]) > p) p = fabsf(b[i]); return p; }
static float frms(const float *b, int n) { float s = 0; for (int i = 0; i < n; i++) s += b[i] * b[i]; return sqrtf(s / (float)n); }
static int spk(const short *b, int n) { int m = 0; for (int i = 0; i < 2 * n; i++) { int v = abs(b[i]); if (v > m) m = v; } return m; }

static int valid_pat(const char *p, const char *ok) {
    if (!p || !*p || strlen(p) % MUSIC_STEPS_BAR) return 0;
    for (; *p; p++) if (!strchr(ok, *p)) return 0;
    return 1;
}

TEST(music_every_track_has_valid_data) {
    const char *notes = "0123456789abcde-.", *drums = "xXo.";
    for (int t = MUS_TITLE; t < MUS_COUNT; t++) {
        const MusicDef *d = &g_music[t];
        EXPECT(d->name != 0);
        EXPECT(d->bpm >= 60 && d->bpm <= 180);
        EXPECT(d->swing_pct >= 0 && d->swing_pct <= 30);
        EXPECT(d->root >= 28 && d->root <= 52);
        EXPECT(d->scale != 0);
        int bars = d->form ? (int)strlen(d->form) : 0;
        EXPECT(bars >= 8);
        for (int b = 0; b < bars; b++) EXPECT(d->form[b] >= 'A' && d->form[b] <= 'H');
        EXPECT(d->chords && *d->chords);
        for (const char *c = d->chords; c && *c; c++) EXPECT(*c >= '1' && *c <= '7');
        EXPECT(d->loop_bar >= 0 && d->loop_bar < bars);
        EXPECT(valid_pat(d->bass, notes));
        EXPECT(valid_pat(d->arp, notes));
        EXPECT(valid_pat(d->lead, notes));
        EXPECT(valid_pat(d->kick, drums));
        EXPECT(valid_pat(d->snare, drums));
        EXPECT(valid_pat(d->hats, drums));
        EXPECT(d->delay_fb >= 0 && d->delay_fb < 0.7f);
        /* M2: each loop lasts 30-90 s */
        float secs = (float)music_song_steps(t) * (float)music_samples_per_step(t) / MUSIC_RATE;
        float loop = (float)(music_song_steps(t) - music_loop_step(t)) * (float)music_samples_per_step(t) / MUSIC_RATE;
        EXPECT(secs >= 30.0f && secs <= 90.0f);
        EXPECT(loop >= 25.0f);
    }
}

TEST(music_sequencer_steps_with_the_tempo) {
    for (int t = MUS_TITLE; t < MUS_COUNT; t++) {
        int sps = music_samples_per_step(t);
        int want = MUSIC_RATE * 60 / (g_music[t].bpm * 4);
        EXPECT(abs(sps - want) <= 1);
        music_init(&s_m);
        music_set(&s_m, t);
        render(&s_m, 16 * sps);              /* one bar, swing or not */
        const MusicDeck *d = music_deck_of(&s_m, t);
        EXPECT(d != 0);
        if (!d) continue;
        EXPECT_EQ(d->step, 16);
        render(&s_m, 32 * sps - 1);
        EXPECT_EQ(d->step, 47);
        render(&s_m, 1);
        EXPECT_EQ(d->step, 48);
    }
}

TEST(music_swing_makes_even_steps_longer) {
    int t = MUS_HUB;
    EXPECT(g_music[t].swing_pct > 0);
    music_init(&s_m);
    music_set(&s_m, t);
    int sps = music_samples_per_step(t);
    render(&s_m, sps + 1);
    const MusicDeck *d = music_deck_of(&s_m, t);
    EXPECT(d && d->step == 0);               /* the first (even) step is longer than plain */
    render(&s_m, sps);
    EXPECT(d && d->step == 2);               /* the pair together is exactly two plain steps (+1) */
}

TEST(music_loop_jumps_back_to_the_loop_bar) {
    for (int t = MUS_TITLE; t < MUS_COUNT; t++) {
        music_init(&s_m);
        music_set(&s_m, t);
        render(&s_m, 1);
        MusicDeck *d = (MusicDeck *)music_deck_of(&s_m, t);
        if (!d) { EXPECT(d != 0); continue; }
        d->step = music_song_steps(t) - 1;   /* the last step of the song */
        d->count = 1;
        render(&s_m, 1);
        EXPECT_EQ(d->step, music_loop_step(t));
        EXPECT_EQ(music_loop_step(t), g_music[t].loop_bar * MUSIC_STEPS_BAR);
    }
    /* once through a whole song the slow way: the step lands exactly on the loop step */
    int t = MUS_ALARM;
    music_init(&s_m);
    music_set(&s_m, t);
    render(&s_m, music_song_steps(t) * music_samples_per_step(t));
    const MusicDeck *d = music_deck_of(&s_m, t);
    EXPECT(d && d->step == music_loop_step(t));
}

TEST(music_crossfade_takes_one_second) {
    music_init(&s_m);
    music_set(&s_m, MUS_RUN);
    render(&s_m, 2 * MUSIC_RATE);
    EXPECT(fabsf(music_gain_of(&s_m, MUS_RUN) - 1.0f) < 0.001f);
    music_set(&s_m, MUS_COMBAT);
    render(&s_m, MUSIC_FADE / 2);
    float a = music_gain_of(&s_m, MUS_RUN), b = music_gain_of(&s_m, MUS_COMBAT);
    EXPECT(fabsf(a - 0.5f) < 0.01f);
    EXPECT(fabsf(b - 0.5f) < 0.01f);
    EXPECT(fabsf(a + b - 1.0f) < 0.01f);
    render(&s_m, MUSIC_FADE / 2 + 1);
    EXPECT(music_gain_of(&s_m, MUS_RUN) == 0.0f);
    EXPECT(fabsf(music_gain_of(&s_m, MUS_COMBAT) - 1.0f) < 0.001f);
    EXPECT(music_voices_on(&s_m) <= MUSIC_VOICES);   /* the old deck is silent now */
    const MusicDeck *d = music_deck_of(&s_m, MUS_COMBAT);
    EXPECT(d && d->step < MUSIC_STEPS_BAR);  /* the new track started from its beginning */
}

TEST(music_quick_switch_back_keeps_the_old_deck_playing) {
    music_init(&s_m);
    music_set(&s_m, MUS_RUN);
    render(&s_m, 3 * MUSIC_RATE);
    int step = music_deck_of(&s_m, MUS_RUN)->step;
    music_set(&s_m, MUS_COMBAT);
    render(&s_m, MUSIC_FADE / 4);
    music_set(&s_m, MUS_RUN);                /* back: no restart, the level climbs again */
    render(&s_m, MUSIC_FADE / 4);
    const MusicDeck *d = music_deck_of(&s_m, MUS_RUN);
    EXPECT(d && d->step > step);
    EXPECT(fabsf(music_gain_of(&s_m, MUS_RUN) - 1.0f) < 0.01f);
    EXPECT(music_gain_of(&s_m, MUS_COMBAT) < 0.01f);
    /* a third track while both decks still sound: waits until one is free, then fades in */
    music_set(&s_m, MUS_COMBAT);
    render(&s_m, MUSIC_FADE / 4);
    music_set(&s_m, MUS_BOSS);
    render(&s_m, 3 * MUSIC_FADE);
    EXPECT(fabsf(music_gain_of(&s_m, MUS_BOSS) - 1.0f) < 0.01f);
    EXPECT(music_gain_of(&s_m, MUS_RUN) == 0.0f);
    EXPECT(music_gain_of(&s_m, MUS_COMBAT) == 0.0f);
}

TEST(music_none_fades_out_to_silence) {
    music_init(&s_m);
    memset(s_f, 0, sizeof(s_f));
    music_render(&s_m, s_f, 4096);
    EXPECT(fpeak(s_f, 4096) == 0.0f);        /* nothing before a track is asked for */
    music_set(&s_m, MUS_COMBAT);
    render(&s_m, MUSIC_RATE);
    music_set(&s_m, MUS_NONE);
    render(&s_m, MUSIC_FADE + 10);
    memset(s_f, 0, sizeof(s_f));
    music_render(&s_m, s_f, 4096);
    EXPECT(fpeak(s_f, 4096) == 0.0f);
    EXPECT_EQ(music_voices_on(&s_m), 0);
}

TEST(music_every_track_sounds_under_the_effects_and_never_clips) {
    float hit = 0;                           /* the loudest common hit, alone */
    synth_init(&s_syn);
    synth_play(&s_syn, SFX_HIT_HEAVY); synth_play(&s_syn, SFX_HIT_HEAVY_LOW);
    synth_render(&s_syn, s_pcm, 8000);
    hit = (float)spk(s_pcm, 8000) / SYNTH_PEAK;
    for (int t = MUS_TITLE; t < MUS_COUNT; t++) {
        music_init(&s_m);
        music_set(&s_m, t);
        float pk = 0, rms = 0;
        for (int sec = 0; sec < 40; sec++) {
            memset(s_f, 0, sizeof(s_f));
            music_render(&s_m, s_f, MUSIC_RATE);
            float p = fpeak(s_f, MUSIC_RATE);
            if (p > pk) pk = p;
            if (sec >= 8) rms += frms(s_f, MUSIC_RATE) / 32.0f;
        }
        printf("  %-7s peak %.3f rms %.3f\n", g_music[t].name, (double)pk, (double)rms);
        EXPECT(rms > 0.03f);                 /* M8: not silent after the intro */
        EXPECT(pk <= MUSIC_GAIN);            /* M5: under the effects ... */
        EXPECT(pk < hit);                    /* ... a heavy hit is louder than any music */
    }
}

/* a feature print of 8 s: rms per half-second; two tracks must differ clearly */
static void print_of(int t, float *fp) {
    music_init(&s_m);
    music_set(&s_m, t);
    render(&s_m, 4 * MUSIC_RATE);
    for (int k = 0; k < 16; k++) {
        memset(s_f, 0, sizeof(s_f));
        music_render(&s_m, s_f, MUSIC_RATE / 2);
        fp[k] = frms(s_f, MUSIC_RATE / 2);
    }
}

TEST(music_tracks_are_distinct_and_moods_order_the_tempo) {
    static float fp[MUS_COUNT][16];
    for (int t = MUS_TITLE; t < MUS_COUNT; t++) print_of(t, fp[t]);
    for (int a = MUS_TITLE; a < MUS_COUNT; a++)
        for (int b = a + 1; b < MUS_COUNT; b++) {
            float d = 0;
            for (int k = 0; k < 16; k++) d += fabsf(fp[a][k] - fp[b][k]);
            EXPECT(d > 0.05f);
            EXPECT(g_music[a].bpm != g_music[b].bpm || g_music[a].root != g_music[b].root);
        }
    /* M1: moods by tempo */
    EXPECT(g_music[MUS_BOSS].bpm > g_music[MUS_COMBAT].bpm);
    EXPECT(g_music[MUS_COMBAT].bpm > g_music[MUS_RUN].bpm);
    EXPECT(g_music[MUS_RUN].bpm > g_music[MUS_SHOP].bpm);
    EXPECT(g_music[MUS_SHOP].bpm > g_music[MUS_HUB].bpm);
    EXPECT(g_music[MUS_ALARM].bpm > g_music[MUS_INFIL].bpm);
    EXPECT(g_music[MUS_TITLE].bpm < g_music[MUS_RUN].bpm);
    /* infiltration is sparse: no snare in the main sections */
    int snares = 0;
    for (const char *p = g_music[MUS_INFIL].snare; *p; p++) snares += *p != '.';
    EXPECT(snares <= 2);
    /* the alarm keeps the infiltration's key so the switch feels like the same place */
    EXPECT_EQ(g_music[MUS_ALARM].root % 12, g_music[MUS_INFIL].root % 12);
}

static int notes_in(const char *p) { int n = 0; for (; *p; p++) n += *p != '.' && *p != '-'; return n; }

/* M13 (B23): the city by day is a laid-back neon groove, by night a slower, darker pad with a
 * sparse arp, on the same tonic so the clock's crossfade sounds like the same street */
TEST(music_city_day_grooves_and_night_is_slower_and_darker) {
    const MusicDef *d = &g_music[MUS_CITY_DAY], *n = &g_music[MUS_CITY_NIGHT];
    EXPECT(d->scale && n->scale && d->arp && n->arp && n->snare);
    if (!d->scale || !n->scale || !d->arp || !n->arp || !n->snare) return;
    EXPECT(d->name && !strcmp(d->name, "city_day"));
    EXPECT(n->name && !strcmp(n->name, "city_night"));
    EXPECT(d->bpm >= 96 && d->bpm <= 110);                  /* laid back: under the run */
    EXPECT(d->bpm < g_music[MUS_RUN].bpm);
    EXPECT(d->swing_pct > 0);                               /* a groove */
    EXPECT(n->bpm < d->bpm && n->bpm <= 84);                /* night: slower */
    EXPECT_EQ(d->root % 12, n->root % 12);                  /* same tonic */
    EXPECT(n->root <= d->root);                             /* lower or equal: darker */
    EXPECT(n->scale[2] == 3 && n->scale[5] == 8);           /* minor third and sixth: aeolian or phrygian */
    EXPECT(n->lvl_pad > d->lvl_pad);                        /* the pad carries the night */
    EXPECT(n->pad_cut < d->pad_cut);                        /* darker pad */
    EXPECT(n->delay_mix >= d->delay_mix);
    int an = notes_in(n->arp) * 16 / (int)strlen(n->arp), ad = notes_in(d->arp) * 16 / (int)strlen(d->arp);
    EXPECT(an <= 3);                                        /* sparse: a few notes per bar */
    EXPECT(an < ad);
    EXPECT(notes_in(n->snare) <= 2);                        /* no backbeat at night */
}

TEST(music_is_deterministic) {
    static Music a, b;
    static float fa[8192], fb[8192];
    music_init(&a); music_init(&b);
    music_set(&a, MUS_BOSS); music_set(&b, MUS_BOSS);
    memset(fa, 0, sizeof(fa)); memset(fb, 0, sizeof(fb));
    music_render(&a, fa, 8192); music_render(&b, fb, 8192);
    EXPECT(memcmp(fa, fb, sizeof(fa)) == 0);
    EXPECT(fpeak(fa, 8192) > 0.0f);
}

TEST(music_through_the_synth_with_every_effect_stays_under_the_peak) {
    synth_init(&s_syn);
    synth_music(&s_syn, MUS_BOSS);
    synth_render(&s_syn, s_pcm, MUSIC_RATE);
    EXPECT(spk(s_pcm, MUSIC_RATE) > 1000);   /* the main thread's request reaches the music */
    for (int i = 0; i < SYNTH_VOICES; i++) synth_play(&s_syn, i % 2 ? SFX_DEATH : SFX_BOSS_ROAR);
    synth_render(&s_syn, s_pcm, MUSIC_RATE);
    EXPECT(spk(s_pcm, MUSIC_RATE) <= SYNTH_PEAK);
    synth_music(&s_syn, MUS_NONE);
    synth_render(&s_syn, s_pcm, MUSIC_RATE + 512);
    synth_render(&s_syn, s_pcm, 1024);
    EXPECT_EQ(spk(s_pcm, 1024), 0);
}

TEST(music_voice_count_stays_fixed) {
    music_init(&s_m);
    int worst = 0;
    static const int seq[] = { MUS_RUN, MUS_COMBAT, MUS_BOSS, MUS_ALARM, MUS_INFIL, MUS_TITLE };
    for (int k = 0; k < 6; k++) {
        music_set(&s_m, seq[k]);
        for (int c = 0; c < 40; c++) {
            render(&s_m, 1000);
            int v = music_voices_on(&s_m);
            if (v > worst) worst = v;
        }
    }
    EXPECT(worst <= 2 * MUSIC_VOICES);
    EXPECT(worst > 0);
}

/* M11: cost. One second of each track, and the worst mix (two decks in a crossfade plus all
 * effect voices), on the host. The PSP is about 30-50 times slower than the Mac per sample; the
 * budget keeps the worst mix under 5 % of the PSP's CPU with that margin. */
static double secs_of(clock_t a, clock_t b) { return (double)(b - a) / (double)CLOCKS_PER_SEC; }

TEST(music_cost_stays_in_the_budget) {
    double worst_track = 0;
    for (int t = MUS_TITLE; t < MUS_COUNT; t++) {
        synth_init(&s_syn);
        synth_music(&s_syn, t);
        synth_render(&s_syn, s_pcm, MUSIC_RATE / 4);
        clock_t a = clock();
        for (int r = 0; r < 4; r++) synth_render(&s_syn, s_pcm, MUSIC_RATE);
        double us = secs_of(a, clock()) / 4 * 1e6;
        printf("  cost %-7s %6.0f us per second of audio\n", g_music[t].name, us);
        if (us > worst_track) worst_track = us;
    }
    synth_init(&s_syn);
    synth_music(&s_syn, MUS_BOSS);
    synth_render(&s_syn, s_pcm, MUSIC_RATE);
    clock_t a = clock();
    for (int r = 0; r < 4; r++) {
        synth_music(&s_syn, r % 2 ? MUS_BOSS : MUS_ALARM);    /* always mid-crossfade */
        for (int i = 0; i < SYNTH_VOICES; i++) synth_play(&s_syn, SFX_DEATH);
        synth_render(&s_syn, s_pcm, MUSIC_RATE);
    }
    double worst = secs_of(a, clock()) / 4 * 1e6;
    printf("  cost worst mix %6.0f us per second of audio\n", worst);
    /* B21 CI: wall-clock limits are for the dev machine; shared CI runners are slower and noisy, so
     * there they only catch a gross regression (x4) - a tight limit made the GitHub run flaky */
    double slack = getenv("CI") ? 4.0 : 1.0;
    EXPECT(worst_track < 1500.0 * slack);
    EXPECT(worst < 5000.0 * slack);
}
