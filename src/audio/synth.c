/* Placeholder synth, grown from ECHO's audio.c: one-shot voices with a frequency sweep and a
 * squared decay. Mono, written to both channels. */
#include <math.h>
#include <string.h>
#include "audio/synth.h"

#define TAB 1024

/* B21 effects pass (docs/AUDIO_SPEC.md E1-E8). Layer A: wave, pitch f0 -> f1, seconds, volume;
 * then the shaping (curve, att, jump, vibrato, lp); layer B: wave2, g0 -> g1, dur2, vol2. */
#define B(w, a, b, d, v) .wave2 = w, .g0 = a, .g1 = b, .dur2 = d, .vol2 = v
const SfxDef g_sfx[SFX_COUNT] = {
    [SFX_NONE]          = { .wave = W_SINE, .f0 = 1, .f1 = 1 },
    /* combat: a bright crack plus a body; punchy = fast attack, curve 3 */
    [SFX_HIT_LIGHT]     = { W_NOISE,  7000, 2500, 0.07f, 0.30f, .curve = 3, .att = 0.0005f, B(W_TRI, 900, 300, 0.03f, 0.12f) },
    [SFX_HIT_HEAVY]     = { W_NOISE,  4000, 500,  0.18f, 0.30f, .curve = 3, .att = 0.0008f, .lp = 0.5f, B(W_SINE, 140, 50, 0.16f, 0.30f) },
    [SFX_HIT_HEAVY_LOW] = { W_SINE,   110,  40,   0.22f, 0.26f, .curve = 2 },
    [SFX_BLOCK]         = { W_SQUARE, 520,  300,  0.08f, 0.18f, .curve = 3, .att = 0.0005f, B(W_NOISE, 3000, 1500, 0.03f, 0.12f) },
    [SFX_PARRY]         = { W_TRI,    1760, 1700, 0.30f, 0.30f, .curve = 2, B(W_SQUARE, 2637, 2600, 0.12f, 0.08f) },
    [SFX_PERFECT_PARRY] = { W_TRI,    2640, 2600, 0.40f, 0.30f, .curve = 2, B(W_SINE, 3960, 3960, 0.30f, 0.12f) },
    [SFX_PERFECT_RING]  = { W_SINE,   5280, 5280, 0.45f, 0.16f, .curve = 2 },
    [SFX_DODGE]         = { W_NOISE,  2400, 700,  0.14f, 0.18f, .curve = 1, .att = 0.03f, .lp = 0.3f },
    [SFX_PERFECT_DODGE] = { W_SINE,   700,  1400, 0.20f, 0.22f, B(W_SINE, 1400, 2800, 0.20f, 0.08f) },
    [SFX_STAGGER]       = { W_NOISE,  2600, 160,  0.32f, 0.30f, .curve = 2, B(W_SQUARE, 220, 60, 0.25f, 0.16f) },
    [SFX_FINISHER]      = { W_SAW,    220,  55,   0.55f, 0.28f, .curve = 2, B(W_NOISE, 3000, 200, 0.30f, 0.20f) },
    [SFX_FINISHER_LOW]  = { W_NOISE,  5000, 120,  0.50f, 0.28f, .lp = 0.4f, B(W_SINE, 80, 30, 0.50f, 0.24f) },
    [SFX_OD_ON]         = { W_SINE,   880,  440,  0.50f, 0.30f, B(W_SAW, 440, 220, 0.50f, 0.10f) },
    [SFX_OD_OFF]        = { W_SINE,   440,  880,  0.30f, 0.22f, B(W_TRI, 220, 440, 0.30f, 0.08f) },
    [SFX_PLAYER_HURT]   = { W_SQUARE, 260,  70,   0.22f, 0.24f, .curve = 2, B(W_NOISE, 2000, 500, 0.10f, 0.15f) },
    [SFX_DEATH]         = { W_NOISE,  2500, 40,   1.20f, 0.34f, .lp = 0.6f, B(W_SAW, 220, 30, 1.00f, 0.20f) },
    [SFX_DANGER]        = { W_SQUARE, 1200, 1200, 0.18f, 0.20f, .curve = 1, .vib_hz = 30, .vib = 0.03f },
    [SFX_WAVE_CLEAR]    = { W_SQUARE, 500,  600,  0.35f, 0.18f, .jump_t = 0.4f, .jump = 1.5f, B(W_TRI, 1000, 1200, 0.35f, 0.08f) },
    [SFX_SHOT]          = { W_NOISE,  9000, 1500, 0.08f, 0.26f, .curve = 3, .att = 0.0005f, B(W_SINE, 180, 60, 0.06f, 0.24f) },
    [SFX_RELOAD]        = { W_SQUARE, 900,  1300, 0.10f, 0.14f, .jump_t = 0.5f, .jump = 1.4f, B(W_NOISE, 6000, 6000, 0.03f, 0.08f) },
    [SFX_LASER]         = { W_SQUARE, 2400, 2200, 0.14f, 0.12f, .vib_hz = 25, .vib = 0.02f },
    [SFX_HACK_UP]       = { W_SQUARE, 600,  1200, 0.12f, 0.14f, B(W_TRI, 1200, 2400, 0.12f, 0.06f) },
    [SFX_HACK_DONE]     = { W_TRI,    1200, 1200, 0.22f, 0.22f, .jump_t = 0.35f, .jump = 1.5f, B(W_SINE, 2400, 2400, 0.22f, 0.06f) },
    [SFX_HACK_ABORT]    = { W_SQUARE, 700,  180,  0.18f, 0.18f, B(W_NOISE, 800, 300, 0.12f, 0.08f) },
    [SFX_HACK_WARN]     = { W_SAW,    880,  620,  0.32f, 0.20f, .vib_hz = 12, .vib = 0.05f },
    /* B21 ids */
    [SFX_BOSS_PHASE]    = { W_SAW,    110,  55,   0.90f, 0.30f, .curve = 2, .lp = 0.3f, B(W_NOISE, 3000, 100, 0.80f, 0.28f) },
    [SFX_BOSS_ROAR]     = { W_NOISE,  900,  200,  0.70f, 0.30f, .att = 0.04f, .vib_hz = 8, .vib = 0.15f, .lp = 0.35f, B(W_SAW, 90, 55, 0.70f, 0.28f) },
    [SFX_ALARM]         = { W_SQUARE, 700,  700,  0.80f, 0.22f, .curve = 1, .att = 0.05f, .vib_hz = 3, .vib = 0.2f, .lp = 0.5f },
    [SFX_CAM_OFF]       = { W_SINE,   1600, 200,  0.30f, 0.24f, .curve = 1, B(W_NOISE, 4000, 2000, 0.05f, 0.08f) },
    [SFX_TAKEDOWN]      = { W_SINE,   160,  50,   0.14f, 0.20f, .curve = 3, .att = 0.0005f, B(W_NOISE, 1500, 400, 0.06f, 0.08f) },
    [SFX_BUY]           = { W_SQUARE, 1320, 1320, 0.25f, 0.14f, .jump_t = 0.25f, .jump = 1.335f, B(W_SINE, 2640, 2640, 0.25f, 0.06f) },
    [SFX_DOOR]          = { W_NOISE,  1200, 400,  0.45f, 0.16f, .curve = 1, .att = 0.02f, .lp = 0.25f, B(W_SINE, 90, 50, 0.15f, 0.25f) },
    [SFX_MENU_MOVE]     = { W_TRI,    1800, 1800, 0.03f, 0.10f, .curve = 3 },
    [SFX_MENU_OK]       = { W_SQUARE, 880,  880,  0.12f, 0.14f, .jump_t = 0.4f, .jump = 1.5f, B(W_TRI, 1760, 1760, 0.12f, 0.05f) },
    /* B23 C77: a car horn, two squares a major third apart, held flat, slightly dark */
    [SFX_HORN]          = { W_SQUARE, 400,  400,  0.32f, 0.16f, .curve = 1, .att = 0.01f, .lp = 0.5f, B(W_SQUARE, 500, 500, 0.32f, 0.13f) },
};
#undef B

