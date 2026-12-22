/* The placeholder synth on the PSP: pspaudiolib channel 0 calls synth_render in its own thread. */
#pragma once
#include "audio/synth.h"

int  audio_start(void);           /* < 0: no sound, the game runs on */
void audio_stop(void);            /* first step of the exit order */
void audio_frame(const int *ids, int n, int pitch_pct);   /* main thread, once per frame */
unsigned audio_played(void);
unsigned audio_dropped(void);
