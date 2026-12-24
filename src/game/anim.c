/* Sprite animation selection (B18). Pure C: unit-tested in tests/test_anim.c. */
#include <string.h>
#include "core/pak.h"
#include "game/anim.h"
#include "game/game.h"
#include "combat/ai.h"

#define PARRY_ANIM 15       /* frames of the parry animation (Game.parry_t starts here) */
#define SHOOT_ACTIVE 2      /* frames the shoot animation's strike frame shows */

enum { M_LOOP, M_SPREAD, M_HOLD };
#define ANY 0xFF

/* One row: for a character set (or ANY) and an action key, the sprite names to try in order
 * ("{w}" = katana / hammer, the actor's melee weapon), how the frames run, and the timing data:
 *   M_LOOP   frame = tick / rate, looping
 *   M_SPREAD windup frames over the startup, strike frames over the active frames, the rest over
 *            the recovery (anim_spread); without phases evenly over the action
 *   M_HOLD   rate frames per animation frame from the action start, then the last frame is held
 * Set rows come first and win. New names need only a row here (or none: missing = graybox). */
typedef struct { uint8_t set, key, mode, windup, strike, rate; const char *names; } AnimRow;
static const AnimRow k_rows[] = {
    { ANIM_SET_PUNK,     AK_LIGHT1,      M_SPREAD, 2, 1, 0,  "attack" },   /* ASSETS 5.2: 2 wind-up, 1 stab, 2 back */
    { ANIM_SET_PUNK,     AK_LIGHT2,      M_SPREAD, 2, 1, 0,  "attack" },
    { ANIM_SET_PUNK,     AK_LIGHT3,      M_SPREAD, 2, 1, 0,  "attack" },
    { ANIM_SET_PUNK,     AK_DASH_ATTACK, M_SPREAD, 2, 1, 0,  "attack" },
    { ANIM_SET_SHIELD,   AK_LIGHT1,      M_SPREAD, 2, 1, 0,  "attack" },
    { ANIM_SET_SHIELD,   AK_LIGHT2,      M_SPREAD, 2, 1, 0,  "attack" },
    { ANIM_SET_SHIELD,   AK_GUARD,       M_HOLD,   0, 0, 3,  "block|guard" },
    { ANIM_SET_DRONE,    AK_IDLE,        M_LOOP,   0, 0, 4,  "fly" },
    { ANIM_SET_DRONE,    AK_MOVE,        M_LOOP,   0, 0, 4,  "fly" },
    { ANIM_SET_DRONE,    AK_AIM,         M_LOOP,   0, 0, 4,  "fly" },
    { ANIM_SET_DRONE,    AK_STAGGER,     M_SPREAD, 0, 0, 0,  "hit|low" },
    /* B24 (V83): the Enforcer: the white combo swings attack_a (overhead), the red charge is attack_b,
     * the red ground slam from the combo attack_c (ASSETS 5.3) */
    { ANIM_SET_MINIBOSS, AK_MOVE,        M_LOOP,   0, 0, 6,  "walk|run" },
    { ANIM_SET_MINIBOSS, AK_LIGHT1,      M_SPREAD, 2, 2, 0,  "attack_a" },
    { ANIM_SET_MINIBOSS, AK_LIGHT2,      M_SPREAD, 2, 2, 0,  "attack_a" },
    { ANIM_SET_MINIBOSS, AK_LIGHT3,      M_SPREAD, 2, 2, 0,  "attack_a" },
    { ANIM_SET_MINIBOSS, AK_HEAVY,       M_SPREAD, 2, 2, 0,  "attack_b|attack_a" },
    { ANIM_SET_MINIBOSS, AK_HEAVY_COMBO, M_SPREAD, 2, 2, 0,  "attack_c|attack_a" },
    { ANIM_SET_BOSS,     AK_MOVE,        M_LOOP,   0, 0, 6,  "walk|run" },   /* boss_p1_* (prefix) */
    { ANIM_SET_BOSS,     AK_LIGHT1,      M_SPREAD, 2, 2, 0,  "attack_a" },
    { ANIM_SET_BOSS,     AK_LIGHT2,      M_SPREAD, 2, 2, 0,  "attack_b|attack_a" },
    { ANIM_SET_BOSS,     AK_LIGHT3,      M_SPREAD, 2, 2, 0,  "attack_b|attack_a" },
    { ANIM_SET_BOSS,     AK_HEAVY,       M_SPREAD, 2, 2, 0,  "attack_c|attack_a" },
    { ANIM_SET_BOSS,     AK_HEAVY_COMBO, M_SPREAD, 2, 2, 0,  "attack_c|attack_a" },
    { ANIM_SET_BOSS,     AK_HIT,         M_SPREAD, 0, 0, 0,  "hit|phase|idle" },     /* no boss hit art */
    { ANIM_SET_BOSS,     AK_STAGGER,     M_SPREAD, 0, 0, 0,  "stagger|phase|idle" },
    { ANIM_SET_BOSS,     AK_DEATH,       M_HOLD,   0, 0, 6,  "death|phase" },
    { ANIM_SET_BOSS,     AK_PHASE,       M_HOLD,   0, 0, 8,  "phase|idle" },     /* B21: 8 pictures over the 60-frame roar */
    { ANY, AK_IDLE,        M_LOOP,   0, 0, 8,  "idle" },
    { ANY, AK_MOVE,        M_LOOP,   0, 0, 5,  "run|walk" },
    { ANY, AK_DASH,        M_SPREAD, 0, 0, 0,  "dash|run|walk" },
    { ANY, AK_LIGHT1,      M_SPREAD, 1, 1, 0,  "{w}_light1|light1|attack" },
    { ANY, AK_LIGHT2,      M_SPREAD, 1, 1, 0,  "{w}_light2|{w}_light1|light2|attack" },
    { ANY, AK_LIGHT3,      M_SPREAD, 1, 1, 0,  "{w}_light3|{w}_light2|light3|attack" },
    { ANY, AK_HEAVY,       M_SPREAD, 2, 2, 0,  "{w}_heavy|heavy|attack" },   /* 2 charge frames held */
    { ANY, AK_HEAVY_COMBO, M_SPREAD, 2, 2, 0,  "{w}_heavy|heavy|attack" },   /* B24: as the heavy */
    { ANY, AK_DASH_ATTACK, M_SPREAD, 1, 1, 0,  "{w}_dash_attack|{w}_light2|{w}_light1|attack" },
    { ANY, AK_GUARD,       M_HOLD,   0, 0, 3,  "guard|block" },
    { ANY, AK_PARRY,       M_HOLD,   0, 0, 5,  "parry|guard|block" },
    { ANY, AK_SHOOT,       M_SPREAD, 1, 1, 0,  "shoot" },
    { ANY, AK_AIM,         M_LOOP,   0, 0, 10, "aim|shoot" },
    { ANY, AK_HACK,        M_LOOP,   0, 0, 8,  "hack" },
    { ANY, AK_ARM_BLADE,   M_SPREAD, 1, 1, 0,  "armblade|{w}_light1" },
    { ANY, AK_SWITCH,      M_SPREAD, 0, 0, 0,  "switch" },
    { ANY, AK_HIT,         M_SPREAD, 0, 0, 0,  "hit" },
    { ANY, AK_STAGGER,     M_SPREAD, 0, 0, 0,  "stagger|hit" },
    { ANY, AK_FINISHER,    M_SPREAD, 0, 0, 0,  "finisher_{w}|finisher_katana|{w}_heavy" },
    { ANY, AK_DEATH,       M_HOLD,   0, 0, 6,  "death" },
    { ANY, AK_FLY_LOW,     M_LOOP,   0, 0, 4,  "low|fly" },
    { ANY, AK_OD,          M_LOOP,   0, 0, 6,  "od" },
};
#define NROWS ((int)(sizeof(k_rows) / sizeof(k_rows[0])))

