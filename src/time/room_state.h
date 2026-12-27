/* TIME_SPEC Z2: the time room's small state, kept in Game (game.h). The recording itself lives in
 * time/room.c (about 100 KB, outside Game). */
#ifndef TIME_ROOM_STATE_H
#define TIME_ROOM_STATE_H
#include "combat/combat.h"

#define TR_FRAMES 1200            /* the section: 20 s recorded, then 20 s inverted */
#define TR_DONE_FRAMES 120        /* the closing banner */
#define TR_FLASH 8                /* frames of a recorded figure's hit flash */

enum { TR_OFF, TR_REC, TR_INV, TR_DONE, TR_FWD };   /* TR_FWD: K1 future room, part 2 */
enum { TR_KIND_ROOM, TR_KIND_FUTURE };              /* Z2 time room / K1 future room (TIME_SPEC 8.2) */
#define TR_FIX_MAX 8
#define TR_FIX_SLACK 120          /* K1: a fixpoint enemy must be dead this long after its time at the latest */

typedef struct {
    int phase;                    /* TR_* */
    int t;                        /* the clock on the section's time axis: up in REC, down in INV */
    int len;                      /* frames recorded */
    int done_left;                /* TR_DONE: frames of the banner left */
    int closed;                   /* TR_DONE: 1 = the inverted layer reached t = 0 (loop closed) */
    int flash[CB_MAX_ACTORS];     /* TR_INV: a recorded figure was hit at this t (T16: wound first) */
    /* K1 future room */
    int kind;                     /* TR_KIND_* */
    int nfix, fix_done_n;
    int16_t fix_t[TR_FIX_MAX];    /* when the future self killed it */
    int8_t fix_slot[TR_FIX_MAX];
    int16_t fix_done[TR_FIX_MAX]; /* when the player killed it, -1 = not yet */
    int paradoxes;
    int sync;                     /* TR_DONE: 0..100 */
} TimeRoom;
#endif
