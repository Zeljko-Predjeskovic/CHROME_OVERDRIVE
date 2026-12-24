/* The hideout (hub.h, H1-H24 in docs/HUB_SPEC.md). Pure C, no PSP calls. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "audio/synth.h"
#include "game/game.h"
#include "combat/weapons.h"

#define CAM_FOLLOW_HUB 0.12f
#define WALL_IN        8.0f        /* the body stays this far inside the walls */

static void sfx(Game *g, int id) {
    for (int i = 0; i < g->nsfx; i++) if (g->sfx[i] == id) return;
    if (g->nsfx < GAME_SFX_MAX) g->sfx[g->nsfx++] = id;
}
static void msg(Game *g, const char *text) { g->hub.msg = text; g->hub.msg_frames = HUB_MSG_FRAMES; }

/* ------------------------------------------------------------------ upgrades (H9-H12) */

const HubUpgradeDef g_hub_upgrades[HUB_UPG_COUNT] = {
    [HUB_UPG_FRAME]    = { "REINFORCED FRAME", "+10 MAX HP",                       3, { 40, 90, 150 } },
    [HUB_UPG_RAM]      = { "RAM EXPANSION",    "+2 RAM",                           2, { 50, 110 } },
    [HUB_UPG_SEED]     = { "SEED MONEY",       "RUN: START WITH +40 CREDITS",      3, { 30, 60, 100 } },
    [HUB_UPG_COLDBOOT] = { "COLD BOOT",        "START WITH +25 OVERDRIVE",         2, { 60, 120 } },
    [HUB_UPG_FIELD]    = { "FIELD UPGRADE",    "RUN: +1 UPGRADE OFFER AT THE START", 2, { 80, 160 } },
    [HUB_UPG_IMPLANT]  = { "IMPLANT CACHE",    "RUN: START WITH A RANDOM IMPLANT", 1, { 150 } },
    [HUB_UPG_HAMMER]   = { "HAMMER LICENSE",   "START WITH THE MONO HAMMER",       1, { 100 } },
    [HUB_UPG_SHOTGUN]  = { "SHOTGUN LICENSE",  "START WITH THE SHOTGUN",           1, { 120 } },
    [HUB_UPG_MEDIC]    = { "FIELD MEDIC",      "+10% HEAL AFTER AN AREA OR FLOOR", 2, { 45, 90 } },
    [HUB_UPG_GHOST]    = { "GHOST STEP",       "INFILTRATION: QUIETER DASH",       2, { 50, 100 } },
    [HUB_UPG_LOOP]     = { "LOOP DAEMON",      "INFILTRATION: CAM LOOP +5 S",      2, { 40, 80 } },
    [HUB_UPG_MINER]    = { "DATA MINER",       "+10% DATA FROM EVERY MISSION",     2, { 80, 160 } },
};
_Static_assert(HUB_UPG_COUNT <= META_UPG_SLOTS, "meta.h keeps a tier byte for every hub upgrade");

/* the tier, never past the definition (a save can hold any byte) */
static int tier(const MetaState *m, int id) {
    if (id < 0 || id >= HUB_UPG_COUNT) return 0;
    int t = m->upg[id];
    return t > g_hub_upgrades[id].tiers ? g_hub_upgrades[id].tiers : t;
}

int hub_upgrade_cost(const MetaState *m, int id) {
    if (id < 0 || id >= HUB_UPG_COUNT) return -1;
    int t = tier(m, id);
    return t >= g_hub_upgrades[id].tiers ? -1 : g_hub_upgrades[id].cost[t];
}

HubBuy hub_buy(MetaState *m, int id) {
    if (id < 0 || id >= HUB_UPG_COUNT) return HUB_BUY_BAD;
    int c = hub_upgrade_cost(m, id);
    if (c < 0) return HUB_BUY_MAXED;
    if (m->data < (uint32_t)c) return HUB_BUY_NO_DATA;
    m->data -= (uint32_t)c;
    m->upg[id] = (uint8_t)(tier(m, id) + 1);
    return HUB_BUY_OK;
}

