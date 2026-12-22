/* Quickhacks (docs/COMBAT_SPEC.md 6, 7; proposals V24-V33 in section 20).
 *
 * Part of the shared combat core: the player and every enemy hack with the same rules. A hack is
 * not an action: the hacker keeps moving and fighting while the upload runs (spec 6). The upload,
 * the effects and the RAM all count in the actor's own time (spec 8.1).
 *
 * Order inside combat_step (spec 2, step 8, after all hits of the step):
 *   timers of running effects -> aborts caused by this step's hits -> new uploads -> progress. */
#include <math.h>
#include "combat/combat.h"

#define HACK_SIGHT        300.0f   /* V27: no cover yet; farther than the lock range counts as no sight */
#define HACK_BLIND_FRAMES 30       /* spec 6 */
#define RAM_REGEN_FRAMES  120      /* spec 6: 1 RAM per 120 frames */
#define BLOCK_GUN_FRAMES  240
#define SHORT_DMG         20
#define SHORT_POISE       40
#define MACHINE_FACTOR    2
#define OD_FREEZE_FRAMES  30
#define OD_BLOCK_FRAMES   300
#define JAM_FRAMES        180      /* spec 7 */
#define INTERRUPT_POISE   10       /* 5.2, as in combat.c */
#define STAGGER_DAMAGE    125
#define B_HACK            6        /* intent bit of IN_HACK */

const HackDef g_hacks[HACK_COUNT] = {
    [HACK_NONE]          = { "",               0, 0  },
    [HACK_WEAPON_BLOCK]  = { "BLOCK WEAPON",   3, 30 },
    [HACK_SHORT_CIRCUIT] = { "SHORT CIRCUIT",  4, 45 },
    [HACK_OD_BREAK]      = { "OVERDRIVE BREAK", 5, 15 },
    [HACK_OPTICS]        = { "JAM OPTICS",     4, 60 },   /* V30: the enemies' hack */
};

int hack_progress_pct(const Actor *a) {
    if (a->hack == HACK_NONE) return -1;
    int32_t len = g_hacks[a->hack].upload * FX_ONE;
    int pct = (int)((int64_t)a->hack_t * 100 / len);
    return pct > 100 ? 100 : pct;
}

void hack_intent(Actor *a, const Intent *in) {
    if (!(in->pressed & IN_HACK)) return;
    a->hack_req = in->hack ? in->hack : (uint8_t)HACK_WEAPON_BLOCK;
    a->hack_req_at = (uint8_t)in->hack_at;
}

static void clear(Actor *a) {
    a->hack = HACK_NONE;
    a->hack_target = -1;
    a->hack_paid = 0;
    a->hack_t = a->hack_blind = 0;
}

/* V26: half the paid RAM is lost, the other half (rounded up) comes back */
static void abort_upload(Combat *c, int i) {
    Actor *a = &c->a[i];
    if (a->hack == HACK_NONE) return;
    int back = a->alive ? (a->hack_paid + 1) / 2 : 0;
    a->ram += back;
    if (a->ram > a->ram_max) a->ram = a->ram_max;
    cb_emit(c, EV_HACK_ABORT, i, a->hack_target, back);
    clear(a);
}

static void tick(int32_t *v, int32_t dt) { if (*v > 0) { *v -= dt; if (*v < 0) *v = 0; } }

static float dist2(const Actor *a, const Actor *b) {
    float dx = b->x - a->x, dy = b->y - a->y;
    return dx * dx + dy * dy;
}

/* ------------------------------------------------------------------ effects (spec 6 table, 7) */

static void short_circuit(Combat *c, int att, int j) {
    Actor *b = &c->a[j];
    int k = b->machine ? MACHINE_FACTOR : 1;
    int dmg = SHORT_DMG * k, pd = SHORT_POISE * k;
    /* V28: the damage formula of 5.3 (stagger bonus, armor), no crit; no guard, dodge or hitstop */
    int was_staggered = b->act == ACT_STAGGER;
    if (was_staggered) dmg = dmg * STAGGER_DAMAGE / 100;
    int armor = b->armor > 0 ? b->armor : 0;
    dmg = (dmg * 100 + (100 + armor) / 2) / (100 + armor);
    if (dmg < 1) dmg = 1;
    b->hp -= dmg;
    cb_emit(c, EV_HIT, att, j, dmg);
    int in_startup = combat_phase(b) == 0;
    int superarmor = in_startup && b->act <= ACT_DASH_ATTACK && (b->moves->act[b->act].flags & AF_SUPERARMOR);
    if (superarmor) pd /= 2;
    if (b->poise_max > 0) { b->poise -= pd * FX_ONE; b->poise_idle = -b->time; }
    cb_kill_check(c, att, j);
    if (!b->alive) return;
    if (b->hack != HACK_NONE && pd > 0) abort_upload(c, j);        /* spec 6: poise damage breaks its upload */
    if (b->poise_max > 0 && b->poise <= 0 && !was_staggered) cb_stagger(c, j, b->stagger_frames);
    else if (b->poise_max <= 0 && b->machine && !was_staggered) cb_stagger(c, j, b->stagger_frames);   /* spec 11: drone */
    else if (in_startup && !superarmor && pd >= INTERRUPT_POISE) { cb_emit(c, EV_INTERRUPT, att, j, 0); cb_idle(b); }
}

