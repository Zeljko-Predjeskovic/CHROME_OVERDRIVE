/* Run mode: rooms, doors, fades, death and the results (R31-R40 in docs/RUN_SPEC.md).
 * game.c calls run_begin (new run), run_frozen / run_update (every frame) and run_constrain
 * (after the arena clamp). Pure C, no PSP calls. */
#include <math.h>
#include <string.h>
#include "audio/synth.h"
#include "game/game.h"

#define BODY_R        8.0f         /* actor radius against pillars */
#define BANNER_RUN    60

_Static_assert(RUN_ENTRY_IN == RUN_ENTRY_IN_GEN, "runmap keeps the entry spots free");

static void sfx(Game *g, int id) {
    for (int i = 0; i < g->nsfx; i++) if (g->sfx[i] == id) return;
    if (g->nsfx < GAME_SFX_MAX) g->sfx[g->nsfx++] = id;
}
static void say(Game *g, const char *text) { g->banner = text; g->banner_frames = BANNER_RUN; }

static Room *room(Game *g) { return &g->run.map.room[g->run.room]; }

uint32_t run_next_seed(uint32_t seed) {
    uint32_t x = seed * 747796405u + 2891336453u;
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15;
    return x == seed ? x + 1 : x;
}

int run_doors_open(const Game *g) { return g->mode == GAME_MODE_RUN && g->run.phase == RP_OPEN; }

int run_frozen(const Game *g) {
    RunPhase p = g->run.phase;
    return p == RP_FADE_OUT || p == RP_FADE_IN || p == RP_DEAD || p == RP_WON;
}

/* B15: the stock is rolled in pf_enter_room; X at the merchant opens the shop screen (progress_flow.c) */
void run_on_enter_shop(Game *g, int r) {
    g->run.shop_visits++;
    switch (g->run.map.room[r].type) {           /* B21 (R93): the three vendors greet the same way */
    case ROOM_CLINIC:      say(g, "CLINIC: X AT THE CYBERDOC"); break;
    case ROOM_WEAPONS:     say(g, "WEAPONS: X AT THE DEALER"); break;
    case ROOM_BLACKMARKET: say(g, "BLACK MARKET: X AT THE FIXER"); break;
    default:               say(g, "SHOP: X AT THE MERCHANT"); break;
    }
}

/* R32: enemies of a wave stand in the half of the room away from the player */
static void spawn_wave(Game *g) {
    Room *r = room(g);
    if (g->run.wave >= r->nwaves) return;
    const RoomWave *w = &r->wave[g->run.wave];
    const Actor *p = &g->cb.a[g->player];
    float half = (float)(r->hw < r->hh ? r->hw : r->hh);
    float cy = p->y > 0 ? -0.3f * (float)r->hh : 0.3f * (float)r->hh;
    float rad = 0.45f * half;
    int n = runmap_wave_count(w), k = 0;
    /* EDITOR_SPEC D26: a template's spawn points, the farthest from the player first; more enemies
     * than points stand in a small ring around them */
    const RoomTemplate *t = runmap_template(r->tpl);
    int ns = t ? t->nspawns : 0, ord[RUN_TPL_SPAWNS_MAX];
    float far[RUN_TPL_SPAWNS_MAX];
    for (int i = 0; i < ns; i++) {
        float dx = (float)t->spawn[i].x - p->x, dy = (float)t->spawn[i].y - p->y;
        far[i] = dx * dx + dy * dy;
        ord[i] = i;
        for (int j = i; j > 0 && far[ord[j]] > far[ord[j - 1]]; j--) { int x = ord[j]; ord[j] = ord[j - 1]; ord[j - 1] = x; }
    }
    static const AiKind k_order[] = { AI_ENFORCER, AI_RAZOR, AI_SWARM, AI_DRONE, AI_GUNSLINGER, AI_STREET_PUNK };   /* the guard first: the far point */
    for (unsigned o = 0; o < sizeof(k_order) / sizeof(k_order[0]); o++)
        for (int j = 0, kind = k_order[o]; j < w->n[kind]; j++, k++) {
            float a = (p->y > 0 ? -1.5707963f : 1.5707963f) + 6.2831853f * (float)k / (float)n;
            float x = rad * cosf(a), y = cy + rad * sinf(a);
            if (ns > 0) {
                const RoomTplSpawn *sp = &t->spawn[ord[k % ns]];
                float ring = (float)(k / ns) * 18.0f, b = 2.3999632f * (float)k;
                x = (float)sp->x + ring * cosf(b);
                y = (float)sp->y + ring * sinf(b);
                float lx = (float)r->hw - BODY_R, ly = (float)r->hh - BODY_R;
                x = x < -lx ? -lx : x > lx ? lx : x;
                y = y < -ly ? -ly : y > ly ? ly : y;
            }
            int e = game_spawn(g, (AiKind)kind, x, y, r->seed + (uint32_t)g->run.wave * 131u + (uint32_t)k);
            if (e >= 0) {                         /* B17, R63: tougher with the tier */
                Actor *a = &g->cb.a[e];
                a->hp_max = (a->hp_max * runmap_tier_hp_pct(r->tier) + 50) / 100;
                a->hp = a->hp_max;
            }
        }
    g->run.wave++;
}

