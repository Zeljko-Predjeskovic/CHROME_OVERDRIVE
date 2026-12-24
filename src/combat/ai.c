/* Street Punk (COMBAT_SPEC 11): comes in groups, knife 2-hit combo, dash back, reaction 20.
 * Rules from section 10: decides every 10 frames of its own time, sees the player with a
 * delay, attacks only with one of the 2 melee tokens; the others circle at a distance. */
#include <math.h>
#include <string.h>
#include "combat/ai.h"

/* The numbers per kind live in data/enemies.json (docs/EDITOR_SPEC.md D17), read here through g_enemy
 * (src/gen/enemies_gen.c). The values quoted in the comments are the spec's at the time of the move. */
#define SEPARATION        22.0f     /* push away from other enemies closer than this */
#define STAGGER_COOLDOWN(b) (g_enemy[(b)->kind].body.stagger_cooldown)   /* 90 */

/* Street Punk (spec 11), punk.punk */
#define PK (&g_enemy[AI_STREET_PUNK].punk)
#define PUNK_ATTACK_DIST  (PK->attack_dist)     /* 26: knife reach is 28 E */
#define PUNK_STOP_DIST    (PK->stop_dist)       /* 20 */
#define WAIT_NEAR         (PK->wait_near)       /* waiting punks keep 55-85 E */
#define WAIT_FAR          (PK->wait_far)
#define COOLDOWN_MIN      (PK->cooldown_min)    /* 60 */
#define COOLDOWN_SPREAD   (PK->cooldown_spread) /* 60 */

/* Gunslinger (spec 10, 11; V14); the drone and the swarm move with the same brain, each with its own
 * row: <kind>.ranged (spec 10: ranged enemies keep 120-180 E, run closer than 70, shoot from 100-260,
 * 60-119 frames between bursts, stop backing into a wall 28 E from the edge) */
#define RG(b) (&g_enemy[(b)->kind].ranged)
#define GS (&g_enemy[AI_GUNSLINGER].gunslinger)
#define GS_DASH_DIST      (GS->dash_dist)       /* 48: closer than this it dashes to the side */
#define GS_DASH_CD        (GS->dash_cooldown)   /* 120 */
#define GS_HACK_FIRST     (GS->hack_first)      /* V31: Jam Optics not before 5 s after it appears ... */
#define GS_HACK_EVERY     (GS->hack_every)      /* ... then at most every 10 s */
#define DRONE_PERIOD      (g_enemy[AI_DRONE].drone.fire_period)   /* spec 11: one shot every 90 frames, start to start */
#define SWARM_PERIOD      (g_enemy[AI_SWARM].swarm.fire_period)   /* V66: the swarm fires like a drone, but slower: 150 */
/* reactions (body.react): Gunslinger 16 (spec 10: 12-20 per enemy), drone and swarm 12 (V19: a machine
 * reacts faster), Razor 12, boss 14; the Street Punk's is g_tune.punk_react (debug menu), 20 */

/* Razor, the elite (spec 11; V20-V22), razor.razor */
#define RZ (&g_enemy[AI_RAZOR].razor)
#define RZ_ATTACK_DIST    (RZ->attack_dist)     /* 30: katana reach is 34 E */
#define RZ_NEAR           (RZ->wait_near)       /* 45-70: without a token it circles closer than a punk */
#define RZ_FAR            (RZ->wait_far)
#define RZ_HEAVY_PCT      (RZ->heavy_pct)       /* 30 */
#define RZ_COOLDOWN_MIN   (RZ->cooldown_min)    /* 40 */
#define RZ_COOLDOWN_SPREAD (RZ->cooldown_spread) /* 40 */
#define RZ_STEP_OUT_PCT   (RZ->step_out_pct)    /* 30: dash back after the chain */
#define RZ_READ_HITS      (RZ->read_hits)       /* spec 11: after the second hit */
#define RZ_READ_QUIET     (RZ->read_quiet)      /* ... in a row: a 60-frame gap forgets them */
#define RZ_PARRY_PCT      (RZ->parry_pct)       /* 30 */
#define RZ_PARRY_REACH    (RZ->parry_reach)     /* 50 */
#define RZ_GUARD_HOLD     (RZ->guard_hold)      /* 14 */
#define RZ_OD_WARN        (RZ->od_warn)         /* spec 9: cyan glitch, 30 frames */
#define RZ_OD_FRAMES      (RZ->od_frames)       /* spec 11: overdrive 90 frames ... */
#define RZ_OD_EVERY       (RZ->od_every)        /* ... once per 20 s (1200) */
#define RZ_OD_RANGE       (RZ->od_range)        /* 150 */
#define RZ_OD_RETRY       (RZ->od_retry)        /* 120 */
#define RZ_OD_FIRST       (RZ->od_first)        /* the first overdrive not before 10 s after it appears */

