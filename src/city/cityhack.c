/* City hacks, heat and shards (CITY_SPEC C30-C32).
 *
 * Hold up for LIFE_HACK_HOLD frames near a hackable entity (terminal, camera, locked door,
 * billboard prop with hack = 1) within CITY_HACK_REACH: its one action shows. Letting go uploads
 * for LIFE_HACK_FRAMES with RAM cost `a` taken from the player's combat actor; walking out of
 * reach aborts and gives half the RAM back, rounded up (hack.c's rule). A shorter tap of up is
 * not a hack (CORE may use it as "interact").
 *   terminal   credits `b`, once per game day (a bitset by terminal order, reset when the day
 *              changes; kept across life_init so leaving the city does not reset it)
 *   camera     off for 30 s
 *   door       open for good: the world's door bit by the door's order among the CE_DOOR entities
 *   billboard  flips its picture; the first flip of each billboard gives street reputation +1
 * Heat (C31): a hack that a working camera sees (cone LIFE_CAM_RANGE / +-35 deg, line of sight
 * past the buildings; the hacked camera itself does not count) adds LIFE_HEAT_HACK. Heat decays
 * 1 per second, LIFE_HEAT_ALLEY times as fast in an alley. Reaching LIFE_HEAT_MAX sends a drone
 * patrol for 30 s that blocks entrances; an alley shakes it off; the hideout clears everything.
 * Shards (C32): x on a shard sets the world's shard bit `a` and shows its lore text. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "city/life.h"
#include "city/life_int.h"
#include "audio/synth.h"

/* C32: SYSTEMS' generated lore table replaces this */
__attribute__((weak)) const char *lore_text(int i) { (void)i; return NULL; }

static const float k_dir[8][2] = {
    { 1, 0 }, { 0.70710678f, 0.70710678f }, { 0, 1 }, { -0.70710678f, 0.70710678f },
    { -1, 0 }, { -0.70710678f, -0.70710678f }, { 0, -1 }, { 0.70710678f, -0.70710678f },
};

static CityWorld *W(Game *g) { return &g->run.meta.city; }
static const CityWorld *Wc(const Game *g) { return &g->run.meta.city; }

/* the entity's index among the entities of its kind (cameras, terminals, doors, billboards) */
static int order_of(const CityMap *m, int ent) {
    int kind = m->ent[ent].kind, o = 0;
    for (int i = 0; i < ent; i++)
        if (m->ent[i].kind == kind && (kind != CE_PROP || m->ent[i].hack)) o++;
    return o;
}

static int bit(const uint8_t *bits, int i, int max) { return i >= 0 && i < max && (bits[i >> 3] >> (i & 7) & 1); }

static int present(const Game *g, const CityEnt *e) { return !e->flag || world_flag(Wc(g), e->flag); }

int life_ent_state(const Game *g, int ent) {
    const CityMap *m = g->city.map;
    if (!m || ent < 0 || ent >= m->nents) return 0;
    const CityEnt *e = &m->ent[ent];
    const LifeState *L = &g->city.life;
    const CityWorld *w = Wc(g);
    int o = order_of(m, ent);
    switch (e->kind) {
    case CE_SHARD:    return bit(w->shards, e->a, WORLD_SHARDS_MAX) ? LIFE_ENT_GONE : 0;
    case CE_DOOR:     return bit(w->doors, o, WORLD_DOORS_MAX) ? LIFE_ENT_OPEN : 0;
    case CE_CAMERA:   return o < LIFE_CAMS_MAX && L->cam_off[o] > 0 ? LIFE_ENT_OFF : 0;
    case CE_TERMINAL: return o < 32 && L->term_day == w->day && (L->term_bits >> o & 1) ? LIFE_ENT_DONE : 0;
    case CE_PROP:     return e->hack && o < 32 && (L->bb_flip >> o & 1) ? LIFE_ENT_FLIPPED : 0;
    default:          return 0;
    }
}

