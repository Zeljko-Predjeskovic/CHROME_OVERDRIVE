#include <math.h>
#include <stdio.h>
#include <string.h>
#include "audio/synth.h"
#include "game/game.h"
#include "time/room.h"
#include "combat/weapons.h"

#define PLAYER_HP      100
#define PLAYER_POISE   60
#define PLAYER_STAGGER 30          /* COMBAT_SPEC 5.2 */
/* Enemy HP and poise are <kind>.body in data/enemies.json (g_enemy; COMBAT_SPEC 11): punk 40 / 30,
 * Gunslinger 35 / 25, guard drone 30 / no poise, swarm 70 / no poise (V65, B20: one actor for the
 * whole swarm), Razor (the elite) 120 / 80, boss 1500 / 180; the Gunslinger's RAM is gunslinger.ram,
 * 4 (V31: enough for one Jam Optics). */
#define SWARM_WAVE_FROM 8          /* R74 (B20): in the arena the swarm replaces the drone in wave 8, 12, 16 ... */
#define PLAYER_RAM     10          /* COMBAT_SPEC 5.1 */
#define SPAWN_AHEAD    100.0f      /* debug spawn: this far in front of the player */
#define CAM_FOLLOW     0.12f
#define BANNER_FRAMES  45

static void shake(Game *g, float px, int frames) {
    if (g->shake_frames > 0 && px < g->shake_px) return;   /* a stronger shake keeps running */
    g->shake_px = px;
    g->shake_frames = frames;
}

static void banner(Game *g, const char *text) {
    g->banner = text;
    g->banner_frames = BANNER_FRAMES;
}

/* puts an enemy into a dead slot, or a new one; the pool never grows past the largest wave */
static int spawn_enemy(Game *g, AiKind kind, float x, float y, uint32_t seed) {
    Combat *c = &g->cb;
    int slot = -1;
    for (int i = 0; i < c->n; i++)
        if (i != g->player && !c->a[i].alive) { slot = i; break; }
    int keep = c->n;
    if (slot >= 0) c->n = slot;                    /* combat_add writes at index n */
    int gun = kind == AI_GUNSLINGER, drone = kind == AI_DRONE, razor = kind == AI_RAZOR, swarm = kind == AI_SWARM;
    int boss = kind == AI_BOSS, enf = kind == AI_ENFORCER;
    const EnemyBody *body = &g_enemy[(int)kind > AI_NONE && (int)kind < AI_KIND_COUNT ? kind : AI_STREET_PUNK].body;
    /* Gunslinger, drone and swarm have the punk's legs, never its knife; Razor has the player's katana */
    int id = combat_add(c, boss ? &g_boss_p1 : enf ? &g_enforcer : razor ? &g_katana : &g_punk_knife, 1, body->hp, body->poise, x, y);
    if (slot >= 0) c->n = keep;
    if (id < 0) return -1;
    float dx = c->a[g->player].x - x, dy = c->a[g->player].y - y, l = sqrtf(dx * dx + dy * dy);
    if (l > 0.001f) { c->a[id].face_x = dx / l; c->a[id].face_y = dy / l; }
    combat_give_gun(c, id, gun ? &g_jackal_pistol : drone || swarm ? &g_drone_gun : 0);
    if (drone) combat_make_drone(&c->a[id]);   /* V61-V63 */
    if (swarm) combat_make_swarm(&c->a[id]);   /* V65-V67 */
    if (gun) { c->a[id].ram = c->a[id].ram_max = g_enemy[AI_GUNSLINGER].gunslinger.ram; c->a[id].hacks = HACK_BIT(HACK_OPTICS); }
    if (razor) { c->a[id].elite = 1; c->a[id].od = 100 * FX_ONE; }
    ai_add(&g->ai, id, kind, seed);
    if (boss) boss_setup(g, id);                /* B21: phases, roar, adds (boss.c) */
    if (enf) miniboss_setup(g, id);             /* B24: the Enforcer's body rules, banner, bar (boss.c) */
    memset(g->trail[id], 0, sizeof(g->trail[id]));
    g->flash[id] = 0;
    g->parry_t[id] = 0;
    return id;
}