/* gang leader boss (V72), boss.boss: it always holds one melee token (its adds share the other).
 * B24: the Enforcer (V80) runs the same brain with its own enforcer.boss and enforcer.phases[0] */
#define BS (&g_enemy[b->kind].boss)
#define BOSS_CHARGE_CD    (BS->charge_cooldown) /* 200: own frames from one charge to the next */
#define BOSS_SHOOT_CD     (BS->shoot_cooldown)  /* 300: ... from one barrage to the next */
#define BOSS_FIRST_CD     (BS->first_cooldown)  /* 90: the first charge / barrage of a phase not before this */
#define BOSS_NEAR         (BS->wait_near)       /* while it waits it keeps 55-90 E */
#define BOSS_FAR          (BS->wait_far)
#define BOSS_BACK_NEAR    (BS->back_near)       /* hanging back behind its gang (phases 2, 3): 120-180 E */
#define BOSS_BACK_FAR     (BS->back_far)
#define BOSS_WALL         (BS->wall_margin)     /* 28, like the Gunslinger */

/* what the boss does in each phase (boss.phases[], one row per AI_BOSS_STAGES); the frame data are
 * the phase's moveset (movesets.c). Phase 1: cleaver, charge; 2: slam, barrage; 3: fast, everything */
typedef EnemyPhase BossAi;

static uint32_t rnd(AiBrain *b) {
    uint32_t x = b->rng ? b->rng : 1u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return b->rng = x;
}

void ai_init(Ai *ai, int player) { memset(ai, 0, sizeof(*ai)); ai->player = player; }

void ai_add(Ai *ai, int actor, AiKind kind, uint32_t seed) {
    AiBrain *b = &ai->b[actor];
    memset(b, 0, sizeof(*b));
    b->kind = kind;
    b->react = (int)kind > AI_STREET_PUNK && (int)kind < AI_KIND_COUNT ? g_enemy[kind].body.react : g_tune.punk_react;
    b->rng = seed * 2654435761u + 1u;
    b->circle = (rnd(b) & 1) ? 1 : -1;
    b->think = (int32_t)(rnd(b) % AI_THINK) * FX_ONE;   /* spread the decisions over the frames */
    if (kind == AI_RAZOR) b->od_cd = RZ_OD_FIRST * FX_ONE;
    if (kind == AI_GUNSLINGER) b->hack_cd = GS_HACK_FIRST * FX_ONE;
    if (kind == AI_BOSS || kind == AI_ENFORCER) ai_boss_stage(ai, actor, 0);   /* B24: the Enforcer's one row */
}

void ai_boss_stage(Ai *ai, int actor, int stage) {
    AiBrain *b = &ai->b[actor];
    if (stage < 0) stage = 0;
    if (stage >= AI_BOSS_STAGES) stage = AI_BOSS_STAGES - 1;
    if (b->kind == AI_ENFORCER) stage = 0;
    b->stage = stage;
    b->phase = 0;
    b->plan = 0;
    b->combo_heavy = 0;
    b->charge_cd = b->shoot_cd = BOSS_FIRST_CD * FX_ONE;
    b->cooldown = 0;
}

int ai_tokens_in_use(const Ai *ai) {
    int n = 0;
    for (int i = 0; i < CB_MAX_ACTORS; i++) n += ai->b[i].kind != AI_NONE && ai->b[i].token;
    return n;
}

int ai_gun_tokens_in_use(const Ai *ai) {
    int n = 0;
    for (int i = 0; i < CB_MAX_ACTORS; i++) n += ai->b[i].kind != AI_NONE && ai->b[i].gun_token;
    return n;
}

static int is_attack(ActionId a) { return a >= ACT_LIGHT1 && a <= ACT_DASH_ATTACK; }

static void give_back(AiBrain *b, int cooldown) {
    b->token = 0;
    b->phase = 0;
    b->think = 0;                  /* decide at once where to go after the attack */
    b->cooldown = cooldown * FX_ONE;
}

