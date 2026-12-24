/* Meta progression (ROADMAP Phase 2: "one permanent unlock"; R34-R38 in docs/RUN_SPEC.md;
 * B21: the hideout's currency DATA, records and permanent upgrades, H1-H24 in docs/HUB_SPEC.md).
 * What survives a run: total kills, runs started / won, the deepest room reached, the unlocked
 * perks, DATA, the infiltration records and the tier of every hub upgrade, and (B23) the open city's world
 * state. Serialized to a fixed 144-byte buffer (version 3, CITY_SPEC C23) with magic, version and
 * checksum; a version 2 save (64 bytes) loads with a fresh city, a version 1 save (32 bytes) still
 * loads and is migrated (H17). A short, corrupt or unknown buffer gives a
 * fresh state and never crashes. Pure C: the Memory Stick files are in core/meta_file.c, the
 * safe write order in run/meta_store.c. */
#ifndef RUN_META_H
#define RUN_META_H
#include <stdint.h>
#include "city/world.h"

#define META_VERSION       3
#define META_BYTES         144      /* version 3 (B23) */
#define META_V2_BYTES      64       /* version 2 (builds 21-22) */
#define META_V1_BYTES      32       /* version 1 (builds 14-20) */
#define META_UPG_SLOTS     12       /* tiers of the hub upgrades (HubUpgrade in game/hub.h) */
#define META_UNLOCK_KILLS  40       /* R35: total kills over all runs that unlock the perk */
#define META_PERK_OD       50       /* R34: Overdrive energy every run starts with, once unlocked */

enum { META_UNLOCK_OD_START = 1u << 0 };   /* "OVERCLOCKED START" */
/* meta_deserialize results */
enum { META_LOAD_FRESH = 0, META_LOAD_OK = 1, META_LOAD_MIGRATED = 2 };

typedef struct {
    uint32_t total_kills, runs, wins, best_depth, unlocks;
    /* B21 (version 2) */
    uint32_t data;                 /* DATA to spend in the hideout (H6) */
    uint32_t data_total;           /* DATA ever earned */
    uint32_t infil_runs, infil_wins;
    uint32_t best_infil;           /* best infiltration score 0..9 (H8) */
    uint8_t  upg[META_UPG_SLOTS];  /* tier of each hub upgrade, 0 = not bought */
    /* B23 (version 3, CITY_SPEC C23; SYSTEMS serializes it) */
    CityWorld city;
} MetaState;

void meta_fresh(MetaState *m);
/* adds one finished run; returns the unlock bits that are new now (for the banner) */
uint32_t meta_end_run(MetaState *m, int kills, int won, int depth);
/* B21: one finished infiltration (score 0..9, H8); returns the new unlock bits */
uint32_t meta_end_infil(MetaState *m, int kills, int won, int score);
int  meta_has(const MetaState *m, uint32_t unlock);
/* buffer of META_BYTES; returns bytes written */
int  meta_serialize(const MetaState *m, uint8_t *buf, int cap);
/* META_LOAD_OK for a valid version 3 save, META_LOAD_MIGRATED for a valid version 1 or 2 save
 * (every old field kept, the new ones fresh: zero, the city world_fresh), else META_LOAD_FRESH (0)
 * and *m is fresh. Out-of-range city values of a valid save are repaired (clock, reputation, job). */
int  meta_deserialize(MetaState *m, const uint8_t *buf, int len);

#endif