int hub_tiers_owned(const MetaState *m) {
    int n = 0;
    for (int k = 0; k < HUB_UPG_COUNT; k++) n += tier(m, k);
    return n;
}

int hub_tiers_total(void) {
    int n = 0;
    for (int k = 0; k < HUB_UPG_COUNT; k++) n += g_hub_upgrades[k].tiers;
    return n;
}

/* ------------------------------------------------------------------ DATA (H6-H8) */

static int miner(int base, int t) { return base <= 0 ? 0 : base * (100 + 10 * t) / 100; }

int hub_data_for_run(int kills, int depth, int won, int miner_tier) {
    int base = (kills > 0 ? kills : 0) + 3 * (depth > 0 ? depth : 0) + (won ? 50 : 0);
    return miner(base, miner_tier);
}

int hub_infil_score(const int *rating, int floors) {
    int s = 0;
    for (int k = 0; k < floors; k++)
        s += rating[k] == RATE_GHOST ? 3 : rating[k] == RATE_SILENT ? 2 : rating[k] == RATE_LOUD ? 1 : 0;
    return s;
}

int hub_data_for_infil(int floors_done, int score, int takedowns, int won, int miner_tier) {
    int base = 10 * (floors_done > 0 ? floors_done : 0) + 4 * (score > 0 ? score : 0) + (takedowns > 0 ? takedowns : 0) + (won ? 30 : 0);
    return miner(base, miner_tier);
}

/* ------------------------------------------------------------------ perks (H13) */

int   hub_perk_hp(const MetaState *m) { return 10 * tier(m, HUB_UPG_FRAME); }
int   hub_perk_ram(const MetaState *m) { return 2 * tier(m, HUB_UPG_RAM); }
int   hub_perk_credits(const MetaState *m) { return 40 * tier(m, HUB_UPG_SEED); }
int   hub_perk_od(const MetaState *m) { return 25 * tier(m, HUB_UPG_COLDBOOT); }
int   hub_perk_heal_pct(const MetaState *m) { return 10 * tier(m, HUB_UPG_MEDIC); }
int   hub_perk_cam_loop(const MetaState *m) { return 5 * 60 * tier(m, HUB_UPG_LOOP); }
float hub_perk_dash_noise(const MetaState *m, float base) {
    float r = base - 10.0f * (float)tier(m, HUB_UPG_GHOST);
    return r > 0 ? r : 0;
}

void hub_apply_run_start(Game *g, int stealth) {
    const MetaState *m = &g->run.meta;
    Actor *p = &g->cb.a[g->player];
    int hp = hub_perk_hp(m), ram = hub_perk_ram(m), od = hub_perk_od(m);
    if (hp) { p->hp_max += hp; p->hp = p->hp_max; }
    if (ram) { p->ram_max += ram; p->ram = p->ram_max; }
    if (od) {
        int e = p->od / FX_ONE + od;
        p->od = (e > 100 ? 100 : e) * FX_ONE;
    }
    if (tier(m, HUB_UPG_HAMMER)) weapon_equip(p, WPN_MONO_HAMMER, 1);
    if (tier(m, HUB_UPG_SHOTGUN)) weapon_equip(p, WPN_SHOTGUN, 0);
    if (stealth) return;                       /* credits, offers and implants are the run's */
    Progress *pr = &g->pf.p;
    if (tier(m, HUB_UPG_HAMMER)) pr->weapons_owned |= (uint8_t)(1u << PW_MELEE2);
    if (tier(m, HUB_UPG_SHOTGUN)) pr->weapons_owned |= (uint8_t)(1u << PW_RANGED2);
    pr->credits += hub_perk_credits(m);
    pr->pending += tier(m, HUB_UPG_FIELD);
    if (tier(m, HUB_UPG_IMPLANT)) {
        uint32_t x = run_next_seed(g->run.seed ^ 0x1A7u);
        ImplantId id = (ImplantId)(x % IMP_COUNT);
        pr->implants_owned |= (uint8_t)(1u << id);
        progress_install(pr, id);
        pf_apply(g);
    }
}

