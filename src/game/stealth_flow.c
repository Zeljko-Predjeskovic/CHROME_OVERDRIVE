/* Infiltration mode in the game (stealth_flow.h, docs/STEALTH_SPEC.md S1-S20). Pure C, no PSP
 * calls. Only the glue lives here: the rules of sight, alarm and objectives are the simulation's
 * (src/stealth/), the fight stays the combat core's. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "audio/synth.h"
#include "game/game.h"

#define BANNER_ST       60
#define CAM_HACKS       (HACK_BIT(HACK_CAM_LOOP) | HACK_BIT(HACK_SHUTDOWN))
#define MOVE_R          6.0f       /* body radius against the maze walls (E) */
#define DOWNLOAD_FRAMES 300        /* S4: 5 s of pulling data */

static void sfx(Game *g, int id) {
    for (int i = 0; i < g->nsfx; i++) if (g->sfx[i] == id) return;
    if (g->nsfx < GAME_SFX_MAX) g->sfx[g->nsfx++] = id;
}
static void say(Game *g, const char *text) { g->banner = text; g->banner_frames = BANNER_ST; }

/* ------------------------------------------------------------------ pure decisions */

int title_menu(int *sel, unsigned pressed) {
    if (pressed & PAD_UP) *sel = (*sel + TITLE_ITEMS - 1) % TITLE_ITEMS;
    if (pressed & PAD_DOWN) *sel = (*sel + 1) % TITLE_ITEMS;
    return (pressed & (PAD_START | PAD_CROSS)) != 0;
}

HackId sf_hack_choice(int sel, int target_is_camera) {
    if (sel < 0 || sel >= INPUT_HACKS) sel = 0;
    if (!target_is_camera) return (HackId)(HACK_WEAPON_BLOCK + sel);
    return sel == 0 ? HACK_CAM_LOOP : sel == 1 ? HACK_SHUTDOWN : HACK_NONE;
}

int sf_cam_hack_frames(HackId h) { return h == HACK_CAM_LOOP ? SF_CAM_LOOP_FRAMES : h == HACK_SHUTDOWN ? -1 : 0; }

float sf_noise_radius(unsigned src) {
    return (src & SF_SRC_SHOT) ? SF_NOISE_SHOT : (src & SF_SRC_MELEE) ? SF_NOISE_MELEE : (src & SF_SRC_DASH) ? SF_NOISE_DASH : 0.0f;
}

/* S11: the player's own noise this step. A hit of the player is a blade (or a bullet that already
 * made its shot noise); the enemies' shots and hits are not the player's. */
unsigned sf_noise_sources(const Combat *c, int player, int dash_started) {
    unsigned s = dash_started ? SF_SRC_DASH : 0u;
    for (int k = 0; k < c->nev; k++) {
        const CombatEvent *e = &c->ev[k];
        if (e->src != player) continue;
        if (e->type == EV_SHOT) s |= SF_SRC_SHOT;
        if (e->type == EV_HIT && e->dst != player) s |= SF_SRC_MELEE;
    }
    return s;
}

int sf_floor_bonus(StRating r) { return r == RATE_GHOST ? SF_BONUS_GHOST : r == RATE_SILENT ? SF_BONUS_SILENT : 0; }
int sf_after_floor(int level) { return level + 1 < ST_LEVELS ? SF_NEXT_FLOOR : SF_TO_REPORT; }

float sf_stick01(int lx, int ly) {
    float dx = (float)(lx - 128) / 127.0f, dy = (float)(ly - 128) / 127.0f;
    float l = sqrtf(dx * dx + dy * dy);
    return l > 1.0f ? 1.0f : l;
}

const char *sf_rating_name(int r) {
    return r == RATE_GHOST ? "GHOST" : r == RATE_SILENT ? "SILENT" : r == RATE_LOUD ? "LOUD" : "-";
}

void sf_objective_line(const Stealth *s, char *out, int n) {
    switch (s->map.mission) {
    case MIS_CODES:
        if (s->exit_open) snprintf(out, (size_t)n, "TO THE EXIT");
        else if (s->codes < s->codes_need) snprintf(out, (size_t)n, "CODES %d/%d", s->codes, s->codes_need);
        else snprintf(out, (size_t)n, "OPEN THE VAULT");
        break;
    case MIS_RESCUE:
        snprintf(out, (size_t)n, s->hostage_free ? "ESCORT TO THE EXIT" : "RESCUE");
        break;
    default: {
        if (s->exit_open) { snprintf(out, (size_t)n, "TO THE EXIT"); break; }
        int p = 0;
        for (int k = 0; k < s->map.nobj; k++)
            if (s->map.obj[k].kind == OBJ_SERVER) p = s->obj[k].done ? 100 : (int)(s->obj[k].progress * 100 / DOWNLOAD_FRAMES);
        snprintf(out, (size_t)n, "DOWNLOAD %d%%", p > 100 ? 100 : p);
        break;
    }
    }
}

