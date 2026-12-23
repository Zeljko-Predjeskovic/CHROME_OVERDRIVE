/* Run map generator (R21-R30 in docs/RUN_SPEC.md; waves and budgets B17, R57-R62). Integer only,
 * deterministic by seed. */
#include <string.h>
#include "run/runmap.h"

#define START_HALF 180
#define EXIT_HALF  230
#define DOOR_MARGIN (RUN_DOOR_HALF + 8)
#define RUN_TIER_HP_STEP 50          /* R63: 45; R75 (B20): 50, the runs lost their drones' share */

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
    case AI_SWARM:       return 2;          /* R74: takes a drone's place */
    default:             return 0;
    }
}

/* R71: drones from tier 2, one per wave, two at the top tier */
int runmap_wave_drones(int tier) { return tier < 2 ? 0 : tier >= RUN_TIER_MAX ? 2 : 1; }

int runmap_room_swarms(const Room *r) {
    int n = 0;
    for (int w = 0; w < r->nwaves; w++) n += r->wave[w].n[AI_SWARM];
    return n;
}

/* ---- B17 pacing (R57-R62) */

/* R57: the relative depth, rounded, on a scale of 0 (start) to RUN_TIER_MAX (exit) */
int runmap_tier(int depth, int exit_depth) {
    if (exit_depth <= 0 || depth <= 0) return 0;
    if (depth >= exit_depth) return RUN_TIER_MAX;
    return (RUN_TIER_MAX * depth + exit_depth / 2) / exit_depth;
}

/* R58: waves per area; a map without combat rooms (4 rooms) gives start and elite one more */
int runmap_waves_for(RoomType type, int ncombat) {
    switch (type) {
    case ROOM_START:  return ncombat == 0 ? 6 : 5;
    case ROOM_COMBAT: return 5;
    case ROOM_ELITE:  return ncombat == 0 ? 6 : 5;
    case ROOM_EXIT:   return 6;
    default:          return 0;
    }
}

/* R61: the elite's Razor comes with the last wave; R62: the exit sends one in each of its last two */
int runmap_wave_razors(RoomType type, int w, int nwaves) {
    if (type == ROOM_ELITE) return w == nwaves - 1;
    if (type == ROOM_EXIT) return w >= nwaves - 2;
    return 0;
}

/* R60: bodies in one wave (Razors included): 4 at tier 0-1, 5 at tier 2-3, 6 at tier 4; crowds are
 * what hurts most, so they grow with the depth */
/* R60: shooters in one wave: none at tier 0, then 2 per tier, never more than the free bodies */
int runmap_wave_shooters(int tier, int razors) {
    int free = runmap_wave_bodies(tier) - razors, n = tier <= 0 ? 0 : 2 * tier;
    return n < free ? n : free;
}

int runmap_wave_bodies(int tier) {
    int n = 4 + (tier < 0 ? 0 : tier) / 2;
    return n > RUN_WAVE_ENEMIES ? RUN_WAVE_ENEMIES : n;
}

/* R59: escorts 3 + 2 x tier + wave, capped by what the free bodies can carry; plus the Razors */
int runmap_wave_budget(RoomType type, int tier, int w, int nwaves) {
    if (runmap_peaceful(type) || w < 0 || w >= nwaves) return 0;
    int razors = runmap_wave_razors(type, w, nwaves);
    int escorts = 3 + 2 * tier + w;
    int cap = runmap_wave_bodies(tier) - razors + runmap_wave_shooters(tier, razors);   /* what fits */
    if (escorts > cap) escorts = cap;
    return escorts + razors * runmap_kind_cost(AI_RAZOR);
}

/* R63: deeper enemies take longer to kill: +45 % HP per tier; R75: +50 % (tier 4: x3.0); damage and poise stay */
int runmap_tier_hp_pct(int tier) {
    if (tier < 0) tier = 0;
    if (tier > RUN_TIER_MAX) tier = RUN_TIER_MAX;
    return 100 + RUN_TIER_HP_STEP * tier;
}