int game_spawn(Game *g, AiKind kind, float x, float y, uint32_t seed) { return spawn_enemy(g, kind, x, y, seed); }

static float clampf(float v, float lim) { return v < -lim ? -lim : v > lim ? lim : v; }

static void start_wave(Game *g, int wave) {
    g->wave = wave;
    g->state = GS_FIGHT;
    int n = WAVE_FIRST + wave - 1;
    if (n > WAVE_MAX) n = WAVE_MAX;
    int guns = wave >= 3 ? WAVE_GUNS_MAX : wave - 1;   /* V15: none in wave 1, one in wave 2, then two */
    int drones = wave >= 4 ? WAVE_DRONES_MAX : 0;   /* V19; R73 (B20): one at most, never alone */
    int razors = wave >= 6 && wave % 3 == 0;                         /* V23: waves 6, 9, 12 ... */
    const Actor *p = &g->cb.a[g->player];
    for (int k = 0; k < n; k++) {
        float a = 6.2831853f * (float)k / (float)n + 0.4f * (float)wave;
        float x = clampf(p->x + SPAWN_RING * cosf(a), ARENA_HALF - 10);
        float y = clampf(p->y + SPAWN_RING * sinf(a), ARENA_HALF - 10);
        AiKind kind = k < guns ? AI_GUNSLINGER : k < guns + drones ? (wave >= SWARM_WAVE_FROM && wave % 4 == 0 ? AI_SWARM : AI_DRONE) :
                      k < guns + drones + razors ? AI_RAZOR : AI_STREET_PUNK;
        spawn_enemy(g, kind, x, y, (uint32_t)wave * 31u + (uint32_t)k);
    }
}

/* B12 debug loadout: kept across runs until a merchant / loot hands weapons out */
static const WeaponId k_dbg_melee2[2] = { WPN_NONE, WPN_MONO_HAMMER };
static const WeaponId k_dbg_gun[2] = { WPN_PISTOL, WPN_SHOTGUN };
static void apply_loadout(Game *g) {
    Actor *p = &g->cb.a[g->player];
    if (k_dbg_melee2[g->dbg.melee2] == WPN_NONE) combat_equip_melee(p, 1, 0);
    else weapon_equip(p, k_dbg_melee2[g->dbg.melee2], 1);
    if (p->gun != weapon_get(k_dbg_gun[g->dbg.gun])->gun) weapon_equip(p, k_dbg_gun[g->dbg.gun], 0);
}

/* B16 debug: switch the upgrade rules (COMBAT_SPEC 22) on the player; other modifiers stay */
static const uint16_t k_dbg_rules[8] = { 0, AMF_PARRY_HEAL, AMF_SHOCK_TRAIL, AMF_BULLET_REFLECT, AMF_HEAVY_WAVE,
                                         AMF_WEAKSPOTS, AMF_ARM_BLADE, 0x3F };
static const char *const k_dbg_rules_name[8] = { "OFF", "PARRY HEAL", "SHOCK TRAIL", "BULLET REFLECT",
                                                 "HEAVY WAVE", "WEAK SPOTS", "ARM BLADE", "ALL" };
static void apply_debug_rules(Game *g) {
    Actor *p = &g->cb.a[g->player];
    ActorMods m = p->mods;
    m.flags = k_dbg_rules[g->dbg.rules];
    combat_set_mods(p, &m);
}

