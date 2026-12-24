/* TIME_SPEC Z0 (T28): the determinism gate. Plays a section with some input source, records every
 * frame's input and a copy of the whole Game every `every` frames, starts the section again from the
 * same seed, feeds the recorded input back and compares the Game byte for byte at each checkpoint.
 * Pure C on the host: no PSP calls. Used by tests/test_determinism.c. */
#ifndef TIME_DETERMINISM_H
#define TIME_DETERMINISM_H
#include <stddef.h>
#include <stdint.h>
#include "game/game.h"

typedef struct { uint16_t held; uint8_t lx, ly; } DetInput;   /* one frame of the pad: 4 bytes */

/* sets up the section on a game_init'ed Game */
typedef void (*DetStartFn)(Game *g, uint32_t seed);
/* the input for this frame (the bot, or a scripted walker); st is the source's own state */
typedef unsigned (*DetInputFn)(void *st, const Game *g, int *lx, int *ly);

typedef struct {
    int frames, checkpoints;       /* frames played, checkpoints compared */
    int first_bad_frame;           /* -1 = every checkpoint matched */
    size_t first_bad_offset;       /* byte offset into Game of the first difference */
    const char *first_bad_field;   /* the Game member holding that byte */
    uint32_t hash;                 /* FNV-1a of the final Game, the same in both passes when it holds */
} DetResult;

/* the Game member at a byte offset (diagnostics) */
const char *det_field_at(size_t off);
/* FNV-1a of the whole Game: for checks inside one process (it hashes pointers too, and their values
 * differ from process to process and from Mac to PSP) */
uint32_t det_hash(const Game *g);
/* FNV-1a of the values that matter, without pointers or padding: the same on every machine that
 * computes the same game (Mac against PSP, T36) */
uint32_t det_digest(const Game *g);
/* checkpoints of a section: frame 0 (after start) and after every `every` frames */
int det_snap_count(int frames, int every);
/* pass 1 (record): plays with `in`, fills inputs[frames] and snaps[det_snap_count]; returns its hash */
uint32_t det_record(Game *g, DetStartFn start, uint32_t seed, DetInputFn in, void *st,
                    int frames, int every, DetInput *inputs, Game *snaps);
/* pass 2 (replay): starts again, feeds `inputs`, compares with `snaps` */
DetResult det_replay(Game *g, DetStartFn start, uint32_t seed, const DetInput *inputs, int frames,
                     int every, const Game *snaps);

/* the same with a hash per checkpoint instead of a copy (4 bytes instead of 30 KB: for the PSP) */
uint32_t det_record_hashes(Game *g, DetStartFn start, uint32_t seed, DetInputFn in, void *st,
                           int frames, int every, DetInput *inputs, uint32_t *hashes);
DetResult det_replay_hashes(Game *g, DetStartFn start, uint32_t seed, const DetInput *inputs, int frames,
                            int every, const uint32_t *hashes);
#endif
