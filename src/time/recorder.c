/* TIME_SPEC Z1: see recorder.h */
#include <math.h>
#include <string.h>
#include "time/recorder.h"
#include "combat/weapons.h"

#define TWO_PI 6.28318531f

static int16_t clamp16(float v) {
    if (v > 32767.0f) return 32767;
    if (v < -32768.0f) return -32768;
    return (int16_t)lrintf(v);
}
static uint16_t clampu16(int v) { return (uint16_t)(v < 0 ? 0 : v > 65535 ? 65535 : v); }

void time_frame_of(const Actor *a, int moving, int parry_t, TimeFrame *f) {
    memset(f, 0, sizeof(*f));
    f->x = clamp16(a->x * TIME_POS_SCALE);
    f->y = clamp16(a->y * TIME_POS_SCALE);
    f->face = (uint8_t)((int)lrintf(atan2f(a->face_y, a->face_x) * (256.0f / TWO_PI)) & 255);
    f->act = (uint8_t)a->act;
    f->frame = clampu16(a->frame);
    f->len = clampu16(a->act_len / FX_ONE);
    f->hp = clampu16(a->hp);
    f->melee = (uint8_t)(weapon_of_melee(a->moves) + 1);
    f->gun = (uint8_t)(weapon_of_gun(a->gun) + 1);
    f->hack = (uint8_t)a->hack;
    f->flags = (uint8_t)((a->alive ? TF_ALIVE : 0) | (moving ? TF_MOVING : 0) | (a->hover ? TF_HOVER : 0) |
                         (combat_flies_high(a) ? TF_FLIES_HIGH : 0) | (a->od_active ? TF_OD : 0));
    f->parry_t = (uint8_t)(parry_t < 0 ? 0 : parry_t > 255 ? 255 : parry_t);
}

void time_actor_of(const TimeFrame *f, Actor *a, AnimCtx *c) {
    memset(a, 0, sizeof(*a));
    memset(c, 0, sizeof(*c));
    a->alive = (f->flags & TF_ALIVE) != 0;
    a->x = (float)f->x / TIME_POS_SCALE;
    a->y = (float)f->y / TIME_POS_SCALE;
    float ang = (float)f->face * (TWO_PI / 256.0f);
    a->face_x = cosf(ang);
    a->face_y = sinf(ang);
    a->act = (ActionId)f->act;
    a->frame = f->frame;
    a->act_len = (int32_t)f->len * FX_ONE;
    a->hp = f->hp;
    const WeaponDef *m = f->melee ? weapon_get((WeaponId)(f->melee - 1)) : 0;
    const WeaponDef *g = f->gun ? weapon_get((WeaponId)(f->gun - 1)) : 0;
    a->moves = m ? m->melee : 0;
    a->melee[0] = a->moves;
    a->gun = g ? g->gun : 0;
    a->hack = (HackId)f->hack;
    a->hover = (f->flags & TF_HOVER) != 0;
    a->low_left = (f->flags & TF_FLIES_HIGH) ? 0 : 1;   /* combat_flies_high() gives the recorded answer */
    a->od_active = (f->flags & TF_OD) != 0;
    a->lock = a->aim_target = a->hack_target = a->finisher_target = -1;
    c->set = (AnimSet)f->set;
    c->moving = (f->flags & TF_MOVING) != 0;
    c->parry_t = f->parry_t;
    c->dead_t = a->alive ? -1 : 0;
}

/* ---- coding */
enum { G_POS = 1, G_FACE = 2, G_ACT = 4, G_FRAME = 8, G_HP = 16, G_GEAR = 32, G_LOOK = 64 };
#define MAX_DELTA 32   /* header + the largest groups, bytes */

static int put_var(uint8_t *p, int32_t v) {   /* zigzag varint */
    uint32_t u = ((uint32_t)v << 1) ^ (uint32_t)(v >> 31);
    int n = 0;
    while (u >= 0x80) { p[n++] = (uint8_t)(u | 0x80); u >>= 7; }
    p[n++] = (uint8_t)u;
    return n;
}
static int32_t get_var(const uint8_t **p) {
    uint32_t u = 0;
    int s = 0;
    uint8_t b;
    do { b = *(*p)++; u |= (uint32_t)(b & 0x7f) << s; s += 7; } while (b & 0x80);
    return (int32_t)(u >> 1) ^ -(int32_t)(u & 1);
}

/* what the next frame is expected to be, from the last two */
static void predict(const TimeFrame *last, const TimeFrame *prev, TimeFrame *p) {
    *p = *last;
    p->x = (int16_t)(2 * last->x - prev->x);
    p->y = (int16_t)(2 * last->y - prev->y);
    if (last->act == prev->act) p->frame = (uint16_t)(2 * last->frame - prev->frame);
}

