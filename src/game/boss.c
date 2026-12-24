/* The gang leader boss (B21; COMBAT_SPEC 24, V69-V77). Pure C, unit-tested in tests/test_boss.c. */
#include <math.h>
#include <string.h>
#include "audio/synth.h"
#include "game/boss.h"
#include "game/game.h"

#define BOSS_BANNER 75

/* V69-V73: phase 1 down to 66 %, phase 2 down to 33 %, phase 3 to the end. The numbers are
 * boss.phases in data/enemies.json; at the time of the move:
 *    hp %  walk  punks guns  refill: below every n  gang
 *    66    -10   0     0             0     0     0  0
 *    33    0     3     0             3     150   2  14
 *    0     30    3     0             3     150   2  14 */
#define PHASE(k, moves, gun, banner) { ENEMY_BOSS_PHASE##k##_HP_PCT, moves, gun, ENEMY_BOSS_PHASE##k##_MOVE_PCT, \
    ENEMY_BOSS_PHASE##k##_ADDS, ENEMY_BOSS_PHASE##k##_ADD_GUNS, ENEMY_BOSS_PHASE##k##_REFILL_BELOW,             \
    ENEMY_BOSS_PHASE##k##_REFILL_EVERY, ENEMY_BOSS_PHASE##k##_REFILL_N, ENEMY_BOSS_PHASE##k##_GANG, banner }
const BossPhaseDef g_boss_phase[BOSS_PHASES] = {
    /*     moveset      gun             banner */
    PHASE(0, &g_boss_p1,  0,              BOSS_NAME),
    PHASE(1, &g_boss_p2,  &g_boss_cannon, "PHASE 2"),
    PHASE(2, &g_boss_p3,  &g_boss_cannon, "PHASE 3: OVERDRIVE"),
};
#undef PHASE

static void sfx(Game *g, int id) {
    for (int i = 0; i < g->nsfx; i++) if (g->sfx[i] == id) return;
    if (g->nsfx < GAME_SFX_MAX) g->sfx[g->nsfx++] = id;
}
static void say(Game *g, const char *text) { g->banner = text; g->banner_frames = BOSS_BANNER; }
static void miniboss_update(Game *g);

void boss_reset(BossState *b) {
    memset(b, 0, sizeof(*b));
    b->actor = -1;
    b->mini = -1;
    for (int k = 0; k < BOSS_ADDS_MAX; k++) b->adds[k] = -1;
}

int boss_phase_floor(int phase, int hp_max) {
    if (phase < 0 || phase >= BOSS_PHASES) return 0;
    return hp_max * g_boss_phase[phase].hp_pct / 100;
}

/* moveset, gun, walk speed and floor of phase k; full poise; the AI's row */
static void enter_phase(Game *g, int i, int k) {
    Actor *a = &g->cb.a[i];
    const BossPhaseDef *d = &g_boss_phase[k];
    combat_equip_melee(a, 0, d->moves);
    if (a->gun != d->gun) combat_equip_gun(a, d->gun);
    ActorMods m = a->mods;
    m.move_pct = d->move_pct;
    combat_set_mods(a, &m);
    a->hp_floor = boss_phase_floor(k, a->hp_max);
    a->poise = a->poise_max;
    ai_boss_stage(&g->ai, i, k);
    g->boss.phase = k;
}

void boss_setup(Game *g, int i) {
    Actor *a = &g->cb.a[i];
    BossState *b = &g->boss;
    int mini = b->mini, down = b->mini_down;
    boss_reset(b);
    b->mini = mini;                   /* B24: an Enforcer beside it stays known (debug spawns) */
    b->mini_down = down;
    b->actor = i;
    a->elite = 1;                     /* 5.5: a finisher takes 20 %, never kills outright */
    a->stagger_frames = BOSS_STAGGER;
    a->hurt = BOSS_HURT;
    a->hack_resist = BOSS_HACK_RESIST;
    a->finisher_pct = BOSS_FINISHER;
    a->od = 0;
    enter_phase(g, i, 0);
    b->intro = BOSS_INTRO;
    g->banner = BOSS_NAME;
    g->banner_frames = BOSS_INTRO;
}

