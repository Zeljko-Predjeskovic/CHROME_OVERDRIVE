/* Run map generator (R21-R30 in docs/RUN_SPEC.md). Integer only, deterministic by seed. */
#include <string.h>
#include "run/runmap.h"

#define START_HALF 180
#define EXIT_HALF  230
#define DOOR_MARGIN (RUN_DOOR_HALF + 8)

static uint32_t rnd(uint32_t *s) {          /* LCG, upper bits */
    *s = *s * 1664525u + 1013904223u;
    return *s >> 8;
}
static int rnd_n(uint32_t *s, int n) { return (int)(rnd(s) % (uint32_t)n); }

/* R30 */
int runmap_kind_cost(AiKind kind) {
    switch (kind) {
    case AI_STREET_PUNK: return 1;
    case AI_GUNSLINGER:  return 2;
    case AI_DRONE:       return 2;
    case AI_RAZOR:       return 5;
    default:             return 0;
    }
}

int runmap_budget(RoomType type, int depth) {
    switch (type) {
    case ROOM_START:  return 2;
    case ROOM_COMBAT: return 3 + 2 * depth;
    case ROOM_ELITE:  return 7 + 2 * depth;
    case ROOM_EXIT:   return 10 + 2 * depth;
    default:          return 0;
    }
}

int runmap_wave_cost(const RoomWave *w) {
    int c = 0;
    for (int k = AI_STREET_PUNK; k <= AI_RAZOR; k++) c += w->n[k] * runmap_kind_cost((AiKind)k);
    return c;
}
int runmap_wave_count(const RoomWave *w) {
    int c = 0;
    for (int k = AI_STREET_PUNK; k <= AI_RAZOR; k++) c += w->n[k];
    return c;
}
int runmap_room_cost(const Room *r) {
    int c = 0;
    for (int w = 0; w < r->nwaves; w++) c += runmap_wave_cost(&r->wave[w]);
    return c;
}

const char *runmap_type_name(RoomType t) {
    static const char *const k[ROOM_TYPE_COUNT] = { "START", "COMBAT", "SHOP", "ELITE", "EXIT" };
    return (unsigned)t < ROOM_TYPE_COUNT ? k[t] : "?";
}

int runmap_door_to(const Room *r, int to) {
    for (int d = 0; d < r->ndoors; d++) if (r->door[d].to == to) return d;
    return -1;
}
int runmap_connected(const RunMap *m, int a, int b) {
    if (a < 0 || a >= m->nrooms) return 0;
    return runmap_door_to(&m->room[a], b) >= 0;
}
int runmap_exit(const RunMap *m) { return m->nrooms - 1; }

/* one wave from a point budget (R30): gunslingers from depth 1, drones from depth 2; a forced
 * Razor first; the rest random, but never more than RUN_WAVE_ENEMIES bodies */
static void fill_wave(RoomWave *w, int budget, int depth, int razor, uint32_t *s) {
    memset(w, 0, sizeof(*w));
    if (razor) { w->n[AI_RAZOR] = 1; budget -= runmap_kind_cost(AI_RAZOR); }
    AiKind allowed[3];
    int na = 0;
    allowed[na++] = AI_STREET_PUNK;
    if (depth >= 1) allowed[na++] = AI_GUNSLINGER;
    if (depth >= 2) allowed[na++] = AI_DRONE;
    int maxc = na > 1 ? 2 : 1;
    while (budget > 0 && runmap_wave_count(w) < RUN_WAVE_ENEMIES) {
        int slots = RUN_WAVE_ENEMIES - runmap_wave_count(w);
        AiKind k = allowed[rnd_n(s, na)];
        if (budget > (slots - 1) * maxc) k = allowed[na - 1];        /* must spend faster to fit */
        if (runmap_kind_cost(k) > budget) k = AI_STREET_PUNK;
        w->n[k]++;
        budget -= runmap_kind_cost(k);
    }
}

