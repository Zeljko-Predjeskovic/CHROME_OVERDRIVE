/* The open city as a game mode (city_flow.h, CITY_SPEC C1-C4, C14, C18, C22, C30). Pure C, no PSP
 * calls. The player is the combat core's actor (position, facing, walk animation) but the city never
 * hands it an attack: combat_step only gets the stick. Walls are the district's (city_move).
 * Dialogue, the job board, life and hacks are the other parts' (dialogue.h, jobs.h, life.h); this
 * file decides who gets the frame and what an interaction does.
 * Input (contract with LIFE): life_hack_input runs first every frame; x uses the thing in reach on
 * the press, up uses it on a release before CITY_UP_TAP frames (a longer hold is LIFE's hack). */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "audio/synth.h"
#include "game/game.h"

#define CAM_FOLLOW_CITY 0.12f

/* LIFE (C31): entering the hideout clears the heat. Declared in life.h on the LIFE branch; this weak
 * stand-in keeps CORE building alone and gives way to LIFE's definition. */
void life_enter_hideout(struct Game *g);
__attribute__((weak)) void life_enter_hideout(struct Game *g) { (void)g; }

static void sfx(Game *g, int id) {
    for (int i = 0; i < g->nsfx; i++) if (g->sfx[i] == id) return;
    if (g->nsfx < GAME_SFX_MAX) g->sfx[g->nsfx++] = id;
}

void city_say(Game *g, const char *msg) { g->city.msg = msg; g->city.msg_frames = msg ? CITY_MSG_FRAMES : 0; }

static Actor *player(Game *g) { return &g->cb.a[g->player]; }
static const CityEnt *ent_of(const Game *g, int ent) {
    const CityMap *m = g->city.map;
    return m && ent >= 0 && ent < m->nents ? &m->ent[ent] : NULL;
}

/* ------------------------------------------------------------------ presence and reach */

static int flag_cb(void *ctx, const char *name) { return world_flag(&((const Game *)ctx)->run.meta.city, name); }

static int bit(const uint8_t *bits, int i, int max) { return i >= 0 && i < max && ((bits[i / 8] >> (i % 8)) & 1); }

int city_ent_here(const Game *g, int ent) {
    const CityEnt *e = ent_of(g, ent);
    if (!e) return 0;
    if (!city_ent_present(e, world_hour(&g->run.meta.city), flag_cb, (void *)g)) return 0;
    if (e->kind == CE_SHARD && bit(g->run.meta.city.shards, e->a, WORLD_SHARDS_MAX)) return 0;   /* taken (C32) */
    return 1;
}

int city_door_open(const Game *g, int ent) {
    const CityEnt *e = ent_of(g, ent);
    if (!e || e->kind != CE_DOOR) return 0;
    if (bit(g->run.meta.city.doors, city_door_index(g->city.map, ent), WORLD_DOORS_MAX)) return 1;   /* hacked (C30) */
    return e->flag && e->flag[0] && city_ent_present(e, world_hour(&g->run.meta.city), flag_cb, (void *)g);   /* by its flag */
}

static int usable(const CityEnt *e) {
    switch (e->kind) {
    case CE_NPC: case CE_ENTRANCE: case CE_TERMINAL: case CE_JOBBOARD: case CE_VENDOR:
    case CE_CAMERA: case CE_DOOR: case CE_SHARD: return 1;
    case CE_PROP: return e->hack;
    default: return 0;
    }
}

int city_interactable(const Game *g) {
    const CityMap *m = g->city.map;
    if (!m) return -1;
    const Actor *p = &g->cb.a[g->player];
    int best = -1;
    float bd = CITY_REACH * CITY_REACH;
    for (int i = 0; i < m->nents; i++) {
        const CityEnt *e = &m->ent[i];
        if (!usable(e)) continue;
        float dx = (float)e->x - p->x, dy = (float)e->y - p->y, d = dx * dx + dy * dy;
        if (d <= bd && city_ent_here(g, i)) { bd = d; best = i; }
    }
    return best;
}

const char *city_prompt(const Game *g, int ent) {
    const CityEnt *e = ent_of(g, ent);
    if (!e || !usable(e)) return NULL;
    switch (e->kind) {
    case CE_NPC:      return "TALK";
    case CE_VENDOR:   return "TRADE";
    case CE_JOBBOARD: return "JOBS";
    case CE_TERMINAL: return "USE";
    case CE_SHARD:    return "TAKE";
    case CE_CAMERA:
    case CE_PROP:     return "HACK";
    case CE_DOOR:     return city_door_open(g, ent) ? "ENTER" : "LOCKED";
    case CE_ENTRANCE:
        return e->target == CT_HIDEOUT ? "HIDEOUT" : e->target == CT_VENDOR ? "TRADE" : e->target == CT_WARP ? "GO" : "ENTER";
    default:          return NULL;
    }
}

