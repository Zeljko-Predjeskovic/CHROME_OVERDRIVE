#include <pspkernel.h>
#include <pspaudiolib.h>
#include "audio/audio_psp.h"

static Synth s_synth;
static int s_on;
static unsigned s_played, s_dropped;

static void callback(void *buf, unsigned int n, void *data) {
    (void)data;
    synth_render(&s_synth, (short *)buf, (int)n);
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

void audio_frame(const int *ids, int n, int pitch_pct) {
    if (!s_on) return;
    s_synth.pitch_pct = pitch_pct;
    for (int i = 0; i < n; i++) {
        if (synth_play(&s_synth, ids[i])) s_played++;
        else s_dropped++;
    }
}

unsigned audio_played(void) { return s_played; }
unsigned audio_dropped(void) { return s_dropped; }