static int hackable(const Game *g, int i) {
    const CityEnt *e = &g->city.map->ent[i];
    if (!present(g, e)) return 0;
    int st = life_ent_state(g, i);
    switch (e->kind) {
    case CE_TERMINAL: return !(st & LIFE_ENT_DONE);
    case CE_CAMERA:   return !(st & LIFE_ENT_OFF);
    case CE_DOOR:     return !(st & LIFE_ENT_OPEN);
    case CE_PROP:     return e->hack != 0;
    default:          return 0;
    }
}

static float pdist2(const Game *g, const CityEnt *e) {
    const Actor *p = &g->cb.a[g->player];
    float dx = (float)e->x - p->x, dy = (float)e->y - p->y;
    return dx * dx + dy * dy;
}

int life_hack_target(const Game *g) {
    const CityMap *m = g->city.map;
    if (!m) return -1;
    int best = -1;
    float bd = CITY_HACK_REACH * CITY_HACK_REACH;
    for (int i = 0; i < m->nents; i++) {
        float d = pdist2(g, &m->ent[i]);
        if (d <= bd && hackable(g, i)) { bd = d; best = i; }
    }
    return best;
}

const char *life_hack_action(const Game *g, int ent) {
    const CityMap *m = g->city.map;
    if (!m || ent < 0 || ent >= m->nents) return NULL;
    switch (m->ent[ent].kind) {
    case CE_TERMINAL: return "HACK: DRAIN CREDITS";
    case CE_CAMERA:   return "HACK: LOOP CAMERA";
    case CE_DOOR:     return "HACK: UNLOCK";
    case CE_PROP:     return m->ent[ent].hack ? "HACK: FLIP BILLBOARD" : NULL;
    default:          return NULL;
    }
}

const char *life_hack_shown(const Game *g) {
    const LifeState *L = &g->city.life;
    if (L->hack_ent >= 0 || L->hack_sel < 0 || L->up_age < LIFE_HACK_HOLD) return NULL;
    return life_hack_action(g, L->hack_sel);
}

float life_hack_progress(const Game *g) {
    const LifeState *L = &g->city.life;
    return L->hack_ent >= 0 ? (float)L->hack_frames / (float)LIFE_HACK_FRAMES : 0.0f;
}

/* ------------------------------------------------------------------ cameras and heat */

static int block_at(const CityMap *m, float x, float y) {
    int tx = (int)floorf(x / CITY_TILE), ty = (int)floorf(y / CITY_TILE);
    for (int i = 0; i < m->nblocks; i++) {
        const CityBlock *b = &m->block[i];
        if (tx >= b->x && tx < b->x + b->w && ty >= b->y && ty < b->y + b->h) return 1;
    }
    return 0;
}

/* nothing built between: samples every 8 E, ignoring the first 12 E (cameras hang on walls) */
static int line_clear(const CityMap *m, float ax, float ay, float bx, float by, float d) {
    int n = (int)(d / 8.0f);
    for (int k = 1; k < n; k++) {
        float t = (float)k / (float)n;
        if (t * d < 12.0f) continue;
        if (block_at(m, ax + (bx - ax) * t, ay + (by - ay) * t)) return 0;
    }
    return 1;
}

int life_camera_sees(const Game *g, float x, float y, int except_ent) {
    const CityMap *m = g->city.map;
    if (!m) return 0;
    const float cos_half = cosf(LIFE_CAM_HALF_DEG * 3.14159265f / 180.0f);
    for (int i = 0; i < m->nents; i++) {
        const CityEnt *e = &m->ent[i];
        if (e->kind != CE_CAMERA || i == except_ent || !present(g, e)) continue;
        if (life_ent_state(g, i) & LIFE_ENT_OFF) continue;
        float dx = x - (float)e->x, dy = y - (float)e->y, d2 = dx * dx + dy * dy;
        if (d2 > LIFE_CAM_RANGE * LIFE_CAM_RANGE || d2 < 0.25f) continue;
        float d = sqrtf(d2);
        if ((dx * k_dir[e->dir & 7][0] + dy * k_dir[e->dir & 7][1]) < cos_half * d) continue;
        if (line_clear(m, (float)e->x, (float)e->y, x, y, d)) return 1;
    }
    return 0;
}