/* ------------------------------------------------------------------ vendors (the run's vendor screen) */

static uint32_t day_seed(int day) { return run_next_seed(0xC17A0000u ^ ((uint32_t)day * 2654435761u)); }

/* g->pf holds the city's Progress; the stock follows the day */
static void city_progress(Game *g) {
    CityState *c = &g->city;
    ProgFlow *f = &g->pf;
    int day = g->run.meta.city.day;
    if (!c->pf_ready) {
        memset(f, 0, sizeof(*f));
        progress_init(&f->p, day_seed(day));
        f->shop_room = f->last_room = -1;
        c->pf_ready = 1;
        c->stock_day = day + 1;
    } else if (c->stock_day != day + 1) {
        uint32_t s = day_seed(day);
        f->p.rng_shop = s;
        f->p.rng_loot = run_next_seed(s);
        f->p.rng_offer = run_next_seed(s ^ 0x0FFEu);
        c->stock_day = day + 1;
    }
    f->p.credits = g->run.meta.city.credits;          /* C60/C67: the screen spends the city purse */
}

int city_open_vendor(Game *g, const char *type) {
    static const struct { const char *name; int room; } k_vendors[] = {
        { "clinic", ROOM_CLINIC }, { "weapons", ROOM_WEAPONS }, { "blackmarket", ROOM_BLACKMARKET }, { "shop", ROOM_SHOP } };
    int room = -1;
    for (unsigned k = 0; type && k < sizeof(k_vendors) / sizeof(k_vendors[0]); k++)
        if (strcmp(type, k_vendors[k].name) == 0) room = k_vendors[k].room;
    if (room < 0) return 0;
    city_progress(g);
    ProgFlow *f = &g->pf;
    if (room == ROOM_SHOP) { progress_shop_open(&f->p, 0); f->screen = PF_SHOP; }
    else { vendor_visit(&f->p); f->screen = PF_VENDOR; }
    f->vendor = room;
    f->tab = 0;
    f->sel = f->top = 0;
    f->shop_opened++;
    sfx(g, SFX_MENU_OK);
    return 1;
}

/* ------------------------------------------------------------------ entering and leaving */

void city_enter_at(Game *g, int ent) {
    g->mode = GAME_MODE_CITY;
    g->paused = 0;
    g->dbg.open = 0;
    g->hub.abandon_armed = 0;
    g->city.map = city_map(0);
    g->city.enter_ent = ent;
    game_new_run(g);                                  /* -> city_begin (life_init there) */
}

void city_enter(Game *g) { city_enter_at(g, -1); }

void city_from_title(Game *g, uint32_t seed) {
    if (seed) g->hub.seed = seed;                     /* the hideout's terminal keeps its seed chain (H5) */
    g->city.from_city = 0;
    city_enter(g);
}

void city_begin(Game *g) {
    CityState *c = &g->city;
    Actor *p = player(g);
    if (!c->map) c->map = city_map(0);
    float x, y;
    if (c->enter_ent >= 0) city_front_of(c->map, c->enter_ent, CITY_FRONT, CITY_BODY_R, &x, &y);
    else city_spawn_point(c->map, &x, &y);
    p->x = x; p->y = y;
    p->face_x = 0; p->face_y = 1;
    p->lock = -1;
    g->ai.bound = 0;
    g->cam_x = p->x; g->cam_y = p->y;
    g->state = GS_FIGHT;
    g->wave = 0;
    g->to_title = 0;
    c->screen = CITY_SCR_NONE;
    c->timer = 0;
    c->near = -1;
    c->title_armed = 0;
    c->used_ent = c->used_kind = -1;
    c->ram_frac = 0;
    c->up_frames = 0;
    c->jobboard = 0;
    c->dlg.active = 0;
    city_say(g, NULL);
    g->pf.screen = PF_NONE;
    c->save_hour = world_hour(&g->run.meta.city);
    life_init(g, g->hub.seed ^ ((uint32_t)g->run.meta.city.day * 0x9E3779B9u));
}