int sf_report_line(const SfState *f, int k, char *out, int n) {
    if (k < ST_LEVELS) {
        if (f->rating[k] < 0) { snprintf(out, (size_t)n, "FLOOR %d   -", k + 1); return 1; }
        char b[12], c[24] = "";
        snprintf(b, sizeof(b), "+%d", f->bonus[k]);
        if (f->cache[k] > 0) snprintf(c, sizeof(c), "   CACHE +%d", f->cache[k]);
        snprintf(out, (size_t)n, "FLOOR %d   %-6s %5s CR%s", k + 1, sf_rating_name(f->rating[k]), b, c);
        return 1;
    }
    if (k == ST_LEVELS) { snprintf(out, (size_t)n, "CREDITS %d", f->credits); return 1; }
    return 0;
}

/* ------------------------------------------------------------------ queries */

int sf_is_camera(const Game *g, int actor) { return actor >= 0 && actor < g->cb.n && g->cb.a[actor].camera; }

int sf_hack_slot(const Game *g, int k) {
    int t = g->cb.a[g->player].lock;
    return sf_hack_choice(k, sf_is_camera(g, t));
}

int sf_obj_near(const Stealth *s, float x, float y) {
    int best = -1;
    float bd = SF_INTERACT_R * SF_INTERACT_R;
    for (int k = 0; k < s->map.nobj; k++) {
        if (s->obj[k].done) continue;
        float dx = s->map.obj[k].x - x, dy = s->map.obj[k].y - y, d = dx * dx + dy * dy;
        if (d <= bd) { bd = d; best = k; }
    }
    return best;
}

int sf_takedown_target(const Stealth *s, const Combat *c, int player) {
    int best = -1;
    float bd = 1e9f;
    for (int i = 0; i < s->map.ng; i++) {
        int a = s->g[i].actor;
        if (a < 0 || a >= c->n || !c->a[a].alive || !st_takedown_ok(s, c, player, a)) continue;
        float dx = c->a[a].x - c->a[player].x, dy = c->a[a].y - c->a[player].y, d = dx * dx + dy * dy;
        if (d < bd) { bd = d; best = a; }
    }
    return best;
}

/* ------------------------------------------------------------------ spawning */

/* a dead slot the simulation still points at (a guard's body, a camera) is kept */
static int referenced(const Stealth *s, int i) {
    for (int k = 0; k < s->map.ng; k++) if (s->g[k].actor == i) return 1;
    for (int k = 0; k < s->map.ncam; k++) if (s->cam[k].actor == i) return 1;
    return 0;
}

/* game_spawn, but never into a slot of the simulation: those stay dead for st_step */
static int spawn_free(Game *g, AiKind kind, float x, float y, uint32_t seed) {
    Combat *c = &g->cb;
    const Stealth *s = &g->sf.st;
    uint8_t hold[CB_MAX_ACTORS] = { 0 };
    for (int i = 0; i < c->n; i++)
        if (i != g->player && !c->a[i].alive && referenced(s, i)) { hold[i] = 1; c->a[i].alive = 1; }
    int id = game_spawn(g, kind, x, y, seed);
    for (int i = 0; i < c->n; i++) if (hold[i] && i != id) c->a[i].alive = 0;
    return id;
}

static int add_camera(Game *g, int k) {
    Combat *c = &g->cb;
    const StCamSpawn *cs = &g->sf.st.map.cam[k];
    if (c->n >= CB_MAX_ACTORS) return -1;
    int id = combat_add(c, &g_punk_knife, 1, SF_CAM_HP, 0, cs->x, cs->y);
    if (id < 0) return -1;
    Actor *a = &c->a[id];
    a->camera = 1;
    a->machine = 1;
    a->hover = 1;                  /* on the wall, out of the blade's reach: a shot or a hack */
    a->face_x = cosf(cs->base);
    a->face_y = sinf(cs->base);
    memset(&g->ai.b[id], 0, sizeof(g->ai.b[id]));
    g->flash[id] = 0;
    g->parry_t[id] = 0;
    memset(g->trail[id], 0, sizeof(g->trail[id]));
    return id;
}

