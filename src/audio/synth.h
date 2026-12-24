/* Sound (GDD: synthesizer in code, like ECHO). Pure C: the voices, the trigger queue, the music
 * (music_engine.h) and the mixer run on the host in the unit tests and on the PSP in the audio
 * thread (audio_psp.c). One producer (main thread) pushes ids, one consumer (audio thread) renders.
 * B21 (docs/AUDIO_SPEC.md E1-E8): effects have two layers, exponential pitch sweeps, a decay
 * curve, an attack, a pitch jump, vibrato and a noise filter. */
#pragma once
#include <stdint.h>
#include "audio/music_engine.h"

enum {
    SFX_NONE,
    SFX_HIT_LIGHT,      /* "kurzer Schnitt" (COMBAT_SPEC 12) */
    SFX_HIT_HEAVY,      /* "tiefer Schlag" */
    SFX_HIT_HEAVY_LOW,  /*   its low layer */
    SFX_BLOCK,
    SFX_PARRY,          /* "Metallklang" */
    SFX_PERFECT_PARRY,  /* "heller" */
    SFX_PERFECT_RING,   /*   its high layer */
    SFX_DODGE,
    SFX_PERFECT_DODGE,
    SFX_STAGGER,        /* "Brechgeräusch" */
    SFX_FINISHER,       /* "eigener Klang" */
    SFX_FINISHER_LOW,
    SFX_OD_ON,          /* "Ton fällt eine Oktave" */
    SFX_OD_OFF,
    SFX_PLAYER_HURT,    /* "Schmerzton" */
    SFX_DEATH,
    SFX_DANGER,         /* red flash + tone: unparryable attack (COMBAT_SPEC 9) */
    SFX_WAVE_CLEAR,
    SFX_SHOT,           /* pistol (4.4) */
    SFX_RELOAD,
    SFX_LASER,          /* Gunslinger starts aiming (spec 9) */
    SFX_HACK_UP,        /* the player's upload starts (spec 6) */
    SFX_HACK_DONE,      /* an upload lands */
    SFX_HACK_ABORT,     /* an upload breaks, or no hack (hint) */
    SFX_HACK_WARN,      /* violet ring: an enemy hacks the player (spec 7, 9) */
    /* B21 shared ids (placeholder sounds; the audio agent shapes them) */
    SFX_BOSS_PHASE,     /* the boss enters its next phase */
    SFX_BOSS_ROAR,      /* the boss's big telegraph */
    SFX_ALARM,          /* Infiltration alarm starts */
    SFX_CAM_OFF,        /* a camera goes blind / dies */
    SFX_TAKEDOWN,       /* silent takedown */
    SFX_BUY,            /* a purchase or an unlock in a shop / the hub */
    SFX_DOOR,           /* a door opens */
    SFX_MENU_MOVE,
    SFX_MENU_OK,
    SFX_HORN,           /* B23 C77: a car stops for the player (on screen only) */
    SFX_COUNT
};

#define SYNTH_RATE   44100
#define SYNTH_VOICES 12
#define SYNTH_QUEUE  64
#define SYNTH_PEAK   30000      /* output never exceeds this */

#define SYNTH_CHUNK  256        /* music is rendered in chunks of this many samples */

typedef struct {
    int on, id, wave, wave2, len, len2, pos, att, jump_at, curve;
    float ph, f, fmul, vol, hold, lp, lpz;      /* layer A */
    float ph2, f2, f2mul, vol2, hold2;          /* layer B */
    float jump, vib, vibinc, vibph;
} SynthVoice;

typedef struct {
    SynthVoice v[SYNTH_VOICES];
    volatile int q[SYNTH_QUEUE];
    volatile int head, tail;          /* producer writes head, consumer writes tail */
    volatile int pitch_pct;           /* 100 normal, 50 = an octave lower (Overdrive) */
    volatile int volume_pct;
    volatile int music_want;          /* MusicTrack, written by the main thread */
    uint32_t seed;
    Music mus;                        /* audio thread only */
    float mbuf[SYNTH_CHUNK];
} Synth;

/* One effect (E1). Layer A: wave, pitch f0 -> f1 (exponential), dur seconds, vol. Optional:
 * curve = decay exponent 1..4 (0 means 2), att = attack seconds (0 = 1.5 ms), jump = pitch factor
 * from jump_t (fraction of dur) on, vib_hz / vib = pitch wobble (rate, depth as a fraction),
 * lp = low-pass 0..1 on layer A (1 = off, small = dark noise). Layer B (vol2 > 0): wave2,
 * pitch g0 -> g1, its own length dur2 (<= dur), same curve. */
typedef struct {
    int wave; float f0, f1, dur, vol;
    int curve; float att, jump_t, jump, vib_hz, vib, lp;
    int wave2; float g0, g1, dur2, vol2;
} SfxDef;
extern const SfxDef g_sfx[SFX_COUNT];
enum { W_SQUARE, W_SAW, W_NOISE, W_SINE, W_TRI };

void synth_init(Synth *s);
/* main thread: queue an effect; returns 0 when the queue is full */
int  synth_play(Synth *s, int id);
/* audio thread: start queued effects, then mix n stereo frames into out (2*n shorts) */
void synth_render(Synth *s, short *out, int n);
int  synth_active(const Synth *s);
/* main thread: the music track that should play (MUS_NONE fades out) */
void synth_music(Synth *s, int track);
