/* Status effects as data (ROADMAP Phase 2, COMBAT_SPEC 21, proposals V40-V43).
 *
 * A status is one row of a table: how long it lasts in the carrier's OWN frames (spec 8.1: it runs
 * slower while the world is slowed by somebody's Overdrive, and pauses in hitstop), what happens when
 * it is applied again, and which modifiers it puts on the carrier while it runs. The combat core reads
 * only the table; quickhacks, cyberware and weapons apply statuses with combat_apply_status() and
 * never need their own timers. Pure data, no PSP calls. */
#ifndef COMBAT_STATUS_H
#define COMBAT_STATUS_H
#include <stdint.h>

#define CB_MAX_STATUS 4     /* active statuses per actor; when full, the one ending soonest is replaced (V42) */

typedef enum {
    ST_NONE, ST_BURN, ST_SLOW, ST_WEAPON_BLOCKED, ST_OPTICS_JAMMED, ST_STUN,
    ST_OD_BLOCKED,     /* B16, V57: "Overdrive unterbrechen" - no Overdrive for 300 own frames */
    ST_COUNT
} StatusId;

typedef enum {
    STACK_REFRESH,     /* again: the duration starts over */
    STACK_EXTEND,      /* again: the duration is added, at most max_stacks x duration */
    STACK_INTENSITY,   /* again: one more stack (up to max_stacks), duration starts over; effects x stacks */
    STACK_IGNORE,      /* again while running: nothing happens (no stun lock) */
} StackRule;

/* flags: what the carrier cannot do */
enum {
    SF_NO_SHOOT = 1,   /* no new shot; a running burst fires no more bullets */
    SF_NO_LOCK  = 2,   /* no lock-on (a running lock is dropped), no gun aim assist, no melee magnetism (V56) */
    SF_NO_ACT   = 4,   /* stunned: no new action, no walking, no Overdrive; a running action is cut off */
    SF_NO_OD    = 8,   /* B16: Overdrive cannot be switched on */
};

typedef struct {
    StatusId id;
    const char *name;          /* HUD text */
    int16_t duration;          /* own frames */
    uint8_t stack;             /* StackRule */
    uint8_t max_stacks;        /* INTENSITY: stack cap; EXTEND: duration cap in durations */
    int16_t move_pct;          /* walk and dash distance, percent added (-40 = 60 % speed) */
    int16_t dmg_taken_pct;     /* damage the carrier takes from hits and DoT, percent added */
    int16_t poise_regen_pct;   /* poise regeneration, percent added (-100 = none) */
    uint8_t flags;             /* SF_* */
    int16_t dot, dot_period;   /* damage per stack every dot_period own frames (first tick after one period) */
} StatusDef;

/* one running status on an actor; id ST_NONE = free slot */
typedef struct {
    uint8_t id, stacks;
    int16_t src;               /* who applied it (kills by DoT count for them), -1 = nobody */
    int32_t left;              /* fixed: own frames left */
    int32_t tick;              /* fixed: own time since the last DoT tick */
} ActiveStatus;

extern const StatusDef g_status[ST_COUNT];
const StatusDef *status_def(StatusId id);   /* NULL for ST_NONE or out of range */

#endif