uint32_t sf_floor_seed(uint32_t seed, int level) {
    uint32_t x = seed + (uint32_t)level * 0x9E3779B9u;
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15;
    return x;
}

static void floor_start(Game *g, int level) {
    SfState *f = &g->sf;
    Stealth *s = &f->st;
    Combat *c = &g->cb;
    f->level = level;
    f->floor_gen++;
    f->phase = SF_PLAY;
    f->timer = 0;
    f->map_open = f->up_used = 0;
    f->up_obj = -1;
    f->ev_flags = 0;
    memset(&f->noise, 0, sizeof(f->noise));
    for (int i = 0; i < c->n; i++) if (i != g->player) c->a[i].alive = 0;
    if (g->player == 0) c->n = 1;
    for (int i = 0; i < CB_MAX_PROJ; i++) c->p[i].alive = 0;
    ai_init(&g->ai, g->player);
    g->ai.bound = 0;               /* the maze, not an arena square */
    st_start(s, sf_floor_seed(f->seed, level), level);
    Actor *p = &c->a[g->player];
    p->x = s->map.start_x; p->y = s->map.start_y;
    p->face_x = 0; p->face_y = -1;
    p->lock = -1;
    p->hacks |= CAM_HACKS;
    for (int i = 0; i < s->map.ng; i++) {   /* guards first: the actor pool is 16 */
        const StGuardSpawn *gs = &s->map.g[i];
        AiKind kind = gs->kind >= AI_STREET_PUNK && gs->kind <= AI_RAZOR ? (AiKind)gs->kind : AI_STREET_PUNK;
        s->g[i].actor = game_spawn(g, kind, gs->x, gs->y, f->seed + (uint32_t)(level * 31 + i));
    }
    for (int k = 0; k < s->map.ncam; k++) s->cam[k].actor = add_camera(g, k);
    for (int i = 0; i < c->n; i++) { f->ox[i] = c->a[i].x; f->oy[i] = c->a[i].y; }
    f->prev_act = p->act;
    memset(g->trail, 0, sizeof(g->trail));
    memset(g->flash, 0, sizeof(g->flash));
    g->cam_x = p->x; g->cam_y = p->y;
    g->wave = level + 1;           /* the log and the stats see the floor */
    g->state = GS_FIGHT;
    static const char *const k_floor[ST_LEVELS] = { "FLOOR 1", "FLOOR 2", "FLOOR 3" };
    say(g, k_floor[level < ST_LEVELS ? level : ST_LEVELS - 1]);
}

void sf_start(Game *g, uint32_t seed) { sf_start_job(g, seed, 0, -1); }

void sf_start_job(Game *g, uint32_t seed, int level, int mission) {
    if (level < 0) level = 0;
    if (level >= ST_LEVELS) level = ST_LEVELS - 1;
    for (int k = 0; mission >= 0 && k < 64 && (int)st_mission_of(sf_floor_seed(seed, level), level) != mission; k++)
        seed = run_next_seed(seed);
    g->mode = GAME_MODE_STEALTH;
    g->sf.seed = seed;
    g->sf.start_level = level;
    game_new_run(g);
}

void sf_begin(Game *g) {
    SfState *f = &g->sf;
    uint32_t seed = f->seed, gen = f->floor_gen;
    int first = f->start_level;
    memset(f, 0, sizeof(*f));
    f->seed = seed;
    f->floor_gen = gen;            /* keeps counting: a new mission is a new maze to draw */
    f->start_level = first;
    for (int k = 0; k < ST_LEVELS; k++) f->rating[k] = -1;
    g->to_title = 0;
    floor_start(g, first);
    hub_apply_run_start(g, 1);     /* B21 (H13): the hideout's permanent upgrades */
}

/* ------------------------------------------------------------------ the frame */

int sf_frozen(const Game *g) { return g->sf.phase != SF_PLAY || g->sf.map_open; }

void sf_toggle_map(Game *g) { if (g->sf.phase == SF_PLAY) g->sf.map_open = !g->sf.map_open; }