static void build_waves(Room *r, uint32_t *s) {
    int b = runmap_budget((RoomType)r->type, r->depth);
    r->nwaves = 0;
    switch (r->type) {
    case ROOM_SHOP: break;
    case ROOM_START:
    case ROOM_ELITE:
        fill_wave(&r->wave[0], b, r->depth, r->type == ROOM_ELITE, s);
        r->nwaves = 1;
        break;
    case ROOM_EXIT:                      /* R29: two waves, the Razor (boss stand-in) in the second */
        fill_wave(&r->wave[0], b / 2, r->depth, 0, s);
        fill_wave(&r->wave[1], b - b / 2, r->depth, 1, s);
        r->nwaves = 2;
        break;
    default:                             /* R28: from depth 2 a combat room has two waves */
        if (r->depth >= 2) {
            fill_wave(&r->wave[0], b / 2, r->depth, 0, s);
            fill_wave(&r->wave[1], b - b / 2, r->depth, 0, s);
            r->nwaves = 2;
        } else {
            fill_wave(&r->wave[0], b, r->depth, 0, s);
            r->nwaves = 1;
        }
    }
}

static void add_door(Room *r, RoomWall wall, int to) {
    if (r->ndoors >= RUN_DOORS_MAX) return;
    r->door[r->ndoors].wall = (uint8_t)wall;
    r->door[r->ndoors].to = (int8_t)to;
    r->door[r->ndoors].pos = 0;
    r->ndoors++;
}
static void link(RunMap *m, int a, int b) {     /* a is one layer above b */
    add_door(&m->room[a], WALL_YNEG, b);
    add_door(&m->room[b], WALL_YPOS, a);
}

/* R27: one door on a wall sits near the middle; two split the wall, ordered by the slot of the
 * room behind them so the walls match the minimap */
static void place_doors(RunMap *m, Room *r, uint32_t *s) {
    for (int wall = WALL_YNEG; wall <= WALL_YPOS; wall++) {
        int idx[RUN_DOORS_MAX], n = 0;
        for (int d = 0; d < r->ndoors; d++) if (r->door[d].wall == wall) idx[n++] = d;
        for (int i = 1; i < n; i++)                         /* sort by the slot behind */
            for (int j = i; j > 0 && m->room[r->door[idx[j]].to].slot < m->room[r->door[idx[j - 1]].to].slot; j--) {
                int t = idx[j]; idx[j] = idx[j - 1]; idx[j - 1] = t;
            }
        if (n == 1) {
            int span = r->hw / 3;
            r->door[idx[0]].pos = (int16_t)(rnd_n(s, 2 * span / 10 + 1) * 10 - span);
        } else if (n == 2) {
            r->door[idx[0]].pos = (int16_t)(-r->hw / 2);
            r->door[idx[1]].pos = (int16_t)(r->hw / 2);
        }
    }
}

/* R26: 0-2 pillars in combat, elite and exit rooms, point-symmetric, never in the door lanes */
static void place_pillars(Room *r, uint32_t *s) {
    r->npillars = 0;
    if (r->type == ROOM_SHOP || r->type == ROOM_START) return;
    int n = rnd_n(s, RUN_PILLARS_MAX + 1);
    int xmax = r->hw - RUN_PILLAR_HALF - 20, ymax = r->hh - RUN_ENTRY_IN_GEN - RUN_PILLAR_HALF - 20;
    int x = r->hw * 35 / 100 + rnd_n(s, r->hw * 20 / 100 + 1);
    int y = rnd_n(s, ymax + 1);
    if (x > xmax) x = xmax;
    for (int k = 0; k < n; k++) {
        r->pillar[k].x = (int16_t)(k ? -x : x);
        r->pillar[k].y = (int16_t)(k ? -y : y);
    }
    r->npillars = (uint8_t)n;
}