static void heat_add(Game *g, int n) {
    LifeState *L = &g->city.life;
    int h = W(g)->heat + n;
    if (h >= LIFE_HEAT_MAX) {
        h = LIFE_HEAT_MAX;
        if (L->patrol <= 0) {
            L->patrol = LIFE_PATROL;
            life_sfx(g, SFX_ALARM);
            life_msg(g, "DRONE PATROL - LOSE IT IN AN ALLEY");
        }
    }
    W(g)->heat = (uint8_t)h;
}

int life_blocks_entrances(const Game *g) { return g->city.life.patrol > 0; }

void life_enter_hideout(Game *g) {
    g->city.life.patrol = 0;
    g->city.life.heat_frac = 0;
    W(g)->heat = 0;
}

static int in_alley(const Game *g) {
    const CityMap *m = g->city.map;
    if (!m) return 0;
    const Actor *p = &g->cb.a[g->player];
    int tx = (int)floorf(p->x / CITY_TILE), ty = (int)floorf(p->y / CITY_TILE);
    return tx >= 0 && ty >= 0 && tx < CITY_TW && ty < CITY_TH && m->g[ty][tx] == CG_ALLEY;
}

/* ------------------------------------------------------------------ uploads */

static void land(Game *g, int ent) {
    LifeState *L = &g->city.life;
    const CityMap *m = g->city.map;
    const CityEnt *e = &m->ent[ent];
    int o = order_of(m, ent);
    life_sfx(g, SFX_HACK_DONE);
    switch (e->kind) {
    case CE_TERMINAL:
        if (o < 32) L->term_bits |= 1u << o;
        g->pf.p.credits += e->b;
        snprintf(L->msg_buf, sizeof(L->msg_buf), "+%d CR", e->b);
        life_msg(g, L->msg_buf);
        break;
    case CE_CAMERA:
        if (o < LIFE_CAMS_MAX) L->cam_off[o] = LIFE_CAM_OFF;
        life_sfx(g, SFX_CAM_OFF);
        life_msg(g, "CAMERA LOOPED");
        break;
    case CE_DOOR:
        if (o < WORLD_DOORS_MAX) W(g)->doors[o >> 3] |= (uint8_t)(1u << (o & 7));
        life_sfx(g, SFX_DOOR);
        life_msg(g, "DOOR UNLOCKED");
        break;
    case CE_PROP:
        if (o < 32) {
            L->bb_flip ^= 1u << o;
            if (!(L->bb_rep >> o & 1)) {
                L->bb_rep |= 1u << o;
                int8_t *r = &W(g)->rep[FAC_STREET];
                if (*r < 100) (*r)++;
                life_msg(g, "BILLBOARD HACKED  STREET +1");
                break;
            }
        }
        life_msg(g, "BILLBOARD HACKED");
        break;
    default:
        break;
    }
}

static void abort_upload(Game *g) {
    LifeState *L = &g->city.life;
    Actor *p = &g->cb.a[g->player];
    p->ram += (L->hack_paid + 1) / 2;
    if (p->ram > p->ram_max) p->ram = p->ram_max;
    L->hack_ent = -1; L->hack_frames = 0; L->hack_paid = 0;
    life_sfx(g, SFX_HACK_ABORT);
    life_msg(g, "HACK ABORTED");
}

static int start_upload(Game *g, int ent) {
    LifeState *L = &g->city.life;
    Actor *p = &g->cb.a[g->player];
    const CityEnt *e = &g->city.map->ent[ent];
    int cost = e->a > 0 ? e->a : 0;
    if (p->ram < cost) {
        life_sfx(g, SFX_HACK_ABORT);
        life_msg(g, "NOT ENOUGH RAM");
        return 0;
    }
    p->ram -= cost;
    L->hack_paid = cost;
    L->hack_ent = ent;
    L->hack_frames = 0;
    life_sfx(g, SFX_HACK_UP);
    if (life_camera_sees(g, p->x, p->y, ent)) heat_add(g, LIFE_HEAT_HACK);
    return 1;
}

