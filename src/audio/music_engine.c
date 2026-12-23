/* Music engine (B21, docs/AUDIO_SPEC.md M1-M12). The sequencer runs inside the sample loop: each
 * deck counts down the samples of the current sixteenth step; at 0 it reads the next column of
 * the song's patterns and (re)triggers its six voices. Mono; the synth writes it to both channels. */
#include <math.h>
#include <string.h>
#include "audio/music_engine.h"

#define TAB      1024
#define BLOCK    256                /* pending track changes are looked at this often */

enum { V_PAD, V_BASS, V_ARP, V_LEAD, V_KICK, V_NOISE };

static float s_sin[TAB];
static float s_hz[128];

static void tables(void) {
    if (s_hz[69] != 0.0f) return;
    for (int i = 0; i < TAB; i++) s_sin[i] = sinf((float)i / TAB * 6.2831853f);
    for (int n = 0; n < 128; n++) s_hz[n] = 440.0f * powf(2.0f, (float)(n - 69) / 12.0f);
}

/* per-sample factor that falls to 1/1000 (-60 dB) in `secs` */
static float fall(float secs) { return secs <= 0 ? 0.0f : expf(-6.9f / (secs * (float)MUSIC_RATE)); }

int music_samples_per_step(int track) {
    if (track <= MUS_NONE || track >= MUS_COUNT || g_music[track].bpm <= 0) return 1;
    return MUSIC_RATE * 60 / (g_music[track].bpm * 4);
}
int music_song_steps(int track) {
    if (track <= MUS_NONE || track >= MUS_COUNT || !g_music[track].form) return 1;
    return (int)strlen(g_music[track].form) * MUSIC_STEPS_BAR;
}
int music_loop_step(int track) {
    if (track <= MUS_NONE || track >= MUS_COUNT) return 0;
    return g_music[track].loop_bar * MUSIC_STEPS_BAR;
}

static int step_len(const MusicDeck *d, int step) { return d->base_len + (step % 2 ? -d->sw : d->sw); }

static char pat(const char *p, int step) {
    int n = (int)strlen(p);
    return n ? p[step % n] : '.';
}
static int note_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'e') return c - 'a' + 10;
    return -1;
}
/* MIDI note of scale step n above scale degree deg, oct octaves over the root */
static int note_of(const MusicDef *t, int deg, int n, int oct) {
    int i = deg + n;
    int m = t->root + 12 * oct + 12 * (i / 7) + t->scale[i % 7];
    return m < 0 ? 0 : m > 127 ? 127 : m;
}
static float inc_of(int midi) { return s_hz[midi] / (float)MUSIC_RATE; }

static void gate_on(MusicVoice *v, float att_secs) {
    v->gate = 1;
    v->att = 1.0f / (att_secs * (float)MUSIC_RATE);
}

