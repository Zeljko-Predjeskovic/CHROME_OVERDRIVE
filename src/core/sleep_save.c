#include "core/sleep_save.h"

int power_event_is_sleep(unsigned flags) {
    /* a resume reports SUSPENDING's neighbours too; never save while waking up */
    if (flags & (unsigned)PWR_RESUMING) return 0;
    return (flags & ((unsigned)PWR_POWER_SWITCH | (unsigned)PWR_SUSPENDING | (unsigned)PWR_STANDBY)) != 0;
}

void save_request(SaveRequest *r) { r->requested = r->requested + 1; }
int save_request_done(const SaveRequest *r) { return r->done == r->requested; }
int save_request_pending(const SaveRequest *r) { return r->done != r->requested; }
void save_request_ack(SaveRequest *r) { r->done = r->requested; }