static void new_run(Game *g) {
    combat_init(&g->cb);
    g->player = combat_add(&g->cb, &g_katana, 0, PLAYER_HP, PLAYER_POISE, 0, 0);
    Actor *p = &g->cb.a[g->player];
    p->is_player = 1;
    p->stagger_frames = PLAYER_STAGGER;
    p->ram = p->ram_max = PLAYER_RAM;
    p->hacks = HACK_BIT(HACK_WEAPON_BLOCK) | HACK_BIT(HACK_SHORT_CIRCUIT) | HACK_BIT(HACK_OD_BREAK);
    combat_give_gun(&g->cb, g->player, &g_pistol);   /* 4.4: the pistol is always on circle */
    apply_loadout(g);
    if (g->dbg.rules) apply_debug_rules(g);
    ai_init(&g->ai, g->player);
    g->ai.bound = ARENA_HALF;
    g->kills = 0;
    memset(g->trail, 0, sizeof(g->trail));
    memset(g->flash, 0, sizeof(g->flash));
    memset(g->last_act, 0, sizeof(g->last_act));
    g->shake_frames = g->shake_px = g->red_edge = g->banner_frames = 0;
    boss_reset(&g->boss);
    if (g->mode == GAME_MODE_STEALTH) sf_begin(g);   /* B20: floor 1 of an infiltration */
    else if (g->mode == GAME_MODE_RUN) run_begin(g);   /* B14: the start room of a run */
    else if (g->mode == GAME_MODE_HUB) hub_begin(g);   /* B21: the hideout */
    else if (g->mode == GAME_MODE_CITY) city_begin(g); /* B23: the open city */
    else start_wave(g, 1);
}

void game_new_run(Game *g) { new_run(g); }

void game_init(Game *g) {
    memset(g, 0, sizeof(*g));
    input_init(&g->in);
    stats_new_tester(&g->stats, 1);
    new_run(g);
}

int game_debug_spawn(Game *g, AiKind kind) {
    const Actor *p = &g->cb.a[g->player];
    float x = clampf(p->x + p->face_x * SPAWN_AHEAD, ARENA_HALF - 10);
    float y = clampf(p->y + p->face_y * SPAWN_AHEAD, ARENA_HALF - 10);
    if (fabsf(x - p->x) < 30 && fabsf(y - p->y) < 30)   /* facing a wall: spawn behind instead */
        x = clampf(p->x - p->face_x * SPAWN_AHEAD, ARENA_HALF - 10), y = clampf(p->y - p->face_y * SPAWN_AHEAD, ARENA_HALF - 10);
    int id = spawn_enemy(g, kind, x, y, (uint32_t)g->frame * 7u + (uint32_t)kind);
    if (id >= 0 && g->state == GS_WAVE_CLEAR) g->state = GS_FIGHT;   /* a spawn during the pause is fought now */
    return id;
}

int game_hack_choice(const Game *g, int k) {
    return g->mode == GAME_MODE_STEALTH ? sf_hack_slot(g, k) : HACK_WEAPON_BLOCK + k;
}

int game_enemies_alive(const Game *g) {
    int n = 0;
    for (int i = 0; i < g->cb.n; i++) n += i != g->player && g->cb.a[i].alive;
    return n;
}

static void sfx(Game *g, int id) {
    for (int i = 0; i < g->nsfx; i++) if (g->sfx[i] == id) return;
    if (g->nsfx < GAME_SFX_MAX) g->sfx[g->nsfx++] = id;
}

/* the sound column of COMBAT_SPEC 12 */
static void feedback_sound(Game *g, const CombatEvent *e) {
    switch (e->type) {
    case EV_HIT:
        if (e->dst == g->player) sfx(g, SFX_PLAYER_HURT);
        else if (e->amount >= 20) { sfx(g, SFX_HIT_HEAVY); sfx(g, SFX_HIT_HEAVY_LOW); }
        else sfx(g, SFX_HIT_LIGHT);
        break;
    case EV_BLOCK:          sfx(g, SFX_BLOCK); break;
    case EV_PARRY:          sfx(g, SFX_PARRY); break;
    case EV_PERFECT_PARRY:  sfx(g, SFX_PERFECT_PARRY); sfx(g, SFX_PERFECT_RING); break;
    case EV_DODGE:          sfx(g, SFX_DODGE); break;
    case EV_PERFECT_DODGE:  sfx(g, SFX_PERFECT_DODGE); break;
    case EV_STAGGER:
    case EV_GUARD_BREAK:    sfx(g, SFX_STAGGER); break;
    case EV_FINISHER:       sfx(g, SFX_FINISHER); sfx(g, SFX_FINISHER_LOW); break;
    case EV_OVERDRIVE_ON:   sfx(g, SFX_OD_ON); break;
    case EV_OVERDRIVE_OFF:  if (e->src == g->player) sfx(g, SFX_OD_OFF); break;
    case EV_DEATH:          if (e->dst == g->player) sfx(g, SFX_DEATH); break;
    case EV_SHOT:           sfx(g, SFX_SHOT); break;
    case EV_RELOAD:         if (e->src == g->player) sfx(g, SFX_RELOAD); break;   /* an enemy dying: its hit already sounded */
    case EV_HACK_START:     /* own upload: a chirp; an enemy's on the player: the warning of spec 7 */
        if (e->src == g->player) sfx(g, SFX_HACK_UP);
        else if (e->dst == g->player) sfx(g, SFX_HACK_WARN);
        break;
    case EV_HACK_DONE:      if (e->src == g->player || e->dst == g->player) sfx(g, SFX_HACK_DONE); break;
    case EV_HACK_ABORT:
    case EV_HACK_FAIL:      if (e->src == g->player || e->dst == g->player) sfx(g, SFX_HACK_ABORT); break;
    default: break;
    }
}

