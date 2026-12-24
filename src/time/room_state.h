/* TIME_SPEC Z2: the time room's small state, kept in Game (game.h). The recording itself lives in
 * time/room.c (about 100 KB, outside Game). */
#ifndef TIME_ROOM_STATE_H
#define TIME_ROOM_STATE_H
#include "combat/combat.h"

#define TR_FRAMES 1200            /* the section: 20 s recorded, then 20 s inverted */
#define TR_DONE_FRAMES 120        /* the closing banner */
#define TR_FLASH 8                /* frames of a recorded figure's hit flash */

enum { TR_OFF, TR_REC, TR_INV, TR_DONE };

typedef struct {
    int phase;                    /* TR_* */
    int t;                        /* the clock on the section's time axis: up in REC, down in INV */
    int len;                      /* frames recorded */
    int done_left;                /* TR_DONE: frames of the banner left */
    int closed;                   /* TR_DONE: 1 = the inverted layer reached t = 0 (loop closed) */
    int flash[CB_MAX_ACTORS];     /* TR_INV: a recorded figure was hit at this t (T16: wound first) */
} TimeRoom;
#endif