static float s_sin[TAB];

void synth_init(Synth *s) {
    memset(s, 0, sizeof(*s));
    s->pitch_pct = 100;
    s->volume_pct = 100;
    s->seed = 0x1234567u;
    if (s_sin[TAB / 4] == 0.0f)
        for (int i = 0; i < TAB; i++) s_sin[i] = sinf((float)i / TAB * 6.2831853f);
    music_init(&s->mus);
}

int synth_play(Synth *s, int id) {
    if (id <= SFX_NONE || id >= SFX_COUNT) return 0;
    int nh = (s->head + 1) % SYNTH_QUEUE;
    if (nh == s->tail) return 0;
    s->q[s->head] = id;
    s->head = nh;
    return 1;
}

void synth_music(Synth *s, int track) { s->music_want = track; }

static float rnd(Synth *s) {
    uint32_t x = s->seed;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    s->seed = x;
    return (float)(x & 0xFFFF) / 32768.0f - 1.0f;
}

/* per-sample factor of an exponential sweep from a to b over n samples (one powf per trigger) */
static float sweep(float a, float b, int n) {
    if (a <= 0 || b <= 0 || n <= 1 || a == b) return 1.0f;
    return powf(b / a, 1.0f / (float)n);
}

static void start(Synth *s, int id) {
    int slot = 0, oldest = -1;
    for (int i = 0; i < SYNTH_VOICES; i++) {
        if (!s->v[i].on) { slot = i; break; }
        if (s->v[i].pos > oldest) { oldest = s->v[i].pos; slot = i; }
    }
    const SfxDef *d = &g_sfx[id];
    float p = (float)s->pitch_pct / 100.0f;
    SynthVoice *x = &s->v[slot];
    memset(x, 0, sizeof(*x));
    x->on = 1;
    x->id = id;
    x->wave = d->wave;
    x->len = (int)(d->dur * SYNTH_RATE);
    if (x->len < 1) x->len = 1;
    x->att = d->att > 0 ? (int)(d->att * SYNTH_RATE) : 64;   /* no click at the start */
    if (x->att >= x->len) x->att = x->len / 2 + 1;
    x->curve = d->curve > 0 ? d->curve : 2;
    x->f = d->f0 * p;
    x->fmul = sweep(d->f0, d->f1, x->len);
    x->vol = d->vol;
    x->lp = d->lp > 0 && d->lp < 1 ? d->lp : 1.0f;
    x->jump = d->jump > 0 ? d->jump : 1.0f;
    x->jump_at = d->jump > 0 ? (int)(d->jump_t * (float)x->len) : -1;
    x->vib = d->vib;
    x->vibinc = d->vib_hz / (float)SYNTH_RATE;
    if (d->vol2 > 0) {
        x->wave2 = d->wave2;
        x->len2 = (int)((d->dur2 > 0 ? d->dur2 : d->dur) * SYNTH_RATE);
        if (x->len2 > x->len) x->len2 = x->len;
        x->f2 = d->g0 * p;
        x->f2mul = sweep(d->g0, d->g1, x->len2);
        x->vol2 = d->vol2;
    }
}