static void parry_anim(Game *g, int who) { if (who >= 0 && who < CB_MAX_ACTORS) g->parry_t[who] = GAME_PARRY_ANIM; }

void game_feedback(Game *g, const CombatEvent *e) {
    feedback_sound(g, e);
    switch (e->type) {
    case EV_HIT:
        if (e->dst >= 0 && e->dst < CB_MAX_ACTORS) g->flash[e->dst] = e->amount >= 20 ? 3 : 2;
        if (e->dst == g->player) { g->red_edge = 30; shake(g, 3, 8); }
        else if (e->amount >= 20) shake(g, 3, 8);
        break;
    case EV_PARRY:          shake(g, 2, 6);   banner(g, "PARRY"); parry_anim(g, e->src); break;
    case EV_PERFECT_PARRY:  shake(g, 4, 10);  banner(g, "PERFECT PARRY"); parry_anim(g, e->src); break;
    case EV_PERFECT_DODGE:  banner(g, "PERFECT DODGE"); break;
    case EV_FINISHER:       shake(g, 5, 15);  banner(g, "FINISHER"); break;
    case EV_GUARD_BREAK:    banner(g, e->dst == g->player ? "GUARD BROKEN" : "GUARD BREAK"); break;
    case EV_OVERDRIVE_ON:   banner(g, e->src == g->player ? "OVERDRIVE" : "ENEMY OVERDRIVE"); break;
    case EV_DEATH:          if (e->dst != g->player && !(e->dst >= 0 && e->dst < CB_MAX_ACTORS && g->cb.a[e->dst].camera)) g->kills++; break;   /* B20: a camera is no kill */
    case EV_HACK_START:     if (e->dst == g->player && e->src != g->player) banner(g, "ENEMY HACK"); break;
    case EV_HACK_DONE:
        if (e->src == g->player)
            banner(g, e->amount == HACK_WEAPON_BLOCK ? "WEAPON BLOCKED" : e->amount == HACK_SHORT_CIRCUIT ? "SHORT CIRCUIT" : "OVERDRIVE BROKEN");
        else if (e->dst == g->player) banner(g, "ENEMY HACK: OPTICS JAMMED");
        break;
    case EV_HACK_ABORT:
        if (e->src == g->player) banner(g, "HACK ABORTED");
        else if (e->dst == g->player) banner(g, "HACK BROKEN");
        break;
    case EV_HACK_FAIL:      /* spec 6: no lock, no hack - a short hint */
        if (e->src == g->player)
            banner(g, e->amount == HACK_FAIL_NO_TARGET ? "NO TARGET" : e->amount == HACK_FAIL_NO_RAM ? "NO RAM" : "UPLOAD RUNNING");
        break;
    case EV_STATUS_DMG:     if (e->dst >= 0 && e->dst < CB_MAX_ACTORS) g->flash[e->dst] = 1; break;
    default: break;
    }
}

