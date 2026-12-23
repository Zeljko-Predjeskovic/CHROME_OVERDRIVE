/* Placeholder synth, grown from ECHO's audio.c: one-shot voices with a frequency sweep and a
 * squared decay. Mono, written to both channels. */
#include <math.h>
#include <string.h>
#include "audio/synth.h"

enum { W_SQUARE, W_SAW, W_NOISE, W_SINE, W_TRI };
#define TAB 1024

/*                                    wave      f0     f1    dur    vol */
const SfxDef g_sfx[SFX_COUNT] = {
    [SFX_NONE]          = { W_SINE,   1,     1,    0,     0     },
    [SFX_HIT_LIGHT]     = { W_NOISE,  7000,  2200, 0.06f, 0.30f },
    [SFX_HIT_HEAVY]     = { W_NOISE,  3500,  600,  0.16f, 0.34f },
    [SFX_HIT_HEAVY_LOW] = { W_SQUARE, 150,   45,   0.20f, 0.30f },
    [SFX_BLOCK]         = { W_SQUARE, 520,   380,  0.06f, 0.20f },
    [SFX_PARRY]         = { W_TRI,    1760,  1700, 0.28f, 0.34f },
    [SFX_PERFECT_PARRY] = { W_TRI,    2640,  2600, 0.40f, 0.34f },
    [SFX_PERFECT_RING]  = { W_SINE,   5280,  5280, 0.45f, 0.16f },
    [SFX_DODGE]         = { W_NOISE,  2400,  700,  0.12f, 0.14f },
    [SFX_PERFECT_DODGE] = { W_SINE,   700,   1400, 0.20f, 0.22f },
    [SFX_STAGGER]       = { W_NOISE,  2600,  160,  0.32f, 0.34f },
    [SFX_FINISHER]      = { W_SAW,    220,   55,   0.55f, 0.30f },
    [SFX_FINISHER_LOW]  = { W_NOISE,  5000,  120,  0.50f, 0.34f },
    [SFX_OD_ON]         = { W_SINE,   880,   440,  0.50f, 0.32f },
    [SFX_OD_OFF]        = { W_SINE,   440,   880,  0.30f, 0.22f },
    [SFX_PLAYER_HURT]   = { W_SQUARE, 260,   70,   0.22f, 0.28f },
    [SFX_DEATH]         = { W_NOISE,  2500,  40,   1.20f, 0.40f },
    [SFX_DANGER]        = { W_SQUARE, 1200,  1200, 0.18f, 0.22f },
    [SFX_WAVE_CLEAR]    = { W_SQUARE, 500,   1600, 0.35f, 0.20f },
    [SFX_SHOT]          = { W_NOISE,  9000,  1800, 0.07f, 0.26f },
    [SFX_RELOAD]        = { W_SQUARE, 900,   1300, 0.09f, 0.14f },
    [SFX_LASER]         = { W_SQUARE, 2400,  2200, 0.14f, 0.12f },
    [SFX_HACK_UP]       = { W_SQUARE, 600,   1200, 0.12f, 0.14f },
    [SFX_HACK_DONE]     = { W_TRI,    1200,  2400, 0.22f, 0.24f },
    [SFX_HACK_ABORT]    = { W_SQUARE, 700,   180,  0.18f, 0.18f },
    [SFX_HACK_WARN]     = { W_SAW,    880,   620,  0.32f, 0.20f },
    /* B21 placeholders */
    [SFX_BOSS_PHASE]    = { W_SQUARE, 220,   55,   0.60f, 0.40f },
    [SFX_BOSS_ROAR]     = { W_NOISE,  900,   200,  0.50f, 0.40f },
    [SFX_ALARM]         = { W_SQUARE, 880,   660,  0.40f, 0.30f },
    [SFX_CAM_OFF]       = { W_SINE,   1200,  200,  0.15f, 0.25f },
    [SFX_TAKEDOWN]      = { W_NOISE,  2500,  800,  0.10f, 0.25f },
    [SFX_BUY]           = { W_SINE,   900,   1800, 0.12f, 0.25f },
    [SFX_DOOR]          = { W_NOISE,  600,   300,  0.25f, 0.20f },
    [SFX_MENU_MOVE]     = { W_SQUARE, 1400,  1400, 0.03f, 0.15f },
    [SFX_MENU_OK]       = { W_SQUARE, 1000,  2000, 0.08f, 0.20f },
};