/* unit vector of (x, y), or zero */
static void norm(float *x, float *y) {
    float l = sqrtf(*x * *x + *y * *y);
    if (l > 0.001f) { *x /= l; *y /= l; } else { *x = *y = 0; }
}

/* keep apart from the other enemies; separation steers, it does not slow down */
static void steer(const Combat *c, int i, float *pmx, float *pmy) {
    const Actor *a = &c->a[i];
    float mx = *pmx, my = *pmy;
    float px = 0, py = 0;
    for (int j = 0; j < c->n; j++) {
        const Actor *o = &c->a[j];
        if (j == i || !o->alive || o->team != a->team) continue;
        float ox = a->x - o->x, oy = a->y - o->y, od = sqrtf(ox * ox + oy * oy);
        if (od < SEPARATION && od > 0.001f) { px += ox / od * (1 - od / SEPARATION); py += oy / od * (1 - od / SEPARATION); }
    }
    float want = sqrtf(mx * mx + my * my);         /* how fast it meant to go */
    mx += px * 1.5f; my += py * 1.5f;
    float l = sqrtf(mx * mx + my * my);
    if (l > 0.001f) {                               /* separation steers, it does not slow down */
        float k = (want > 0.001f ? want : (l > 1 ? 1 : l)) / l;
        mx *= k; my *= k;
    }
    *pmx = mx; *pmy = my;
}

static void think_punk(Ai *ai, const Combat *c, int i, float sx, float sy, Intent *out) {
    AiBrain *b = &ai->b[i];
    const Actor *a = &c->a[i];
    float dx = sx - a->x, dy = sy - a->y, d = sqrtf(dx * dx + dy * dy);
    float tx = dx, ty = dy;
    norm(&tx, &ty);

    if (!b->token && b->cooldown <= 0 && ai_tokens_in_use(ai) < g_tune.melee_tokens) b->token = 1;

    float mx = 0, my = 0;
    if (b->token) {
        if (d <= PUNK_ATTACK_DIST && a->act == ACT_IDLE && b->phase == 0) {
            out->pressed |= IN_LIGHT;
            out->held |= IN_LIGHT;
            b->phase = 1;
            mx = tx * 0.5f; my = ty * 0.5f;            /* aims the attack (stick sets facing) */
        } else if (d > PUNK_STOP_DIST) {
            mx = tx; my = ty;
        }
    } else {
        if (d < WAIT_NEAR) { mx = -tx; my = -ty; }
        else if (d > WAIT_FAR) { mx = tx; my = ty; }
        else { mx = -ty * (float)b->circle * 0.6f; my = tx * (float)b->circle * 0.6f; }
    }

    steer(c, i, &mx, &my);
    b->mx = mx; b->my = my;
}

static void think_gunslinger(Ai *ai, const Combat *c, int i, float sx, float sy, Intent *out) {
    AiBrain *b = &ai->b[i];
    const Actor *a = &c->a[i];
    float dx = sx - a->x, dy = sy - a->y, d = sqrtf(dx * dx + dy * dy);
    float tx = dx, ty = dy;
    norm(&tx, &ty);
    float mx = 0, my = 0;
    int ready = a->gun && a->ammo > 0 && a->reload <= 0 && !(combat_status_flags(a) & SF_NO_SHOOT) && b->cooldown <= 0;
    /* near a wall: dash and slide to the side that leads back into the room */
    const EnemyRanged *r = RG(b);
    float lim = ai->bound - r->wall_margin;
    int at_wall = ai->bound > 0 && (fabsf(a->x) > lim || fabsf(a->y) > lim);
    if (at_wall) b->circle = (-ty * -a->x + tx * -a->y) >= 0 ? 1 : -1;

    if (b->kind == AI_GUNSLINGER && d < GS_DASH_DIST && a->act == ACT_IDLE && a->dash_charges > 0 && b->dash_cd <= 0) {
        mx = -ty * (float)b->circle; my = tx * (float)b->circle;     /* spec 11: dash to the side */
        out->pressed |= IN_DASH;
        out->held |= IN_DASH;
        b->dash_cd = GS_DASH_CD * FX_ONE;
        b->mx = mx; b->my = my;                                         /* the dash reads the stick */
        return;
    }
    if (ready && a->act == ACT_IDLE && d >= r->shoot_min && d <= r->shoot_max &&
        ai_gun_tokens_in_use(ai) < AI_GUN_TOKENS) {
        b->gun_token = 1;
        b->phase = 1;
        out->pressed |= IN_SHOOT;
        out->held |= IN_SHOOT;
        b->mx = b->my = 0;                                              /* the laser aims, the stick rests */
        return;
    }
    if (d < r->keep_near) {
        float k = d < r->flee_dist ? 1.0f : 0.8f;
        mx = -tx * k; my = -ty * k;
        if (at_wall && (mx * a->x + my * a->y) > 0) {   /* backing out of the arena: go around instead */
            mx = -ty * (float)b->circle * k; my = tx * (float)b->circle * k;
        }
    }
    else if (d > r->keep_far) { mx = tx; my = ty; }
    else { mx = -ty * (float)b->circle * 0.5f; my = tx * (float)b->circle * 0.5f; }
    steer(c, i, &mx, &my);
    b->mx = mx; b->my = my;
}