void boss_scale(Game *g, int hp_pct) {
    BossState *b = &g->boss;
    b->hp_pct = hp_pct;
    if (b->actor < 0 || hp_pct <= 0) return;
    Actor *a = &g->cb.a[b->actor];
    a->hp_max = (a->hp_max * hp_pct + 50) / 100;
    a->hp = a->hp_max;
    a->hp_floor = boss_phase_floor(b->phase, a->hp_max);
}

static int adds_alive(const Game *g) {
    int n = 0;
    for (int k = 0; k < BOSS_ADDS_MAX; k++) n += g->boss.adds[k] >= 0 && g->cb.a[g->boss.adds[k]].alive;
    return n;
}

/* the adds of a phase come in from the room's sides, level with the boss */
static void call_adds(Game *g, AiKind kind, int n) {
    BossState *b = &g->boss;
    const Actor *a = &g->cb.a[b->actor];
    float half = ARENA_HALF - 20;
    if (g->mode == GAME_MODE_RUN) {
        const Room *r = &g->run.map.room[g->run.room];
        half = (float)(r->hw < r->hh ? r->hw : r->hh) - 20;
    }
    int left = g_boss_phase[b->phase].gang - b->called;
    if (n > left) n = left;
    for (int k = 0; k < n; k++) {
        int slot = -1;
        for (int s = 0; s < BOSS_ADDS_MAX && slot < 0; s++)
            if (b->adds[s] < 0 || !g->cb.a[b->adds[s]].alive) slot = s;
        if (slot < 0) return;
        float x = (k & 1) ? half : -half, y = a->y;
        if (y > half) y = half;
        if (y < -half) y = -half;
        int e = game_spawn(g, kind, x, y, g->frame * 31u + (uint32_t)b->phase * 97u + (uint32_t)k + 11u);
        if (e < 0) return;
        b->adds[slot] = e;
        b->called++;
    }
}

void boss_update(Game *g) {
    BossState *b = &g->boss;
    if (b->intro > 0) b->intro--;
    miniboss_update(g);
    int i = b->actor;
    if (i < 0) return;
    if (i >= g->cb.n || g->ai.b[i].kind != AI_BOSS) { b->actor = -1; return; }
    Actor *a = &g->cb.a[i];
    if (!a->alive) {                  /* V76: the boss falls, its gang flees: the fight is over */
        /* R104 (B24, was R80): its brain keeps AI_BOSS, so pf_events pays its XP and its drop
         * (boss.rewards, boss.drop) once, from the EV_DEATH of this step */
        b->actor = -1;
        b->roar = 0;
        b->defeated = 1;
        for (int k = 0; k < BOSS_ADDS_MAX; k++) {
            if (b->adds[k] >= 0 && g->cb.a[b->adds[k]].alive) g->cb.a[b->adds[k]].alive = 0;
            b->adds[k] = -1;
        }
        say(g, "JACKAL KING DOWN");
        return;
    }
    if (b->roar > 0) {                /* V74: the roar runs in the boss's own time, invulnerable */
        b->roar -= a->time;
        a->od_invuln = 2 * FX_ONE;
        if (b->roar <= 0) {
            b->roar = 0;
            a->od_invuln = 0;
            sfx(g, SFX_BOSS_PHASE);
            call_adds(g, AI_GUNSLINGER, g_boss_phase[b->phase].add_guns);
            call_adds(g, AI_STREET_PUNK, g_boss_phase[b->phase].adds);
        }
        return;
    }
    const BossPhaseDef *d = &g_boss_phase[b->phase];   /* V76: the gang keeps coming while the phase lasts */
    if (d->refill_n > 0 && adds_alive(g) < d->refill_below) {
        if (b->refill <= 0) b->refill = d->refill_every;
        else if (--b->refill <= 0) call_adds(g, AI_STREET_PUNK, d->refill_n);
    } else {
        b->refill = 0;
    }
    if (b->phase < BOSS_PHASES - 1 && a->hp <= boss_phase_floor(b->phase, a->hp_max)) {
        enter_phase(g, i, b->phase + 1);
        cb_freeze(a, BOSS_ROAR);      /* stands and roars: ACT_RECOIL, the AI waits */
        a->od_invuln = 2 * FX_ONE;
        b->roar = BOSS_ROAR * FX_ONE;
        b->refill = 0;
        b->called = 0;
        sfx(g, SFX_BOSS_ROAR);
        say(g, g_boss_phase[b->phase].banner);
    }
}