static void tick_feedback(Game *g) {
    if (g->shake_frames > 0 && --g->shake_frames == 0) g->shake_px = 0;
    if (g->red_edge > 0) g->red_edge--;
    if (g->banner_frames > 0) g->banner_frames--;
    for (int i = 0; i < CB_MAX_ACTORS; i++) if (g->flash[i] > 0) g->flash[i]--;
    for (int i = 0; i < CB_MAX_ACTORS; i++) if (g->parry_t[i] > 0) g->parry_t[i]--;

    /* afterimages while dashing or in Overdrive, one every 2 frames */
    for (int i = 0; i < g->cb.n; i++) {
        Ghost *t = g->trail[i];
        for (int k = 0; k < TRAIL_LEN; k++) if (t[k].age > 0) t[k].age++;
        const Actor *a = &g->cb.a[i];
        int every = a->act == ACT_DASH ? 2 : 4;   /* 8.3: overdrive leaves one every 4th frame */
        if (!a->alive || (g->frame % (uint32_t)every)) continue;
        if (a->act == ACT_DASH || a->od_active) {
            memmove(&t[1], &t[0], sizeof(Ghost) * (TRAIL_LEN - 1));
            t[0] = (Ghost){ a->x, a->y, 1 };
        }
    }
}

/* ------------------------------------------------------------------ debug menu */

typedef struct { const char *name; int *v; int min, max, step; } Item;

static const AiKind k_spawn_kind[7] = { AI_STREET_PUNK, AI_GUNSLINGER, AI_DRONE, AI_RAZOR, AI_SWARM, AI_BOSS, AI_ENFORCER };
static const char *const k_spawn_name[7] = { "PUNK", "GUNSLINGER", "DRONE", "RAZOR", "SWARM", "BOSS", "ENFORCER" };

static Item item(Game *g, int i) {
    CombatTuning *t = &g_tune;
    switch (i) {
    case DBG_HITBOXES:      return (Item){ "HITBOXES", &g->dbg.hitboxes, 0, 1, 1 };
    case DBG_INFO:          return (Item){ "FRAME INFO", &g->dbg.info, 0, 1, 1 };
    case DBG_SPEED:         return (Item){ "SPEED", &g->dbg.slow, 0, 3, 1 };
    case DBG_PERFECT_PARRY: return (Item){ "PERFECT PARRY", &t->perfect_parry_end, 1, t->parry_end, 1 };
    case DBG_PARRY:         return (Item){ "PARRY UNTIL", &t->parry_end, t->perfect_parry_end, 20, 1 };
    case DBG_DASH_FROM:     return (Item){ "DASH IFRAMES FROM", &t->dash_iframe_first, 1, t->dash_iframe_last, 1 };
    case DBG_DASH_TO:       return (Item){ "DASH IFRAMES TO", &t->dash_iframe_last, t->dash_iframe_first, 14, 1 };
    case DBG_PERFECT_DODGE: return (Item){ "PERFECT DODGE TO", &t->dash_perfect_last, t->dash_iframe_first, t->dash_iframe_last, 1 };
    case DBG_HITSTOP:       return (Item){ "HITSTOP %", &t->hitstop_pct, 0, 200, 25 };
    case DBG_WALK:          return (Item){ "WALK SPEED", &t->walk_x10, 10, 30, 1 };
    case DBG_OD_DRAIN:      return (Item){ "OD DRAIN /S", &t->od_drain, 10, 80, 5 };
    case DBG_REACT:         return (Item){ "PUNK REACTION", &t->punk_react, 0, 40, 2 };
    case DBG_TOKENS:        return (Item){ "MELEE TOKENS", &t->melee_tokens, 1, 4, 1 };
    case DBG_SPAWN:         return (Item){ "SPAWN ENEMY (X)", &g->dbg.spawn, 0, 6, 1 };
    case DBG_MELEE2:        return (Item){ "2ND MELEE", &g->dbg.melee2, 0, 1, 1 };
    case DBG_GUN:           return (Item){ "GUN", &g->dbg.gun, 0, 1, 1 };
    case DBG_STATUS:        return (Item){ "STATUS ON LOCK (X)", &g->dbg.status, 0, ST_COUNT - 2, 1 };
    case DBG_MODE:          return (Item){ "MODE", &g->mode, GAME_MODE_WAVES, GAME_MODE_RUN, 1 };
    case DBG_RULES:         return (Item){ "UPGRADE RULES", &g->dbg.rules, 0, 7, 1 };
    case DBG_TIMEROOM:      return (Item){ "TIME ROOM (X)", &g->tr.phase, g->tr.phase, g->tr.phase, 1 };
    case DBG_FUTUREROOM:    return (Item){ "FUTURE ROOM (X)", &g->tr.kind, g->tr.kind, g->tr.kind, 1 };
    case DBG_TIMETEST:      return (Item){ "TIME SELFTEST (X)", &g->dbg.timetest, g->dbg.timetest, g->dbg.timetest, 1 };
    default:                return (Item){ "RESET VALUES (X)", 0, 0, 0, 0 };
    }
}

