/* B24: see save_queue.h. The main thread owns IDLE -> QUEUED and DONE -> IDLE, the save thread
 * QUEUED -> WRITING -> DONE; the copy is made before `state` says QUEUED, so the thread never reads
 * a half-written snapshot (one CPU core: the store order is the program order). */
#include <string.h>
#include "core/save_queue.h"

void save_queue_init(SaveQueue *q) { memset(q, 0, sizeof(*q)); q->state = SQ_IDLE; }

int save_queue_offer(SaveQueue *q, const MetaState *m) {
    if (q->state != SQ_IDLE) return 0;
    q->snap = *m;
    q->state = SQ_QUEUED;
    return 1;
}

int save_queue_take(SaveQueue *q) {
    if (q->state != SQ_QUEUED) return 0;
    q->state = SQ_WRITING;
    return 1;
}

void save_queue_finish(SaveQueue *q, int result) {
    if (q->state != SQ_WRITING) return;
    q->result = result;
    q->state = SQ_DONE;
}

int save_queue_collect(SaveQueue *q, int *result) {
    if (q->state != SQ_DONE) return 0;
    if (result) *result = q->result;
    q->state = SQ_IDLE;
    return 1;
}

int save_queue_idle(const SaveQueue *q) { return q->state == SQ_IDLE; }