/* moves the player into room `to`, standing inside the door that leads back to `from` */
static void enter_room(Game *g, int to, int from) {
    Combat *c = &g->cb;
    RunState *rs = &g->run;
    pf_enter_room(g, from, to);                  /* B15: leftover items, shop stock */
    boss_reset(&g->boss);                        /* B21: the actors of the last room are gone */
    for (int i = 0; i < c->n; i++) if (i != g->player) c->a[i].alive = 0;
    if (g->player == 0) c->n = 1;
    for (int i = 0; i < CB_MAX_PROJ; i++) c->p[i].alive = 0;
    ai_init(&g->ai, g->player);
    rs->room = to;
    Room *r = room(g);
    g->ai.bound = (float)(r->hw < r->hh ? r->hw : r->hh);
    Actor *p = &c->a[g->player];
    int d = from >= 0 ? runmap_door_to(r, from) : -1;
    if (d >= 0) {
        p->x = (float)r->door[d].pos;
        p->y = r->door[d].wall == WALL_YNEG ? (float)(-r->hh + RUN_ENTRY_IN) : (float)(r->hh - RUN_ENTRY_IN);
    } else {                                     /* start of the run: in from the near (+y) side */
        p->x = 0;
        p->y = (float)(r->hh - RUN_ENTRY_IN);
    }
    p->face_x = 0; p->face_y = p->y > 0 ? -1.0f : 1.0f;
    p->lock = -1;
    memset(g->trail, 0, sizeof(g->trail));
    memset(g->flash, 0, sizeof(g->flash));
    g->cam_x = p->x; g->cam_y = p->y;
    rs->visited[to] = 1;
    if (r->depth > rs->depth_max) rs->depth_max = r->depth;
    g->wave = r->depth + 1;                      /* the log and the stats see the depth */
    rs->wave = 0;
    if (r->nwaves == 0) rs->cleared[to] = 1;
    if (r->type == ROOM_EXIT && !rs->cleared[to]) {   /* B21, R76: the exit is the boss's arena, no waves */
        rs->wave = r->nwaves;
        game_spawn(g, AI_BOSS, 0, p->y > 0 ? -0.35f * (float)r->hh : 0.35f * (float)r->hh, r->seed);
        boss_scale(g, runmap_tier_hp_pct(r->tier));   /* R77: the boss and its adds at the exit's tier HP */
    } else if (!rs->cleared[to]) spawn_wave(g);
    if (runmap_peaceful(r->type)) run_on_enter_shop(g, to);   /* B21: and the vendors */
}

void run_start(Game *g, uint32_t seed) { run_start_tier(g, seed, 1); }

void run_start_tier(Game *g, uint32_t seed, int tier) {
    g->mode = GAME_MODE_RUN;
    g->run.seed = seed;
    g->run.tier_bonus = tier > 1 ? tier - 1 : 0;
    game_new_run(g);
}

void run_begin(Game *g) {
    RunState *rs = &g->run;
    MetaState meta = rs->meta;
    int dirty = rs->meta_dirty;
    uint32_t seed = rs->seed, unl = rs->new_unlocks;
    int bonus = rs->tier_bonus;
    memset(rs, 0, sizeof(*rs));
    rs->meta = meta; rs->meta_dirty = dirty; rs->seed = seed; rs->new_unlocks = unl; rs->tier_bonus = bonus;
    runmap_generate(&rs->map, seed);
    for (int i = 0; bonus > 0 && i < rs->map.nrooms; i++) {   /* B23: a harder city job (HP and boss scale) */
        int t = rs->map.room[i].tier + bonus;
        rs->map.room[i].tier = (uint8_t)(t > RUN_TIER_MAX ? RUN_TIER_MAX : t);
    }
    Actor *p = &g->cb.a[g->player];
    if (meta_has(&rs->meta, META_UNLOCK_OD_START)) p->od = META_PERK_OD * FX_ONE;   /* R34 */
    pf_run_start(g);                             /* B15: fresh Progress with this run's seed */
    hub_apply_run_start(g, 0);                   /* B21 (H13): the hideout's permanent upgrades */
    enter_room(g, 0, -1);
    rs->phase = RP_FIGHT;
    g->state = GS_FIGHT;
    say(g, "RUN START");
}

static void end_run(Game *g, int won) {
    RunState *rs = &g->run;
    hub_on_run_end(g, won);                      /* B21: meta counts, DATA, summary, meta_dirty */
    rs->phase = won ? RP_WON : RP_DEAD;
    rs->timer = won ? 0 : RUN_DEAD_FRAMES;
}

/* B21 (H21): both ends lead to the hideout; the next run starts at its terminal */
static void next_run(Game *g) { hub_enter(g, 0); }

