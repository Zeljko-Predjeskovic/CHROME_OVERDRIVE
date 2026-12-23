/* Rules for upgrades and cyberware (COMBAT_SPEC 22, proposals V46-V60; Build 16).
 *
 * Part of the shared combat core: every rule here reads the carrier's ActorMods, so an enemy with
 * the same modifiers fights by the same rules. combat.c calls these from small hooks:
 *   shock trail (V50)    a dash leaves its path behind; enemies touching it take damage once
 *   shock wave (V52)     a fully charged heavy hits everybody around at its first active frame
 *   weak spots (V53)     back and attack startup; hits there always crit
 *   bullet reflection (V51), parry heal, arm blade data (V55).
 * Pure C, no PSP calls. */
#include <math.h>
#include "combat/combat.h"
#include "combat/combat_internal.h"

#define TRAIL_FRAMES   40                       /* V50: own frames from the dash start */
#define TRAIL_REACH    (CB_BODY_RADIUS + 4.0f)  /* a body this close to the path touches it */
#define WAVE_RANGE     72.0f                    /* V52 */
#define WAVE_DMG       12
#define WAVE_POISE     25
#define WAVE_KNOCK     16.0f
#define WAVE_SHOW      20                       /* frames the ring is drawn */
#define WAVE_DONE      (1u << 31)               /* hit_mask bit: this heavy already sent its wave */
#define INTERRUPT_POISE 10                      /* 5.2 */
#define STAGGER_DAMAGE 125

/* V55 Scythe arm blade: a short lunge, the same data for every carrier (not part of a moveset)
 *                              startup active recovery damage poise hitstop step  range arc  flags cancel knock */
const ActionDef g_arm_blade = { 6,      4,     18,      14,    20,   4,      40,   36,   90,  0,    8,     8 };

int cb_armor(const Actor *a) {
    int v = a->armor + a->mods.armor_bonus;
    return v > 0 ? v : 0;
}

/* ------------------------------------------------------------------ weak spots (V53) */

int cb_weak_dir(const Combat *c, int att, int def, float fx, float fy) {
    if (att < 0 || att >= c->n || def < 0 || def >= c->n) return 0;
    const Actor *a = &c->a[att], *b = &c->a[def];
    if (!(a->mods.flags & AMF_WEAKSPOTS) || !b->alive) return 0;
    if (fx * b->face_x + fy * b->face_y < 0) return 1;   /* the back: outside the front half */
    return combat_phase(b) == 0;                          /* an attack or shot in its startup */
}

int combat_weak_spot(const Combat *c, int att, int def) {
    if (att < 0 || att >= c->n || def < 0 || def >= c->n) return 0;
    return cb_weak_dir(c, att, def, c->a[att].x - c->a[def].x, c->a[att].y - c->a[def].y);
}

/* ------------------------------------------------------------------ shock trail (V50) */

void cb_trail_start(Actor *a) {
    if (!(a->mods.flags & AMF_SHOCK_TRAIL)) return;
    a->trail_x0 = a->trail_x1 = a->x;
    a->trail_y0 = a->trail_y1 = a->y;
    a->trail_left = TRAIL_FRAMES * FX_ONE;
    a->trail_hit = 0;
}

static float seg_dist2(float px, float py, float x0, float y0, float x1, float y1) {
    float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy, t = 0;
    if (l2 > 0.0001f) {
        t = ((px - x0) * dx + (py - y0) * dy) / l2;
        if (t < 0) t = 0;
        if (t > 1) t = 1;
    }
    float ex = x0 + dx * t - px, ey = y0 + dy * t - py;
    return ex * ex + ey * ey;
}

static void add_hit(CbHit *hits, int *n, int att, int def, int kind) {
    if (*n < CB_MAX_HITS) hits[(*n)++] = (CbHit){ att, def, kind };
}

void cb_trail_hits(Combat *c, int i, CbHit *hits, int *n) {
    Actor *a = &c->a[i];
    if (a->trail_left <= 0) return;
    for (int j = 0; j < c->n; j++) {
        const Actor *b = &c->a[j];
        if (j == i || !b->alive || b->team == a->team || (a->trail_hit & (1u << j))) continue;
        if (combat_flies_high(b)) continue;                 /* on the ground: a hovering drone is above it */
        float tr = TRAIL_REACH + b->hurt;                    /* V61 */
        if (seg_dist2(b->x, b->y, a->trail_x0, a->trail_y0, a->trail_x1, a->trail_y1) > tr * tr) continue;
        a->trail_hit |= 1u << j;
        add_hit(hits, n, i, j, HK_TRAIL);
    }
}

/* ------------------------------------------------------------------ shock wave (V52) */

