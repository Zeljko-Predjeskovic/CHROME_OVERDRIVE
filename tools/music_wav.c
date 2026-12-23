/* Host tool (B21): renders the eight music tracks to WAV, to listen on the Mac. make music
 *   build/music/<nn>_<name>.wav            one whole song (intro + one loop), 44.1 kHz mono
 *   build/music/xfade_run_combat.wav       run -> combat -> run, to hear the 1 s crossfade
 *   docs/audio_previews/<nn>_<name>.wav    the first 30 s, 22.05 kHz mono (< 1.5 MB, committed)
 * The level is the game's music level + 6 dB (the effects are not in these files). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "audio/synth.h"

#define PREVIEW_SECS 30
#define LEVEL (2.0f * (float)SYNTH_PEAK)

static void put32(FILE *f, unsigned v) { fputc((int)(v & 255), f); fputc((int)(v >> 8 & 255), f); fputc((int)(v >> 16 & 255), f); fputc((int)(v >> 24), f); }
static void put16(FILE *f, unsigned v) { fputc((int)(v & 255), f); fputc((int)(v >> 8 & 255), f); }

static int write_wav(const char *path, const float *x, int n, int rate) {
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); return 0; }
    unsigned bytes = (unsigned)n * 2;
    fwrite("RIFF", 1, 4, f); put32(f, 36 + bytes); fwrite("WAVEfmt ", 1, 8, f);
    put32(f, 16); put16(f, 1); put16(f, 1); put32(f, (unsigned)rate); put32(f, (unsigned)rate * 2); put16(f, 2); put16(f, 16);
    fwrite("data", 1, 4, f); put32(f, bytes);
    for (int i = 0; i < n; i++) {
        float v = x[i] * LEVEL;
        if (v > 32767) v = 32767;
        if (v < -32768) v = -32768;
        put16(f, (unsigned)(unsigned short)(short)v);
    }
    fclose(f);
    printf("%s (%u KB)\n", path, (36 + bytes + 8) / 1024);
    return 1;
}

static Music s_m;

int main(void) {
    for (int t = MUS_TITLE; t < MUS_COUNT; t++) {
        int n = music_song_steps(t) * music_samples_per_step(t);
        float *x = calloc((size_t)n, sizeof(float));
        if (!x) return 1;
        music_init(&s_m);
        music_set(&s_m, t);
        music_render(&s_m, x, n);
        char path[96];
        snprintf(path, sizeof(path), "build/music/%02d_%s.wav", t, g_music[t].name);
        if (!write_wav(path, x, n, MUSIC_RATE)) return 1;
        /* the preview: the first 30 s at half the rate (pairs averaged), 2 s fade at the end */
        int pn = PREVIEW_SECS * MUSIC_RATE / 2;
        float *p = calloc((size_t)pn, sizeof(float));
        if (!p) return 1;
        for (int i = 0; i < pn && 2 * i + 1 < n; i++) {
            float v = 0.5f * (x[2 * i] + x[2 * i + 1]);
            int left = pn - i, fade = MUSIC_RATE;          /* 2 s at 22.05 kHz */
            if (left < fade) v *= (float)left / (float)fade;
            p[i] = v;
        }
        snprintf(path, sizeof(path), "docs/audio_previews/%02d_%s.wav", t, g_music[t].name);
        if (!write_wav(path, p, pn, MUSIC_RATE / 2)) return 1;
        free(p);
        free(x);
    }
    /* the crossfade: 6 s run, 6 s combat, 6 s run again */
    int n = 18 * MUSIC_RATE;
    float *x = calloc((size_t)n, sizeof(float));
    if (!x) return 1;
    music_init(&s_m);
    music_set(&s_m, MUS_RUN);
    music_render(&s_m, x, 6 * MUSIC_RATE);
    music_set(&s_m, MUS_COMBAT);
    music_render(&s_m, x + 6 * MUSIC_RATE, 6 * MUSIC_RATE);
    music_set(&s_m, MUS_RUN);
    music_render(&s_m, x + 12 * MUSIC_RATE, 6 * MUSIC_RATE);
    int ok = write_wav("build/music/xfade_run_combat.wav", x, n, MUSIC_RATE);
    free(x);
    return ok ? 0 : 1;
}
