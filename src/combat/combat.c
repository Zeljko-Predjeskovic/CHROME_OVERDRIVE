/* Combat rules, docs/COMBAT_SPEC.md. Section numbers of the spec are in the comments.
 *
 * Step order (spec 2): inputs into the buffer, overdrive switches, time per actor, actions
 * (start, per-frame logic, collect hits), resolve all hits at once, resources, advance time. */
#include <math.h>
#include <string.h>
#include "combat/combat.h"
#include "combat/combat_internal.h"

/* ---- constants from the spec */
#define GUARD_WALK        0.4f            /* (4.3) */
#define MOVE_DEADZONE     0.3f
#define WHIFF_FRAMES      16
#define CHIP_PERCENT      20
#define GUARD_BREAK_FRAMES 75
#define RECOIL_FRAMES     24
#define PERFECT_PARRY_POISE 50
#define PARRY_POISE       25
#define PERFECT_PARRY_HITSTOP 12
#define PARRY_HITSTOP     8
#define DASH_ATTACK_FROM  10
#define DASH_CHARGES      2
#define DASH_RECHARGE     45
#define FINISHER_RANGE    32.0f           /* (5.5) */
#define POISE_IDLE        90              /* (5.2) */
#define POISE_REGEN       (30 * FX_ONE / 60)
#define INTERRUPT_POISE   10
#define STAGGER_DAMAGE    125             /* percent */
#define OD_MAX            (100 * FX_ONE)  /* (8.2) */
#define OD_MIN            (30 * FX_ONE)
#define OD_REGEN_PER_SEC  2
#define OD_COOLDOWN       60
#define OD_ACTIVATION     6
#define OD_GAIN_PERFECT_PARRY 20
#define OD_GAIN_PARRY     10
#define OD_GAIN_PERFECT_DODGE 15
#define OD_GAIN_KILL      10
#define OD_GAIN_FINISHER  25
#define TIME_WORLD_OD     (FX_ONE / 4)    /* (8.1) */
#define TIME_PLAYER_VS_OD (FX_ONE / 2)    /* decision F1 */
#define OD_GUARD_CANCEL   5               /* L+R: a guard this young is dropped without whiff (F6) */
#define LOCK_ARC          120.0f          /* (4.5) */
#define LOCK_RANGE        220.0f
#define LOCK_BREAK        300.0f
#define MAGNET_TURN       30.0f           /* (4.1) */
#define MAGNET_REACH      1.5f            /* x attack range */
#define DEG               (3.14159265f / 180.0f)

enum { B_LIGHT, B_HEAVY, B_DASH, B_GUARD, B_SHOOT, B_OVERDRIVE, B_HACK, B_SWITCH, B_CYBER };
#define ARM_BLADE_CD 90     /* V55: own frames from the start of one lunge to the next */

typedef CbHit Hit;

/* ------------------------------------------------------------------ helpers */

static void emit(Combat *c, CombatEventType t, int src, int dst, int amount) {
    c->ev_total[t]++;
    if (c->nev < CB_MAX_EVENTS) c->ev[c->nev++] = (CombatEvent){ t, src, dst, amount };
}
void cb_emit(Combat *c, CombatEventType t, int src, int dst, int amount) { emit(c, t, src, dst, amount); }

/* B12 modifiers (V44): percent added to a value, rounded half up; 0 leaves the value exact */
static int pct(int v, int p) { return p ? (v * (100 + p) + 50) / 100 : v; }
static float move_factor(const Actor *a) {
    int p = a->mods.move_pct + cb_status_move_pct(a);
    if (p < -100) p = -100;
    return p ? (float)(100 + p) / 100.0f : 1.0f;
}
static int stunned(const Actor *a) { return (combat_status_flags(a) & SF_NO_ACT) != 0; }

static const ActionDef *def_of(const Actor *a, ActionId id) { return id == ACT_ARM_BLADE ? &g_arm_blade : &a->moves->act[id]; }
static int exists(const ActionDef *d) { return d->startup || d->active || d->recovery; }
static int is_attack(ActionId id) { return (id >= ACT_LIGHT1 && id <= ACT_DASH_ATTACK) || id == ACT_ARM_BLADE; }
/* B16 modifiers of the defence and the resources (V46-V49) */
int combat_perfect_end(const Actor *a) { return g_tune.perfect_parry_end + a->mods.parry_bonus; }
int combat_parry_end(const Actor *a) { return g_tune.parry_end + a->mods.parry_bonus; }
int combat_dash_max(const Actor *a) { return DASH_CHARGES + (a->mods.dash_bonus > 0 ? a->mods.dash_bonus : 0); }
int combat_mag(const Actor *a) {
    if (!a->gun) return 0;
    int b = a->mods.mag_bonus > 0 ? a->mods.mag_bonus : 0;
    return a->gun->mag + b * a->gun->mag / g_pistol.mag;   /* V48: the pistol +b, other guns pro rata */
}

#define DRONE_LOW (g_enemy[AI_DRONE].drone.low_frames)   /* V17: own frames a drone flies low after its shot: 45 (data/enemies.json) */
#define AIM_FROZEN 10   /* V12: the laser stops following in its last 10 frames */

static int gun_shots(const GunDef *g) { return g->burst > 1 ? g->burst : 1; }
static int gun_first(const GunDef *g) { return g->aim + g->startup + 1; }               /* frame of shot 1 */
static int gun_last(const GunDef *g) { return gun_first(g) + (gun_shots(g) - 1) * g->gap; }
static int gun_len(const GunDef *g) { return gun_last(g) - 1 + g->recovery; }

static int32_t action_len(const Actor *a) {
    switch (a->act) {
    case ACT_IDLE: case ACT_GUARD: return 0;                    /* open-ended */
    case ACT_STAGGER: case ACT_RECOIL: case ACT_GUARD_WHIFF: case ACT_SWITCH: return a->act_len;
    case ACT_SHOOT: return a->gun ? gun_len(a->gun) * FX_ONE : 0;
    default: {
        const ActionDef *d = def_of(a, a->act);
        return (d->startup + d->active + d->recovery) * FX_ONE;
    }
    }
}

static void start(Actor *a, ActionId id, int32_t len) {
    a->act = id;
    a->t = 0;
    a->frame = 0;
    a->act_len = len;
    a->hit_mask = 0;
    a->charge = 0;
    a->dash_perfect = 0;
    a->guard_parry_used = 0;
}

static int buffered(const Actor *a, int bit) { return a->buf_age[bit] != 0; }
static void consume(Actor *a, int bit) { a->buf_age[bit] = 0; }

static float move_len(const Actor *a) { return sqrtf(a->mx * a->mx + a->my * a->my); }

static void face_move(Actor *a) {
    float l = move_len(a);
    if (l > MOVE_DEADZONE) { a->face_x = a->mx / l; a->face_y = a->my / l; }
}

static void stagger(Combat *c, int i, int frames) {
    Actor *a = &c->a[i];
    start(a, ACT_STAGGER, frames * FX_ONE);
    emit(c, EV_STAGGER, -1, i, frames);
    if (a->od_active) { a->od_active = 0; a->od_cooldown = OD_COOLDOWN * FX_ONE; emit(c, EV_OVERDRIVE_OFF, i, i, 0); }
}

static void set_hitstop(Actor *a, int frames) {
    frames = frames * g_tune.hitstop_pct / 100;
    if (frames * FX_ONE > a->hitstop) a->hitstop = frames * FX_ONE;
}