static float osc(Synth *s, int wave, float *ph, float inc, float *hold) {
    *ph += inc;
    if (*ph >= 1) { *ph -= (float)(int)*ph; if (wave == W_NOISE) *hold = rnd(s); }
    switch (wave) {
    case W_SQUARE: return *ph < 0.5f ? 0.7f : -0.7f;
    case W_SAW:    return *ph * 2.0f - 1.0f;
    case W_NOISE:  return *hold;
    case W_TRI:    return *ph < 0.5f ? *ph * 4.0f - 1.0f : 3.0f - *ph * 4.0f;
    default:       return s_sin[(int)(*ph * TAB) & (TAB - 1)];
    }
}

static float shape(float u, int curve) {   /* u = 1 - t, falling 1 -> 0 */
    float e = u;
    for (int k = 1; k < curve; k++) e *= u;
    return e;
}

/* one sample of all effect voices */
static float sfx_sample(Synth *s) {
    float m = 0;
    for (int k = 0; k < SYNTH_VOICES; k++) {
        SynthVoice *x = &s->v[k];
        if (!x->on) continue;
        if (x->pos == x->jump_at) { x->f *= x->jump; x->f2 *= x->jump; }
        float f = x->f;
        if (x->vib > 0) {
            x->vibph += x->vibinc;
            if (x->vibph >= 1) x->vibph -= 1;
            f *= 1.0f + x->vib * s_sin[(int)(x->vibph * TAB) & (TAB - 1)];
        }
        float w = osc(s, x->wave, &x->ph, f / (float)SYNTH_RATE, &x->hold);
        x->lpz += (w - x->lpz) * x->lp;
        float env = shape(1.0f - (float)x->pos / (float)x->len, x->curve);
        if (x->pos < x->att) env *= (float)x->pos / (float)x->att;
        float out = x->lpz * env * x->vol;
        if (x->vol2 > 0 && x->pos < x->len2) {
            float w2 = osc(s, x->wave2, &x->ph2, x->f2 / (float)SYNTH_RATE, &x->hold2);
            float e2 = shape(1.0f - (float)x->pos / (float)x->len2, x->curve);
            if (x->pos < 64) e2 *= (float)x->pos / 64.0f;
            out += w2 * e2 * x->vol2;
            x->f2 *= x->f2mul;
        }
        m += out;
        x->f *= x->fmul;
        if (++x->pos >= x->len) x->on = 0;
    }
    return m;
}

void synth_render(Synth *s, short *out, int n) {
    while (s->tail != s->head) {
        start(s, s->q[s->tail]);
        s->tail = (s->tail + 1) % SYNTH_QUEUE;
    }
    music_set(&s->mus, s->music_want);
    float master = (float)SYNTH_PEAK * (float)s->volume_pct / 100.0f;
    for (int done = 0; done < n; done += SYNTH_CHUNK) {
        int c = n - done < SYNTH_CHUNK ? n - done : SYNTH_CHUNK;
        for (int i = 0; i < c; i++) s->mbuf[i] = 0;
        music_render(&s->mus, s->mbuf, c);
        short *o = out + 2 * done;
        for (int i = 0; i < c; i++) {
            float m = s->mbuf[i] + sfx_sample(s);
            if (m > 1) m = 1;
            if (m < -1) m = -1;
            short v = (short)(m * master);
            o[2 * i] = v;
            o[2 * i + 1] = v;
        }
    }
}

int synth_active(const Synth *s) {
    int n = 0;
    for (int i = 0; i < SYNTH_VOICES; i++) n += s->v[i].on;
    return n;
}
