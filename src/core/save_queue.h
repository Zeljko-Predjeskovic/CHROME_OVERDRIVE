/* B24: the meta save leaves the main loop. Build 23 on a PSP-3000: every meta save froze the game for
 * 8-9 vblanks (~150 ms of Memory Stick opens and writes), and the city saves every 2 game hours
 * (60 s). The main loop now only copies the state into this queue; a low-priority thread writes it.
 * Pure state machine (no PSP calls), shared by both threads through `state`:
 *   IDLE -offer(main)-> QUEUED -take(worker)-> WRITING -finish(worker)-> DONE -collect(main)-> IDLE
 * One save at a time; while one is under way a new offer is refused and the caller keeps its dirty
 * flag, so the newest state goes out with the next offer. */
#ifndef CORE_SAVE_QUEUE_H
#define CORE_SAVE_QUEUE_H
#include "run/meta.h"

enum { SQ_IDLE, SQ_QUEUED, SQ_WRITING, SQ_DONE };

typedef struct {
    volatile int state;
    int result;          /* bytes written or < 0, valid in SQ_DONE */
    MetaState snap;      /* the state being written: a copy, so the game may change its own */
} SaveQueue;

void save_queue_init(SaveQueue *q);
int  save_queue_offer(SaveQueue *q, const MetaState *m);    /* main: 1 = taken (copy made), 0 = busy */
int  save_queue_take(SaveQueue *q);                         /* worker: 1 = there is a save to write */
void save_queue_finish(SaveQueue *q, int result);           /* worker: the write is over */
int  save_queue_collect(SaveQueue *q, int *result);         /* main: 1 = a save finished (result set) */
int  save_queue_idle(const SaveQueue *q);                   /* nothing queued or being written */
#endif