/* overdrive gains (8.2), scaled by od_gain_pct (V44) */
static void gain_od(Actor *a, int amount) {
    a->od += a->mods.od_gain_pct ? amount * FX_ONE * (100 + a->mods.od_gain_pct) / 100 : amount * FX_ONE;
    if (a->od > OD_MAX) a->od = OD_MAX;
}

static void kill_check(Combat *c, int att, int def) {
    Actor *d = &c->a[def];
    if (d->hp_floor > 0 && d->alive && d->hp < d->hp_floor) d->hp = d->hp_floor;   /* V71: the boss's phase floor */
    if (d->hp > 0 || !d->alive) return;
    d->hp = 0;
    d->alive = 0;
    emit(c, EV_DEATH, att, def, 0);
    if (att < 0) return;
    Actor *k = &c->a[att];
    gain_od(k, OD_GAIN_KILL);
    if (k->od_active && k->mods.od_kill_bonus > 0) gain_od(k, k->mods.od_kill_bonus);   /* Blutrausch */
}

/* dash i-frames (4.2): 1 = the hit passes, perfect dodge counted once per dash */
int cb_dodged(Combat *c, int att, int j) {
    Actor *b = &c->a[j];
    if (b->act != ACT_DASH || b->frame < g_tune.dash_iframe_first || b->frame > g_tune.dash_iframe_last) return 0;
    if (b->frame <= g_tune.dash_perfect_last && !b->dash_perfect) {
        b->dash_perfect = 1;
        gain_od(b, OD_GAIN_PERFECT_DODGE);
        emit(c, EV_PERFECT_DODGE, att, j, 0);
    } else {
        emit(c, EV_DODGE, att, j, 0);
    }
    return 1;
}

/* shared with hack.c */
void cb_stagger(Combat *c, int i, int frames) { stagger(c, i, frames); }
void cb_idle(Actor *a) { start(a, ACT_IDLE, 0); }
void cb_freeze(Actor *a, int frames) { start(a, ACT_RECOIL, frames * FX_ONE); }
void cb_kill_check(Combat *c, int att, int def) { kill_check(c, att, def); }
void cb_cut_action(Actor *a) { start(a, ACT_IDLE, 0); a->weave_left = 0; }

/* ------------------------------------------------------------------ public */

/* punk_react: the Street Punk's reaction in data/enemies.json (20) */
#define TUNING_DEFAULTS { 4, 10, 2, 10, 6, 100, 18, 40, ENEMY_PUNK_BODY_REACT, 2 }
CombatTuning g_tune = TUNING_DEFAULTS;
void combat_tuning_reset(void) { g_tune = (CombatTuning)TUNING_DEFAULTS; }

void combat_init(Combat *c) { memset(c, 0, sizeof(*c)); c->rng = 0x9E3779B9u; }

int combat_add(Combat *c, const Moveset *m, int team, int hp, int poise, float x, float y) {
    if (c->n >= CB_MAX_ACTORS) return -1;
    Actor *a = &c->a[c->n];
    memset(a, 0, sizeof(*a));
    a->alive = 1;
    a->team = team;
    a->hp = a->hp_max = hp;
    a->poise = a->poise_max = poise * FX_ONE;
    a->x = x; a->y = y;
    a->face_x = 1;
    a->moves = m;
    a->melee[0] = m;
    a->stagger_frames = 60;
    a->dash_charges = DASH_CHARGES;
    a->time = FX_ONE;
    a->lock = -1;
    a->aim_target = -1;
    a->hack_target = -1;
    return c->n++;
}

static float dist2(const Actor *a, const Actor *b) {
    float dx = b->x - a->x, dy = b->y - a->y;
    return dx * dx + dy * dy;
}
/* angle between a's facing and the direction to b, degrees 0..180 */
static float off_angle(const Actor *a, const Actor *b) {
    float dx = b->x - a->x, dy = b->y - a->y, l = sqrtf(dx * dx + dy * dy);
    if (l < 0.001f) return 0;
    float c = (dx * a->face_x + dy * a->face_y) / l;
    if (c > 1) c = 1;
    if (c < -1) c = -1;
    return acosf(c) / DEG;
}
static int enemy_of(const Actor *a, const Actor *b) { return b != a && b->alive && b->team != a->team; }

int combat_lock(Combat *c, int i) {
    Actor *a = &c->a[i];
    if (a->lock >= 0 || (combat_status_flags(a) & SF_NO_LOCK)) { a->lock = -1; return -1; }   /* spec 7 / V41 */
    int best_arc = -1, best_any = -1;
    float d_arc = LOCK_RANGE * LOCK_RANGE, d_any = d_arc;
    for (int j = 0; j < c->n; j++) {
        const Actor *b = &c->a[j];
        if (!enemy_of(a, b)) continue;
        float d = dist2(a, b);
        if (d <= d_any) { d_any = d; best_any = j; }
        if (d <= d_arc && off_angle(a, b) <= LOCK_ARC / 2) { d_arc = d; best_arc = j; }
    }
    a->lock = best_arc >= 0 ? best_arc : best_any;
    return a->lock;
}

static void face_to(Actor *a, const Actor *b) {
    float dx = b->x - a->x, dy = b->y - a->y, l = sqrtf(dx * dx + dy * dy);
    if (l > 0.001f) { a->face_x = dx / l; a->face_y = dy / l; }
}

/* attacks: with a lock always to the target; without, turn at most 30 degrees to the nearest
 * enemy inside the attack's arc (4.1) */
static void aim_attack(Combat *c, int i, ActionId id) {
    Actor *a = &c->a[i];
    face_move(a);
    if (a->lock >= 0) { face_to(a, &c->a[a->lock]); return; }
    if (combat_status_flags(a) & SF_NO_LOCK) return;   /* spec 7, V56: no aim help while the optics are jammed */
    const ActionDef *d = def_of(a, id);
    float reach = d->range * MAGNET_REACH, best = reach * reach;
    int t = -1;
    for (int j = 0; j < c->n; j++) {
        const Actor *b = &c->a[j];
        if (!enemy_of(a, b)) continue;
        float dd = dist2(a, b);
        if (dd <= best && off_angle(a, b) <= d->arc / 2) { best = dd; t = j; }
    }
    if (t < 0) return;
    const Actor *b = &c->a[t];
    float have = atan2f(a->face_y, a->face_x), want = atan2f(b->y - a->y, b->x - a->x);
    float diff = want - have;
    while (diff > 3.14159265f) diff -= 2 * 3.14159265f;
    while (diff < -3.14159265f) diff += 2 * 3.14159265f;
    if (diff > MAGNET_TURN * DEG) diff = MAGNET_TURN * DEG;
    if (diff < -MAGNET_TURN * DEG) diff = -MAGNET_TURN * DEG;
    a->face_x = cosf(have + diff);
    a->face_y = sinf(have + diff);
}


int combat_count(const Combat *c, CombatEventType t) { return c->ev_total[t]; }
void combat_give_gun(Combat *c, int i, const GunDef *gun) { combat_equip_gun(&c->a[i], gun); }

void combat_equip_gun(Actor *a, const GunDef *gun) {
    a->gun = gun;
    a->ammo = combat_mag(a);
    a->reload = a->since_shot = 0;
    if (a->act == ACT_SHOOT) start(a, ACT_IDLE, 0);   /* a running shot belonged to the old gun */
}