/* V31: Jam Optics on the player from shooting range, while it keeps moving and shooting. Only one
 * enemy uploads to the player at a time, and never while the player's optics are already jammed. */
static void maybe_hack(Ai *ai, const Combat *c, int i, Intent *out) {
    AiBrain *b = &ai->b[i];
    const Actor *a = &c->a[i];
    const Actor *p = &c->a[ai->player];
    if (b->hack_cd > 0) b->hack_cd -= a->time;
    if (b->hack_cd > 0 || a->hack != HACK_NONE || !(a->hacks & HACK_BIT(HACK_OPTICS)) ||
        a->ram < g_hacks[HACK_OPTICS].ram || !p->alive || combat_status_left(p, ST_OPTICS_JAMMED) > 0 || a->act == ACT_STAGGER)
        return;
    for (int j = 0; j < c->n; j++)
        if (c->a[j].alive && c->a[j].hack != HACK_NONE && c->a[j].hack_target == ai->player) return;
    if (ai->hack_press && ai->frames - ai->hack_press <= CB_BUFFER_FRAMES) return;   /* a press still in a buffer */
    float dx = p->x - a->x, dy = p->y - a->y, d2 = dx * dx + dy * dy;
    const EnemyRanged *r = RG(b);              /* hacks from its shooting range */
    if (d2 < r->shoot_min * r->shoot_min || d2 > r->shoot_max * r->shoot_max) return;
    out->pressed |= IN_HACK;
    out->hack = HACK_OPTICS;
    out->hack_at = (int8_t)(ai->player + 1);
    b->hack_cd = GS_HACK_EVERY * FX_ONE;
    ai->hack_press = ai->frames;
}

static void step_gunslinger(Ai *ai, const Combat *c, int i, Intent *out) {
    AiBrain *b = &ai->b[i];
    const Actor *a = &c->a[i];
    if (b->cooldown > 0) b->cooldown -= a->time;
    if (b->dash_cd > 0) b->dash_cd -= a->time;
    if (b->kind == AI_GUNSLINGER) maybe_hack(ai, c, i, out);
    if (a->act == ACT_SHOOT) { b->phase = 2; out->mx = out->my = 0; return; }
    if (b->phase != 0) {                       /* the burst ended, was broken, or never started */
        b->gun_token = 0;
        b->phase = 0;
        b->think = 0;
        b->cooldown = (RG(b)->cooldown_min + (int)(rnd(b) % (uint32_t)RG(b)->cooldown_spread)) * FX_ONE;
        if ((b->kind == AI_DRONE || b->kind == AI_SWARM) && a->gun) {   /* the next decision falls exactly on the beat */
            int wait = (b->kind == AI_SWARM ? SWARM_PERIOD : DRONE_PERIOD) - combat_gun_frames(a->gun);
            b->cooldown = wait * FX_ONE;
            b->think = (wait + 1) * FX_ONE;
        }
    }
    if (a->act == ACT_DASH) { out->mx = b->mx; out->my = b->my; return; }
    b->think -= a->time;
    if (b->think <= 0) {
        b->think += AI_THINK * FX_ONE;
        if (ai->frames > (uint32_t)b->react) {
            uint32_t k = (ai->frames - 1 - (uint32_t)b->react) % AI_HISTORY;
            think_gunslinger(ai, c, i, ai->hx[k], ai->hy[k], out);
        } else {
            b->mx = b->my = 0;
        }
    }
    out->mx = b->mx;
    out->my = b->my;
}