void game_menu_line(int i, const Game *g, char *out, int n) {
    Item it = item((Game *)g, i);
    char v[16] = "";
    if (!it.v) v[0] = 0;
    else if (i == DBG_HITBOXES || i == DBG_INFO) snprintf(v, sizeof(v), "%s", *it.v ? "ON" : "OFF");
    else if (i == DBG_SPEED) snprintf(v, sizeof(v), "1/%d", 1 << *it.v);
    else if (i == DBG_WALK) snprintf(v, sizeof(v), "%d.%d", *it.v / 10, *it.v % 10);
    else if (i == DBG_SPAWN) snprintf(v, sizeof(v), "%s", k_spawn_name[*it.v]);
    else if (i == DBG_MELEE2) snprintf(v, sizeof(v), "%s", *it.v ? weapon_get(k_dbg_melee2[*it.v])->name : "NONE");
    else if (i == DBG_GUN) snprintf(v, sizeof(v), "%s", weapon_get(k_dbg_gun[*it.v])->name);
    else if (i == DBG_STATUS) snprintf(v, sizeof(v), "%s", g_status[*it.v + 1].name);
    else if (i == DBG_MODE) snprintf(v, sizeof(v), "%s", *it.v == GAME_MODE_RUN ? "RUN" : "WAVES");
    else if (i == DBG_RULES) snprintf(v, sizeof(v), "%s", k_dbg_rules_name[*it.v]);
    else if (i == DBG_TIMEROOM) snprintf(v, sizeof(v), "%s", *it.v == TR_REC ? "REC" : *it.v == TR_INV ? "INV" : *it.v == TR_DONE ? "DONE" : "-");
    else if (i == DBG_FUTUREROOM) snprintf(v, sizeof(v), "%s", g->tr.kind == TR_KIND_FUTURE && g->tr.phase != TR_OFF ? "ON" : "-");
    else if (i == DBG_TIMETEST) snprintf(v, sizeof(v), "%s", *it.v == DBG_TT_ASKED ? "RUNNING" : *it.v == DBG_TT_OK ? "OK" : *it.v == DBG_TT_FAIL ? "FAIL" : "-");
    else snprintf(v, sizeof(v), "%d", *it.v);
    snprintf(out, (size_t)n, "%-18s %s", it.name, v);
}

