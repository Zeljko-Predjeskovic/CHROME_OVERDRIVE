/* Status effects (status.h; COMBAT_SPEC 21, V40-V43). The table is the whole definition: the
 * rules below only read it. Timers count down by the carrier's own time (spec 8.1). */
#include <string.h>
#include "combat/combat.h"
#include "combat/combat_internal.h"

/*  id                 name            dur  stack            max move taken regen flags         dot period */
const StatusDef g_status[ST_COUNT] = {
    [ST_BURN]          = { ST_BURN,          "BURN",    180, STACK_INTENSITY, 3, 0,   0,   -100, 0,            2, 30 },
    [ST_SLOW]          = { ST_SLOW,          "SLOW",    120, STACK_REFRESH,   1, -40, 0,   0,    0,            0, 0 },
    [ST_WEAPON_BLOCKED]= { ST_WEAPON_BLOCKED,"NO GUN",  240, STACK_REFRESH,   1, 0,   0,   0,    SF_NO_SHOOT,  0, 0 },
    [ST_OPTICS_JAMMED] = { ST_OPTICS_JAMMED, "JAMMED",  180, STACK_REFRESH,   1, 0,   0,   0,    SF_NO_LOCK,   0, 0 },
    [ST_STUN]          = { ST_STUN,          "STUN",    30,  STACK_IGNORE,    1, 0,   25,  0,    SF_NO_ACT,    0, 0 },
    [ST_OD_BLOCKED]    = { ST_OD_BLOCKED,    "NO OD",   300, STACK_REFRESH,   1, 0,   0,   0,    SF_NO_OD,     0, 0 },
};

const StatusDef *status_def(StatusId id) {
    if (id <= ST_NONE || id >= ST_COUNT) return 0;
    return &g_status[id];
}

static ActiveStatus *find(Actor *a, StatusId id) {
    for (int k = 0; k < CB_MAX_STATUS; k++) if (a->st[k].id == id) return &a->st[k];
    return 0;
}
static const ActiveStatus *cfind(const Actor *a, StatusId id) { return find((Actor *)a, id); }

int combat_apply_status(Combat *c, int i, StatusId id, int src) {
    const StatusDef *d = status_def(id);
    if (!d || i < 0 || i >= c->n || !c->a[i].alive) return 0;
    Actor *a = &c->a[i];
    int32_t full = d->duration * FX_ONE;
    ActiveStatus *s = find(a, id);
    if (s) {
        switch ((StackRule)d->stack) {
        case STACK_IGNORE: return 0;
        case STACK_REFRESH: s->left = full; break;
        case STACK_EXTEND: {
            int32_t cap = full * (d->max_stacks > 1 ? d->max_stacks : 1);
            s->left += full;
            if (s->left > cap) s->left = cap;
            break;
        }
        case STACK_INTENSITY:
            if (s->stacks < d->max_stacks) s->stacks++;
            s->left = full;
            break;
        }
        s->src = (int16_t)src;
    } else {
        /* V42: a free slot, else the status that would end soonest makes room */
        for (int k = 0; k < CB_MAX_STATUS && !s; k++) if (a->st[k].id == ST_NONE) s = &a->st[k];
        if (!s) {
            s = &a->st[0];
            for (int k = 1; k < CB_MAX_STATUS; k++) if (a->st[k].left < s->left) s = &a->st[k];
            cb_emit(c, EV_STATUS_OFF, s->src, i, s->id);
        }
        *s = (ActiveStatus){ (uint8_t)id, 1, (int16_t)src, full, 0 };
    }
    if (d->flags & SF_NO_LOCK) a->lock = -1;   /* the lock drops at once */
    if ((d->flags & SF_NO_ACT) && a->act != ACT_STAGGER && a->act != ACT_FINISHER && a->act != ACT_IDLE)
        cb_cut_action(a);                      /* V43: a stun cuts what was running */
    cb_emit(c, EV_STATUS_ON, src, i, id);
    return 1;
}

int cb_apply_status_late(Combat *c, int i, StatusId id, int src) {
    int r = combat_apply_status(c, i, id, src);
    ActiveStatus *s = (i >= 0 && i < c->n) ? find(&c->a[i], id) : 0;
    if (r && s) s->left += c->a[i].time;   /* this step's tick (step 6) must not count */
    return r;
}

void cb_status_tick(Combat *c, int i) {
    Actor *a = &c->a[i];
    for (int k = 0; k < CB_MAX_STATUS; k++) {
        ActiveStatus *s = &a->st[k];
        const StatusDef *d = status_def((StatusId)s->id);
        if (!d) continue;
        if (d->dot > 0 && d->dot_period > 0) {
            s->tick += a->time;
            while (s->tick >= d->dot_period * FX_ONE && a->alive) {   /* V40: DoT ignores armor and guard */
                s->tick -= d->dot_period * FX_ONE;
                int taken = cb_status_taken_pct(a);
                int dmg = d->dot * s->stacks;
                if (taken) dmg = (dmg * (100 + taken) + 50) / 100;
                if (dmg < 1) dmg = 1;
                a->hp -= dmg;
                cb_emit(c, EV_STATUS_DMG, s->src, i, dmg);
                cb_kill_check(c, s->src, i);
            }
            if (!a->alive) return;
        }
        s->left -= a->time;
        if (s->left <= 0) {
            cb_emit(c, EV_STATUS_OFF, s->src, i, s->id);
            memset(s, 0, sizeof(*s));
        }
    }
}

int combat_status_left(const Actor *a, StatusId id) {
    const ActiveStatus *s = cfind(a, id);
    return s && id != ST_NONE ? (int)((s->left + FX_ONE - 1) / FX_ONE) : 0;
}
int combat_status_stacks(const Actor *a, StatusId id) {
    const ActiveStatus *s = cfind(a, id);
    return s && id != ST_NONE ? s->stacks : 0;
}
void combat_clear_status(Actor *a, StatusId id) {
    ActiveStatus *s = id != ST_NONE ? find(a, id) : 0;
    if (s) memset(s, 0, sizeof(*s));
}

int combat_status_flags(const Actor *a) {
    int f = 0;
    for (int k = 0; k < CB_MAX_STATUS; k++) if (a->st[k].id) f |= g_status[a->st[k].id].flags;
    return f;
}

/* percent modifiers add up; intensity stacks multiply theirs */
#define SUM_FIELD(field) \
    int p = 0; \
    for (int k = 0; k < CB_MAX_STATUS; k++) \
        if (a->st[k].id) p += g_status[a->st[k].id].field * a->st[k].stacks; \
    return p;
int cb_status_move_pct(const Actor *a)  { SUM_FIELD(move_pct) }
int cb_status_taken_pct(const Actor *a) { SUM_FIELD(dmg_taken_pct) }
int cb_status_regen_pct(const Actor *a) { SUM_FIELD(poise_regen_pct) }