int ai_razor_reading(const Ai *ai, int actor) {
    const AiBrain *b = &ai->b[actor];
    return b->kind == AI_RAZOR && b->hits_row >= RZ_READ_HITS;
}
int ai_od_warning(const Ai *ai, int actor) { return ai->b[actor].od_warn > 0; }

static void press(Intent *o, unsigned bits) { o->pressed |= (uint16_t)bits; o->held |= (uint16_t)bits; }

/* Razor uses exactly the player's katana, guard and overdrive: only the decisions are its own */
static void step_razor(Ai *ai, const Combat *c, int i, Intent *out) {
    AiBrain *b = &ai->b[i];
    const Actor *a = &c->a[i];
    const Actor *p = &c->a[ai->player];
    float dx = p->x - a->x, dy = p->y - a->y, d = sqrtf(dx * dx + dy * dy);
    float tx = dx, ty = dy;
    norm(&tx, &ty);

    /* what happened to it in the last step */
    for (int k = 0; k < c->nev; k++) {
        const CombatEvent *e = &c->ev[k];
        if (e->type == EV_HIT && e->dst == i && e->src == ai->player) { b->hits_row++; b->quiet = 0; }
        if ((e->type == EV_PARRY || e->type == EV_PERFECT_PARRY) && e->src == i) b->hits_row = 0;
    }
    b->quiet += a->time;
    if (b->quiet >= RZ_READ_QUIET * FX_ONE) b->hits_row = 0;
    if (b->cooldown > 0) b->cooldown -= a->time;
    if (b->od_cd > 0) b->od_cd -= a->time;

    if (a->act == ACT_STAGGER || a->act == ACT_RECOIL) {
        if (b->token) give_back(b, STAGGER_COOLDOWN(b));
        b->guard_left = 0;
        if (b->od_warn > 0) { b->od_warn = 0; b->od_cd = RZ_OD_RETRY * FX_ONE; }
        b->mx = b->my = 0;
        out->mx = out->my = 0;
        b->seen_act = p->act; b->seen_frame = p->frame;
        return;
    }

    /* V22: announced overdrive, 90 own frames, once per 20 s */
    if (a->od_active) {
        b->od_left -= a->time;
        if (b->od_left <= 0) press(out, IN_OVERDRIVE);
    } else if (b->od_warn > 0) {
        b->od_warn -= a->time;
        if (b->od_warn <= 0) {
            b->od_warn = 0;
            press(out, IN_OVERDRIVE);
            b->od_left = RZ_OD_FRAMES * FX_ONE;
            b->od_cd = RZ_OD_EVERY * FX_ONE;
        }
    } else if (b->od_cd <= 0 && a->od >= 30 * FX_ONE && a->od_cooldown <= 0 && d < RZ_OD_RANGE && p->alive) {
        b->od_warn = RZ_OD_WARN * FX_ONE;
    }

    /* V21: once reading, a newly started light of the player is parried 30 % of the time.
     * It looks without the reaction delay here: the glowing blade is the warning. */
    int new_act = p->act != b->seen_act || p->frame < b->seen_frame;
    b->seen_act = p->act; b->seen_frame = p->frame;
    if (new_act && (p->act == ACT_LIGHT1 || p->act == ACT_LIGHT2 || p->act == ACT_LIGHT3) &&
        ai_razor_reading(ai, i) && d < RZ_PARRY_REACH && (a->act == ACT_IDLE || a->act == ACT_GUARD) &&
        (int)(rnd(b) % 100u) < RZ_PARRY_PCT)
        b->guard_left = RZ_GUARD_HOLD * FX_ONE;
    if (b->guard_left > 0) {
        b->guard_left -= a->time;
        if (a->act != ACT_GUARD) out->pressed |= IN_GUARD;
        out->held |= IN_GUARD;
        out->mx = tx * 0.5f; out->my = ty * 0.5f;   /* V6: the guard faces the stick (above the 0.3 dead zone) */
        return;
    }

    /* the running attack: chain lights up to the plan, then give the token back */
    if (b->phase >= 1 && is_attack(a->act)) {
        b->phase = 2;
        const ActionDef *ad = &a->moves->act[a->act];
        int lights = a->act == ACT_LIGHT1 ? 1 : a->act == ACT_LIGHT2 ? 2 : a->act == ACT_LIGHT3 ? 3 : 0;
        if (lights && lights < b->plan && a->frame >= ad->startup + ad->active + a->moves->light_cancel)
            press(&out[0], IN_LIGHT);
        out->mx = tx * 0.4f; out->my = ty * 0.4f;
        return;
    } else if (b->phase == 2 || (b->phase == 1 && a->act == ACT_IDLE && b->think <= -AI_THINK * FX_ONE)) {
        give_back(b, RZ_COOLDOWN_MIN + (int)(rnd(b) % RZ_COOLDOWN_SPREAD));
        if ((rnd(b) % 100u) < (uint32_t)RZ_STEP_OUT_PCT) {  /* step out after the chain */
            press(out, IN_DASH);
            b->mx = -tx; b->my = -ty;
            out->mx = b->mx; out->my = b->my;
            return;
        }
    }
    if (b->phase == 1) { b->think -= a->time; out->mx = b->mx; out->my = b->my; return; }
    if (a->act == ACT_DASH) { out->mx = b->mx; out->my = b->my; return; }

    b->think -= a->time;
    if (b->think > 0 || ai->frames <= (uint32_t)b->react) { out->mx = b->mx; out->my = b->my; return; }
    b->think += AI_THINK * FX_ONE;
    uint32_t k = (ai->frames - 1 - (uint32_t)b->react) % AI_HISTORY;
    float sx = ai->hx[k] - a->x, sy = ai->hy[k] - a->y, sd = sqrtf(sx * sx + sy * sy);
    norm(&sx, &sy);

    if (!b->token && b->cooldown <= 0 && ai_tokens_in_use(ai) < g_tune.melee_tokens) b->token = 1;
    float mx = 0, my = 0;
    if (b->token) {
        if (sd <= RZ_ATTACK_DIST && a->act == ACT_IDLE) {
            int heavy = (int)(rnd(b) % 100u) < RZ_HEAVY_PCT;
            b->plan = heavy ? -1 : 2 + (int)(rnd(b) & 1u);
            press(out, heavy ? IN_HEAVY : IN_LIGHT);
            if (heavy) out->held &= (uint16_t)~IN_HEAVY;   /* tap: an uncharged heavy */
            b->phase = 1;
            b->think = 0;
            mx = sx * 0.5f; my = sy * 0.5f;
        } else {
            mx = sx; my = sy;
        }
    } else {
        if (sd < RZ_NEAR) { mx = -sx; my = -sy; }
        else if (sd > RZ_FAR) { mx = sx; my = sy; }
        else { mx = -sy * (float)b->circle * 0.7f; my = sx * (float)b->circle * 0.7f; }
    }
    steer(c, i, &mx, &my);
    b->mx = mx; b->my = my;
    out->mx = mx; out->my = my;
}