void city_start_mission(Game *g, int ent, const JobMission *m) {
    CityState *c = &g->city;
    c->mission = *m;
    c->from_city = 1;
    c->return_ent = ent;
    c->pf_ready = 0;                                  /* the run takes g->pf over */
    g->hub.sum.kind = HUB_SUM_NONE;
    g->run.meta_dirty = 1;                            /* C23: saved at the start */
    if (m->kind == JOB_INFIL) sf_start_job(g, m->seed, m->level, m->mission);   /* no run purse: it stays */
    else {
        run_start_tier(g, m->seed, m->tier);          /* pf_run_start: a fresh run Progress */
        g->pf.p.credits += world_take_credits(&g->run.meta.city);   /* C60: the purse goes into the run */
    }
}

void city_on_mission_end(Game *g, int won) {
    CityState *c = &g->city;
    JobMission m = c->mission;
    c->from_city = 0;
    jobs_on_mission_end(g, &m, won);                  /* C22: reward or drop; adds the 2 hours (C66) */
    g->run.meta_dirty = 1;
    city_enter_at(g, c->return_ent);
    c->screen = CITY_SCR_SUMMARY;                     /* shows g->hub.sum (hub_on_run_end / _infil_end) */
    c->timer = 0;
}

/* ------------------------------------------------------------------ interaction */

static void warp(Game *g, const char *target) {
    CityState *c = &g->city;
    int t = city_ent_find(c->map, target);
    if (t < 0) return;
    Actor *p = player(g);
    float x, y;
    city_front_of(c->map, t, CITY_FRONT, CITY_BODY_R, &x, &y);
    p->x = x; p->y = y;
    g->cam_x = x; g->cam_y = y;
    c->warps++;
    sfx(g, SFX_DOOR);
}

static void entrance(Game *g, int ent, const CityEnt *e) {
    switch (e->target) {
    case CT_HIDEOUT:                                  /* always open, also during a patrol (C31) */
        life_enter_hideout(g);
        g->hub.sum.kind = HUB_SUM_NONE;
        g->run.meta_dirty = 1;                        /* saved on entering the hideout */
        sfx(g, SFX_DOOR);
        hub_enter(g, 0);
        return;
    case CT_RUN:
    case CT_INFIL: {
        if (life_blocks_entrances(g)) { city_say(g, "DRONE PATROL: NO WAY IN"); sfx(g, SFX_HACK_ABORT); return; }
        JobMission m;
        memset(&m, 0, sizeof(m));
        m.job = -1;
        m.kind = e->target == CT_INFIL ? JOB_INFIL : JOB_RUN;
        const char *msg = NULL;
        if (jobs_entrance(g, ent, &m, &msg)) { sfx(g, SFX_MENU_OK); city_start_mission(g, ent, &m); }
        else { city_say(g, msg ? msg : "NO JOB HERE"); sfx(g, SFX_HACK_ABORT); }
        return;
    }
    case CT_VENDOR: city_open_vendor(g, e->target_id); return;
    case CT_WARP:   warp(g, e->target_id); return;
    default: return;
    }
}

void city_use(Game *g, int ent) {
    CityState *c = &g->city;
    const CityEnt *e = ent_of(g, ent);
    if (!e) return;
    c->used_ent = ent;
    c->used_kind = e->kind;
    c->uses++;
    switch (e->kind) {
    case CE_NPC:
        if (e->dialogue) dlg_start(g, e->dialogue, ent);
        sfx(g, SFX_MENU_OK);
        return;
    case CE_VENDOR:   city_open_vendor(g, e->target_id); return;
    case CE_JOBBOARD: jobs_board_open(g); sfx(g, SFX_MENU_OK); return;
    case CE_ENTRANCE: entrance(g, ent, e); return;
    case CE_DOOR:
        if (city_door_open(g, ent)) warp(g, e->target_id);
        else { city_say(g, "LOCKED: HOLD UP TO HACK IT"); sfx(g, SFX_HACK_ABORT); }
        return;
    case CE_TERMINAL: case CE_CAMERA: case CE_SHARD: case CE_PROP:
        life_interact(g, ent);
        return;
    default: return;
    }
}

/* ------------------------------------------------------------------ the frame */

/* the stick moves the player's actor; no button reaches the combat core (C4). combat_step also
 * refills RAM at 1 per 120 frames (hack.c), which is C30's city rate. */
static void walk(Game *g, unsigned held, unsigned pressed, int lx, int ly, int still) {
    CityState *c = &g->city;
    Actor *p = player(g);
    Intent in[CB_MAX_ACTORS];
    memset(in, 0, sizeof(in));
    PadOut pad = input_map(&g->in, held, pressed, lx, ly, CAM_YAW_DEG);
    if (!still) { in[g->player].mx = pad.intent.mx; in[g->player].my = pad.intent.my; }
    float ox = p->x, oy = p->y;
    combat_step(&g->cb, in);
    float nx = p->x, ny = p->y;
    p->x = ox; p->y = oy;
    city_move(c->map, &p->x, &p->y, nx - ox, ny - oy, CITY_BODY_R);
    g->cam_x += (p->x - g->cam_x) * CAM_FOLLOW_CITY;
    g->cam_y += (p->y - g->cam_y) * CAM_FOLLOW_CITY;
}

