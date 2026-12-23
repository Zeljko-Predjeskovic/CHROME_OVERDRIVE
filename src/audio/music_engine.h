/* Music engine (B21, docs/AUDIO_SPEC.md M1-M12): a small pattern sequencer that synthesizes the
 * eight MusicTrack songs at run time on the audio thread. Pure C, no PSP calls: the unit tests
 * and the WAV tool run it on the host.
 *
 * Two decks crossfade: a track change fades the old deck out and the new one in over
 * MUSIC_FADE samples (1 s). Each deck has MUSIC_VOICES fixed voices (pad, bass, arp, lead, kick,
 * noise) and its own echo. Everything is float, no double, no per-sample sinf (one table). */
#ifndef AUDIO_MUSIC_ENGINE_H
#define AUDIO_MUSIC_ENGINE_H
#include <stdint.h>
#include "audio/music.h"

#define MUSIC_RATE       44100
#define MUSIC_FADE       MUSIC_RATE        /* samples of a crossfade (M3) */
#define MUSIC_VOICES     6                 /* per deck (M4) */
#define MUSIC_GAIN       0.42f             /* music under the effects (M5): a deck's sum is scaled by this */
#define MUSIC_STEPS_BAR  16                /* sixteenth steps per bar */
#define MUSIC_DELAY_MAX  16384             /* echo line, samples (0.37 s) */

/* the layers a song section switches on (M6) */
enum { ML_PAD = 1, ML_BASS = 2, ML_KICK = 4, ML_SNARE = 8, ML_HATS = 16, ML_ARP = 32, ML_LEAD = 64 };
enum { MW_SAW, MW_SQUARE, MW_TRI, MW_SINE, MW_PULSE };

/* One song as data (M7). Patterns are strings, one char per sixteenth step, cycling by their own
 * length: '0'..'9','a'..'e' = scale steps 0..14 above the reference (the chord root for bass and
 * arp, the key root for the lead), '-' = hold the note, '.' = rest/release. Drums: 'x' hit,
 * 'X' accent, 'o' open hat, '.' nothing. */
typedef struct {
    const char *name;
    int bpm;
    int swing_pct;               /* even sixteenths longer by this, odd ones shorter */
    int root;                    /* MIDI note of the key root (bass octave) */
    const int8_t *scale;         /* 7 semitone offsets */
    const char *chords;          /* one char per bar, '1'..'7' = scale degree of the chord root */
    const char *form;            /* one char per bar, 'A'..'H' = section; its length is the song */
    uint8_t sec[8];              /* ML_* mask of each section */
    int loop_bar;                /* the loop jumps back to this bar (intro not repeated) */
    const char *bass, *arp, *lead;
    const char *kick, *snare, *hats;
    int8_t pad_tones[3];         /* scale steps above the chord root, e.g. {0,2,4} triad, {0,2,6} 7th */
    int8_t arp_oct, lead_oct, pad_oct;   /* octaves above root */
    uint8_t bass_wave, arp_wave, lead_wave;
    float bass_cut, bass_env;    /* filter: base and envelope amount (0..1) */
    float bass_dec;              /* seconds of the bass note decay */
    float pad_cut;               /* one-pole cutoff of the pad (0..1) */
    float arp_dec;               /* seconds of an arp pluck */
    float lead_cut;
    float vib;                   /* lead vibrato depth (fraction of the pitch) */
    int delay_steps;             /* echo time in sixteenths (capped to MUSIC_DELAY_MAX) */
    float delay_fb, delay_mix;
    float lvl_pad, lvl_bass, lvl_arp, lvl_lead, lvl_kick, lvl_noise;
} MusicDef;

extern const MusicDef g_music[MUS_COUNT];

typedef struct {
    float ph[3], inc[3];         /* oscillators (the pad uses three) */
    float tinc;                  /* glide target (lead) */
    float env, att, rel;         /* amplitude: level, attack step, release factor */
    float dec;                   /* decay factor while held (bass, pluck, drums) */
    float sus;                   /* level the decay stops at */
    int gate;                    /* 1 while the note is held */
    float f, fenv;               /* filter: SVF state lp/bp in z1/z2, envelope */
    float z1, z2;
    float aux, auxd;             /* kick pitch env / snare body */
    float tone;                  /* noise voice: 0 hat .. 1 snare */
} MusicVoice;

typedef struct {
    int track;                   /* MUS_*, MUS_NONE = idle */
    int level, target;           /* crossfade: samples into the fade, 0..MUSIC_FADE, and where it goes */
    float gain;                  /* level / MUSIC_FADE */
    int step;                    /* song step (bar * 16 + sixteenth) */
    int count;                   /* samples left in this step */
    int base_len;                /* samples per sixteenth without swing */
    int sw;                      /* swing in samples */
    int chord;                   /* scale degree of the chord root (0..6) */
    MusicVoice v[MUSIC_VOICES];
    float lfo;                   /* 0..1 phase of the slow pad/vibrato LFO */
    uint32_t rng;
    int dlen, dpos;
    int16_t dl[MUSIC_DELAY_MAX];
} MusicDeck;

typedef struct {
    MusicDeck d[2];
    int cur;                     /* the deck that plays the wanted track */
    int want;                    /* last request */
    int pending;                 /* a track waiting for a free deck, -1 = none */
} Music;

void music_init(Music *m);
/* audio side: the wanted track (MUS_NONE fades out); cheap when unchanged */
void music_set(Music *m, int track);
/* audio side: ADD n mono samples of music (about -MUSIC_GAIN..MUSIC_GAIN) to out */
void music_render(Music *m, float *out, int n);
/* for tests and tools */
int  music_samples_per_step(int track);      /* without swing */
int  music_song_steps(int track);
int  music_loop_step(int track);             /* where the loop jumps back to */
float music_gain_of(const Music *m, int track);   /* crossfade level of a track, 0 when not on a deck */
const MusicDeck *music_deck_of(const Music *m, int track);
int  music_voices_on(const Music *m);        /* voices sounding on both decks */

#endif
