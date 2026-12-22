/* Saving the log before the PSP sleeps, without racing the main thread.
 *
 * The power callback runs on its own thread and may interrupt the main thread in the middle
 * of a log_write. So the callback only raises a request and waits (bounded) until the main
 * loop, at the top of a frame where no log write is in progress, has saved the log and
 * acknowledged. Pure C, unit-tested on the PC; the waiting itself lives in main.c. */
#ifndef CORE_SLEEP_SAVE_H
#define CORE_SLEEP_SAVE_H

/* the power flags this module cares about; main.c checks they equal psppower.h */
enum {
    PWR_POWER_SWITCH = (int)0x80000000u,
    PWR_STANDBY      = 0x00080000,
    PWR_RESUMING     = 0x00020000,
    PWR_SUSPENDING   = 0x00010000,
};

typedef struct { volatile unsigned requested, done; } SaveRequest;

/* the console is about to sleep or switch off */
int  power_event_is_sleep(unsigned flags);
/* callback side */
void save_request(SaveRequest *r);
int  save_request_done(const SaveRequest *r);
/* main-loop side: returns 1 once if a save is owed; call save_request_ack after saving */
int  save_request_pending(const SaveRequest *r);
void save_request_ack(SaveRequest *r);

#endif