static void menu(Game *g, unsigned pressed) {
    DebugState *d = &g->dbg;
    int mode = g->mode;
    if (pressed & PAD_UP) d->sel = (d->sel + DBG_COUNT - 1) % DBG_COUNT;
    if (pressed & PAD_DOWN) d->sel = (d->sel + 1) % DBG_COUNT;
    Item it = item(g, d->sel);
    if (it.v) {
        int v = *it.v;
        if (pressed & PAD_LEFT) v -= it.step;
        if (pressed & PAD_RIGHT) v += it.step;
        if (v < it.min) v = it.min;
        if (v > it.max) v = it.max;
        *it.v = v;
    } else if (pressed & (PAD_CROSS | PAD_RIGHT)) {
        combat_tuning_reset();
    }
    if (d->sel == DBG_TIMETEST && (pressed & PAD_CROSS)) d->timetest = DBG_TT_ASKED;   /* Z1: main.c runs it */
    if (d->sel == DBG_SPAWN && (pressed & PAD_CROSS)) game_debug_spawn(g, k_spawn_kind[d->spawn]);
    if ((d->sel == DBG_MELEE2 || d->sel == DBG_GUN) && (pressed & (PAD_LEFT | PAD_RIGHT))) apply_loadout(g);
    if (d->sel == DBG_RULES && (pressed & (PAD_LEFT | PAD_RIGHT))) apply_debug_rules(g);
    if (d->sel == DBG_STATUS && (pressed & PAD_CROSS)) {   /* on the lock target, without one on the player */
        int t = g->cb.a[g->player].lock;
        combat_apply_status(&g->cb, t >= 0 ? t : g->player, (StatusId)(d->status + 1), g->player);
    }
    if (g->mode != mode) {   /* B14: MODE starts a fresh run or fresh waves */
        if (g->mode == GAME_MODE_RUN) run_start(g, run_next_seed(g->run.seed ^ g->frame));
        else game_new_run(g);
    }
    if (d->sel == DBG_TIMEROOM && (pressed & PAD_CROSS)) {   /* Z2: after MODE, which would start a fresh fight */
        troom_start(g);
        d->open = 0;
    }
    if (d->sel == DBG_FUTUREROOM && (pressed & PAD_CROSS)) {   /* K1 (TIME_SPEC 8.2) */
        troom_start_future(g);
        d->open = 0;
    }
}

static void advance(Game *g, unsigned held, unsigned pressed, int lx, int ly);

void game_update(Game *g, unsigned held, unsigned pressed, int lx, int ly) {
    g->nsfx = 0;   /* one list per update: a paused or frozen game asks for nothing */
    if (g->mode == GAME_MODE_HUB) { hub_update(g, held, pressed, lx, ly); return; }   /* B21: no pause, no debug menu */
    if (g->mode == GAME_MODE_CITY) { city_update(g, held, pressed, lx, ly); return; } /* B23: its own pause (C4) */
    if (g->mode == GAME_MODE_STEALTH && !g->paused && (pressed & PAD_SELECT)) {   /* B20, S20: the map, not the debug menu */
        sf_toggle_map(g);
        return;
    }
#ifndef RELEASE   /* the Alpha release has no playtest tester switch and no debug menu */
    if (g->paused && (pressed & PAD_SELECT)) {   /* playtest: this tester is done, the next one starts fresh */
        g->stats_prev = g->stats;
        g->tester_done = 1;
        stats_new_tester(&g->stats, g->stats_prev.tester + 1);
        new_run(g);
        return;                                   /* still paused: the next tester presses Start */
    }
    if (!g->paused && (pressed & PAD_SELECT)) {
        g->dbg.open = !g->dbg.open;
        g->stats.debug_used = 1;
        return;
    }
#endif
    if (g->dbg.open) {
        menu(g, pressed);
        if (pressed & PAD_R) advance(g, 0, 0, 128, 128);   /* single step */
        return;
    }
    if (pressed & PAD_START) {
        g->paused = !g->paused;
        g->hub.abandon_armed = 0;                /* B21 (H23): a new pause asks again */
        if (g->paused) return;
    }
    if (g->paused) { hub_pause_input(g, pressed); return; }   /* B21: triangle twice = RETURN TO HUB */
    if (g->dbg.slow > 0) {
        g->stats.debug_used = 1;                                  /* slow motion: keep presses for the next step */
        g->dbg.acc_pressed |= pressed;
        if (++g->dbg.slow_tick % (1 << g->dbg.slow)) return;
        pressed = g->dbg.acc_pressed;
        g->dbg.acc_pressed = 0;
    }
    advance(g, held, pressed, lx, ly);
}

