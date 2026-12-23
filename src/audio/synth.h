/* Placeholder sound (GDD: synthesizer in code, like ECHO; samples later). Pure C: the voices, the
 * trigger queue and the mixer run on the host in the unit tests and on the PSP in the audio
 * thread (audio_psp.c). One producer (main thread) pushes ids, one consumer (audio thread) renders. */
#pragma once
#include <stdint.h>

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
    SFX_COUNT
};

#define SYNTH_RATE   44100
#define SYNTH_VOICES 12
#define SYNTH_QUEUE  64
#define SYNTH_PEAK   30000      /* output never exceeds this */

typedef struct { int on, id, wave, len, pos; float ph, f0, f1, vol, hold; } SynthVoice;

typedef struct {
    SynthVoice v[SYNTH_VOICES];
    volatile int q[SYNTH_QUEUE];
    volatile int head, tail;          /* producer writes head, consumer writes tail */
    volatile int pitch_pct;           /* 100 normal, 50 = an octave lower (Overdrive) */
    volatile int volume_pct;
    uint32_t seed;
} Synth;

typedef struct { int wave; float f0, f1, dur, vol; } SfxDef;
extern const SfxDef g_sfx[SFX_COUNT];

void synth_init(Synth *s);
/* main thread: queue an effect; returns 0 when the queue is full */
int  synth_play(Synth *s, int id);
/* audio thread: start queued effects, then mix n stereo frames into out (2*n shorts) */
void synth_render(Synth *s, short *out, int n);
int  synth_active(const Synth *s);