static void pause_input(Game *g, unsigned pressed) {
    CityState *c = &g->city;
    c->timer++;
    if (pressed & (PAD_START | PAD_CIRCLE)) { c->screen = CITY_SCR_NONE; c->title_armed = 0; sfx(g, SFX_MENU_OK); return; }
    if (pressed & PAD_R) { c->pause_tab = (c->pause_tab + 1) % CITY_PAUSE_TABS; sfx(g, SFX_MENU_MOVE); }
    if (pressed & PAD_L) { c->pause_tab = (c->pause_tab + CITY_PAUSE_TABS - 1) % CITY_PAUSE_TABS; sfx(g, SFX_MENU_MOVE); }
    if (c->pause_tab == CITY_PAUSE_JOURNAL && jobs_journal_input(g, pressed)) return;   /* C18/C68: X twice drops */
    if (pressed & PAD_TRIANGLE) {                    /* like H23: the first asks, the second goes */
        if (!c->title_armed) { c->title_armed = 1; sfx(g, SFX_MENU_MOVE); return; }
        c->screen = CITY_SCR_NONE;
        c->title_armed = 0;
        g->run.meta_dirty = 1;
        g->to_title = 1;
        sfx(g, SFX_MENU_OK);
    }
}

static void tick_clock(Game *g) {
    CityState *c = &g->city;
    CityWorld *w = &g->run.meta.city;
    world_tick(w, 1);
    int h = world_hour(w);
    if (((h - c->save_hour) % 24 + 24) % 24 >= 2) { c->save_hour = h; g->run.meta_dirty = 1; }   /* C23 */
}

void city_update(Game *g, unsigned held, unsigned pressed, int lx, int ly) {
    CityState *c = &g->city;
    g->frame++;
    if (c->msg_frames > 0 && --c->msg_frames == 0) c->msg = 0;
    if (g->banner_frames > 0) g->banner_frames--;
    if (!c->map) return;
    if (c->screen == CITY_SCR_SUMMARY) {
        if (++c->timer >= HUB_SUMMARY_MIN && (pressed & (PAD_CROSS | PAD_CIRCLE))) {
            c->screen = CITY_SCR_NONE;
            g->hub.sum.kind = HUB_SUM_NONE;
            sfx(g, SFX_MENU_OK);
        }
        return;
    }
    if (c->screen == CITY_SCR_PAUSE) { pause_input(g, pressed); return; }
    int busy = g->pf.screen != PF_NONE || dlg_active(g) || jobs_board_active(g);
    if (!busy && (pressed & PAD_START)) {           /* C4: map, journal, controls; the clock stops */
        c->screen = CITY_SCR_PAUSE;
        c->title_armed = 0;
        c->timer = 0;
        sfx(g, SFX_MENU_OK);
        return;
    }
    tick_clock(g);                                  /* C14 */
    life_update(g);                                 /* C35, heat, the upload */
    int up_tap = 0;                                 /* up released before CITY_UP_TAP frames */
    if (held & PAD_UP) c->up_frames++;
    else { up_tap = c->up_frames > 0 && c->up_frames < CITY_UP_TAP; c->up_frames = 0; }
    if (busy) {
        if (g->pf.screen != PF_NONE) {              /* the vendor screen: the player stands */
            pf_update(g, &pressed);
            if (g->pf.screen == PF_NONE) {          /* closed: what is left goes back into the purse */
                CityWorld *w = &g->run.meta.city;
                world_add_credits(w, g->pf.p.credits - w->credits);
                g->run.meta_dirty = 1;
            }
        } else if (dlg_active(g)) dlg_update(g, pressed);                 /* C16 */
        else jobs_board_update(g, pressed);
        c->up_frames = (held & PAD_UP) ? CITY_UP_TAP : 0;  /* an up held into the city again is no tap */
        walk(g, 0, 0, 128, 128, 1);
        return;
    }
    int hack = life_hack_input(g, held, pressed);   /* C30: first; a hack eats the frame's use */
    walk(g, held, pressed, lx, ly, 0);
    c->near = city_interactable(g);
    if (!hack && c->near >= 0 && ((pressed & PAD_CROSS) || up_tap)) city_use(g, c->near);
}