static void advance(Game *g, unsigned held, unsigned pressed, int lx, int ly) {
    g->frame++;
    stats_frame(&g->stats, g->wave);
    if (g->mode == GAME_MODE_RUN && run_frozen(g)) { tick_feedback(g); run_update(g, pressed); return; }   /* B14: fade, screens */
    if (g->mode == GAME_MODE_RUN && pf_update(g, &pressed)) return;   /* B15: offer / shop screen, pickups */
    int stealth = g->mode == GAME_MODE_STEALTH;
    if (stealth && sf_frozen(g)) { tick_feedback(g); sf_update(g, pressed); return; }   /* B20: map, screens */

    Intent in[CB_MAX_ACTORS];
    memset(in, 0, sizeof(in));
    PadOut pad = input_map(&g->in, held, pressed, lx, ly, CAM_YAW_DEG);
    Actor *p = &g->cb.a[g->player];
    if (p->alive) {
        in[g->player] = pad.intent;
        if (pad.lock) combat_lock(&g->cb, g->player);
    }
    if (stealth) sf_pad(g, &in[g->player], held, pressed);   /* B20: interact, takedown, camera hacks */
    ai_step(&g->ai, &g->cb, in);
    if (stealth) sf_after_ai(g, in, lx, ly);                   /* st_step: guards that are not ALERT */
    combat_step(&g->cb, in);
    for (int k = 0; k < g->cb.nev; k++) { game_feedback(g, &g->cb.ev[k]); stats_event(&g->stats, &g->cb.ev[k], g->player); }
    if (stealth) sf_events(g);
    if (!stealth) boss_update(g);                 /* B21: phases, roar, adds, the boss's end (before pf_events, boss.c) */
    if (g->mode == GAME_MODE_RUN) pf_events(g);   /* B15: XP, credits, drops */
    for (int i = 0; i < g->cb.n; i++) {   /* COMBAT_SPEC 9: the red flash of an unparryable attack has a tone */
        const Actor *a = &g->cb.a[i];
        if (i != g->player && a->alive && a->act != g->last_act[i] && a->act >= ACT_LIGHT1 && a->act <= ACT_DASH_ATTACK &&
            (a->moves->act[a->act].flags & AF_UNPARRYABLE))
            sfx(g, SFX_DANGER);
        if (i != g->player && a->alive && a->act != g->last_act[i] && a->act == ACT_SHOOT && a->gun && a->gun->aim > 0)
            sfx(g, SFX_LASER);                             /* spec 9: the laser line starts */
        g->last_act[i] = a->act;
    }
    g->sfx_pitch = p->od_active ? 50 : 100;

    for (int i = 0; i < g->cb.n && !stealth; i++) {   /* the maze is bigger than the arena: its walls instead */
        Actor *a = &g->cb.a[i];
        a->x = clampf(a->x, ARENA_HALF);
        a->y = clampf(a->y, ARENA_HALF);
    }
    if (g->mode == GAME_MODE_RUN) run_constrain(g);   /* B14: room walls and pillars */
    if (stealth) sf_constrain(g);                     /* B20: maze walls, cameras stay on theirs */
    tick_feedback(g);
    g->cam_x += (p->x - g->cam_x) * CAM_FOLLOW;
    g->cam_y += (p->y - g->cam_y) * CAM_FOLLOW;

    if (g->mode == GAME_MODE_RUN) { run_update(g, pressed); return; }   /* B14: rooms instead of waves */
    if (stealth) { sf_update(g, pressed); return; }                     /* B20: floors, report */
    if (g->tr.phase != TR_OFF && troom_step(g)) return;                 /* Z2: the time room */
    switch (g->state) {
    case GS_FIGHT:
        if (!p->alive) { g->state = GS_DEAD; g->timer = RESTART_FRAMES; }
        else if (game_enemies_alive(g) == 0) { g->state = GS_WAVE_CLEAR; g->timer = WAVE_PAUSE; banner(g, "WAVE CLEAR"); sfx(g, SFX_WAVE_CLEAR); }
        break;
    case GS_WAVE_CLEAR:
        if (!p->alive) { g->state = GS_DEAD; g->timer = RESTART_FRAMES; }
        else if (--g->timer <= 0) start_wave(g, g->wave + 1);
        break;
    case GS_DEAD:
        if (--g->timer <= 0) new_run(g);
        break;
    }
}