/* V72: the gang leader. Same Intents as everybody; its phase picks the row of boss.phases and the
 * game swaps its moveset and gun (boss.c). It reads the player with its body.react (14) frames of delay.
 * B24 (V80): the Enforcer runs it too, with its one row enforcer.phases[0] and its own timers. */
static void step_boss(Ai *ai, const Combat *c, int i, Intent *out) {
    AiBrain *b = &ai->b[i];
    const Actor *a = &c->a[i];
    const Actor *p = &c->a[ai->player];
    const BossAi *k = &g_enemy[b->kind].phases[b->stage];
    float dx = p->x - a->x, dy = p->y - a->y;
    float tx = dx, ty = dy;
    norm(&tx, &ty);
    if (b->cooldown > 0) b->cooldown -= a->time;
    if (b->charge_cd > 0) b->charge_cd -= a->time;
    if (b->shoot_cd > 0) b->shoot_cd -= a->time;
    out->mx = out->my = 0;

    if (a->act == ACT_STAGGER || a->act == ACT_RECOIL) {   /* also the roar between phases */
        b->token = 0;
        b->gun_token = 0;
        b->phase = 0;
        b->mx = b->my = 0;
        return;
    }
    b->token = 1;                                          /* its token: one add at most attacks with it */
    if (a->act == ACT_SHOOT) { b->phase = 2; return; }     /* the laser aims by itself */

    /* the running chain: the next light from the recovery, or the heavy combo at its end */
    if (b->phase >= 1 && is_attack(a->act)) {
        b->phase = 2;
        const ActionDef *ad = &a->moves->act[a->act];
        int lights = a->act == ACT_LIGHT1 ? 1 : a->act == ACT_LIGHT2 ? 2 : a->act == ACT_LIGHT3 ? 3 : 0;
        int rec = a->frame - ad->startup - ad->active;
        if (lights && rec >= a->moves->light_cancel) {
            if (lights < b->plan) press(out, IN_LIGHT);
            else if (b->combo_heavy && lights < 3) { press(out, IN_HEAVY); out->held &= (uint16_t)~IN_HEAVY; b->combo_heavy = 0; }
        }
        out->mx = tx * 0.4f; out->my = ty * 0.4f;          /* the next hit of the chain turns to the player */
        return;
    }
    if (b->phase == 2 || (b->phase == 1 && a->act == ACT_IDLE && b->think <= -AI_THINK * FX_ONE)) {
        b->phase = 0;
        b->think = 0;
        b->gun_token = 0;
        b->cooldown = (k->cool_min + (int)(rnd(b) % (uint32_t)(k->cool_spread > 0 ? k->cool_spread : 1))) * FX_ONE;
    }
    if (b->phase == 1) { b->think -= a->time; out->mx = b->mx; out->my = b->my; return; }

    b->think -= a->time;
    if (b->think > 0 || ai->frames <= (uint32_t)b->react) { out->mx = b->mx; out->my = b->my; return; }
    b->think += AI_THINK * FX_ONE;
    uint32_t h = (ai->frames - 1 - (uint32_t)b->react) % AI_HISTORY;
    float sx = ai->hx[h] - a->x, sy = ai->hy[h] - a->y, sd = sqrtf(sx * sx + sy * sy);
    norm(&sx, &sy);
    float mx = 0, my = 0;
    int ready = b->cooldown <= 0 && a->act == ACT_IDLE && p->alive;
    int gang = 0;                                          /* its gang still fights */
    for (int j = 0; j < c->n; j++) gang += j != i && c->a[j].alive && c->a[j].team == a->team;
    int back = k->hang_back && gang > 0;
    int can_shoot = a->gun && a->ammo > 0 && a->reload <= 0 && !(combat_status_flags(a) & SF_NO_SHOOT) &&
                    ai_gun_tokens_in_use(ai) < AI_GUN_TOKENS;
    if (ready && k->shoot_pct && can_shoot && b->shoot_cd <= 0 && sd >= k->shoot_min && sd <= k->shoot_max &&
        (int)(rnd(b) % 100u) < k->shoot_pct) {
        press(out, IN_SHOOT);
        b->gun_token = 1;
        b->shoot_cd = BOSS_SHOOT_CD * FX_ONE;
        b->phase = 1;
        b->think = 0;
        mx = sx * 0.5f; my = sy * 0.5f;                    /* turns toward the player; the laser follows */
    } else if (back && !(ready && sd <= k->reach)) {      /* behind the gang: keep the distance, circle */
        if (sd < BOSS_BACK_NEAR) { mx = -sx * 0.8f; my = -sy * 0.8f; }
        else if (sd > BOSS_BACK_FAR) { mx = sx * 0.6f; my = sy * 0.6f; }
        else { mx = -sy * (float)b->circle * 0.5f; my = sx * (float)b->circle * 0.5f; }
        float lim = ai->bound - BOSS_WALL;                 /* backing into a wall: around instead */
        if (ai->bound > 0 && (fabsf(a->x) > lim || fabsf(a->y) > lim) && (mx * a->x + my * a->y) > 0) {
            b->circle = (-sy * -a->x + sx * -a->y) >= 0 ? 1 : -1;
            mx = -sy * (float)b->circle * 0.8f; my = sx * (float)b->circle * 0.8f;
        }
    } else if (ready && k->charge_pct && b->charge_cd <= 0 && sd >= k->charge_min && sd <= k->charge_max &&
               (int)(rnd(b) % 100u) < k->charge_pct) {
        press(out, IN_HEAVY);
        out->held &= (uint16_t)~IN_HEAVY;                  /* a tap: the boss never charges a heavy up */
        b->charge_cd = BOSS_CHARGE_CD * FX_ONE;
        b->plan = -1;
        b->phase = 1;
        b->think = 0;
        mx = sx * 0.5f; my = sy * 0.5f;                    /* the charge runs where it saw the player */
    } else if (ready && sd <= k->reach) {
        if (k->near_heavy_pct && (int)(rnd(b) % 100u) < k->near_heavy_pct) {
            press(out, IN_HEAVY);
            out->held &= (uint16_t)~IN_HEAVY;
            b->plan = -1;
        } else {
            b->plan = k->chain_min + (int)(rnd(b) % (uint32_t)(k->chain_max - k->chain_min + 1));
            b->combo_heavy = (int)(rnd(b) % 100u) < k->combo_heavy_pct;
            press(out, IN_LIGHT);
        }
        b->phase = 1;
        b->think = 0;
        mx = sx * 0.5f; my = sy * 0.5f;
    } else if (b->cooldown > 0) {                          /* waiting: keep 55-90 E and circle */
        if (sd < BOSS_NEAR) { mx = -sx * 0.6f; my = -sy * 0.6f; }
        else if (sd > BOSS_FAR) { mx = sx; my = sy; }
        else { mx = -sy * (float)b->circle * 0.6f; my = sx * (float)b->circle * 0.6f; }
    } else {
        mx = sx; my = sy;                                  /* closes in */
    }
    steer(c, i, &mx, &my);
    b->mx = mx; b->my = my;
    out->mx = mx; out->my = my;
}