void cb_wave_hits(Combat *c, int i, CbHit *hits, int *n) {
    Actor *a = &c->a[i];
    const Moveset *m = a->moves;
    if (!(a->mods.flags & AMF_HEAVY_WAVE) || a->act != ACT_HEAVY || (a->hit_mask & WAVE_DONE)) return;
    if (!m || m->charge_max <= 0 || combat_charge_level(a) < (m->charge_levels > 0 ? m->charge_levels : 1)) return;
    a->hit_mask |= WAVE_DONE;
    a->wave_left = WAVE_SHOW * FX_ONE;
    a->wave_x = a->x; a->wave_y = a->y;
    for (int j = 0; j < c->n; j++) {
        const Actor *b = &c->a[j];
        if (j == i || !b->alive || b->team == a->team || (a->hit_mask & (1u << j))) continue;   /* the blade had it */
        if (combat_flies_high(b)) continue;
        float dx = b->x - a->x, dy = b->y - a->y, wr = WAVE_RANGE + b->hurt;   /* V61 */
        if (dx * dx + dy * dy > wr * wr) continue;
        a->hit_mask |= 1u << j;
        add_hit(hits, n, i, j, HK_WAVE);
    }
}

/* ------------------------------------------------------------------ trail and wave hits
 * Ground effects: no guard or parry, a dash's i-frames and invulnerability avoid them. Fixed
 * damage by the formula of 5.3 (stagger x1.25, armor, statuses), no crit, no modifiers, no hitstop. */
void cb_resolve_area(Combat *c, CbHit h) {
    Actor *a = &c->a[h.att], *b = &c->a[h.def];
    if (!b->alive) return;
    if (b->act == ACT_FINISHER || b->od_invuln > 0) return;
    if (cb_dodged(c, h.att, h.def)) return;
    int wave = h.kind == HK_WAVE;
    int dmg = wave ? WAVE_DMG : (a->mods.trail_dmg > 0 ? a->mods.trail_dmg : CB_TRAIL_DMG);
    int pd = wave ? WAVE_POISE : 0;
    int was_staggered = b->act == ACT_STAGGER;
    if (was_staggered) dmg = dmg * STAGGER_DAMAGE / 100;
    int armor = cb_armor(b);
    dmg = (dmg * 100 + (100 + armor) / 2) / (100 + armor);
    int taken = cb_status_taken_pct(b);
    if (taken) dmg = (dmg * (100 + taken) + 50) / 100;
    if (dmg < 1) dmg = 1;
    b->hp -= dmg;
    cb_emit(c, EV_HIT, h.att, h.def, dmg);
    int in_startup = combat_phase(b) == 0, superarmor = 0;
    if (b->act >= ACT_LIGHT1 && b->act <= ACT_DASH_ATTACK) {   /* as in 5.2: startup and active frames */
        const ActionDef *bd = &b->moves->act[b->act];
        superarmor = (bd->flags & AF_SUPERARMOR) && b->frame <= bd->startup + bd->active;
    }
    if (superarmor) pd /= 2;
    if (b->poise_max <= 0) pd = 0;
    if (pd > 0) { b->poise -= pd * FX_ONE; b->poise_idle = -b->time; }
    if (wave) {
        float dx = b->x - a->x, dy = b->y - a->y, l = sqrtf(dx * dx + dy * dy);
        if (l > 0.001f) { b->x += dx / l * WAVE_KNOCK; b->y += dy / l * WAVE_KNOCK; }
    }
    cb_kill_check(c, h.att, h.def);
    if (!b->alive) return;
    if (b->poise_max > 0 && b->poise <= 0 && !was_staggered) cb_stagger(c, h.def, b->stagger_frames);
    else if (in_startup && !superarmor && pd >= INTERRUPT_POISE) { cb_emit(c, EV_INTERRUPT, h.att, h.def, 0); cb_idle(b); }
}

/* ------------------------------------------------------------------ parry upgrades */

void cb_reflect(Combat *c, Projectile *p, int j) {
    const Actor *s = &c->a[p->owner], *b = &c->a[j];
    float dx = -p->dx, dy = -p->dy;
    if (s->alive) {   /* back at the shooter, wherever it stands now */
        float ex = s->x - p->x, ey = s->y - p->y, l = sqrtf(ex * ex + ey * ey);
        if (l > 0.001f) { dx = ex / l; dy = ey / l; }
    }
    p->owner = j;
    p->team = b->team;
    p->dx = dx; p->dy = dy;
    p->left = p->gun->range;
    p->passed = 0;
    p->reflected = 1;
}

void cb_parry_heal(Combat *c, int j) {
    Actor *b = &c->a[j];
    if (!(b->mods.flags & AMF_PARRY_HEAL) || !b->alive) return;
    int heal = b->mods.parry_heal > 0 ? b->mods.parry_heal : CB_PARRY_HEAL;
    if (b->hp + heal > b->hp_max) heal = b->hp_max - b->hp;
    if (heal <= 0) return;
    b->hp += heal;
    cb_emit(c, EV_HEAL, j, j, heal);
}