static float s_sin[TAB];

void synth_init(Synth *s) {
    memset(s, 0, sizeof(*s));
    s->pitch_pct = 100;
    s->volume_pct = 100;
    s->seed = 0x1234567u;
    if (s_sin[TAB / 4] == 0.0f)
        for (int i = 0; i < TAB; i++) s_sin[i] = sinf((float)i / TAB * 6.2831853f);
}

int synth_play(Synth *s, int id) {
    if (id <= SFX_NONE || id >= SFX_COUNT) return 0;
    int nh = (s->head + 1) % SYNTH_QUEUE;
    if (nh == s->tail) return 0;
    s->q[s->head] = id;
    s->head = nh;
    return 1;
}

static float rnd(Synth *s) {
    uint32_t x = s->seed;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    s->seed = x;
    return (float)(x & 0xFFFF) / 32768.0f - 1.0f;
}

static void start(Synth *s, int id) {
    int slot = 0, oldest = -1;
    for (int i = 0; i < SYNTH_VOICES; i++) {
        if (!s->v[i].on) { slot = i; break; }
        if (s->v[i].pos > oldest) { oldest = s->v[i].pos; slot = i; }
    }
    const SfxDef *d = &g_sfx[id];
    float p = (float)s->pitch_pct / 100.0f;
    s->v[slot] = (SynthVoice){ 1, id, d->wave, (int)(d->dur * SYNTH_RATE), 0, 0, d->f0 * p, d->f1 * p, d->vol, 0 };
}

void synth_render(Synth *s, short *out, int n) {
    while (s->tail != s->head) {
        start(s, s->q[s->tail]);
        s->tail = (s->tail + 1) % SYNTH_QUEUE;
    }
    float master = (float)SYNTH_PEAK * (float)s->volume_pct / 100.0f;
    for (int i = 0; i < n; i++) {
        float m = 0;
        for (int k = 0; k < SYNTH_VOICES; k++) {
            SynthVoice *x = &s->v[k];
            if (!x->on) continue;
            float t = (float)x->pos / (float)x->len;
            x->ph += (x->f0 + (x->f1 - x->f0) * t) / (float)SYNTH_RATE;
            if (x->ph >= 1) { x->ph -= (float)(int)x->ph; if (x->wave == W_NOISE) x->hold = rnd(s); }
            float w;
            switch (x->wave) {
            case W_SQUARE: w = x->ph < 0.5f ? 0.7f : -0.7f; break;
            case W_SAW:    w = x->ph * 2.0f - 1.0f; break;
            case W_NOISE:  w = x->hold; break;
            case W_TRI:    w = x->ph < 0.5f ? x->ph * 4.0f - 1.0f : 3.0f - x->ph * 4.0f; break;
            default:       w = s_sin[(int)(x->ph * TAB) & (TAB - 1)]; break;
            }
            float env = 1.0f - t;
            if (x->pos < 64) env *= (float)x->pos / 64.0f;   /* no click at the start */
            m += w * env * env * x->vol;
            if (++x->pos >= x->len) x->on = 0;
        }
        if (m > 1) m = 1;
        if (m < -1) m = -1;
        short o = (short)(m * master);
        out[2 * i] = o;
        out[2 * i + 1] = o;
    }
}

int synth_active(const Synth *s) {
    int n = 0;
    for (int i = 0; i < SYNTH_VOICES; i++) n += s->v[i].on;
    return n;
}