void ai_step(Ai *ai, const Combat *c, Intent *out) {
    const Actor *p = &c->a[ai->player];
    ai->hx[ai->frames % AI_HISTORY] = p->x;
    ai->hy[ai->frames % AI_HISTORY] = p->y;
    ai->frames++;

    for (int i = 0; i < c->n; i++) {
        AiBrain *b = &ai->b[i];
        const Actor *a = &c->a[i];
        if (b->kind == AI_NONE) continue;
        if (!a->alive) { if (b->token) give_back(b, 0); b->gun_token = 0; continue; }
        if (b->kind == AI_RAZOR) { step_razor(ai, c, i, &out[i]); continue; }
        if (b->kind == AI_BOSS || b->kind == AI_ENFORCER) { step_boss(ai, c, i, &out[i]); continue; }

        if (a->act == ACT_STAGGER || a->act == ACT_RECOIL) {
            if (b->token) give_back(b, STAGGER_COOLDOWN(b));
            if (b->gun_token) { b->gun_token = 0; b->phase = 0; b->cooldown = STAGGER_COOLDOWN(b) * FX_ONE; }
            b->mx = b->my = 0;
            out[i].mx = out[i].my = 0;
            continue;
        }
        if (b->kind == AI_GUNSLINGER || b->kind == AI_DRONE || b->kind == AI_SWARM) { step_gunslinger(ai, c, i, &out[i]); continue; }
        if (b->cooldown > 0) b->cooldown -= a->time;

        /* the running combo: chain light 2 from light 1's recovery, then give the token back */
        if (b->phase >= 1 && is_attack(a->act)) {
            b->phase = 2;
            const ActionDef *d = &a->moves->act[ACT_LIGHT1];
            if (a->act == ACT_LIGHT1 && a->frame >= d->startup + d->active) {
                out[i].pressed |= IN_LIGHT;
                out[i].held |= IN_LIGHT;
            }
        } else if (b->phase == 2) {
            give_back(b, COOLDOWN_MIN + (int)(rnd(b) % COOLDOWN_SPREAD));
            if (rnd(b) & 1) {                                  /* dash back */
                float bx = a->x - p->x, by = a->y - p->y;
                norm(&bx, &by);
                out[i].pressed |= IN_DASH;
                out[i].held |= IN_DASH;
                b->mx = bx; b->my = by;
            }
        }

        if (b->phase != 0 || a->act == ACT_DASH) {    /* busy: the clock waits, no catch-up later */
            out[i].mx = b->mx;
            out[i].my = b->my;
            continue;
        }
        b->think -= a->time;
        if (b->think <= 0) {
            b->think += AI_THINK * FX_ONE;
            if (ai->frames > (uint32_t)b->react) {
                uint32_t k = (ai->frames - 1 - (uint32_t)b->react) % AI_HISTORY;
                think_punk(ai, c, i, ai->hx[k], ai->hy[k], &out[i]);
            } else {
                b->mx = b->my = 0;
            }
        }
        out[i].mx = b->mx;
        out[i].my = b->my;
    }
}