void sf_apply_events(Game *g, const StEvents *ev) {
    SfState *f = &g->sf;
    unsigned fl = ev->flags;
    f->ev_flags |= fl;
    if (fl & STE_CAM_OFF) { say(g, "CAMERA OFF"); sfx(g, SFX_CAM_OFF); }
    if (fl & STE_OBJ) {
        f->last_obj = ev->obj;
        static const char *const k_obj[] = { "CODE FOUND", "VAULT OPEN", "HOSTAGE FREED", "DOWNLOAD COMPLETE", "KEYCARD", "+40 CREDITS" };
        int kind = ev->obj >= 0 && ev->obj < f->st.map.nobj ? (int)f->st.map.obj[ev->obj].kind : 0;
        say(g, kind >= 0 && kind <= OBJ_CACHE ? k_obj[kind] : "OBJECTIVE");
        sfx(g, SFX_HACK_DONE);
    }
    if (fl & STE_EXIT_OPEN) { say(g, "EXIT OPEN"); sfx(g, SFX_WAVE_CLEAR); }
    if (fl & STE_SPOTTED) { say(g, "SPOTTED"); sfx(g, SFX_LASER); }
    if (fl & STE_REINFORCE) {
        spawn_free(g, AI_DRONE, ev->rx, ev->ry, f->seed + f->st.frame);
        say(g, "REINFORCEMENTS");
    }
    if (fl & STE_ALARM_END) say(g, "ALARM OVER");
    if (fl & STE_ALARM) { say(g, "ALARM"); sfx(g, SFX_ALARM); }
}

static void takedown(Game *g, int t) {
    SfState *f = &g->sf;
    Actor *e = &g->cb.a[t];
    e->hp = 0;
    e->alive = 0;
    e->hack = HACK_NONE;
    st_on_takedown(&f->st, st_guard_of(&f->st, t));
    f->takedowns++;
    say(g, "TAKEDOWN");
    sfx(g, SFX_TAKEDOWN);
}

void sf_pad(Game *g, Intent *pin, unsigned held, unsigned pressed) {
    (void)pressed;
    SfState *f = &g->sf;
    Stealth *s = &f->st;
    const Actor *p = &g->cb.a[g->player];
    f->ev_flags = 0;
    if (!p->alive || f->phase != SF_PLAY) return;
    /* S17: up near an objective works it; that hold of up is no hack when it is let go */
    StEvents ev;
    memset(&ev, 0, sizeof(ev));
    int up = (held & PAD_UP) != 0;
    f->up_obj = st_interact(s, p->x, p->y, up, &ev);
    if (up && f->up_obj >= 0) f->up_used = 1;
    if (f->up_used) { pin->pressed &= (uint16_t)~IN_HACK; pin->held &= (uint16_t)~IN_HACK; }
    if (!up) f->up_used = 0;
    sf_apply_events(g, &ev);
    /* S15: on a camera the choice is CAM LOOP / SHUTDOWN */
    pin->hack = (uint8_t)game_hack_choice(g, g->in.hack_sel);
    /* S12: square from behind a guard that is not alerted */
    if (pin->pressed & IN_LIGHT) {
        int t = sf_takedown_target(s, &g->cb, g->player);
        if (t >= 0) {
            takedown(g, t);
            pin->pressed &= (uint16_t)~IN_LIGHT;
            pin->held &= (uint16_t)~IN_LIGHT;
        }
    }
}

void sf_after_ai(Game *g, Intent *in, int lx, int ly) {
    SfState *f = &g->sf;
    Stealth *s = &f->st;
    Combat *c = &g->cb;
    if (f->phase != SF_PLAY) return;
    StEvents ev;
    memset(&ev, 0, sizeof(ev));
    st_step(s, c, g->player, sf_stick01(lx, ly), &f->noise, in, &ev);
    sf_apply_events(g, &ev);
    for (int i = 0; i < c->n; i++) { f->ox[i] = c->a[i].x; f->oy[i] = c->a[i].y; }
}