/* walls of the room (the arena clamp of game.c already ran) and pillars */
void run_constrain(Game *g) {
    Room *r = room(g);
    for (int i = 0; i < g->cb.n; i++) {
        Actor *a = &g->cb.a[i];
        if (!a->alive) continue;
        float hw = (float)r->hw, hh = (float)r->hh;
        if (a->x < -hw) a->x = -hw;
        if (a->x > hw) a->x = hw;
        if (a->y < -hh) a->y = -hh;
        if (a->y > hh) a->y = hh;
        if (a->hover) continue;                  /* drones fly over the pillars */
        for (int k = 0; k < r->npillars; k++) {
            float lim = RUN_PILLAR_HALF + BODY_R;
            float dx = a->x - (float)r->pillar[k].x, dy = a->y - (float)r->pillar[k].y;
            if (fabsf(dx) >= lim || fabsf(dy) >= lim) continue;
            if (lim - fabsf(dx) < lim - fabsf(dy)) a->x = (float)r->pillar[k].x + (dx < 0 ? -lim : lim);
            else a->y = (float)r->pillar[k].y + (dy < 0 ? -lim : lim);
        }
    }
}

/* an open door the player stands in, or -1 */
static int door_hit(Game *g) {
    Room *r = room(g);
    const Actor *p = &g->cb.a[g->player];
    for (int d = 0; d < r->ndoors; d++) {
        const RoomDoor *D = &r->door[d];
        int at_wall = D->wall == WALL_YNEG ? p->y <= (float)(-r->hh + RUN_DOOR_ZONE) : p->y >= (float)(r->hh - RUN_DOOR_ZONE);
        if (at_wall && fabsf(p->x - (float)D->pos) < (float)RUN_DOOR_HALF) return d;
    }
    return -1;
}

void run_update(Game *g, unsigned pressed) {
    RunState *rs = &g->run;
    const Actor *p = &g->cb.a[g->player];
    rs->frames++;
    switch (rs->phase) {
    case RP_FADE_OUT:
        if (--rs->timer <= 0) {
            enter_room(g, rs->next_room, rs->room);
            rs->phase = RP_FADE_IN;
            rs->timer = RUN_FADE;
        }
        return;
    case RP_FADE_IN:
        if (--rs->timer <= 0) rs->phase = rs->cleared[rs->room] ? RP_OPEN : RP_FIGHT;
        return;
    case RP_DEAD:
        if (--rs->timer <= 0 || ((pressed & PAD_CROSS) && rs->timer < RUN_DEAD_FRAMES - RUN_WON_MIN)) next_run(g);
        return;
    case RP_WON:
        if (++rs->timer >= RUN_WON_MIN && (pressed & PAD_CROSS)) next_run(g);
        return;
    default: break;
    }
    if (!p->alive) { end_run(g, 0); return; }
    int alive = game_enemies_alive(g);
    Room *r = room(g);
    if (rs->phase == RP_OPEN) {
        if (alive > 0) { rs->phase = RP_FIGHT; return; }    /* a debug spawn shuts the doors again */
        int d = door_hit(g);
        if (d >= 0) {
            rs->phase = RP_FADE_OUT;
            rs->timer = RUN_FADE;
            rs->next_room = r->door[d].to;
            rs->next_door = d;
        }
        return;
    }
    /* RP_FIGHT */
    if (alive > 0) { rs->timer = 0; return; }
    if (rs->wave < r->nwaves) {                  /* R28: the next wave after a short pause */
        if (rs->timer <= 0) rs->timer = RUN_WAVE_PAUSE;
        else if (--rs->timer <= 0) spawn_wave(g);
        return;
    }
    if (!rs->cleared[rs->room]) {                /* B17, R64: a breather: clearing an area heals, once */
        Actor *pl = &g->cb.a[g->player];
        pl->hp += pl->hp_max * (RUN_CLEAR_HEAL_PCT + hub_perk_heal_pct(&g->run.meta)) / 100;   /* B21: FIELD MEDIC */
        if (pl->hp > pl->hp_max) pl->hp = pl->hp_max;
    }
    rs->cleared[rs->room] = 1;
    int calm = runmap_peaceful(r->type);         /* B21: a vendor room had no fight to win */
    if (!calm) sfx(g, SFX_WAVE_CLEAR);
    if (r->type == ROOM_EXIT) { end_run(g, 1); say(g, "RUN COMPLETE"); return; }   /* R76: the boss and its adds are down */
    rs->phase = RP_OPEN;
    sfx(g, SFX_DOOR);                            /* B21: the doors open */
    say(g, calm ? pf_vendor_title(r->type) : "ROOM CLEAR");   /* picture test: no "ROOM CLEAR" at a vendor */
}

void run_debug_enter(Game *g, int to) {
    if (to < 0 || to >= g->run.map.nrooms) return;
    g->run.phase = RP_FIGHT;
    enter_room(g, to, -1);
}

int run_find_room(const Game *g, int type, int need_pillars) {
    for (int i = 0; i < g->run.map.nrooms; i++) {
        const Room *r = &g->run.map.room[i];
        if (r->type == type && (!need_pillars || r->npillars > 0)) return i;
    }
    return -1;
}