void combat_equip_melee(Actor *a, int slot, const Moveset *m) {
    if (slot < 0 || slot > 1 || (slot == 0 && !m)) return;   /* slot 0 is never empty */
    a->melee[slot] = m;
    if (!m && a->melee_slot == slot) a->melee_slot = 0;      /* emptied the active slot */
    const Moveset *now = a->melee[a->melee_slot];
    if (now != a->moves) {
        a->moves = now;
        if (is_attack(a->act) || a->act == ACT_FINISHER) start(a, ACT_IDLE, 0);   /* its frames were the old table's */
        a->weave_left = 0;
    }
}

void combat_set_mods(Actor *a, const ActorMods *m) {
    int grow = m->max_hp_bonus - a->mods.max_hp_bonus;
    int ram_grow = m->ram_max_bonus - a->mods.ram_max_bonus;
    int mag0 = combat_mag(a), dash0 = combat_dash_max(a);
    a->mods = *m;
    a->hp_max += grow;
    if (a->hp_max < 1) a->hp_max = 1;
    if (grow > 0) a->hp += grow;
    if (a->hp > a->hp_max) a->hp = a->hp_max;
    /* B16: RAM maximum, magazine and dash charges grow (and shrink) the same way */
    a->ram_max += ram_grow;
    if (a->ram_max < 0) a->ram_max = 0;
    if (ram_grow > 0) a->ram += ram_grow;
    if (a->ram > a->ram_max) a->ram = a->ram_max;
    int mag = combat_mag(a), dash = combat_dash_max(a);
    if (mag > mag0 && a->reload <= 0) a->ammo += mag - mag0;
    if (a->ammo > mag) a->ammo = mag;
    if (dash > dash0) a->dash_charges += dash - dash0;
    if (a->dash_charges > dash) a->dash_charges = dash;
}

int combat_charge_level(const Actor *a) {
    const Moveset *m = a->moves;
    if (!m || m->charge_max <= 0 || a->charge <= 0) return 0;
    if (m->charge_levels <= 0) return a->charge >= m->charge_max * FX_ONE;
    int lv = (int)((int64_t)a->charge * m->charge_levels / (m->charge_max * FX_ONE));
    return lv > m->charge_levels ? m->charge_levels : lv;
}

/* how far the heavy's charge has come, as num / den (stepped for charge_levels) */
static void charge_frac(const Actor *a, int32_t *num, int32_t *den) {
    const Moveset *m = a->moves;
    *num = 0; *den = 1;
    if (a->act != ACT_HEAVY || a->charge <= 0 || m->charge_max <= 0) return;
    if (m->charge_levels > 0) { *num = combat_charge_level(a); *den = m->charge_levels; }
    else { *num = a->charge; *den = m->charge_max * FX_ONE; }
}

int combat_flies_high(const Actor *a) {
    /* V17; V63: also low during its whole shot, laser included */
    return a->hover && a->alive && a->low_left <= 0 && a->act != ACT_STAGGER && a->act != ACT_SHOOT;
}
void combat_make_swarm(Actor *a) {
    a->hover = 0;                          /* V65: a low cloud, every blade reaches it */
    a->parry_stagger = CB_SWARM_PARRIES;   /* V66 */
    a->machine = 1;
    a->hurt = CB_SWARM_HURT;               /* V65: one shared hurtbox around all its drones */
    a->mods.move_pct = CB_SWARM_MOVE_PCT;
}
/* V67: the drawn drones follow the HP, rounded up: 5 at 81-100 %, ..., 1 at 1-20 % */
int combat_swarm_drones(const Actor *a) {
    if (!a->alive || a->hp <= 0 || a->hp_max <= 0) return 0;
    int n = (a->hp * CB_SWARM_DRONES + a->hp_max - 1) / a->hp_max;
    return n < 1 ? 1 : n > CB_SWARM_DRONES ? CB_SWARM_DRONES : n;
}

/* V63: heavies swing up and reach a hovering drone; lights and ground effects pass under it */
static int reaches_up(ActionId id) { return id == ACT_HEAVY || id == ACT_HEAVY_COMBO; }
int combat_gun_frames(const GunDef *g) { return gun_len(g); }

void combat_make_drone(Actor *a) {
    a->hover = 1;
    a->parry_stagger = g_enemy[AI_DRONE].drone.parry_stagger;   /* V18: 2 (data/enemies.json) */
    a->machine = 1;                       /* V28 */
    a->hurt = CB_DRONE_HURT;              /* V61 */
    a->mods.move_pct = CB_DRONE_MOVE_PCT; /* V62 */
}

int combat_aiming(const Actor *a) {
    return a->act == ACT_SHOOT && a->gun && a->gun->aim > 0 && a->frame >= 1 && a->frame <= a->gun->aim;
}
int combat_aim_locked(const Actor *a) {
    return combat_aiming(a) && a->frame > a->gun->aim - AIM_FROZEN;
}

int combat_projectiles(const Combat *c) {
    int n = 0;
    for (int k = 0; k < CB_MAX_PROJ; k++) n += c->p[k].alive;
    return n;
}

int combat_phase(const Actor *a) {
    if (a->act == ACT_SHOOT && a->gun) return a->frame < gun_first(a->gun) ? 0 : 2;
    if (!is_attack(a->act) && a->act != ACT_FINISHER) return -1;
    const ActionDef *d = def_of(a, a->act);
    if (a->frame <= d->startup) return 0;
    if (a->frame <= d->startup + d->active) return 1;
    return 2;
}

uint32_t combat_hash(const Combat *c) {
    uint32_t h = 2166136261u;
#define MIX(v) do { uint32_t m_; int32_t v_ = (int32_t)(v); memcpy(&m_, &v_, 4); \
                    for (int k_ = 0; k_ < 4; k_++) { h ^= (m_ >> (8 * k_)) & 0xFF; h *= 16777619u; } } while (0)
#define MIXF(v) do { float f_ = (v); uint32_t bits_; memcpy(&bits_, &f_, 4); MIX(bits_); } while (0)
    MIX(c->frame);
    for (int i = 0; i < c->n; i++) {
        const Actor *a = &c->a[i];
        MIX(a->alive); MIX(a->hp); MIX(a->poise); MIX(a->act); MIX(a->t); MIX(a->od); MIX(a->od_active);
        MIX(a->hitstop); MIX(a->dash_charges); MIXF(a->x); MIXF(a->y); MIXF(a->face_x); MIXF(a->face_y);
    }
    for (int i = 0; i < c->n; i++)          /* drones only: fights without them hash as before */
        if (c->a[i].hover) { MIX(c->a[i].low_left); MIX(c->a[i].parry_count); }
    for (int i = 0; i < c->n; i++) {        /* B12: weapon slot and statuses, only when used */
        const Actor *a = &c->a[i];
        if (a->melee_slot) { MIX(i); MIX(a->melee_slot); }
        for (int k = 0; k < CB_MAX_STATUS; k++)
            if (a->st[k].id) { MIX(i); MIX(a->st[k].id); MIX(a->st[k].left); MIX(a->st[k].stacks); }
    }
    for (int k = 0; k < CB_MAX_PROJ; k++)   /* only live ones: fights without guns hash as before */
        if (c->p[k].alive) { MIX(k); MIX(c->p[k].owner); MIXF(c->p[k].x); MIXF(c->p[k].y); MIXF(c->p[k].left); }
#undef MIX
#undef MIXF
    return h;
}