/* the patterns of one step */
static void do_step(MusicDeck *d) {
    const MusicDef *t = &g_music[d->track];
    int bar = d->step / MUSIC_STEPS_BAR, pos = d->step % MUSIC_STEPS_BAR;
    int sec = t->form[bar] - 'A';
    unsigned mask = sec >= 0 && sec < 8 ? t->sec[sec] : 0;
    d->chord = t->chords[bar % (int)strlen(t->chords)] - '1';
    MusicVoice *v;

    v = &d->v[V_PAD];                       /* M6: a held chord, new tones on each bar */
    if (pos == 0) {
        if (mask & ML_PAD) {
            for (int k = 0; k < 3; k++) v->inc[k] = inc_of(note_of(t, d->chord, t->pad_tones[k], t->pad_oct));
            if (!v->gate) gate_on(v, 0.35f);
        } else v->gate = 0;
    }

    v = &d->v[V_BASS];
    if (mask & ML_BASS) {
        char c = pat(t->bass, d->step);
        int n = note_val(c);
        if (n >= 0) {
            v->inc[0] = inc_of(note_of(t, d->chord, n, 0));
            gate_on(v, 0.002f);
            v->fenv = 1.0f;
        } else if (c == '.') v->gate = 0;
    } else v->gate = 0;

    v = &d->v[V_ARP];
    if (mask & ML_ARP) {
        int n = note_val(pat(t->arp, d->step));
        if (n >= 0) {
            v->inc[0] = inc_of(note_of(t, d->chord, n, t->arp_oct));
            v->gate = 0;                    /* a pluck: attack, then it only decays */
            v->env = 1.0f;
            v->att = 0;
        }
    }

    v = &d->v[V_LEAD];
    if (mask & ML_LEAD) {
        char c = pat(t->lead, d->step);
        int n = note_val(c);
        if (n >= 0) {
            v->tinc = inc_of(note_of(t, 0, n, t->lead_oct));
            if (!v->gate || v->inc[0] <= 0) v->inc[0] = v->tinc;   /* legato notes glide */
            gate_on(v, 0.012f);
        } else if (c == '.') v->gate = 0;
    } else v->gate = 0;

    if (mask & ML_KICK) {
        char c = pat(t->kick, d->step);
        if (c == 'x' || c == 'X') {
            v = &d->v[V_KICK];
            v->env = c == 'X' ? 1.0f : 0.85f;
            v->aux = 1.0f;
            v->ph[0] = 0;
        }
    }
    v = &d->v[V_NOISE];
    if (mask & ML_HATS) {
        char c = pat(t->hats, d->step);
        if (c != '.') {
            v->env = c == 'X' ? 0.6f : c == 'o' ? 0.45f : 0.35f;
            v->tone = 0;
            v->dec = c == 'o' ? fall(0.22f) : fall(0.045f);
            v->f = 0.75f;                   /* steep: only the hiss */
        }
    }
    if (mask & ML_SNARE) {
        char c = pat(t->snare, d->step);
        if (c == 'x' || c == 'X') {
            v->env = c == 'X' ? 1.0f : 0.8f;
            v->tone = 1;
            v->dec = fall(0.2f);
            v->f = 0.25f;
            v->aux = 1.0f;
            v->ph[0] = 0;
        }
    }
}

static void deck_start(MusicDeck *d, int track) {
    memset(d, 0, sizeof(*d));
    const MusicDef *t = &g_music[track];
    d->track = track;
    d->base_len = music_samples_per_step(track);
    d->sw = d->base_len * t->swing_pct / 100;
    d->rng = 0x9E3779B9u ^ (uint32_t)track * 2654435761u;
    d->dlen = t->delay_steps * d->base_len;
    if (d->dlen > MUSIC_DELAY_MAX) d->dlen = MUSIC_DELAY_MAX;
    if (d->dlen < 1) d->dlen = 1;
    /* fixed envelope factors of this song */
    d->v[V_PAD].rel = fall(1.2f);   d->v[V_PAD].dec = fall(6.0f);  d->v[V_PAD].sus = 0.75f;
    d->v[V_BASS].rel = fall(0.03f); d->v[V_BASS].dec = fall(t->bass_dec); d->v[V_BASS].sus = 0.35f;
    d->v[V_BASS].auxd = fall(t->bass_dec * 0.6f);                  /* filter envelope */
    d->v[V_ARP].rel = fall(t->arp_dec); d->v[V_ARP].dec = fall(t->arp_dec);
    d->v[V_LEAD].rel = fall(0.25f); d->v[V_LEAD].dec = fall(3.0f); d->v[V_LEAD].sus = 0.7f;
    d->v[V_KICK].dec = fall(0.32f); d->v[V_KICK].auxd = fall(0.045f);
    d->v[V_NOISE].auxd = fall(0.09f);
    d->count = step_len(d, 0);
    do_step(d);
}

void music_init(Music *m) {
    tables();
    memset(m, 0, sizeof(*m));
    m->pending = -1;
}

static int audible(const MusicDeck *d) { return d->track != MUS_NONE && (d->level > 0 || d->target > 0); }

static void apply(Music *m) {
    int t = m->want;
    MusicDeck *a = &m->d[m->cur], *b = &m->d[1 - m->cur];
    m->pending = -1;
    if (t <= MUS_NONE || t >= MUS_COUNT) { a->target = 0; b->target = 0; return; }
    if (a->track == t && audible(a)) { a->target = MUSIC_FADE; b->target = 0; return; }
    if (b->track == t && b->level > 0) { m->cur = 1 - m->cur; b->target = MUSIC_FADE; a->target = 0; return; }
    if (!audible(b)) { deck_start(b, t); b->target = MUSIC_FADE; a->target = 0; m->cur = 1 - m->cur; return; }
    if (!audible(a)) { deck_start(a, t); a->target = MUSIC_FADE; b->target = 0; return; }
    a->target = 0;                          /* both still sound: fade both, start when one is free */
    b->target = 0;
    m->pending = t;
}