/* ------------------------------------------------------------------ stations (H2-H4) */

const HubStation g_hub_stations[HUB_STATIONS] = {
    [HUB_ST_MISSION] = { "MISSION TERMINAL", -60.0f, -66.0f, 22.0f, 16.0f },
    [HUB_ST_FIXER]   = { "FIXER",             42.0f, -62.0f, 44.0f, 18.0f },
    [HUB_ST_RECORDS] = { "RECORDS",         -106.0f,   6.0f, 14.0f, 44.0f },
    [HUB_ST_STREET]  = { "STREET",            60.0f,  70.0f, 28.0f, 10.0f },   /* B23 (H25): the door out, front wall */
};

int hub_station_near(float x, float y) {
    int best = -1;
    float bd = HUB_REACH;
    for (int k = 0; k < HUB_STATIONS; k++) {
        const HubStation *s = &g_hub_stations[k];
        float dx = fabsf(x - s->x) - s->bw / 2, dy = fabsf(y - s->y) - s->bd / 2;
        if (dx < 0) dx = 0;
        if (dy < 0) dy = 0;
        float d = sqrtf(dx * dx + dy * dy);
        if (d <= bd) { bd = d; best = k; }
    }
    return best;
}

/* ------------------------------------------------------------------ records */

int hub_records_line(const MetaState *m, int k, char *out, int n) {
    switch (k) {
    case 0: snprintf(out, (size_t)n, "RUNS %u   WON %u", (unsigned)m->runs, (unsigned)m->wins); return 1;
    case 1: snprintf(out, (size_t)n, "DEEPEST ROOM %u", (unsigned)m->best_depth); return 1;
    case 2: snprintf(out, (size_t)n, "KILLS %u", (unsigned)m->total_kills); return 1;
    case 3: snprintf(out, (size_t)n, "INFILTRATIONS %u   WON %u", (unsigned)m->infil_runs, (unsigned)m->infil_wins); return 1;
    case 4: snprintf(out, (size_t)n, "BEST INFILTRATION %u/9", (unsigned)m->best_infil); return 1;
    case 5: snprintf(out, (size_t)n, "DATA EARNED %u", (unsigned)m->data_total); return 1;
    case 6: snprintf(out, (size_t)n, "UPGRADES %d/%d", hub_tiers_owned(m), hub_tiers_total()); return 1;
    case 7:
        if (meta_has(m, META_UNLOCK_OD_START)) snprintf(out, (size_t)n, "OVERCLOCKED START: ON");
        else snprintf(out, (size_t)n, "OVERCLOCKED START: %u/%d KILLS", (unsigned)m->total_kills, META_UNLOCK_KILLS);
        return 1;
    default: return 0;
    }
}

/* ------------------------------------------------------------------ the end of a mission (H6, H7) */

void hub_on_run_end(Game *g, int won) {
    RunState *rs = &g->run;
    MetaState *m = &rs->meta;
    int data = hub_data_for_run(g->kills, rs->depth_max, won, tier(m, HUB_UPG_MINER));
    rs->new_unlocks = meta_end_run(m, g->kills, won, rs->depth_max);
    m->data += (uint32_t)data;
    m->data_total += (uint32_t)data;
    rs->meta_dirty = 1;
    HubSummary s = { HUB_SUM_RUN, won, data, g->kills, rs->depth_max, 0, 0, rs->new_unlocks };
    g->hub.sum = s;
}

void hub_on_infil_end(Game *g, int won) {
    const SfState *f = &g->sf;
    MetaState *m = &g->run.meta;
    int score = hub_infil_score(f->rating, ST_LEVELS);
    int data = hub_data_for_infil(f->floors_done, score, f->takedowns, won, tier(m, HUB_UPG_MINER));
    uint32_t unl = meta_end_infil(m, g->kills, won, score);
    m->data += (uint32_t)data;
    m->data_total += (uint32_t)data;
    g->run.meta_dirty = 1;
    g->run.new_unlocks = unl;
    HubSummary s = { HUB_SUM_INFIL, won, data, g->kills, 0, score, f->floors_done, unl };
    g->hub.sum = s;
}