/* 4.4: the lock target; without a lock the facing, helped toward an enemy within `assist` degrees */
static void aim_shot(Combat *c, int i) {
    Actor *a = &c->a[i];
    a->aim_target = a->lock;
    if (a->lock >= 0) { face_to(a, &c->a[a->lock]); return; }
    int best = -1;
    float best_off = (combat_status_flags(a) & SF_NO_LOCK) ? -1.0f : a->gun->assist;   /* V41: jammed optics */
    for (int j = 0; j < c->n; j++) {
        const Actor *b = &c->a[j];
        if (!enemy_of(a, b) || dist2(a, b) > a->gun->range * a->gun->range) continue;
        float off = off_angle(a, b);
        if (off <= best_off) { best_off = off; best = j; }
    }
    if (best >= 0) face_to(a, &c->a[best]);
    a->aim_target = best;
}

static uint32_t next_rng(Combat *c) {
    uint32_t x = c->rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return c->rng = x;
}

/* ------------------------------------------------------------------ deciding the next action (3.2, 3.3) */

static int finisher_target(const Combat *c, int i) {
    const Actor *a = &c->a[i];
    if (!a->is_player) return -1;     /* 5.5: the finisher is the player's move */
    for (int j = 0; j < c->n; j++) {
        const Actor *b = &c->a[j];
        if (j == i || !b->alive || b->team == a->team || b->act != ACT_STAGGER) continue;
        float dx = b->x - a->x, dy = b->y - a->y;
        if (dx * dx + dy * dy <= FINISHER_RANGE * FINISHER_RANGE) return j;
    }
    return -1;
}

/* which kinds of new action the current one allows */
typedef struct { int defend, light, heavy, finisher, shoot, swap; ActionId next_light, next_heavy, weave; } Allowed;

static Allowed allowed(const Actor *a) {
    Allowed r = { 0, 0, 0, 0, 0, 0, ACT_LIGHT1, ACT_HEAVY, ACT_IDLE };
    int f = a->t / FX_ONE + 1;   /* the frame this step will evaluate */
    switch (a->act) {
    case ACT_IDLE:
        r.defend = r.light = r.heavy = r.finisher = r.shoot = r.swap = 1;
        if (a->weave_left > 0 && exists(def_of(a, a->weave_next))) r.next_light = a->weave_next;   /* 4.4 weaving */
        break;
    case ACT_LIGHT1: case ACT_LIGHT2: case ACT_LIGHT3:
    case ACT_HEAVY: case ACT_HEAVY_COMBO: case ACT_DASH_ATTACK: case ACT_ARM_BLADE: {
        const ActionDef *d = def_of(a, a->act);
        int rec = f - d->startup - d->active;   /* recovery frame, <= 0 before recovery */
        if (rec >= 1 && d->cancel && rec >= d->cancel) r.defend = r.shoot = 1;   /* 3.3: shooting cancels melee recovery */
        if (rec >= 1) r.swap = 1;                                                /* 4.6: from any recovery */
        if (a->act == ACT_LIGHT1 || a->act == ACT_LIGHT2) r.weave = a->act == ACT_LIGHT1 ? ACT_LIGHT2 : ACT_LIGHT3;
        if ((a->act == ACT_LIGHT1 || a->act == ACT_LIGHT2) && rec >= a->moves->light_cancel) {
            ActionId nx = a->act == ACT_LIGHT1 ? ACT_LIGHT2 : ACT_LIGHT3;
            if (exists(def_of(a, nx))) { r.light = 1; r.next_light = nx; }
            if (exists(def_of(a, ACT_HEAVY_COMBO))) { r.heavy = 1; r.next_heavy = ACT_HEAVY_COMBO; }
        }
        break;
    }
    case ACT_SHOOT:
        if (a->gun && f > gun_last(a->gun)) r.defend = r.swap = 1;   /* dash and guard cancel the shot's recovery */
        break;
    case ACT_DASH:
        if (f > def_of(a, ACT_DASH)->active) r.swap = 1;   /* 4.6: the dash's recovery */
        if (f >= DASH_ATTACK_FROM && exists(def_of(a, ACT_DASH_ATTACK))) {
            r.light = 1;
            r.next_light = ACT_DASH_ATTACK;
        }
        break;
    default:   /* guard, whiff, stagger, recoil, finisher: nothing starts */
        break;
    }
    return r;
}

static void decide(Combat *c, int i) {
    Actor *a = &c->a[i];
    if (stunned(a)) return;                   /* V43: presses wait in the buffer */
    Allowed ok = allowed(a);
    /* priority: guard > dash > finisher > heavy > light (3.2) */
    if (ok.defend && buffered(a, B_GUARD)) {
        consume(a, B_GUARD);
        /* V6: the stick decides; without stick input the guard faces the lock target */
        if (move_len(a) > MOVE_DEADZONE || a->lock < 0) face_move(a); else face_to(a, &c->a[a->lock]);
        start(a, ACT_GUARD, 0);
        return;
    }
    if (ok.defend && buffered(a, B_DASH) && a->dash_charges > 0 && exists(def_of(a, ACT_DASH))) {
        consume(a, B_DASH);
        face_move(a);
        a->dash_charges--;
        start(a, ACT_DASH, 0);
        cb_trail_start(a);                    /* V50: Funkenspur */
        return;
    }
    if (ok.finisher && buffered(a, B_LIGHT)) {
        int j = finisher_target(c, i);
        if (j >= 0) {
            consume(a, B_LIGHT);
            start(a, ACT_FINISHER, 0);
            a->finisher_target = j;
            float dx = c->a[j].x - a->x, dy = c->a[j].y - a->y, l = sqrtf(dx * dx + dy * dy);
            if (l > 0.001f) { a->face_x = dx / l; a->face_y = dy / l; }
            return;
        }
    }
    if (ok.heavy && buffered(a, B_HEAVY) && exists(def_of(a, ok.next_heavy))) {
        consume(a, B_HEAVY);
        aim_attack(c, i, ok.next_heavy);
        start(a, ok.next_heavy, 0);
        return;
    }
    if (ok.light && buffered(a, B_LIGHT) && exists(def_of(a, ok.next_light))) {
        consume(a, B_LIGHT);
        aim_attack(c, i, ok.next_light);
        start(a, ok.next_light, 0);
        a->weave_left = 0;
        return;
    }
    /* V64: a trigger held since its press starts the next shot from idle by itself, at the gun's own
     * cadence (pistol 13, shotgun 29 frames); weaving from a melee recovery still needs a press */
    int autofire = a->trigger && a->act == ACT_IDLE;
    if (ok.shoot && (buffered(a, B_SHOOT) || autofire) && a->gun && a->ammo > 0 && a->reload <= 0 &&
        !(combat_status_flags(a) & SF_NO_SHOOT)) {
        consume(a, B_SHOOT);
        aim_shot(c, i);
        /* V9: a shot from a light's recovery keeps the chain open until `weave` frames after the shot */
        if (ok.weave != ACT_IDLE && exists(def_of(a, ok.weave))) {
            a->weave_next = ok.weave;
            a->weave_left = (gun_len(a->gun) + a->gun->weave) * FX_ONE;
        } else {
            a->weave_left = 0;
        }
        start(a, ACT_SHOOT, 0);
        return;
    }
    /* 4.6, V34: the other melee weapon is in hand at once; the 8 frames are the price */
    if (ok.swap && buffered(a, B_SWITCH)) {
        consume(a, B_SWITCH);
        int other = 1 - a->melee_slot;
        if (!a->melee[other]) return;
        a->melee_slot = other;
        a->moves = a->melee[other];
        a->weave_left = 0;
        start(a, ACT_SWITCH, SWITCH_FRAMES * FX_ONE);
        emit(c, EV_SWITCH, i, i, other);
        return;
    }
    /* V55: cyberware last (3.2); the arm blade starts where a shot may start */
    if (ok.shoot && buffered(a, B_CYBER) && (a->mods.flags & AMF_ARM_BLADE) && a->cyber_cd <= 0) {
        consume(a, B_CYBER);
        aim_attack(c, i, ACT_ARM_BLADE);
        start(a, ACT_ARM_BLADE, 0);
        a->cyber_cd = ARM_BLADE_CD * FX_ONE;
        a->weave_left = 0;
    }
}