static const char *const k_prefix[ANIM_SET_COUNT] = {
    "player", "punk", "gunslinger", "drone", "razor", "shield", "miniboss", "boss_p1",   /* later phases: k_boss_prefix */
};
static const char *const k_boss_prefix[3] = { "boss_p1", "boss_p2", "boss_p3" };   /* B21: one art set per phase */
const char *anim_set_prefix(AnimSet s) { return (unsigned)s < ANIM_SET_COUNT ? k_prefix[s] : "?"; }

int anim_spread(int f, int startup, int active, int total, int n, int windup, int strike) {
    if (n <= 1) return 0;
    if (total < 1) total = 1;
    if (f < 1) f = 1;
    if (f > total) f = total;
    int i;
    if (windup <= 0 && strike <= 0) {
        i = (f - 1) * n / total;
    } else {
        if (startup < 0) startup = 0;
        if (active < 0) active = 0;
        if (windup > n - 1) windup = n - 1;
        if (strike > n - windup) strike = n - windup;
        int rec = n - windup - strike, rlen = total - startup - active;
        if (f <= startup) i = windup > 0 ? (f - 1) * windup / startup : 0;
        else if (f <= startup + active) i = windup + (strike > 0 ? (f - startup - 1) * strike / active : 0);
        else if (rec > 0 && rlen > 0) i = windup + strike + (f - startup - active - 1) * rec / rlen;
        else i = windup + strike - 1;
        if (i < 0) i = 0;
    }
    return i < n ? i : n - 1;
}