void sf_events(Game *g) {
    SfState *f = &g->sf;
    Stealth *s = &f->st;
    Combat *c = &g->cb;
    const Actor *p = &c->a[g->player];
    for (int k = 0; k < c->nev; k++) {
        const CombatEvent *e = &c->ev[k];
        int cam = e->dst >= 0 ? st_cam_of(s, e->dst) : -1;
        switch (e->type) {
        case EV_HIT:          /* S9: hit or shot = alerted at once */
        case EV_BLOCK:
            if (e->dst != g->player && e->src != e->dst && st_guard_of(s, e->dst) >= 0) st_on_hit(s, e->dst);
            break;
        case EV_DEATH:        /* S15: a shot camera is off for good */
            if (cam >= 0) {
                st_cam_hack(s, cam, -1);
                s->cam[cam].actor = -1;
                say(g, "CAMERA DESTROYED");
            }
            break;
        case EV_HACK_DONE:
            if (cam >= 0 && sf_cam_hack_frames((HackId)e->amount)) {
                int fr = sf_cam_hack_frames((HackId)e->amount);
                st_cam_hack(s, cam, fr > 0 ? fr + hub_perk_cam_loop(&g->run.meta) : fr);   /* B21: LOOP DAEMON */
                say(g, e->amount == HACK_CAM_LOOP ? "CAMERA LOOPED" : "CAMERA SHUT DOWN");
            }
            break;
        default: break;
        }
    }
    /* S11: the noise of this step, heard by the next st_step */
    int dash = p->alive && p->act == ACT_DASH && f->prev_act != ACT_DASH;
    unsigned src = sf_noise_sources(c, g->player, dash);
    f->noise.radius = !p->alive ? 0.0f : src == SF_SRC_DASH ? hub_perk_dash_noise(&g->run.meta, SF_NOISE_DASH) : sf_noise_radius(src);   /* B21: GHOST STEP */
    f->noise.x = p->x;
    f->noise.y = p->y;
    f->prev_act = p->act;
}

void sf_constrain(Game *g) {
    SfState *f = &g->sf;
    Stealth *s = &f->st;
    Combat *c = &g->cb;
    if (f->phase != SF_PLAY) return;
    for (int k = 0; k < s->map.ncam; k++) {   /* cameras hang where they hang (no knockback, no push) */
        int a = s->cam[k].actor;
        if (a >= 0) { c->a[a].x = s->map.cam[k].x; c->a[a].y = s->map.cam[k].y; }
    }
    for (int i = 0; i < c->n; i++) {
        Actor *a = &c->a[i];
        if (!a->alive || a->camera) continue;
        float nx = a->x, ny = a->y;
        a->x = f->ox[i];
        a->y = f->oy[i];
        st_move(&s->map, &a->x, &a->y, nx - f->ox[i], ny - f->oy[i], MOVE_R);
    }
    for (int k = 0; k < CB_MAX_PROJ; k++) {   /* bullets stop at the walls (at most 8 E a step, walls 16 E) */
        Projectile *pr = &c->p[k];
        if (pr->alive && st_blocked(&s->map, pr->x, pr->y)) pr->alive = 0;
    }
}

static void end_floor(Game *g) {
    SfState *f = &g->sf;
    StRating r = st_rating(&f->st);
    int lv = f->level;
    f->rating[lv] = (int)r;
    f->bonus[lv] = sf_floor_bonus(r);
    f->cache[lv] = f->st.credits;
    f->credits += f->bonus[lv] + f->cache[lv];
    f->floors_done++;
    f->kills += f->st.kills;
    f->timer = 0;
    if (sf_after_floor(lv) == SF_NEXT_FLOOR) {
        f->phase = SF_FLOOR_DONE;
        say(g, "FLOOR CLEAR");
    } else {
        f->phase = SF_REPORT;
        f->won = 1;
        hub_on_infil_end(g, 1);    /* B21: meta, DATA, summary */
        say(g, "MISSION COMPLETE");
    }
    sfx(g, SFX_WAVE_CLEAR);
}

void sf_update(Game *g, unsigned pressed) {
    SfState *f = &g->sf;
    Actor *p = &g->cb.a[g->player];
    f->timer++;
    switch (f->phase) {
    case SF_PLAY:
        if (f->map_open) return;
        if (!p->alive) { f->phase = SF_DEAD; f->timer = 0; say(g, "FLATLINED"); return; }
        if (f->st.phase == ST_WON) end_floor(g);
        else if (f->st.phase == ST_LOST) { f->phase = SF_REPORT; f->timer = 0; f->won = 0; hub_on_infil_end(g, 0); say(g, "MISSION FAILED"); }
        return;
    case SF_FLOOR_DONE:
        if (f->timer >= SF_SCREEN_MIN && (pressed & PAD_CROSS)) {
            p->hp += p->hp_max * (SF_HEAL_PCT + hub_perk_heal_pct(&g->run.meta)) / 100;   /* B21: FIELD MEDIC */
            if (p->hp > p->hp_max) p->hp = p->hp_max;
            floor_start(g, f->level + 1);
        }
        return;
    case SF_DEAD:
        if (f->timer >= SF_DEAD_FRAMES) { f->phase = SF_REPORT; f->timer = 0; hub_on_infil_end(g, 0); }
        return;
    case SF_REPORT:
        if (f->timer >= SF_SCREEN_MIN && (pressed & PAD_CROSS)) hub_enter(g, 0);   /* B21 (H21): to the hideout */
        return;
    }
}
