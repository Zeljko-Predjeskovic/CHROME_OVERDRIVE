/* The synth on the PSP: pspaudiolib channel 0 calls synth_render (effects + music) in its own thread. */
#pragma once
#include "audio/synth.h"

int  audio_start(void);           /* < 0: no sound, the game runs on */
void audio_stop(void);            /* first step of the exit order */
/* main thread, once per frame: the effects of the frame and the wanted MusicTrack (B21) */
void audio_frame(const int *ids, int n, int pitch_pct, int music);
unsigned audio_played(void);
unsigned audio_dropped(void);
/* B21: share of the CPU the audio thread used since the last call, in 1/1000 (effects + music) */
unsigned audio_load_permille(void);