void runmap_generate(RunMap *m, uint32_t seed) {
    memset(m, 0, sizeof(*m));
    m->seed = seed;
    uint32_t s = seed ^ 0x9e3779b9u;
    rnd(&s);
    m->nrooms = RUN_ROOMS_MIN + rnd_n(&s, RUN_ROOMS_MAX - RUN_ROOMS_MIN + 1);

    /* R22: layers of the middle rooms; one of them always holds two rooms */
    int mid = m->nrooms - 2, L = 0;
    int sizes[RUN_ROOMS_MAX];
    if (mid == 2) { sizes[L++] = 2; }
    else if (mid == 3) { int f = rnd_n(&s, 2); sizes[L++] = f ? 2 : 1; sizes[L++] = f ? 1 : 2; }
    else { if (rnd_n(&s, 2)) { sizes[L++] = 2; sizes[L++] = 2; } else { sizes[L++] = 1; sizes[L++] = 2; sizes[L++] = 1; } }
    m->nlayers = L + 2;
    m->layer_size[0] = 1;
    for (int i = 0; i < L; i++) m->layer_size[i + 1] = sizes[i];
    m->layer_size[L + 1] = 1;

    int first[RUN_ROOMS_MAX], id = 0;               /* first room of each layer */
    for (int l = 0; l < m->nlayers; l++) {
        first[l] = id;
        for (int k = 0; k < m->layer_size[l]; k++, id++) {
            Room *r = &m->room[id];
            r->layer = (uint8_t)l; r->slot = (uint8_t)k; r->depth = (uint8_t)l;
            r->type = l == 0 ? ROOM_START : l == m->nlayers - 1 ? ROOM_EXIT : ROOM_COMBAT;
        }
    }
    /* R23: one shop and one elite room among the middle rooms; the elite prefers the deeper half */
    int shop = 1 + rnd_n(&s, mid);
    m->room[shop].type = ROOM_SHOP;
    int elite = -1;
    for (int tries = 0; tries < 16 && elite < 0; tries++) {
        int c = 1 + rnd_n(&s, mid);
        if (c != shop && (m->room[c].depth * 2 >= L + 1 || tries >= 8)) elite = c;
    }
    if (elite < 0) elite = shop == 1 ? 2 : 1;
    m->room[elite].type = ROOM_ELITE;

    /* R22: links between neighbouring layers; 2 -> 2 is straight plus one cross link half the time */
    for (int l = 0; l + 1 < m->nlayers; l++) {
        int a = m->layer_size[l], b = m->layer_size[l + 1];
        if (a == 2 && b == 2) {
            link(m, first[l], first[l + 1]);
            link(m, first[l] + 1, first[l + 1] + 1);
            if (rnd_n(&s, 2)) {
                int from = rnd_n(&s, 2);
                link(m, first[l] + from, first[l + 1] + 1 - from);
            }
        } else {
            for (int i = 0; i < a; i++)
                for (int j = 0; j < b; j++) link(m, first[l] + i, first[l + 1] + j);
        }
    }

    for (int r = 0; r < m->nrooms; r++) {
        Room *R = &m->room[r];
        uint32_t rs = seed * 2654435761u + (uint32_t)r * 40503u + 17u;
        rnd(&rs);
        /* R25: rectangular arenas, 150-230 E half size in steps of 10 */
        if (R->type == ROOM_START) R->hw = R->hh = START_HALF;
        else if (R->type == ROOM_EXIT) R->hw = R->hh = EXIT_HALF;
        else {
            R->hw = (int16_t)(RUN_ROOM_HALF_MIN + 10 * rnd_n(&rs, (RUN_ROOM_HALF_MAX - RUN_ROOM_HALF_MIN) / 10 + 1));
            R->hh = (int16_t)(RUN_ROOM_HALF_MIN + 10 * rnd_n(&rs, (RUN_ROOM_HALF_MAX - RUN_ROOM_HALF_MIN) / 10 + 1));
        }
        place_doors(m, R, &rs);
        place_pillars(R, &rs);
        build_waves(R, &rs);
        R->seed = rs;
    }
}