static int encode(const TimeFrame *f, const TimeFrame *last, const TimeFrame *prev, uint8_t *out) {
    TimeFrame p;
    predict(last, prev, &p);
    uint8_t h = 0;
    int n = 1;
    if (f->x != p.x || f->y != p.y) {
        h |= G_POS;
        n += put_var(out + n, (int16_t)(f->x - p.x));
        n += put_var(out + n, (int16_t)(f->y - p.y));
    }
    if (f->face != p.face) { h |= G_FACE; out[n++] = f->face; }
    if (f->act != p.act || f->len != p.len) { h |= G_ACT; out[n++] = f->act; n += put_var(out + n, f->len); }
    if (f->frame != p.frame) { h |= G_FRAME; n += put_var(out + n, (int16_t)(f->frame - p.frame)); }
    if (f->hp != p.hp) { h |= G_HP; n += put_var(out + n, (int16_t)(f->hp - p.hp)); }
    if (f->melee != p.melee || f->gun != p.gun || f->hack != p.hack || f->set != p.set) {
        h |= G_GEAR; out[n++] = f->melee; out[n++] = f->gun; out[n++] = f->hack; out[n++] = f->set;
    }
    if (f->flags != p.flags || f->parry_t != p.parry_t) { h |= G_LOOK; out[n++] = f->flags; out[n++] = f->parry_t; }
    out[0] = h;
    return n;
}

static const uint8_t *decode(const uint8_t *s, const TimeFrame *last, const TimeFrame *prev, TimeFrame *f) {
    predict(last, prev, f);
    uint8_t h = *s++;
    if (h & G_POS) { f->x = (int16_t)(f->x + get_var(&s)); f->y = (int16_t)(f->y + get_var(&s)); }
    if (h & G_FACE) f->face = *s++;
    if (h & G_ACT) { f->act = *s++; f->len = (uint16_t)get_var(&s); }
    if (h & G_FRAME) f->frame = (uint16_t)(f->frame + get_var(&s));
    if (h & G_HP) f->hp = (uint16_t)(f->hp + get_var(&s));
    if (h & G_GEAR) { f->melee = s[0]; f->gun = s[1]; f->hack = s[2]; f->set = s[3]; s += 4; }
    if (h & G_LOOK) { f->flags = s[0]; f->parry_t = s[1]; s += 2; }
    return s;
}

void time_rec_init(TimeRec *r, uint8_t *buf, uint32_t cap, uint32_t *key, int key_cap) {
    memset(r, 0, sizeof(*r));
    r->buf = buf;
    r->cap = cap;
    r->key = key;
    r->key_cap = key_cap;
    r->cache_block = -1;
}

int time_rec_push(TimeRec *r, const TimeFrame *f) {
    uint8_t tmp[MAX_DELTA];
    if (r->frames % TIME_KEY_EVERY == 0) {   /* keyframe: the whole frame, the prediction starts again */
        int k = r->frames / TIME_KEY_EVERY;
        if (k >= r->key_cap || r->used + sizeof(*f) > r->cap) return 0;
        r->key[k] = r->used;
        memcpy(r->buf + r->used, f, sizeof(*f));
        r->used += (uint32_t)sizeof(*f);
        r->prev = r->last = *f;
    } else {
        int n = encode(f, &r->last, &r->prev, tmp);
        if (r->used + (uint32_t)n > r->cap) return 0;
        memcpy(r->buf + r->used, tmp, (size_t)n);
        r->used += (uint32_t)n;
        r->prev = r->last;
        r->last = *f;
    }
    r->frames++;
    return 1;
}

int time_rec_get(TimeRec *r, int t, TimeFrame *out) {
    if (t < 0 || t >= r->frames) return 0;
    int b = t / TIME_KEY_EVERY, i = t % TIME_KEY_EVERY;
    if (b != r->cache_block || i >= r->cache_n) {   /* decode the block (a new frame may have joined it) */
        int n = r->frames - b * TIME_KEY_EVERY;
        if (n > TIME_KEY_EVERY) n = TIME_KEY_EVERY;
        const uint8_t *s = r->buf + r->key[b];
        memcpy(&r->cache[0], s, sizeof(TimeFrame));
        s += sizeof(TimeFrame);
        for (int k = 1; k < n; k++)
            s = decode(s, &r->cache[k - 1], &r->cache[k > 1 ? k - 2 : 0], &r->cache[k]);
        r->cache_block = b;
        r->cache_n = n;
    }
    *out = r->cache[i];
    return 1;
}