static void land(Combat *c, int i) {
    Actor *a = &c->a[i];
    int j = a->hack_target;
    Actor *b = &c->a[j];
    HackId h = a->hack;
    clear(a);
    cb_emit(c, EV_HACK_DONE, i, j, h);
    switch (h) {
    case HACK_WEAPON_BLOCK:          /* the gun is dead; a shot being aimed or fired stops (V29) */
        b->gun_block = BLOCK_GUN_FRAMES * FX_ONE;
        if (b->act == ACT_SHOOT) cb_idle(b);
        break;
    case HACK_SHORT_CIRCUIT:
        short_circuit(c, i, j);
        break;
    case HACK_OD_BREAK:              /* V29: running Overdrive ends, energy halved, 30 frames frozen; always 300 blocked */
        if (b->od_active) {
            b->od_active = 0;
            b->od_invuln = 0;
            b->od /= 2;
            b->od_cooldown = 60 * FX_ONE;
            cb_emit(c, EV_OVERDRIVE_OFF, j, j, 0);
            cb_freeze(b, OD_FREEZE_FRAMES);
        }
        b->od_block = OD_BLOCK_FRAMES * FX_ONE;
        abort_upload(c, j);          /* spec 7: the counter to an enemy hacker */
        break;
    case HACK_OPTICS:                /* spec 7: lock-on and aim help off */
        b->jammed = JAM_FRAMES * FX_ONE;
        b->lock = -1;
        break;
    default:
        break;
    }
}

/* ------------------------------------------------------------------ starting */

static void try_start(Combat *c, int i) {
    Actor *a = &c->a[i];
    HackId h = (HackId)a->hack_req;
    int t = a->hack_req_at ? a->hack_req_at - 1 : a->lock;
    int fail = 0;
    if (a->hack != HACK_NONE) fail = HACK_FAIL_BUSY;
    else if (h <= HACK_NONE || h >= HACK_COUNT || !(a->hacks & HACK_BIT(h))) fail = HACK_FAIL_UNKNOWN;
    else if (t < 0 || t >= c->n || t == i || !c->a[t].alive || c->a[t].team == a->team) fail = HACK_FAIL_NO_TARGET;
    else if (a->ram < g_hacks[h].ram) fail = HACK_FAIL_NO_RAM;
    if (fail) { cb_emit(c, EV_HACK_FAIL, i, t, fail); return; }
    a->ram -= g_hacks[h].ram;
    a->hack = h;
    a->hack_target = t;
    a->hack_paid = g_hacks[h].ram;
    a->hack_t = a->hack_blind = 0;
    cb_emit(c, EV_HACK_START, i, t, h);
}

/* ------------------------------------------------------------------ the step */

void hack_update(Combat *c, const int32_t *poise_before) {
    /* running effects and RAM count down / up in the actor's own time */
    for (int i = 0; i < c->n; i++) {
        Actor *a = &c->a[i];
        if (!a->alive) continue;
        tick(&a->gun_block, a->time);
        tick(&a->od_block, a->time);
        tick(&a->jammed, a->time);
        if (a->jammed > 0) a->lock = -1;
        if (a->ram < a->ram_max) {
            a->ram_regen += a->time;
            if (a->ram_regen >= RAM_REGEN_FRAMES * FX_ONE) { a->ram++; a->ram_regen -= RAM_REGEN_FRAMES * FX_ONE; }
        } else {
            a->ram_regen = 0;
        }
    }
    /* aborts: the hacker took poise damage, is staggered or frozen, died; the target died or
     * was out of sight for 30 of the hacker's frames */
    for (int i = 0; i < c->n; i++) {
        Actor *a = &c->a[i];
        if (a->hack == HACK_NONE) continue;
        const Actor *b = &c->a[a->hack_target];
        if (!a->alive || a->poise < poise_before[i] || a->act == ACT_STAGGER || a->act == ACT_RECOIL || !b->alive) {
            abort_upload(c, i);
            continue;
        }
        if (dist2(a, b) > HACK_SIGHT * HACK_SIGHT) a->hack_blind += a->time;
        else a->hack_blind = 0;
        if (a->hack_blind >= HACK_BLIND_FRAMES * FX_ONE) abort_upload(c, i);
    }
    /* new uploads, then progress; a press waits in the buffer while the actor is frozen in time */
    for (int i = 0; i < c->n; i++) {
        Actor *a = &c->a[i];
        if (!a->alive || a->time == 0) continue;
        if (a->buf_age[B_HACK] && a->act != ACT_STAGGER && a->act != ACT_RECOIL) {
            a->buf_age[B_HACK] = 0;
            try_start(c, i);
        }
        if (a->hack == HACK_NONE) continue;
        a->hack_t += a->time;
        if (a->hack_t >= g_hacks[a->hack].upload * FX_ONE) land(c, i);
    }
}