void music_set(Music *m, int track) {
    if (track == m->want) return;
    m->want = track;
    apply(m);
}

static float wave(int w, float ph) {
    switch (w) {
    case MW_SQUARE: return ph < 0.5f ? 0.8f : -0.8f;
    case MW_PULSE:  return ph < 0.25f ? 0.8f : -0.8f;
    case MW_TRI:    return ph < 0.5f ? ph * 4.0f - 1.0f : 3.0f - ph * 4.0f;
    case MW_SINE:   return s_sin[(int)(ph * TAB) & (TAB - 1)];
    default:        return ph * 2.0f - 1.0f;
    }
}
static float adv(float *ph, float inc) {
    float p = *ph + inc;
    if (p >= 1.0f) p -= 1.0f;
    *ph = p;
    return p;
}
/* attack, decay toward sus while held, release after */
static float envelope(MusicVoice *v) {
    if (v->gate) {
        if (v->att > 0) {
            v->env += v->att;
            if (v->env >= 1.0f) { v->env = 1.0f; v->att = 0; }
        } else v->env = v->sus + (v->env - v->sus) * v->dec;
    } else if (v->env > 0) {
        v->env *= v->rel;
        if (v->env < 0.0001f) v->env = 0;
    }
    return v->env;
}

static void deck_render(MusicDeck *d, float *out, int n) {
    const MusicDef *t = &g_music[d->track];
    MusicVoice *pad = &d->v[V_PAD], *bass = &d->v[V_BASS], *arp = &d->v[V_ARP], *lead = &d->v[V_LEAD];
    MusicVoice *kick = &d->v[V_KICK], *nz = &d->v[V_NOISE];
    const float pcut = t->pad_cut, lcut = t->lead_cut, bcut = t->bass_cut, benv = t->bass_env;
    const float lfo_inc = 0.13f / (float)MUSIC_RATE, vib_inc = 5.2f / (float)MUSIC_RATE;
    const float arp_lp = 0.45f;
    for (int i = 0; i < n; i++) {
        if (d->level != d->target) {
            d->level += d->level < d->target ? 1 : -1;
            d->gain = (float)d->level * (1.0f / (float)MUSIC_FADE);
        }
        float g = d->gain;
        d->lfo = adv(&d->lfo, lfo_inc);
        float lfo = s_sin[(int)(d->lfo * TAB) & (TAB - 1)];
        float s = 0, send = 0;

        /* pad: three saws through a slow one-pole */
        float e = envelope(pad);
        if (e > 0) {
            float w = adv(&pad->ph[0], pad->inc[0]) + adv(&pad->ph[1], pad->inc[1]) + adv(&pad->ph[2], pad->inc[2]);
            w = (w - 1.5f) * 0.66f;
            pad->z1 += (w - pad->z1) * pcut * (1.0f + 0.4f * lfo);
            s += pad->z1 * e * t->lvl_pad;
            send += pad->z1 * e * t->lvl_pad * 0.25f;
        }
        /* bass: one oscillator through a resonant state-variable low-pass with an envelope */
        e = envelope(bass);
        if (e > 0) {
            float w = wave(t->bass_wave, adv(&bass->ph[0], bass->inc[0]));
            float f = bcut + benv * bass->fenv;
            if (f > 0.85f) f = 0.85f;
            bass->fenv *= bass->auxd;
            bass->z1 += f * bass->z2;                       /* low */
            float hp = w - bass->z1 - 0.55f * bass->z2;
            bass->z2 += f * hp;                             /* band */
            s += bass->z1 * e * t->lvl_bass;
        }
        /* arp: a pluck */
        if (arp->env > 0) {
            float w = wave(t->arp_wave, adv(&arp->ph[0], arp->inc[0]));
            arp->z1 += (w - arp->z1) * arp_lp;
            float v = arp->z1 * arp->env * t->lvl_arp;
            arp->env *= arp->dec;
            if (arp->env < 0.0001f) arp->env = 0;
            s += v;
            send += v;
        }
        /* lead: glide, vibrato, one-pole */
        e = envelope(lead);
        if (e > 0) {
            lead->inc[0] += (lead->tinc - lead->inc[0]) * 0.0015f;
            lead->aux = adv(&lead->aux, vib_inc);
            float vib = 1.0f + t->vib * s_sin[(int)(lead->aux * TAB) & (TAB - 1)];
            float w = wave(t->lead_wave, adv(&lead->ph[0], lead->inc[0] * vib));
            lead->z1 += (w - lead->z1) * lcut;
            float v = lead->z1 * e * t->lvl_lead;
            s += v;
            send += v * 0.8f;
        }
        /* kick: a sine that falls from ~170 Hz to 45 Hz */
        if (kick->env > 0) {
            float f = 45.0f + 125.0f * kick->aux;
            kick->aux *= kick->auxd;
            float w = s_sin[(int)(adv(&kick->ph[0], f / (float)MUSIC_RATE) * TAB) & (TAB - 1)];
            s += w * kick->env * t->lvl_kick;
            kick->env *= kick->dec;
            if (kick->env < 0.0001f) kick->env = 0;
        }
        /* noise: hats (high-passed hiss) and snare (hiss + a short body) */
        if (nz->env > 0) {
            uint32_t x = d->rng;
            x ^= x << 13; x ^= x >> 17; x ^= x << 5;
            d->rng = x;
            float w = (float)(int32_t)x * (1.0f / 2147483648.0f);
            nz->z1 += (w - nz->z1) * nz->f;
            float v = (w - nz->z1) * 0.8f;
            if (nz->tone > 0) {
                v += s_sin[(int)(adv(&nz->ph[0], 185.0f / (float)MUSIC_RATE) * TAB) & (TAB - 1)] * nz->aux * 0.7f;
                nz->aux *= nz->auxd;
            }
            s += v * nz->env * t->lvl_noise;
            nz->env *= nz->dec;
            if (nz->env < 0.0001f) nz->env = 0;
        }
        /* echo */
        float dl = (float)d->dl[d->dpos] * (1.0f / 16384.0f);
        float fb = send + dl * t->delay_fb;
        if (fb > 1.9f) fb = 1.9f;
        if (fb < -1.9f) fb = -1.9f;
        d->dl[d->dpos] = (int16_t)(fb * 16384.0f);
        if (++d->dpos >= d->dlen) d->dpos = 0;
        s += dl * t->delay_mix;

        s *= 0.6667f;                            /* soft clip: unity for small sums, never above 1 (M5) */
        if (s > 1.0f) s = 1.0f;
        if (s < -1.0f) s = -1.0f;
        s *= 1.5f - 0.5f * s * s;
        out[i] += s * g * MUSIC_GAIN;

        if (--d->count <= 0) {               /* the next sixteenth */
            if (++d->step >= music_song_steps(d->track)) d->step = music_loop_step(d->track);
            d->count = step_len(d, d->step);
            do_step(d);
        }
    }
}

void music_render(Music *m, float *out, int n) {
    for (int done = 0; done < n; done += BLOCK) {
        int c = n - done < BLOCK ? n - done : BLOCK;
        if (m->pending >= 0) apply(m);
        for (int k = 0; k < 2; k++)
            if (audible(&m->d[k])) deck_render(&m->d[k], out + done, c);
    }
}

float music_gain_of(const Music *m, int track) {
    float g = 0;
    for (int k = 0; k < 2; k++)
        if (track > MUS_NONE && m->d[k].track == track && m->d[k].gain > g) g = m->d[k].gain;
    return g;
}

const MusicDeck *music_deck_of(const Music *m, int track) {
    if (track <= MUS_NONE) return 0;
    if (m->d[m->cur].track == track) return &m->d[m->cur];
    if (m->d[1 - m->cur].track == track) return &m->d[1 - m->cur];
    return 0;
}

int music_voices_on(const Music *m) {
    int n = 0;
    for (int k = 0; k < 2; k++) {
        if (!audible(&m->d[k])) continue;
        for (int i = 0; i < MUSIC_VOICES; i++) n += m->d[k].v[i].env > 0 || m->d[k].v[i].gate;
    }
    return n;
}