/* ------------------------------------------------------------------ one actor's frame */

static int in_reach(const Actor *a, const Actor *b, const ActionDef *d) {
    float dx = b->x - a->x, dy = b->y - a->y;
    float dist2 = dx * dx + dy * dy;
    float range = d->range, arc = d->arc;
    int32_t num, den;
    charge_frac(a, &num, &den);
    if (num > 0) {   /* V36: a charged heavy may reach further and wider */
        const Moveset *m = a->moves;
        if (m->charge_range > 0) range += (m->charge_range - d->range) * (float)num / (float)den;
        if (m->charge_arc > 0) arc += (m->charge_arc - d->arc) * (float)num / (float)den;
    }
    range += b->hurt;                    /* V61: a bigger hurtbox */
    if (dist2 > range * range) return 0;
    if (arc >= 360.0f || dist2 < 1.0f) return 1;
    float l = sqrtf(dist2);
    float cosang = (dx * a->face_x + dy * a->face_y) / l;
    return cosang >= cosf(arc * 0.5f * 3.14159265f / 180.0f);
}

/* returns 1 if time must not advance this step (heavy charge, guard turned into whiff) */
static int frame_logic(Combat *c, int i, Hit *hits, int *nhits) {
    Actor *a = &c->a[i];
    float dt = (float)a->time / FX_ONE;
    a->frame = a->t / FX_ONE + 1;
    int f = a->frame;

    switch (a->act) {
    case ACT_IDLE: case ACT_SWITCH: {   /* 4.6: walking goes on while switching (V34) */
        float l = move_len(a);
        if (l > MOVE_DEADZONE && !stunned(a)) {
            float s = (l > 1 ? 1 / l : 1) * ((float)g_tune.walk_x10 / 10.0f) * dt * move_factor(a);
            a->x += a->mx * s; a->y += a->my * s;
            face_move(a);
        }
        if (a->lock >= 0) face_to(a, &c->a[a->lock]);
        return 0;
    }
    case ACT_GUARD: {
        int held = (a->held & IN_GUARD) != 0;
        int pe = combat_parry_end(a);
        if (f >= pe && !held) {
            if (f == pe && !a->guard_parry_used) { start(a, ACT_GUARD_WHIFF, WHIFF_FRAMES * FX_ONE); return 1; }
            if (f > pe || a->guard_parry_used) { start(a, ACT_IDLE, 0); return 1; }
        }
        float l = move_len(a);
        if (f > pe && l > MOVE_DEADZONE) {
            float s = (l > 1 ? 1 / l : 1) * ((float)g_tune.walk_x10 / 10.0f) * GUARD_WALK * dt * move_factor(a);
            a->x += a->mx * s; a->y += a->my * s;
        }
        return 0;
    }
    case ACT_DASH: {
        const ActionDef *d = def_of(a, ACT_DASH);
        if (f <= d->active) {
            float s = d->step / (float)d->active * dt * move_factor(a);
            a->x += a->face_x * s; a->y += a->face_y * s;
            if (a->trail_left > 0) { a->trail_x1 = a->x; a->trail_y1 = a->y; }   /* V50: the path grows */
        }
        return 0;
    }
    case ACT_SHOOT: {
        const GunDef *g = a->gun;
        if (!g) return 0;
        if (g->aim > 0 && f <= g->aim - AIM_FROZEN && a->aim_target >= 0 && c->a[a->aim_target].alive)
            face_to(a, &c->a[a->aim_target]);                 /* the laser follows (spec 9, V12) */
        int fired = (int)a->hit_mask;                         /* shots of this burst so far */
        if (fired >= gun_shots(g) || a->ammo <= 0 || f < gun_first(g) + fired * g->gap) return 0;
        if (combat_status_flags(a) & SF_NO_SHOOT) return 0;  /* V41: a blocked weapon stops mid-burst */
        a->hit_mask = (uint32_t)(fired + 1);                  /* V10: shot 1 leaves on frame aim + startup + 1 */
        if (g->aim == 0 && a->lock >= 0) face_to(a, &c->a[a->lock]);
        int pellets = g->pellets > 1 ? g->pellets : 1, k = 0;
        for (int n = 0; n < pellets; n++) {                   /* V38: an even fan over `spread` degrees */
            float dx = a->face_x, dy = a->face_y;
            if (pellets > 1) {
                float ang = (-0.5f * g->spread + g->spread * (float)n / (float)(pellets - 1)) * DEG;
                float cs = cosf(ang), sn = sinf(ang);
                dx = a->face_x * cs - a->face_y * sn;
                dy = a->face_x * sn + a->face_y * cs;
            }
            while (k < CB_MAX_PROJ && c->p[k].alive) k++;
            if (k >= CB_MAX_PROJ) break;
            float o = CB_BODY_RADIUS + 2;
            c->p[k] = (Projectile){ 1, i, a->team, a->x + dx * o, a->y + dy * o, dx, dy, g->range, g, 0, 0 };
        }
        a->ammo--;
        a->since_shot = 0;
        if (a->hover) a->low_left = DRONE_LOW * FX_ONE;   /* V17: it sinks after the shot */
        emit(c, EV_SHOT, i, i, a->ammo);
        if (a->ammo <= 0) { a->reload = g->reload * FX_ONE; emit(c, EV_RELOAD, i, i, 0); }
        return 0;
    }
    case ACT_FINISHER: {
        const ActionDef *d = def_of(a, ACT_FINISHER);
        if (f == d->startup + 1 && a->hit_mask == 0) {
            a->hit_mask = 1;
            int j = a->finisher_target;
            Actor *b = &c->a[j];
            if (b->alive) {
                int lethal = b->elite ? 0 : (b->hp * 100 <= b->hp_max * 40);
                int pc = b->finisher_pct > 0 ? b->finisher_pct : b->elite ? 20 : 40;   /* V71: the boss sets its own */
                int dmg = lethal ? b->hp : b->hp_max * pc / 100;
                b->hp -= dmg;
                emit(c, EV_FINISHER, i, j, dmg);
                set_hitstop(a, d->hitstop);
                set_hitstop(b, d->hitstop);
                gain_od(a, OD_GAIN_FINISHER);
                a->ram += 2 + a->mods.finisher_ram;   /* 5.5 (+ Datenernte), capped by the actor's memory */
                if (a->ram > a->ram_max) a->ram = a->ram_max;
                kill_check(c, i, j);
                if (b->alive) { start(b, ACT_IDLE, 0); b->poise = b->poise_max; }
            }
        }
        return 0;
    }
    default:
        break;
    }

    if (!is_attack(a->act)) return 0;   /* stagger, recoil, whiff: just time */

    const ActionDef *d = def_of(a, a->act);
    if (a->act == ACT_HEAVY && f == d->startup && (a->held & IN_HEAVY) && a->charge < a->moves->charge_max * FX_ONE) {
        a->charge += a->time;              /* charging holds the attack at its last startup frame */
        return 1;
    }
    if (d->flags & AF_LUNGE) {           /* V70: stands through the wind-up, covers the ground while active */
        if (f > d->startup && f <= d->startup + d->active && d->active > 0) {
            float s = d->step / (float)d->active * dt;
            a->x += a->face_x * s; a->y += a->face_y * s;
        }
    } else if (f <= d->startup + d->active) {
        float s = d->step / (float)(d->startup + d->active) * dt;
        a->x += a->face_x * s; a->y += a->face_y * s;
    }
    if (f > d->startup && f <= d->startup + d->active && d->damage > 0) {
        for (int j = 0; j < c->n; j++) {
            Actor *b = &c->a[j];
            if (j == i || !b->alive || b->team == a->team || (a->hit_mask & (1u << j))) continue;
            if (!in_reach(a, b, d)) continue;
            if (combat_flies_high(b) && !reaches_up(a->act)) continue;   /* spec 11: the blade passes under a hovering drone */
            a->hit_mask |= 1u << j;
            if (*nhits < CB_MAX_HITS) hits[(*nhits)++] = (Hit){ i, j, HK_MELEE };
        }
        if (f == d->startup + 1) cb_wave_hits(c, i, hits, nhits);   /* V52: after the blade's own hits */
    }
    return 0;
}

