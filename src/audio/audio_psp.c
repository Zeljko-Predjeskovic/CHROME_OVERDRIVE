#include <pspkernel.h>
#include <pspaudiolib.h>
#include "audio/audio_psp.h"

static Synth s_synth;
static int s_on;
static unsigned s_played, s_dropped;
static volatile unsigned s_cost_us, s_cost_samples;   /* B21: time spent rendering, for the log */

static void callback(void *buf, unsigned int n, void *data) {
    (void)data;
    unsigned t0 = sceKernelGetSystemTimeLow();
    synth_render(&s_synth, (short *)buf, (int)n);
    s_cost_us += sceKernelGetSystemTimeLow() - t0;
    s_cost_samples += n;
}

unsigned audio_load_permille(void) {
    unsigned us = s_cost_us, n = s_cost_samples;
    s_cost_us = 0;
    s_cost_samples = 0;
    if (!n) return 0;
    /* n samples last n / 44100 s = n * 1e6 / 44100 us of audio */
    return (unsigned)((unsigned long long)us * 44100ull * 1000ull / ((unsigned long long)n * 1000000ull));
}

int audio_start(void) {
    synth_init(&s_synth);
    int r = pspAudioInit();
    if (r < 0) return r;
    pspAudioSetChannelCallback(0, callback, 0);
    s_on = 1;
    return 0;
}

void audio_stop(void) {
    if (!s_on) return;
    pspAudioSetChannelCallback(0, 0, 0);
    pspAudioEndPre();
    pspAudioEnd();
    s_on = 0;
}

void audio_frame(const int *ids, int n, int pitch_pct, int music) {
    if (!s_on) return;
    s_synth.pitch_pct = pitch_pct;
    synth_music(&s_synth, music);
    for (int i = 0; i < n; i++) {
        if (synth_play(&s_synth, ids[i])) s_played++;
        else s_dropped++;
    }
}

unsigned audio_played(void) { return s_played; }
unsigned audio_dropped(void) { return s_dropped; }