int boss_active(const Game *g) {
    int i = g->boss.actor;
    return i >= 0 && i < g->cb.n && g->cb.a[i].alive && g->ai.b[i].kind == AI_BOSS ? i : -1;
}
int boss_phase(const Game *g) { return g->boss.phase; }
int boss_roaring(const Game *g) { return boss_active(g) >= 0 && g->boss.roar > 0; }

int boss_roar_frame(const Game *g) {
    if (!boss_roaring(g)) return 0;
    int f = BOSS_ROAR - (g->boss.roar + FX_ONE - 1) / FX_ONE + 1;
    return f < 1 ? 1 : f > BOSS_ROAR ? BOSS_ROAR : f;
}

int boss_hud(const Game *g, BossHud *h) {
    memset(h, 0, sizeof(*h));
    int i = boss_active(g);
    if (i < 0) {                      /* B24 (V83): the Enforcer's bar: name and HP, no phases */
        int m = miniboss_active(g);
        if (m < 0) return 0;
        const Actor *e = &g->cb.a[m];
        h->name = ENFORCER_NAME;
        h->hp = e->hp_max > 0 ? (float)e->hp / (float)e->hp_max : 0;
        if (h->hp < 0) h->hp = 0;
        return 1;
    }
    const Actor *a = &g->cb.a[i];
    h->name = BOSS_NAME;
    h->nphases = BOSS_PHASES;
    h->hp = a->hp_max > 0 ? (float)a->hp / (float)a->hp_max : 0;
    if (h->hp < 0) h->hp = 0;
    h->phase = g->boss.phase;
    h->roar = g->boss.roar > 0;
    for (int k = 0; k < BOSS_PHASES - 1; k++) h->tick[h->nticks++] = (float)g_boss_phase[k].hp_pct / 100.0f;
    return 1;
}

/* ------------------------------------------------------------ B24: the Enforcer (V78-V84) */

void miniboss_setup(Game *g, int i) {
    Actor *a = &g->cb.a[i];
    a->elite = 1;                     /* 5.5: a finisher never kills outright */
    a->stagger_frames = ENFORCER_STAGGER;
    a->hurt = ENFORCER_HURT;
    a->hack_resist = ENFORCER_HACK_RESIST;
    a->finisher_pct = ENFORCER_FINISHER;
    a->hp_floor = 0;
    a->od = 0;
    g->boss.mini = i;
    g->banner = ENFORCER_NAME;        /* V83: its name, and the boss's roar as its entrance */
    g->banner_frames = BOSS_INTRO;
    sfx(g, SFX_BOSS_ROAR);
}

int miniboss_active(const Game *g) {
    int i = g->boss.mini;
    return i >= 0 && i < g->cb.n && g->cb.a[i].alive && g->ai.b[i].kind == AI_ENFORCER ? i : -1;
}

/* its fall: a banner and the phase sound; the kill pays through pf_events like any (R104) */
static void miniboss_update(Game *g) {
    BossState *b = &g->boss;
    int i = b->mini;
    if (i < 0) return;
    if (i >= g->cb.n || g->ai.b[i].kind != AI_ENFORCER) { b->mini = -1; return; }
    if (g->cb.a[i].alive) return;
    b->mini = -1;
    b->mini_down++;
    sfx(g, SFX_BOSS_PHASE);
    say(g, "ENFORCER DOWN");
}