int life_hack_input(Game *g, unsigned held, unsigned pressed) {
    (void)pressed;
    LifeState *L = &g->city.life;
    if (!g->city.map) return 0;
    int up = (held & PAD_UP) != 0;
    if (L->hack_ent >= 0) { L->up_age = up ? L->up_age + 1 : 0; return 0; }   /* busy uploading */
    if (up) {
        L->up_age++;
        L->hack_sel = life_hack_target(g);
        return L->hack_sel >= 0 && L->up_age >= LIFE_HACK_HOLD;
    }
    int age = L->up_age, t = L->hack_sel;
    L->up_age = 0;
    L->hack_sel = -1;
    if (age < LIFE_HACK_HOLD || t < 0 || !hackable(g, t)) return 0;
    if (pdist2(g, &g->city.map->ent[t]) > CITY_HACK_REACH * CITY_HACK_REACH) return 0;
    start_upload(g, t);
    return 1;
}

void life_interact(Game *g, int ent) {
    const CityMap *m = g->city.map;
    if (!m || ent < 0 || ent >= m->nents) return;
    const CityEnt *e = &m->ent[ent];
    LifeState *L = &g->city.life;
    int st = life_ent_state(g, ent);
    switch (e->kind) {
    case CE_TERMINAL: life_msg(g, st & LIFE_ENT_DONE ? "DRAINED - BACK TOMORROW" : "HACK IT"); break;
    case CE_CAMERA:   life_msg(g, st & LIFE_ENT_OFF ? "LOOPED" : "HACK IT"); break;
    case CE_DOOR:     if (!(st & LIFE_ENT_OPEN)) life_msg(g, "LOCKED - HACK IT"); break;
    case CE_PROP:     if (e->hack) life_msg(g, "HACK IT"); break;
    case CE_SHARD: {
        if (st & LIFE_ENT_GONE || e->a < 0 || e->a >= WORLD_SHARDS_MAX) break;
        W(g)->shards[e->a >> 3] |= (uint8_t)(1u << (e->a & 7));
        const char *t = lore_text(e->a);
        if (!t) { snprintf(L->msg_buf, sizeof(L->msg_buf), "DATA SHARD %02d", e->a + 1); t = L->msg_buf; }
        life_msg(g, t);
        life_sfx(g, SFX_BUY);
        break;
    }
    default: break;
    }
}

/* ------------------------------------------------------------------ per frame */

void cityhack_init(Game *g) {
    LifeState *L = &g->city.life;                   /* life_init kept today's terminal bits */
    if (L->term_day != g->run.meta.city.day) { L->term_day = g->run.meta.city.day; L->term_bits = 0; }
    life_enter_hideout(g);
}

void cityhack_update(Game *g) {
    LifeState *L = &g->city.life;
    CityWorld *w = W(g);
    if (L->term_day != w->day) { L->term_day = w->day; L->term_bits = 0; }
    for (int i = 0; i < LIFE_CAMS_MAX; i++) if (L->cam_off[i] > 0) L->cam_off[i]--;
    if (L->hack_ent >= 0 && g->city.map) {
        if (pdist2(g, &g->city.map->ent[L->hack_ent]) > CITY_HACK_REACH * CITY_HACK_REACH) abort_upload(g);
        else if (++L->hack_frames >= LIFE_HACK_FRAMES) {
            int t = L->hack_ent;
            L->hack_ent = -1; L->hack_frames = 0; L->hack_paid = 0;
            land(g, t);
        }
    }
    int alley = in_alley(g);
    if (w->heat > 0) {
        L->heat_frac += alley ? LIFE_HEAT_ALLEY : 1;
        while (L->heat_frac >= LIFE_HEAT_DECAY && w->heat > 0) { L->heat_frac -= LIFE_HEAT_DECAY; w->heat--; }
    }
    if (w->heat == 0) L->heat_frac = 0;
    if (L->patrol > 0) {
        if (alley) { L->patrol = 0; life_msg(g, "PATROL LOST YOU"); }
        else { L->patrol--; L->drone_ang += 0.05f; if (L->drone_ang > 6.2831853f) L->drone_ang -= 6.2831853f; }
    }
}