/* ------------------------------------------------------------------ hit resolution (5.3 - 5.6) */

static void resolve(Combat *c, Hit h) {
    if (h.kind != HK_MELEE) { cb_resolve_area(c, h); return; }
    Actor *a = &c->a[h.att], *b = &c->a[h.def];
    if (!b->alive) return;
    const ActionDef *d = def_of(a, a->act);
    if (!is_attack(a->act)) return;            /* the attacker was interrupted in the same step */

    int dmg = d->damage, pd = d->poise;
    int32_t num, den;
    charge_frac(a, &num, &den);
    if (num > 0) {   /* 4.1 smooth (katana) or V36 in levels (hammer) */
        dmg += (a->moves->charge_dmg - d->damage) * num / den;
        pd += (a->moves->charge_poise - d->poise) * num / den;
    }
    /* V44: melee crits only through a bonus (the roll is skipped without one: replays stay as they were) */
    /* V53: a weak spot always crits, without a roll */
    if (cb_weak_dir(c, h.att, h.def, a->x - b->x, a->y - b->y) ||
        (a->mods.crit_pct_bonus > 0 && (int)(next_rng(c) % 100u) < a->mods.crit_pct_bonus)) dmg = dmg * 3 / 2;
    dmg = pct(dmg, a->mods.damage_pct);
    pd = pct(pd, a->mods.poise_dmg_pct);

    /* invulnerable: finisher, overdrive activation */
    if (b->act == ACT_FINISHER || b->od_invuln > 0) return;

    /* dash i-frames (4.2) */
    if (cb_dodged(c, h.att, h.def)) return;

    /* guard (4.3): only against hits from the front half, never against red attacks */
    float fx = a->x - b->x, fy = a->y - b->y;
    int front = fx * b->face_x + fy * b->face_y >= 0;
    if (b->act == ACT_GUARD && front && !(d->flags & AF_UNPARRYABLE)) {
        if (b->frame <= combat_parry_end(b)) {
            int perfect = b->frame <= combat_perfect_end(b);
            b->guard_parry_used = 1;
            gain_od(b, perfect ? OD_GAIN_PERFECT_PARRY : OD_GAIN_PARRY);
            if (perfect) cb_parry_heal(c, h.def);
            a->poise -= (perfect ? PERFECT_PARRY_POISE : PARRY_POISE) * FX_ONE;
            a->poise_idle = -a->time;   /* the hit frame itself is not quiet */
            set_hitstop(a, perfect ? PERFECT_PARRY_HITSTOP : PARRY_HITSTOP);
            set_hitstop(b, perfect ? PERFECT_PARRY_HITSTOP : PARRY_HITSTOP);
            emit(c, perfect ? EV_PERFECT_PARRY : EV_PARRY, h.def, h.att, 0);
            if (a->poise <= 0) stagger(c, h.att, a->stagger_frames);
            else if (perfect) start(a, ACT_RECOIL, RECOIL_FRAMES * FX_ONE);
            return;
        }
        int chip = (dmg * CHIP_PERCENT + 50) / 100;
        if (chip < 1) chip = 1;
        b->hp -= chip;
        b->poise -= pd * FX_ONE;
        b->poise_idle = -b->time;   /* the hit frame itself is not quiet */
        set_hitstop(a, d->hitstop);
        set_hitstop(b, d->hitstop);
        emit(c, EV_BLOCK, h.att, h.def, chip);
        if (b->poise <= 0) { emit(c, EV_GUARD_BREAK, h.att, h.def, 0); stagger(c, h.def, GUARD_BREAK_FRAMES); }
        kill_check(c, h.att, h.def);
        return;
    }

    /* a clean hit */
    int was_staggered = b->act == ACT_STAGGER;
    if (was_staggered) dmg = dmg * STAGGER_DAMAGE / 100;
    int armor = cb_armor(b);
    dmg = (dmg * 100 + (100 + armor) / 2) / (100 + armor);
    dmg = pct(dmg, cb_status_taken_pct(b));
    if (dmg < 1) dmg = 1;
    b->hp -= dmg;
    emit(c, EV_HIT, h.att, h.def, dmg);

    int superarmor = 0, in_startup = 0;
    if (is_attack(b->act)) {
        const ActionDef *bd = def_of(b, b->act);
        in_startup = b->frame <= bd->startup;
        superarmor = (bd->flags & AF_SUPERARMOR) && b->frame <= bd->startup + bd->active;
    } else if (b->act == ACT_SHOOT && b->gun) {
        in_startup = b->frame < gun_first(b->gun);   /* V11: a shot in its startup breaks like a melee attack */
    }
    if (superarmor) pd /= 2;
    if (b->poise_max <= 0) pd = 0;   /* spec 11: the drone has no poise */
    b->poise -= pd * FX_ONE;
    b->poise_idle = -b->time;   /* the hit frame itself is not quiet */

    set_hitstop(a, d->hitstop);
    set_hitstop(b, d->hitstop);
    float l = sqrtf(fx * fx + fy * fy);
    if (l > 0.001f) { b->x -= fx / l * d->knock; b->y -= fy / l * d->knock; }

    kill_check(c, h.att, h.def);
    if (!b->alive) return;
    if (b->poise_max > 0 && b->poise <= 0 && !was_staggered) stagger(c, h.def, b->stagger_frames);
    else if (in_startup && !superarmor && pd >= INTERRUPT_POISE) {
        emit(c, EV_INTERRUPT, h.att, h.def, 0);
        start(b, ACT_IDLE, 0);
    }
}

/* ------------------------------------------------------------------ projectiles (4.3, 4.4, 5.4) */