/* ------------------------------------------------------------------ entering and leaving */

uint32_t hub_mission_seed(const Game *g) { return run_next_seed(g->hub.seed ? g->hub.seed : 1u); }

void hub_enter(Game *g, uint32_t seed) {
    if (seed) g->hub.seed = seed;
    if (g->city.from_city) { city_on_mission_end(g, g->hub.sum.won); return; }   /* B23 (C3): back to the city */
    g->mode = GAME_MODE_HUB;
    g->paused = 0;
    g->hub.abandon_armed = 0;
    g->dbg.open = 0;
    game_new_run(g);
}

void hub_begin(Game *g) {
    HubState *h = &g->hub;
    Actor *p = &g->cb.a[g->player];
    p->x = HUB_START_X; p->y = HUB_START_Y;
    p->face_x = 0; p->face_y = -1;
    p->lock = -1;
    g->ai.bound = 0;
    g->cam_x = p->x; g->cam_y = p->y;
    g->state = GS_FIGHT;
    g->wave = 0;
    g->to_title = 0;
    h->screen = h->sum.kind != HUB_SUM_NONE ? HUB_SCR_SUMMARY : HUB_SCR_NONE;
    h->sel = h->scroll = h->timer = 0;
    h->near = -1;
    h->msg = 0;
    h->msg_frames = 0;
}

static void start_mission(Game *g, int infil) {
    HubState *h = &g->hub;
    h->seed = hub_mission_seed(g);
    h->missions++;
    h->screen = HUB_SCR_NONE;
    h->sum.kind = HUB_SUM_NONE;
    if (infil) sf_start(g, h->seed);
    else run_start(g, h->seed);
}

int hub_pause_input(Game *g, unsigned pressed) {
    if ((g->mode != GAME_MODE_RUN && g->mode != GAME_MODE_STEALTH) || !(pressed & PAD_TRIANGLE)) return 0;
    if (!g->hub.abandon_armed) { g->hub.abandon_armed = 1; sfx(g, SFX_MENU_MOVE); return 0; }
    if (g->mode == GAME_MODE_RUN) {             /* H23: a loss, unless the end already counted */
        if (g->run.phase != RP_DEAD && g->run.phase != RP_WON) hub_on_run_end(g, 0);
    } else if (g->sf.phase != SF_REPORT) {
        hub_on_infil_end(g, 0);
    }
    hub_enter(g, 0);
    sfx(g, SFX_MENU_OK);
    return 1;
}

/* ------------------------------------------------------------------ the frame */

static void move_sel(Game *g, int n, unsigned pressed) {
    HubState *h = &g->hub;
    if (pressed & PAD_UP) { h->sel = (h->sel + n - 1) % n; sfx(g, SFX_MENU_MOVE); }
    if (pressed & PAD_DOWN) { h->sel = (h->sel + 1) % n; sfx(g, SFX_MENU_MOVE); }
}

static void close_screen(Game *g) { g->hub.screen = HUB_SCR_NONE; g->hub.timer = 0; }

static void screen_input(Game *g, unsigned pressed) {
    HubState *h = &g->hub;
    h->timer++;
    switch (h->screen) {
    case HUB_SCR_SUMMARY:
        if (h->timer >= HUB_SUMMARY_MIN && (pressed & (PAD_CROSS | PAD_CIRCLE))) { close_screen(g); sfx(g, SFX_MENU_OK); }
        return;
    case HUB_SCR_RECORDS:
        if (pressed & (PAD_CROSS | PAD_CIRCLE)) { close_screen(g); sfx(g, SFX_MENU_OK); }
        return;
    case HUB_SCR_MISSION:
        move_sel(g, HUB_MIS_ITEMS, pressed);
        if (pressed & PAD_CIRCLE) { close_screen(g); return; }
        if (pressed & PAD_CROSS) {
            sfx(g, SFX_MENU_OK);
            if (h->sel == HUB_MIS_BACK) close_screen(g);
            else start_mission(g, h->sel == HUB_MIS_INFIL);
        }
        return;
    case HUB_SCR_UPGRADES:
        move_sel(g, HUB_UPG_COUNT, pressed);
        if (h->sel < h->scroll) h->scroll = h->sel;
        if (h->sel >= h->scroll + HUB_UPG_ROWS) h->scroll = h->sel - HUB_UPG_ROWS + 1;
        if (pressed & PAD_CIRCLE) { close_screen(g); return; }
        if (pressed & PAD_CROSS) {
            HubBuy r = hub_buy(&g->run.meta, h->sel);
            if (r == HUB_BUY_OK) {
                g->run.meta_dirty = 1;             /* H19: saved after every purchase */
                sfx(g, SFX_BUY);
                msg(g, "INSTALLED");
            } else {
                sfx(g, SFX_HACK_ABORT);
                msg(g, r == HUB_BUY_MAXED ? "FULLY UPGRADED" : "NOT ENOUGH DATA");
            }
        }
        return;
    default: return;
    }
}