int anim_dir(float sx, float sy, int *mirror) {
    const float t = 0.41421356f;   /* tan 22.5 degrees: the sector borders */
    float ax = sx < 0 ? -sx : sx, ay = sy < 0 ? -sy : sy;
    int d;
    *mirror = 0;
    if (ax == 0 && ay == 0) return PAK_DIR_S;
    if (ay <= t * ax) d = PAK_DIR_E;
    else if (ax <= t * ay) return sy > 0 ? PAK_DIR_S : PAK_DIR_N;
    else d = sy > 0 ? PAK_DIR_SE : PAK_DIR_NE;
    *mirror = sx < 0;
    return d;
}

int anim_dir_fallback(int dir, int k) {
    static const uint8_t order[PAK_DIRS][5] = {
        { PAK_DIR_S, PAK_DIR_SE, PAK_DIR_E, PAK_DIR_N, PAK_DIR_NE },   /* none: as s */
        { PAK_DIR_S, PAK_DIR_SE, PAK_DIR_E, PAK_DIR_NE, PAK_DIR_N },
        { PAK_DIR_SE, PAK_DIR_E, PAK_DIR_S, PAK_DIR_NE, PAK_DIR_N },
        { PAK_DIR_E, PAK_DIR_SE, PAK_DIR_NE, PAK_DIR_S, PAK_DIR_N },
        { PAK_DIR_NE, PAK_DIR_E, PAK_DIR_N, PAK_DIR_SE, PAK_DIR_S },
        { PAK_DIR_N, PAK_DIR_NE, PAK_DIR_E, PAK_DIR_SE, PAK_DIR_S },
    };
    if (dir < 0 || dir >= PAK_DIRS || k < 0 || k >= 5) return 0;
    return order[dir][k];
}

static const ActionDef *def_of(const Actor *a) {
    if (a->act == ACT_ARM_BLADE) return &g_arm_blade;
    return a->moves ? &a->moves->act[a->act] : 0;
}

void anim_timing(const Actor *a, const AnimCtx *c, AnimTiming *t) {
    memset(t, 0, sizeof(*t));
    t->frame = a->frame;
    if (c->dead_t >= 0) { t->key = AK_DEATH; t->frame = c->dead_t + 1; return; }
    if (c->roar > 0) { t->key = AK_PHASE; t->frame = c->roar; return; }   /* B21: the boss roars */
    if (c->parry_t > 0 && (a->act == ACT_IDLE || a->act == ACT_GUARD)) {
        t->key = AK_PARRY; t->frame = PARRY_ANIM - c->parry_t + 1; return;
    }
    const ActionDef *d = def_of(a);
    switch (a->act) {
    case ACT_LIGHT1: t->key = AK_LIGHT1; break;
    case ACT_LIGHT2: t->key = AK_LIGHT2; break;
    case ACT_LIGHT3: t->key = AK_LIGHT3; break;
    case ACT_HEAVY: t->key = AK_HEAVY; break;
    case ACT_HEAVY_COMBO: t->key = AK_HEAVY_COMBO; break;   /* B24: its own key, the same art unless a set has one */
    case ACT_DASH_ATTACK: t->key = AK_DASH_ATTACK; break;
    case ACT_DASH: t->key = AK_DASH; break;
    case ACT_ARM_BLADE: t->key = AK_ARM_BLADE; break;
    case ACT_GUARD: case ACT_GUARD_WHIFF: t->key = AK_GUARD; return;
    case ACT_RECOIL: t->key = AK_HIT; t->total = a->act_len / FX_ONE; return;
    case ACT_STAGGER: t->key = AK_STAGGER; t->total = a->act_len / FX_ONE; return;
    case ACT_FINISHER: t->key = AK_FINISHER; t->total = a->act_len / FX_ONE; return;
    case ACT_SWITCH: t->key = AK_SWITCH; t->total = SWITCH_FRAMES; return;
    case ACT_SHOOT:
        if (combat_aiming(a)) { t->key = AK_AIM; return; }
        t->key = AK_SHOOT;
        if (a->gun) {
            t->startup = a->gun->aim + a->gun->startup; t->active = SHOOT_ACTIVE;
            t->total = combat_gun_frames(a->gun);
        }
        return;
    default:
        if (a->hack != HACK_NONE) t->key = AK_HACK;
        else if (c->od_warn) t->key = AK_OD;
        else if (a->hover && !combat_flies_high(a)) t->key = AK_FLY_LOW;
        else t->key = c->moving ? AK_MOVE : AK_IDLE;
        return;
    }
    if (d) { t->startup = d->startup; t->active = d->active; t->total = d->startup + d->active + d->recovery; }
}

