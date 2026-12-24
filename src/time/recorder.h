/* TIME_SPEC Z1 (T25-T27): the recorder. One figure's state per frame - what drawing it needs, not
 * the whole simulation - kept compact so a whole game fits (T25: 12-16 bytes raw, 4-6 coded).
 * Coding: a keyframe (the full TimeFrame) every TIME_KEY_EVERY frames, in between one header byte
 * with a bit per field group that differs from its prediction, then those groups as zigzag varints.
 * Predictions: position moves on at the last step's speed, the action frame counts on while the
 * action stays, everything else stays. Any frame is reached from its keyframe in < TIME_KEY_EVERY
 * steps, so playback runs forwards and backwards (T27) at the same cost. Pure C, no allocation:
 * the caller gives the memory. */
#ifndef TIME_RECORDER_H
#define TIME_RECORDER_H
#include <stdint.h>
#include "combat/combat.h"
#include "game/anim.h"

#define TIME_POS_SCALE 4          /* positions in quarter E (+-8191 E) */
#define TIME_KEY_EVERY 64

enum {                            /* TimeFrame.flags */
    TF_ALIVE = 1, TF_MOVING = 2, TF_HOVER = 4, TF_FLIES_HIGH = 8, TF_OD = 16,
};

typedef struct {
    int16_t x, y;                 /* E * TIME_POS_SCALE */
    uint8_t face;                 /* facing angle, 256 steps (0 = +x, 64 = +y) */
    uint8_t act;                  /* ActionId */
    uint16_t frame;               /* Actor.frame */
    uint16_t len;                 /* Actor.act_len in frames */
    uint16_t hp;
    uint8_t melee, gun;           /* WeaponId + 1, 0 = none */
    uint8_t hack;                 /* HackId */
    uint8_t flags;                /* TF_* */
    uint8_t parry_t;              /* Game.parry_t of the figure */
    uint8_t set;                  /* AnimSet (Z2: filled by the caller, anim_set_of) */
} TimeFrame;

typedef struct {
    uint8_t *buf;                 /* the coded stream */
    uint32_t cap, used;
    uint32_t *key;                /* byte offset of every keyframe */
    int key_cap;
    int frames;                   /* frames recorded */
    TimeFrame last, prev;         /* the coder's state: the last two frames */
    /* playback cache: one decoded block, so stepping backwards costs no more than forwards */
    int cache_block, cache_n;     /* block in the cache, frames of it decoded */
    TimeFrame cache[TIME_KEY_EVERY];
} TimeRec;

/* the frame of an actor (moving: walking this frame; parry_t: Game.parry_t of it) */
void time_frame_of(const Actor *a, int moving, int parry_t, TimeFrame *out);
/* an Actor and the AnimCtx fields it needs, rebuilt from a frame for drawing a recorded figure */
void time_actor_of(const TimeFrame *f, Actor *a, AnimCtx *c);   /* c: all zero but set, moving, parry_t, dead_t */

void time_rec_init(TimeRec *r, uint8_t *buf, uint32_t cap, uint32_t *key, int key_cap);
/* 1 = stored, 0 = full (nothing changed) */
int  time_rec_push(TimeRec *r, const TimeFrame *f);
/* frame t (0 .. frames-1) into *out; 0 if out of range */
int  time_rec_get(TimeRec *r, int t, TimeFrame *out);
#endif