/* one projectile reaches actor j; returns 1 if the projectile is used up */
static int resolve_proj(Combat *c, Projectile *p, int j) {
    Actor *b = &c->a[j];
    const GunDef *g = p->gun;
    int att = p->owner;
    if (b->act == ACT_FINISHER || b->od_invuln > 0) { p->passed |= 1u << j; return 0; }
    if (cb_dodged(c, att, j)) { p->passed |= 1u << j; return 0; }
    int front = -p->dx * b->face_x - p->dy * b->face_y >= 0;
    if (b->act == ACT_GUARD && front) {
        if (b->frame <= combat_parry_end(b)) {   /* V8: the projectile is destroyed; no poise or hitstop for a distant shooter */
            int perfect = b->frame <= combat_perfect_end(b);
            b->guard_parry_used = 1;
            gain_od(b, perfect ? OD_GAIN_PERFECT_PARRY : OD_GAIN_PARRY);
            if (perfect) cb_parry_heal(c, j);
            emit(c, perfect ? EV_PERFECT_PARRY : EV_PARRY, j, att, 0);
            Actor *s = &c->a[att];   /* V18: a drone breaks after parry_stagger parried bullets */
            if (s->alive && s->parry_stagger > 0 && ++s->parry_count >= s->parry_stagger) {
                s->parry_count = 0;
                stagger(c, att, s->stagger_frames);
            }
            if (b->mods.flags & AMF_BULLET_REFLECT) { cb_reflect(c, p, j); return 0; }   /* V51: it flies back */
            return 1;
        }
        int chip = (g->damage * CHIP_PERCENT + 50) / 100;
        if (chip < 1) chip = 1;
        b->hp -= chip;
        b->poise -= g->poise * FX_ONE;
        b->poise_idle = -b->time;
        emit(c, EV_BLOCK, att, j, chip);
        if (b->poise <= 0) { emit(c, EV_GUARD_BREAK, att, j, 0); stagger(c, j, GUARD_BREAK_FRAMES); }
        kill_check(c, att, j);
        return 1;
    }
    const Actor *s = &c->a[att];
    int dmg = g->damage;
    int crit = (int)(next_rng(c) % 100u) < g->crit_pct + s->mods.crit_pct_bonus;   /* always rolled: replays stay */
    if (crit || cb_weak_dir(c, att, j, -p->dx, -p->dy)) dmg = dmg * 3 / 2;          /* V53 */
    dmg = pct(dmg, s->mods.damage_pct);
    int was_staggered = b->act == ACT_STAGGER;
    if (was_staggered) dmg = dmg * STAGGER_DAMAGE / 100;
    int armor = cb_armor(b);
    dmg = (dmg * 100 + (100 + armor) / 2) / (100 + armor);
    dmg = pct(dmg, cb_status_taken_pct(b));
    if (dmg < 1) dmg = 1;
    b->hp -= dmg;
    emit(c, EV_HIT, att, j, dmg);
    int pd = pct(g->poise, s->mods.poise_dmg_pct), superarmor = 0, in_startup = 0;
    if (is_attack(b->act)) {
        const ActionDef *bd = def_of(b, b->act);
        in_startup = b->frame <= bd->startup;
        superarmor = (bd->flags & AF_SUPERARMOR) && b->frame <= bd->startup + bd->active;
    } else if (b->act == ACT_SHOOT && b->gun) {
        in_startup = b->frame < gun_first(b->gun);
    }
    if (superarmor) pd /= 2;
    if (b->poise_max <= 0) pd = 0;
    b->poise -= pd * FX_ONE;
    b->poise_idle = -b->time;
    set_hitstop(b, 1);                                   /* 5.4: 1 frame, target only */
    b->x += p->dx * g->knock; b->y += p->dy * g->knock;
    kill_check(c, att, j);
    if (!b->alive) return 1;
    if (b->poise_max > 0 && b->poise <= 0 && !was_staggered) stagger(c, j, b->stagger_frames);
    else if (in_startup && !superarmor && pd >= INTERRUPT_POISE) { emit(c, EV_INTERRUPT, att, j, 0); start(b, ACT_IDLE, 0); }
    return 1;
}

/* spec 2, step 7: projectiles move in world time and hit after the melee hits */
static void move_projectiles(Combat *c) {
    for (int k = 0; k < CB_MAX_PROJ; k++) {
        Projectile *p = &c->p[k];
        if (!p->alive) continue;
        float mv = p->gun->speed * (float)c->world_time / FX_ONE;
        int n = (int)(mv / 4.0f) + 1;                    /* sub-steps of at most 4 E: nothing is skipped */
        float sub = mv / (float)n, reach = CB_BODY_RADIUS + p->gun->radius;
        for (int s = 0; s < n && p->alive; s++) {
            p->x += p->dx * sub; p->y += p->dy * sub;
            p->left -= sub;
            for (int j = 0; j < c->n && p->alive; j++) {
                const Actor *b = &c->a[j];
                if (!b->alive || b->team == p->team || (p->passed & (1u << j))) continue;
                float dx = b->x - p->x, dy = b->y - p->y, r = reach + b->hurt;   /* V61 */
                if (dx * dx + dy * dy > r * r) continue;
                if (resolve_proj(c, p, j)) p->alive = 0;
            }
            if (p->left <= 0) p->alive = 0;
        }
    }
}

/* ------------------------------------------------------------------ the step */