/* walls and station blocks */
static void constrain(Actor *a) {
    float lx = (float)HUB_HW - WALL_IN, ly = (float)HUB_HH - WALL_IN;
    if (a->x < -lx) a->x = -lx;
    if (a->x > lx) a->x = lx;
    if (a->y < -ly) a->y = -ly;
    if (a->y > ly) a->y = ly;
    for (int k = 0; k < HUB_STATIONS; k++) {
        const HubStation *s = &g_hub_stations[k];
        float hx = s->bw / 2 + HUB_BODY_R, hy = s->bd / 2 + HUB_BODY_R;
        float dx = a->x - s->x, dy = a->y - s->y;
        if (fabsf(dx) >= hx || fabsf(dy) >= hy) continue;
        if (hx - fabsf(dx) < hy - fabsf(dy)) a->x = s->x + (dx < 0 ? -hx : hx);
        else a->y = s->y + (dy < 0 ? -hy : hy);
    }
}

void hub_update(Game *g, unsigned held, unsigned pressed, int lx, int ly) {
    HubState *h = &g->hub;
    g->frame++;
    if (h->msg_frames > 0 && --h->msg_frames == 0) h->msg = 0;
    if (g->banner_frames > 0) g->banner_frames--;
    if (h->screen != HUB_SCR_NONE) { screen_input(g, pressed); return; }   /* a screen stops the walking */

    Actor *p = &g->cb.a[g->player];
    Intent in[CB_MAX_ACTORS];
    memset(in, 0, sizeof(in));
    PadOut pad = input_map(&g->in, held, pressed, lx, ly, CAM_YAW_DEG);
    in[g->player] = pad.intent;
    in[g->player].pressed &= (uint16_t)~IN_HACK;   /* up is "use" here, never a hack */
    in[g->player].held &= (uint16_t)~IN_HACK;
    combat_step(&g->cb, in);
    for (int k = 0; k < g->cb.nev; k++) game_feedback(g, &g->cb.ev[k]);
    constrain(p);
    g->cam_x += (p->x - g->cam_x) * CAM_FOLLOW_HUB;
    g->cam_y += (p->y - g->cam_y) * CAM_FOLLOW_HUB;

    h->near = hub_station_near(p->x, p->y);
    if (h->near == HUB_ST_STREET && (pressed & PAD_UP)) {   /* B23 (H25): out of the door, into the city */
        sfx(g, SFX_DOOR);
        h->sum.kind = HUB_SUM_NONE;               /* the summary was read: not again when coming back */
        city_enter_at(g, city_ent_find(city_map(0), "hideout_door"));
        return;
    }
    if (h->near >= 0 && (pressed & PAD_UP)) {   /* H3: up near a station opens it */
        static const int k_screen[HUB_STATIONS] = { HUB_SCR_MISSION, HUB_SCR_UPGRADES, HUB_SCR_RECORDS, HUB_SCR_NONE };
        h->screen = k_screen[h->near];
        h->sel = h->scroll = h->timer = 0;
        h->msg = 0;
        sfx(g, SFX_MENU_OK);
    }
}