int runmap_room_budget(const Room *r) {
    int b = 0;
    for (int w = 0; w < r->nwaves; w++) b += runmap_wave_budget((RoomType)r->type, r->tier, w, r->nwaves) - r->wave[w].dropped;
    return b;
}

int runmap_wave_cost(const RoomWave *w) {
    int c = 0;
    for (int k = AI_STREET_PUNK; k < AI_KIND_COUNT; k++) c += w->n[k] * runmap_kind_cost((AiKind)k);
    return c;
}
int runmap_wave_count(const RoomWave *w) {
    int c = 0;
    for (int k = AI_STREET_PUNK; k < AI_KIND_COUNT; k++) c += w->n[k];
    return c;
}
int runmap_room_cost(const Room *r) {
    int c = 0;
    for (int w = 0; w < r->nwaves; w++) c += runmap_wave_cost(&r->wave[w]);
    return c;
}

const char *runmap_type_name(RoomType t) {
    static const char *const k[ROOM_TYPE_COUNT] = { "START", "COMBAT", "SHOP", "ELITE", "EXIT", "CLINIC", "WEAPONS", "BLACK MARKET" };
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

/* one wave from a point budget (R59, R60): the Razors first; then a random mix of punks and
 * shooters (gunslingers from tier 1, drones from tier 2, at most runmap_wave_shooters), never more
 * than runmap_wave_bodies bodies; runmap_wave_budget keeps every budget inside what fits */
/* room_drones: drones placed in the room so far; swarm: 1 = this room gets one swarm (R74), 2 = placed */
static void fill_wave(RoomWave *w, int budget, int tier, int razors, int *room_drones, int *swarm, uint32_t *s) {
    memset(w, 0, sizeof(*w));
    w->n[AI_RAZOR] = (uint8_t)razors;
    budget -= razors * runmap_kind_cost(AI_RAZOR);
    int bodies = runmap_wave_bodies(tier), shooters = runmap_wave_shooters(tier, razors), nr = 0;
    AiKind allowed[3];
    int na = 0;
    allowed[na++] = AI_STREET_PUNK;
    if (tier >= 1) allowed[na++] = AI_GUNSLINGER;
    if (tier >= 2) allowed[na++] = AI_DRONE;
    while (budget > 0 && runmap_wave_count(w) < bodies) {
        int slots = bodies - runmap_wave_count(w);
        AiKind k = allowed[rnd_n(s, na)];
        int room = slots - 1 + (shooters - nr < slots - 1 ? shooters - nr : slots - 1);   /* points left if a punk now */
        if (nr < shooters && budget - 1 > room) k = allowed[na - 1];   /* must spend faster to fit */
        if (nr >= shooters || runmap_kind_cost(k) > budget) k = AI_STREET_PUNK;
        /* R71-R72: a drone over its caps becomes a punk; points the wave then cannot spend are dropped */
        if (k == AI_DRONE && *swarm) {      /* R74: the swarm takes the first drone's place, then no drones */
            k = *swarm == 1 ? AI_SWARM : AI_STREET_PUNK;
            *swarm = 2;
        } else if (k == AI_DRONE && (w->n[AI_DRONE] >= runmap_wave_drones(tier) || *room_drones >= RUN_ROOM_DRONES)) {
            k = AI_STREET_PUNK;
        }
        *room_drones += k == AI_DRONE;
        nr += k != AI_STREET_PUNK;
        w->n[k]++;
        budget -= runmap_kind_cost(k);
    }
    w->dropped = (uint8_t)budget;          /* R72: only where drones were capped (0 otherwise, R59) */
}

static void build_waves(Room *r, int ncombat, uint32_t *s) {
    r->nwaves = (uint8_t)runmap_waves_for((RoomType)r->type, ncombat);
    int drones = 0, swarm = r->tier >= RUN_SWARM_TIER && r->nwaves && rnd_n(s, 100) < RUN_SWARM_PCT;
    for (int w = 0; w < r->nwaves; w++)
        fill_wave(&r->wave[w], runmap_wave_budget((RoomType)r->type, r->tier, w, r->nwaves), r->tier,
                  runmap_wave_razors((RoomType)r->type, w, r->nwaves), &drones, &swarm, s);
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
 * room behind them so the walls match the minimap; B21 (R99): three at -3/5, 0, +3/5 of the half
 * width. keep_single: a wall with one door keeps its position (the vendor pass, R96) */
static void place_doors(RunMap *m, Room *r, uint32_t *s, int keep_single) {
    for (int wall = WALL_YNEG; wall <= WALL_YPOS; wall++) {
        int idx[RUN_DOORS_MAX], n = 0;
        for (int d = 0; d < r->ndoors; d++) if (r->door[d].wall == wall) idx[n++] = d;
        for (int i = 1; i < n; i++)                         /* sort by the slot behind */
            for (int j = i; j > 0 && m->room[r->door[idx[j]].to].slot < m->room[r->door[idx[j - 1]].to].slot; j--) {
                int t = idx[j]; idx[j] = idx[j - 1]; idx[j - 1] = t;
            }
        if (n == 1 && !keep_single) {
            int span = r->hw / 3;
            r->door[idx[0]].pos = (int16_t)(rnd_n(s, 2 * span / 10 + 1) * 10 - span);
        } else if (n == 2) {
            r->door[idx[0]].pos = (int16_t)(-r->hw / 2);
            r->door[idx[1]].pos = (int16_t)(r->hw / 2);
        } else if (n == 3) {
            for (int k = 0; k < 3; k++) r->door[idx[k]].pos = (int16_t)((k - 1) * r->hw * 3 / 5);
        }
    }
}

/* R26: 0-2 pillars in combat, elite and exit rooms, point-symmetric, never in the door lanes */
static void place_pillars(Room *r, uint32_t *s) {
    r->npillars = 0;
    if (runmap_peaceful(r->type) || r->type == ROOM_START) return;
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

void runmap_generate_core(RunMap *m, uint32_t seed) {
    memset(m, 0, sizeof(*m));
    m->seed = seed;
    uint32_t s = seed ^ 0x9e3779b9u;
    rnd(&s);
    m->nrooms = RUN_ROOMS_MIN + rnd_n(&s, RUN_CORE_MAX - RUN_ROOMS_MIN + 1);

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

    int ncombat = 0, exit_depth = m->room[m->nrooms - 1].depth;
    for (int r = 0; r < m->nrooms; r++) {
        ncombat += m->room[r].type == ROOM_COMBAT;
        m->room[r].tier = (uint8_t)runmap_tier(m->room[r].depth, exit_depth);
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
        place_doors(m, R, &rs, 0);
        place_pillars(R, &rs);
        build_waves(R, ncombat, &rs);
        R->seed = rs;
    }
}

int runmap_vendor_count(const RunMap *m) {
    int n = 0;
    for (int r = 0; r < m->nrooms; r++) n += runmap_is_vendor(m->room[r].type);
    return n;
}

/* ---- B21 vendor rooms (R96-R100 in docs/RUN_SPEC.md 15) */

/* the core room of layer l at its left (side 0) or right (side 1) end, in the new numbering */
static int core_end(const RunMap *m, int l, int side) {
    int best = -1;
    for (int r = 0; r < m->nrooms; r++) {
        const Room *R = &m->room[r];
        if (R->layer != l || runmap_is_vendor(R->type)) continue;
        if (best < 0 || (side ? R->slot > m->room[best].slot : R->slot < m->room[best].slot)) best = r;
    }
    return best;
}

/* R96: the core map, then 1-2 vendor rooms of different types, each in its own middle layer at
 * the left or right end; R97: a vendor links only to the nearest core room of each neighbour layer,
 * so it is one more way through its layer, never the only one. A stream of its own: the core rooms
 * stay exactly as runmap_generate_core makes them. */
void runmap_generate(RunMap *m, uint32_t seed) {
    RunMap c;
    runmap_generate_core(&c, seed);
    uint32_t s = seed * 0x2545F491u ^ 0x5EED1E55u;
    rnd(&s);
    int L = c.nlayers - 2;
    int nv = 1 + rnd_n(&s, RUN_VENDORS_MAX);
    if (nv > L) nv = L;
    int layers[RUN_ROOMS_MAX], kinds[3] = { ROOM_CLINIC, ROOM_WEAPONS, ROOM_BLACKMARKET };
    for (int i = 0; i < L; i++) layers[i] = i + 1;
    for (int i = 0; i < nv; i++) {               /* partial shuffles: distinct layers and types */
        int j = i + rnd_n(&s, L - i), t = layers[i]; layers[i] = layers[j]; layers[j] = t;
        int k = i + rnd_n(&s, 3 - i);
        t = kinds[i]; kinds[i] = kinds[k]; kinds[k] = t;
    }
    int vtype[RUN_ROOMS_MAX] = { 0 }, vside[RUN_ROOMS_MAX] = { 0 }, vroom[RUN_ROOMS_MAX];
    for (int i = 0; i < nv; i++) { vtype[layers[i]] = kinds[i]; vside[layers[i]] = rnd_n(&s, 2); }

    memset(m, 0, sizeof(*m));
    m->seed = seed;
    m->nlayers = c.nlayers;
    int map[RUN_ROOMS_MAX], id = 0;
    for (int l = 0; l < c.nlayers; l++) {
        int slot = 0;
        vroom[l] = -1;
        m->layer_size[l] = c.layer_size[l] + (vtype[l] != 0);
        for (int pass = 0; pass < 3; pass++) {   /* vendor left, the core rooms, vendor right */
            if (pass != 1) {
                if (!vtype[l] || vside[l] != pass / 2) continue;
                Room *V = &m->room[id];
                uint32_t vs = seed * 2654435761u + (uint32_t)(64 + l) * 40503u + 29u;
                rnd(&vs);
                V->type = (uint8_t)vtype[l];
                V->layer = V->depth = (uint8_t)l;
                V->slot = (uint8_t)slot++;
                V->tier = (uint8_t)runmap_tier(l, c.nlayers - 1);
                V->hw = (int16_t)(RUN_ROOM_HALF_MIN + 10 * rnd_n(&vs, (RUN_ROOM_HALF_MAX - RUN_ROOM_HALF_MIN) / 10 + 1));
                V->hh = (int16_t)(RUN_ROOM_HALF_MIN + 10 * rnd_n(&vs, (RUN_ROOM_HALF_MAX - RUN_ROOM_HALF_MIN) / 10 + 1));
                V->seed = vs;
                vroom[l] = id++;
                continue;
            }
            for (int r = 0; r < c.nrooms; r++) {
                if (c.room[r].layer != l) continue;
                m->room[id] = c.room[r];
                m->room[id].slot = (uint8_t)slot++;
                map[r] = id++;
            }
        }
    }
    m->nrooms = id;
    for (int r = 0; r < m->nrooms; r++)
        if (!runmap_is_vendor(m->room[r].type))
            for (int d = 0; d < m->room[r].ndoors; d++) m->room[r].door[d].to = (int8_t)map[m->room[r].door[d].to];
    for (int l = 1; l <= L; l++) {
        int v = vroom[l];
        if (v < 0) continue;
        link(m, core_end(m, l - 1, vside[l]), v);
        link(m, v, core_end(m, l + 1, vside[l]));
    }
    for (int r = 0; r < m->nrooms; r++) {
        uint32_t ds = m->room[r].seed ^ 0xD00Bu;
        place_doors(m, &m->room[r], &ds, !runmap_is_vendor(m->room[r].type));
    }
}
