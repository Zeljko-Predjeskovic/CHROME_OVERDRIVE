/* Meta progression (ROADMAP Phase 2: "one permanent unlock"; R34-R38 in docs/RUN_SPEC.md).
 * What survives a run: total kills, runs started / won, the deepest room reached and the
 * unlocked perks. Serialized to a fixed 32-byte buffer with magic, version and checksum;
 * a short, corrupt or unknown buffer gives a fresh state and never crashes.
 * Pure C: the Memory Stick file is in core/meta_file.c. */
#ifndef RUN_META_H
#define RUN_META_H
#include <stdint.h>

#define META_VERSION       1
#define META_BYTES         32
#define META_UNLOCK_KILLS  40       /* R35: total kills over all runs that unlock the perk */
#define META_PERK_OD       50       /* R34: Overdrive energy every run starts with, once unlocked */

enum { META_UNLOCK_OD_START = 1u << 0 };   /* "OVERCLOCKED START" */

typedef struct {
    uint32_t total_kills, runs, wins, best_depth, unlocks;
} MetaState;

void meta_fresh(MetaState *m);
/* adds one finished run; returns the unlock bits that are new now (for the banner) */
uint32_t meta_end_run(MetaState *m, int kills, int won, int depth);
int  meta_has(const MetaState *m, uint32_t unlock);
/* buffer of META_BYTES; returns bytes written */
int  meta_serialize(const MetaState *m, uint8_t *buf, int cap);
/* returns 1 if the buffer was a valid save; else 0 and *m is fresh */
int  meta_deserialize(MetaState *m, const uint8_t *buf, int len);

#endif