/* "<prefix>_<candidate>" with {w} replaced; 0 if it does not fit */
static int make_name(char *out, const char *prefix, const char *cand, int len, const char *weapon) {
    int n = 0;
    for (const char *s = prefix; *s; s++) { if (n >= PAK_NAME_MAX) return 0; out[n++] = *s; }
    if (n >= PAK_NAME_MAX) return 0;
    out[n++] = '_';
    for (int i = 0; i < len; i++) {
        if (cand[i] == '{' && i + 2 < len && cand[i + 1] == 'w' && cand[i + 2] == '}') {
            for (const char *s = weapon; *s; s++) { if (n >= PAK_NAME_MAX) return 0; out[n++] = *s; }
            i += 2;
            continue;
        }
        if (n >= PAK_NAME_MAX) return 0;
        out[n++] = cand[i];
    }
    out[n] = 0;
    return 1;
}

static int frame_of(const AnimRow *r, const AnimTiming *t, uint32_t tick, int n) {
    if (n <= 1) return 0;
    switch (r->mode) {
    case M_LOOP: return (int)((tick / (r->rate ? r->rate : 1)) % (uint32_t)n);
    case M_HOLD: { int i = (t->frame > 0 ? t->frame - 1 : 0) / (r->rate ? r->rate : 1); return i < n ? i : n - 1; }
    default: return anim_spread(t->frame, t->startup, t->active, t->total, n, r->windup, r->strike);
    }
}

/* first row for (set, key) whose candidate exists near dir */
static int try_key(const Actor *a, const AnimCtx *c, const AnimTiming *t, int key, int dir, int mirror,
                   AnimFrames frames, void *ctx, AnimPick *out, const char *prefix) {
    const char *weapon = a->moves == &g_mono_hammer ? "hammer" : "katana";
    for (int pass = 0; pass < 2; pass++)
        for (int r = 0; r < NROWS; r++) {
            const AnimRow *row = &k_rows[r];
            if (row->key != key || (pass == 0 ? row->set != c->set : row->set != ANY)) continue;
            const char *s = row->names;
            while (*s) {
                const char *e = strchr(s, '|');
                int len = e ? (int)(e - s) : (int)strlen(s);
                char name[32];
                if (make_name(name, prefix, s, len, weapon))
                    for (int k = 0; k < 5; k++) {
                        int d = anim_dir_fallback(dir, k);
                        int n = frames(ctx, name, d);
                        if (n <= 0) continue;
                        memcpy(out->name, name, sizeof(name));
                        out->dir = d;
                        out->mirror = mirror && d != PAK_DIR_S && d != PAK_DIR_N;
                        out->n = n;
                        out->key = (AnimKey)key;
                        out->frame = frame_of(row, t, c->tick, n);
                        return 1;
                    }
                s += len;
                if (*s == '|') s++;
            }
            if (pass == 0) break;   /* one set row; if none of its names exist, the generic row */
        }
    return 0;
}

/* the key with the phase's art set first, then phase 1's (B21: missing boss_p2 / p3 names fall back) */
static int try_sets(const Actor *a, const AnimCtx *c, const AnimTiming *t, int key, int dir, int mirror,
                    AnimFrames frames, void *ctx, AnimPick *out) {
    const char *base = anim_set_prefix(c->set);
    if (c->set == ANIM_SET_BOSS && c->phase > 0 && c->phase < 3 &&
        try_key(a, c, t, key, dir, mirror, frames, ctx, out, k_boss_prefix[c->phase]))
        return 1;
    return try_key(a, c, t, key, dir, mirror, frames, ctx, out, base);
}

int anim_pick(const Actor *a, const AnimCtx *c, float sx, float sy, AnimFrames frames, void *ctx, AnimPick *out) {
    AnimTiming t;
    int mirror;
    int dir = anim_dir(sx, sy, &mirror);
    anim_timing(a, c, &t);
    if (try_sets(a, c, &t, t.key, dir, mirror, frames, ctx, out)) return 1;
    if (t.key == AK_DEATH) return 0;          /* no death art: the body is gone, as in the graybox */
    if (t.key != AK_IDLE && try_sets(a, c, &t, AK_IDLE, dir, mirror, frames, ctx, out)) return 1;
    return 0;
}

AnimSet anim_set_of(const struct Game *g, int i) {
    const Actor *a = &g->cb.a[i];
    if (a->is_player) return ANIM_SET_PLAYER;
    switch (g->ai.b[i].kind) {
    case AI_GUNSLINGER: return ANIM_SET_GUNSLINGER;
    case AI_DRONE: return ANIM_SET_DRONE;
    case AI_RAZOR: return ANIM_SET_RAZOR;
    case AI_SWARM: return ANIM_SET_DRONE;   /* B20: the drone's animation, drawn small (draw_swarm) */
    case AI_BOSS: return ANIM_SET_BOSS;     /* B21: boss_p1/p2/p3 by phase (anim.c) */
    case AI_ENFORCER: return ANIM_SET_MINIBOSS;   /* B24 (V83): miniboss_*, 128 x 128 cells like the boss */
    default: return a->hover ? ANIM_SET_DRONE : ANIM_SET_PUNK;
    }
}