void combat_step(Combat *c, const Intent *in) {
    c->nev = 0;

    /* 1. inputs into the buffer; 2. overdrive on/off (8.2) */
    for (int i = 0; i < c->n; i++) {
        Actor *a = &c->a[i];
        if (!a->alive) continue;
        for (int b = 0; b < CB_INTENT_BITS; b++)
            if (in[i].pressed & (1u << b)) a->buf_age[b] = 1;
        a->held = in[i].held;
        if (in[i].pressed & IN_SHOOT) a->trigger = 1;           /* V64: hold to auto-fire */
        if (!(in[i].held & IN_SHOOT)) a->trigger = 0;
        a->mx = in[i].mx; a->my = in[i].my;
        hack_intent(a, &in[i]);
        if (buffered(a, B_OVERDRIVE)) {
            consume(a, B_OVERDRIVE);
            if (a->od_active) {
                a->od_active = 0; a->od_cooldown = OD_COOLDOWN * FX_ONE;
                emit(c, EV_OVERDRIVE_OFF, i, i, 0);
            } else if (a->od >= OD_MIN && a->od_cooldown <= 0 && !(combat_status_flags(a) & SF_NO_OD) &&
                       a->act != ACT_STAGGER && !stunned(a)) {
                a->od_active = 1; a->od_invuln = OD_ACTIVATION * FX_ONE;
                if (a->act == ACT_GUARD && a->t < OD_GUARD_CANCEL * FX_ONE) start(a, ACT_IDLE, 0);
                emit(c, EV_OVERDRIVE_ON, i, i, 0);
            }
        }
    }

    /* 3. time per actor (8.1) */
    int any_od = 0;
    int32_t world = FX_ONE;   /* V47: with several actors in Overdrive the slowest world factor wins */
    for (int i = 0; i < c->n; i++) {
        const Actor *a = &c->a[i];
        if (!a->alive || !a->od_active) continue;
        int32_t w = a->mods.od_world_fx > 0 ? a->mods.od_world_fx : TIME_WORLD_OD;
        any_od = 1;
        if (w < world) world = w;
    }
    c->world_time = world;
    for (int i = 0; i < c->n; i++) {
        Actor *a = &c->a[i];
        if (!a->alive) continue;
        if (a->hitstop > 0) { a->time = 0; a->hitstop -= FX_ONE; if (a->hitstop < 0) a->hitstop = 0; }
        else if (a->od_active) a->time = FX_ONE;
        else if (any_od && a->is_player) a->time = TIME_PLAYER_VS_OD;
        else a->time = c->world_time;
    }

    /* 4. actions */
    Hit hits[CB_MAX_HITS];
    int nhits = 0;
    uint8_t hold_time[CB_MAX_ACTORS] = { 0 };
    for (int i = 0; i < c->n; i++) {
        Actor *a = &c->a[i];
        if (!a->alive || a->time == 0) continue;
        decide(c, i);
        hold_time[i] = (uint8_t)frame_logic(c, i, hits, &nhits);
        cb_trail_hits(c, i, hits, &nhits);   /* V50 */
    }

    /* 5. all hits of this step at once: simultaneous hits trade (spec 2, 16) */
    int32_t poise_before[CB_MAX_ACTORS];
    for (int i = 0; i < c->n; i++) poise_before[i] = c->a[i].poise;
    for (int k = 0; k < nhits; k++) resolve(c, hits[k]);
    move_projectiles(c);
    hack_update(c, poise_before);   /* spec 6: aborts by this step's hits, then uploads and effects */

    /* 6. resources, then advance each actor's own time */
    for (int i = 0; i < c->n; i++) {
        Actor *a = &c->a[i];
        if (!a->alive) continue;

        if (a->od_invuln > 0) a->od_invuln -= FX_ONE;
        if (a->od_cooldown > 0) a->od_cooldown -= FX_ONE;
        if (a->od_active) {
            a->od_frac += pct(g_tune.od_drain, a->mods.od_drain_pct) * a->time;   /* per second -> per frame without rounding loss */
            a->od -= a->od_frac / 60;
            a->od_frac %= 60;
            if (a->od <= 0) {
                a->od = 0; a->od_active = 0; a->od_cooldown = OD_COOLDOWN * FX_ONE;
                emit(c, EV_OVERDRIVE_OFF, i, i, 0);
            }
        } else if (a->od < OD_MAX) {
            a->od_frac += OD_REGEN_PER_SEC * a->time;
            a->od += a->od_frac / 60;
            a->od_frac %= 60;
            if (a->od > OD_MAX) a->od = OD_MAX;
        }

        if (a->gun) {   /* 4.4: reload when empty, or after idle_reload frames without a shot */
            if (a->reload > 0) {
                a->reload -= a->time;
                if (a->reload <= 0) { a->reload = 0; a->ammo = combat_mag(a); }
            } else if (a->ammo < combat_mag(a)) {
                a->since_shot += a->time;
                if (a->since_shot >= a->gun->idle_reload * FX_ONE) {
                    a->since_shot = 0;
                    a->reload = a->gun->reload * FX_ONE;
                    emit(c, EV_RELOAD, i, i, 0);
                }
            }
        }
        if (a->weave_left > 0) a->weave_left -= a->time;
        if (a->low_left > 0) a->low_left -= a->time;
        if (a->cyber_cd > 0) a->cyber_cd -= a->time;
        if (a->trail_left > 0 && (a->trail_left -= a->time) < 0) a->trail_left = 0;
        if (a->wave_left > 0) a->wave_left -= a->time;

        if (a->dash_charges < combat_dash_max(a)) {
            a->dash_recharge += a->time;
            if (a->dash_recharge >= DASH_RECHARGE * FX_ONE) { a->dash_charges++; a->dash_recharge -= DASH_RECHARGE * FX_ONE; }
        } else {
            a->dash_recharge = 0;
        }

        if (a->act != ACT_STAGGER) {
            a->poise_idle += a->time;
            int regen = cb_status_regen_pct(a);
            if (a->poise_idle >= POISE_IDLE * FX_ONE && a->poise < a->poise_max && regen > -100) {
                a->poise += (regen ? POISE_REGEN * (100 + regen) / 100 : POISE_REGEN) * a->time / FX_ONE;
                if (a->poise > a->poise_max) a->poise = a->poise_max;
            }
        }

        if (a->time > 0) {
            cb_status_tick(c, i);                     /* B12: statuses in own time; DoT may kill */
            if (!a->alive) continue;
            for (int b = 0; b < CB_INTENT_BITS; b++)
                if (a->buf_age[b] && ++a->buf_age[b] > CB_BUFFER_FRAMES) a->buf_age[b] = 0;
            if (!hold_time[i] && a->act != ACT_IDLE) {
                a->t += a->time;
                int32_t len = action_len(a);
                if (len > 0 && a->t >= len) {
                    if (a->act == ACT_STAGGER) a->poise = a->poise_max;
                    start(a, ACT_IDLE, 0);
                }
            }
        }
    }
    /* bodies push each other apart; a dashing body passes through (prototype rule) */
    for (int i = 0; i < c->n; i++) {
        Actor *a = &c->a[i];
        if (!a->alive || a->act == ACT_DASH) continue;
        for (int j = i + 1; j < c->n; j++) {
            Actor *b = &c->a[j];
            if (!b->alive || b->act == ACT_DASH) continue;
            float dx = b->x - a->x, dy = b->y - a->y, d2 = dx * dx + dy * dy, min = 2 * CB_BODY_RADIUS;
            if (d2 >= min * min) continue;
            float d = sqrtf(d2), ux, uy;
            if (d < 0.001f) { ux = (i & 1) ? -1.0f : 1.0f; uy = 0; d = 0; }   /* same spot: fixed side */
            else { ux = dx / d; uy = dy / d; }
            float push = (min - d) * 0.5f;
            a->x -= ux * push; a->y -= uy * push;
            b->x += ux * push; b->y += uy * push;
        }
    }

    /* locks end on death or distance (4.5) */
    for (int i = 0; i < c->n; i++) {
        Actor *a = &c->a[i];
        if (a->lock < 0) continue;
        const Actor *b = &c->a[a->lock];
        if (!a->alive || !b->alive || dist2(a, b) > LOCK_BREAK * LOCK_BREAK || (combat_status_flags(a) & SF_NO_LOCK)) a->lock = -1;
    }
    c->frame++;
}


/* V68: the ring turns slowly and breathes; each drone weaves its own angle and wobble on top, so
 * the swarm looks alive but stays inside CB_SWARM_SPREAD (22 + 4 + 1.5 ring + 3 * sqrt 2 wobble = 31.7 at the very worst) */
void combat_swarm_offset(int k, int n, uint32_t t, uint32_t seed, float *dx, float *dy, float *dh) {
    float ft = (float)t, fk = (float)k, ph = (float)(((seed * 2654435761u) >> 16) % 628u) * 0.01f;
    float ang = ph + ft * 0.03f + 6.2831853f * fk / (float)(n > 0 ? n : 1) + 0.15f * sinf(ft * 0.07f + fk * 2.4f);
    float r = n == 1 ? 6.0f : 22.0f + 4.0f * sinf(ft * 0.045f + ph) + 1.5f * sinf(ft * 0.09f + fk * 1.3f);
    *dx = cosf(ang) * r + 3.0f * sinf(ft * 0.11f + fk * 2.1f + ph);
    *dy = sinf(ang) * r + 3.0f * cosf(ft * 0.13f + fk * 1.7f);
    *dh = 5.0f + 3.0f * sinf(ft * 0.15f + fk * 1.7f);
}
