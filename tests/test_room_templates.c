/* Hand-made run room templates (docs/EDITOR_SPEC.md D8-D10, D21-D31): data/maps/rooms/<name>.json ->
 * src/gen/rooms_gen.c -> runmap_generate. Every generated template passes the D10 checks in C too
 * (the same rules as tools/mapgen/rooms.py), templates are picked for every room type, the same
 * seed gives the same map, without templates the map is byte for byte the old generator's, props
 * replace the street dressing, spawn points place the waves, and the bot still finishes runs. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "test.h"
#include "run/runmap.h"
#include "gen/rooms_gen.h"
#include "game/game.h"
#include "game/bot.h"
#include "game/decor.h"

#define TSEEDS 2000
static uint32_t tseed(uint32_t s) { return s * 2654435761u + 11u; }

/* ------------------------------------------------------------------ the D10 checks in C */

static int iabs(int v) { return v < 0 ? -v : v; }
static int types_peaceful(unsigned types) {
    return (types & ((1u << ROOM_SHOP) | (1u << ROOM_CLINIC) | (1u << ROOM_WEAPONS) | (1u << ROOM_BLACKMARKET))) != 0;
}

/* entry spots: the run start (0, hh - RUN_ENTRY_IN) and the spot inside every allowed door */
static int tpl_entries(const RoomTemplate *t, int ex[], int ey[]) {
    int n = 0, in = t->hh - RUN_ENTRY_IN_GEN;
    ex[n] = 0; ey[n++] = in;
    for (int w = 0; w < 2; w++)
        for (int k = 0; k < t->ndoors[w]; k++) { ex[n] = t->door[w][k]; ey[n++] = w == WALL_YNEG ? -in : in; }
    return n;
}

static int grid_blocked(const RoomTemplate *t, int x, int y) {
    if (iabs(x) > t->hw - RUN_TPL_BODY || iabs(y) > t->hh - RUN_TPL_BODY) return 1;
    for (int p = 0; p < t->npillars; p++)
        if (iabs(x - t->pillar[p].x) < RUN_PILLAR_HALF + RUN_TPL_BODY && iabs(y - t->pillar[p].y) < RUN_PILLAR_HALF + RUN_TPL_BODY) return 1;
    return 0;
}
static int snap(int v) { return (int)lround((double)v / RUN_TPL_GRID) * RUN_TPL_GRID; }

#define GMAX 64
/* errors of one template (0 = valid); the geometry rules of D10 and D21-D26 */
static int tpl_errors(const RoomTemplate *t) {
    int bad = 0, P = RUN_PILLAR_HALF, B = RUN_TPL_BODY, D = RUN_DOOR_HALF;
    if (!t->name || !t->name[0] || !t->types || t->types >= (1u << ROOM_TYPE_COUNT)) bad++;
    if (t->tier_min > t->tier_max || t->tier_max > RUN_TIER_MAX || t->weight == 0) bad++;
    if (t->hw < RUN_ROOM_HALF_MIN || t->hw > RUN_ROOM_HALF_MAX || t->hw % 8) bad++;
    if (t->hh < RUN_ROOM_HALF_MIN || t->hh > RUN_ROOM_HALF_MAX || t->hh % 8) bad++;
    if (t->npillars > RUN_PILLARS_MAX || t->nprops > RUN_TPL_PROPS_MAX || t->nspawns > RUN_TPL_SPAWNS_MAX) return bad + 1;
    if (t->ndoors[0] > RUN_TPL_DOORS_MAX || t->ndoors[1] > RUN_TPL_DOORS_MAX) return bad + 1;
    if (types_peaceful(t->types) && t->npillars) bad++;                        /* D23 */
    for (int w = 0; w < 2; w++) {
        for (int k = 0; k < t->ndoors[w]; k++) {
            if (iabs(t->door[w][k]) > t->hw - 3 * D) bad++;                     /* door width to the corner */
            if (k && t->door[w][k] - t->door[w][k - 1] < 2 * D + 16) bad++;     /* D24: ascending, apart */
        }
    }
    /* D21: the types need their walls */
    if ((t->types & (1u << ROOM_START)) && !t->ndoors[WALL_YNEG]) bad++;
    if ((t->types & (1u << ROOM_EXIT)) && !t->ndoors[WALL_YPOS]) bad++;
    if ((t->types & ~((1u << ROOM_START) | (1u << ROOM_EXIT))) && (!t->ndoors[0] || !t->ndoors[1])) bad++;
    int ex[1 + 2 * RUN_TPL_DOORS_MAX], ey[1 + 2 * RUN_TPL_DOORS_MAX], ne = tpl_entries(t, ex, ey);
    for (int p = 0; p < t->npillars; p++) {
        int x = t->pillar[p].x, y = t->pillar[p].y;
        if (iabs(x) + P > t->hw || iabs(y) + P > t->hh) bad++;                  /* inside */
        for (int q = p + 1; q < t->npillars; q++)
            if (iabs(x - t->pillar[q].x) < 2 * P && iabs(y - t->pillar[q].y) < 2 * P) bad++;   /* overlap */
        for (int e = 0; e < ne; e++)
            if (iabs(x - ex[e]) < P + B && iabs(y - ey[e]) < P + B) bad++;      /* on an entry spot */
        for (int w = 0; w < 2; w++)                                             /* in a door lane */
            for (int k = 0; k < t->ndoors[w]; k++)
                if (iabs(x - t->door[w][k]) < D + B + P &&
                    (w == WALL_YNEG ? y - P < -t->hh + RUN_TPL_LANE : y + P > t->hh - RUN_TPL_LANE)) bad++;
        if (t->types & (1u << ROOM_EXIT)) {                                     /* D25: the boss spot */
            int sy = 35 * t->hh / 100;
            if (iabs(x) < P + RUN_TPL_BOSS_CLEAR && (iabs(y - sy) < P + RUN_TPL_BOSS_CLEAR || iabs(y + sy) < P + RUN_TPL_BOSS_CLEAR)) bad++;
        }
    }
    /* reachability: flood fill on the 8 E grid with a 12 E body from the run start entry */
    static uint8_t seen[GMAX][GMAX];
    int gx = t->hw / RUN_TPL_GRID, gy = t->hh / RUN_TPL_GRID;     /* cells -gx..gx */
    if (2 * gx + 1 > GMAX || 2 * gy + 1 > GMAX) return bad + 1;
    memset(seen, 0, sizeof(seen));
    static int qx[GMAX * GMAX], qy[GMAX * GMAX];
    int head = 0, tail = 0, sx = 0, sy = ey[0] / RUN_TPL_GRID;
    if (!grid_blocked(t, 0, ey[0])) { seen[sy + gy][sx + gx] = 1; qx[tail] = sx; qy[tail++] = sy; }
    while (head < tail) {
        int x = qx[head], y = qy[head++];
        static const int d4[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
        for (int k = 0; k < 4; k++) {
            int nx = x + d4[k][0], ny = y + d4[k][1];
            if (nx < -gx || nx > gx || ny < -gy || ny > gy || seen[ny + gy][nx + gx]) continue;
            if (grid_blocked(t, nx * RUN_TPL_GRID, ny * RUN_TPL_GRID)) continue;
            seen[ny + gy][nx + gx] = 1; qx[tail] = nx; qy[tail++] = ny;
        }
    }
    for (int y = -gy; y <= gy; y++)
        for (int x = -gx; x <= gx; x++)
            if (!grid_blocked(t, x * RUN_TPL_GRID, y * RUN_TPL_GRID) && !seen[y + gy][x + gx]) bad++;
    for (int e = 0; e < ne; e++) {
        int x = snap(ex[e]) / RUN_TPL_GRID, y = snap(ey[e]) / RUN_TPL_GRID;
        if (iabs(x) > gx || iabs(y) > gy || !seen[y + gy][x + gx]) bad++;
    }
    /* D26: spawn points inside, free, reachable, away from the entries */
    for (int s = 0; s < t->nspawns; s++) {
        int x = t->spawn[s].x, y = t->spawn[s].y;
        if (grid_blocked(t, x, y)) { bad++; continue; }
        int cx = snap(x) / RUN_TPL_GRID, cy = snap(y) / RUN_TPL_GRID;
        if (iabs(cx) > gx || iabs(cy) > gy || !seen[cy + gy][cx + gx]) bad++;
        for (int e = 0; e < ne; e++)
            if ((x - ex[e]) * (x - ex[e]) + (y - ey[e]) * (y - ey[e]) < RUN_TPL_SPAWN_GAP * RUN_TPL_SPAWN_GAP) bad++;
    }
    /* D27: props have a sprite and stand near the room */
    for (int k = 0; k < t->nprops; k++) {
        const RoomTplProp *p = &t->prop[k];
        if (!p->sprite || !p->sprite[0] || p->h < 0) bad++;
        if (iabs(p->x) > t->hw + RUN_TPL_PROP_OUT || iabs(p->y) > t->hh + RUN_TPL_PROP_OUT) bad++;
    }
    return bad;
}

/* a valid template to start the hand-made tables of these tests from */
static RoomTemplate base_tpl(unsigned types) {
    RoomTemplate t;
    memset(&t, 0, sizeof(t));
    t.name = "test_room"; t.types = (uint16_t)types; t.tier_min = 0; t.tier_max = RUN_TIER_MAX; t.weight = 1;
    t.hw = 192; t.hh = 176;
    t.ndoors[0] = t.ndoors[1] = 3;
    for (int w = 0; w < 2; w++) { t.door[w][0] = -112; t.door[w][1] = 0; t.door[w][2] = 112; }
    if (!types_peaceful(types)) {
        t.npillars = 2;
        t.pillar[0].x = -64; t.pillar[1].x = 64;
    }
    t.nprops = 1; t.prop[0].sprite = "prop_crate_a"; t.prop[0].x = -220; t.prop[0].y = 0;
    return t;
}

TEST(room_tpl_checks_catch_each_broken_rule) {
    RoomTemplate t = base_tpl(1u << ROOM_COMBAT);
    EXPECT_EQ(tpl_errors(&t), 0);
    RoomTemplate b;
    b = t; b.hw = 144; EXPECT(tpl_errors(&b) > 0);                          /* size */
    b = t; b.hh = 180; EXPECT(tpl_errors(&b) > 0);                          /* not a multiple of 8 */
    b = t; b.pillar[0].x = -184; EXPECT(tpl_errors(&b) > 0);                /* outside */
    b = t; b.pillar[0].x = 40; EXPECT(tpl_errors(&b) > 0);                  /* overlap */
    b = t; b.pillar[0].x = 0; b.pillar[0].y = 136; EXPECT(tpl_errors(&b) > 0);   /* entry spot */
    b = t; b.pillar[0].x = -112; b.pillar[0].y = -96; EXPECT(tpl_errors(&b) > 0); /* door lane */
    b = t; b.door[0][2] = 136; EXPECT(tpl_errors(&b) > 0);                  /* door at the corner */
    b = t; b.door[0][1] = -80; EXPECT(tpl_errors(&b) > 0);                  /* doors too close */
    b = t; b.npillars = 8;                                                  /* a closed ring */
    {
        static const int8_t k[8][2] = { { -1, -1 }, { 0, -1 }, { 1, -1 }, { -1, 0 }, { 1, 0 }, { -1, 1 }, { 0, 1 }, { 1, 1 } };
        for (int i = 0; i < 8; i++) { b.pillar[i].x = (int16_t)(32 * k[i][0]); b.pillar[i].y = (int16_t)(32 * k[i][1]); }
        EXPECT(tpl_errors(&b) > 0);
    }
    b = base_tpl(1u << ROOM_SHOP); EXPECT_EQ(tpl_errors(&b), 0);
    b.npillars = 1; b.pillar[0].x = 100; EXPECT(tpl_errors(&b) > 0);       /* pillars in a peaceful room */
    b = base_tpl(1u << ROOM_EXIT); b.pillar[0].x = 0; b.pillar[0].y = -61; b.npillars = 1;
    EXPECT(tpl_errors(&b) > 0);                                             /* the boss spot */
    b = t; b.nspawns = 1; b.spawn[0].x = 0; b.spawn[0].y = -100; EXPECT(tpl_errors(&b) > 0);   /* spawn at an entry */
    b = t; b.nspawns = 1; b.spawn[0].x = 64; b.spawn[0].y = 0; EXPECT(tpl_errors(&b) > 0);     /* spawn in a pillar */
    b = t; b.ndoors[1] = 0; EXPECT(tpl_errors(&b) > 0);                     /* a combat room needs a back door */
}

TEST(room_tpl_generated_templates_pass_the_checks_and_cover_every_type) {
    EXPECT(g_room_template_count >= 10);
    EXPECT_EQ(g_room_template_count, ROOMS_GEN_COUNT);
    EXPECT(g_room_template_count < RUN_TPL_NONE);
    unsigned all = 0;
    for (int i = 0; i < g_room_template_count; i++) {
        const RoomTemplate *t = &g_room_templates[i];
        int e = tpl_errors(t);
        if (e) printf("  template %s: %d errors\n", t->name, e);
        EXPECT_EQ(e, 0);
        all |= t->types;
        if (i) EXPECT(strcmp(g_room_templates[i - 1].name, t->name) < 0);   /* sorted, unique */
    }
    EXPECT_EQ(all, (1u << ROOM_TYPE_COUNT) - 1);
    EXPECT_EQ(runmap_template_count(), g_room_template_count);           /* the default table */
    EXPECT(runmap_template(0) == &g_room_templates[0]);
    EXPECT(runmap_template(RUN_TPL_NONE) == NULL);
}

TEST(room_tpl_fits_by_type_tier_and_doors) {
    RoomTemplate t = base_tpl((1u << ROOM_COMBAT) | (1u << ROOM_ELITE));
    t.tier_min = 1; t.tier_max = 2; t.ndoors[1] = 2;
    int need[2] = { 3, 2 };
    EXPECT(runmap_template_fits(&t, ROOM_COMBAT, 1, need));
    EXPECT(runmap_template_fits(&t, ROOM_ELITE, 2, need));
    EXPECT(!runmap_template_fits(&t, ROOM_SHOP, 1, need));
    EXPECT(!runmap_template_fits(&t, ROOM_COMBAT, 0, need));
    EXPECT(!runmap_template_fits(&t, ROOM_COMBAT, 3, need));
    need[1] = 3;
    EXPECT(!runmap_template_fits(&t, ROOM_COMBAT, 1, need));
    t.weight = 0; need[1] = 1;
    EXPECT(!runmap_template_fits(&t, ROOM_COMBAT, 1, need));
}

/* a templated room has the template's size and pillars and its doors on allowed spots */
static int room_follows_template(const RunMap *m, int r) {
    const Room *R = &m->room[r];
    const RoomTemplate *t = runmap_template(R->tpl);
    if (!t) return 0;
    int bad = 0;
    if (!(t->types & (1u << R->type)) || R->tier < t->tier_min || R->tier > t->tier_max) bad++;
    if (R->hw != t->hw || R->hh != t->hh || R->npillars != t->npillars) bad++;
    for (int p = 0; p < R->npillars && p < t->npillars; p++)
        if (R->pillar[p].x != t->pillar[p].x || R->pillar[p].y != t->pillar[p].y) bad++;
    for (int d = 0; d < R->ndoors; d++) {
        int w = R->door[d].wall, ok = 0;
        for (int k = 0; k < t->ndoors[w]; k++) ok |= t->door[w][k] == R->door[d].pos;
        bad += !ok;
        for (int e = d + 1; e < R->ndoors; e++)
            if (R->door[e].wall == w && R->door[e].pos == R->door[d].pos) bad++;
    }
    return bad;
}

TEST(room_tpl_templates_are_picked_for_every_type_and_shape_the_room) {
    RunMap m;
    int picked[ROOM_TYPE_COUNT] = { 0 }, rooms[ROOM_TYPE_COUNT] = { 0 }, bad = 0, per_tpl[256] = { 0 };
    for (uint32_t s = 0; s < TSEEDS; s++) {
        runmap_generate(&m, tseed(s));
        for (int r = 0; r < m.nrooms; r++) {
            const Room *R = &m.room[r];
            rooms[R->type]++;
            if (R->tpl == RUN_TPL_NONE) continue;
            if (R->tpl >= runmap_template_count()) { bad++; continue; }
            picked[R->type]++;
            per_tpl[R->tpl]++;
            bad += room_follows_template(&m, r);
        }
    }
    EXPECT_EQ(bad, 0);
    int total = 0, all = 0;
    for (int t = 0; t < ROOM_TYPE_COUNT; t++) {
        if (!picked[t]) printf("  no template picked for %s\n", runmap_type_name((RoomType)t));
        EXPECT(picked[t] > 0);
        total += picked[t]; all += rooms[t];
    }
    printf("  templates: %d of %d rooms (%d %%, ROOM_TPL_PCT %d)\n", total, all, 100 * total / (all ? all : 1), ROOM_TPL_PCT);
    EXPECT(total * 100 >= all * ROOM_TPL_PCT / 3);              /* most rooms find one that fits */
    EXPECT(total * 100 <= all * ROOM_TPL_PCT + all);
    for (int i = 0; i < runmap_template_count(); i++) {         /* every template turns up */
        if (!per_tpl[i]) printf("  template %s never picked\n", runmap_template(i)->name);
        EXPECT(per_tpl[i] > 0);
    }
}

TEST(room_tpl_same_seed_gives_the_same_map) {
    static RunMap a, b;
    int bad = 0, some = 0;
    for (uint32_t s = 0; s < 500; s++) {
        runmap_generate(&a, tseed(s) ^ 0x55u);
        runmap_generate(&b, tseed(s) ^ 0x55u);
        bad += memcmp(&a, &b, sizeof(a)) != 0;
        for (int r = 0; r < a.nrooms; r++) some += a.room[r].tpl != RUN_TPL_NONE;
    }
    EXPECT_EQ(bad, 0);
    EXPECT(some > 0);
}

/* ------------------------------------------------------------------ the old generator, verbatim
 * (src/run/runmap.c before the templates, RUN_PILLARS_MAX = 2), for the byte-for-byte check */

static uint32_t ref_rnd(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static int ref_rnd_n(uint32_t *s, int n) { return (int)(ref_rnd(s) % (uint32_t)n); }

static void ref_fill_wave(RoomWave *w, int budget, int tier, int razors, int *room_drones, int *swarm, uint32_t *s) {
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
        AiKind k = allowed[ref_rnd_n(s, na)];
        int room = slots - 1 + (shooters - nr < slots - 1 ? shooters - nr : slots - 1);
        if (nr < shooters && budget - 1 > room) k = allowed[na - 1];
        if (nr >= shooters || runmap_kind_cost(k) > budget) k = AI_STREET_PUNK;
        if (k == AI_DRONE && *swarm) {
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
    w->dropped = (uint8_t)budget;
}
static void ref_build_waves(Room *r, int ncombat, uint32_t *s) {
    r->nwaves = (uint8_t)runmap_waves_for((RoomType)r->type, ncombat);
    int drones = 0, swarm = r->tier >= RUN_SWARM_TIER && r->nwaves && ref_rnd_n(s, 100) < RUN_SWARM_PCT;
    for (int w = 0; w < r->nwaves; w++)
        ref_fill_wave(&r->wave[w], runmap_wave_budget((RoomType)r->type, r->tier, w, r->nwaves), r->tier,
                      runmap_wave_razors((RoomType)r->type, w, r->nwaves), &drones, &swarm, s);
    /* R101 (B24): from tier 2 the Enforcer takes the elite Razor's place, after the draws */
    for (int w = 0; w < r->nwaves; w++)
        if (runmap_wave_enforcers((RoomType)r->type, r->tier, w, r->nwaves) && r->wave[w].n[AI_RAZOR]) {
            r->wave[w].n[AI_RAZOR]--;
            r->wave[w].n[AI_ENFORCER]++;
        }
}
static void ref_add_door(Room *r, RoomWall wall, int to) {
    if (r->ndoors >= RUN_DOORS_MAX) return;
    r->door[r->ndoors].wall = (uint8_t)wall;
    r->door[r->ndoors].to = (int8_t)to;
    r->door[r->ndoors].pos = 0;
    r->ndoors++;
}
static void ref_link(RunMap *m, int a, int b) { ref_add_door(&m->room[a], WALL_YNEG, b); ref_add_door(&m->room[b], WALL_YPOS, a); }
static void ref_place_doors(RunMap *m, Room *r, uint32_t *s, int keep_single) {
    for (int wall = WALL_YNEG; wall <= WALL_YPOS; wall++) {
        int idx[RUN_DOORS_MAX], n = 0;
        for (int d = 0; d < r->ndoors; d++) if (r->door[d].wall == wall) idx[n++] = d;
        for (int i = 1; i < n; i++)
            for (int j = i; j > 0 && m->room[r->door[idx[j]].to].slot < m->room[r->door[idx[j - 1]].to].slot; j--) {
                int t = idx[j]; idx[j] = idx[j - 1]; idx[j - 1] = t;
            }
        if (n == 1 && !keep_single) {
            int span = r->hw / 3;
            r->door[idx[0]].pos = (int16_t)(ref_rnd_n(s, 2 * span / 10 + 1) * 10 - span);
        } else if (n == 2) {
            r->door[idx[0]].pos = (int16_t)(-r->hw / 2);
            r->door[idx[1]].pos = (int16_t)(r->hw / 2);
        } else if (n == 3) {
            for (int k = 0; k < 3; k++) r->door[idx[k]].pos = (int16_t)((k - 1) * r->hw * 3 / 5);
        }
    }
}
static void ref_place_pillars(Room *r, uint32_t *s) {
    r->npillars = 0;
    if (runmap_peaceful(r->type) || r->type == ROOM_START) return;
    int n = ref_rnd_n(s, 2 + 1);
    int xmax = r->hw - RUN_PILLAR_HALF - 20, ymax = r->hh - RUN_ENTRY_IN_GEN - RUN_PILLAR_HALF - 20;
    int x = r->hw * 35 / 100 + ref_rnd_n(s, r->hw * 20 / 100 + 1);
    int y = ref_rnd_n(s, ymax + 1);
    if (x > xmax) x = xmax;
    for (int k = 0; k < n; k++) {
        r->pillar[k].x = (int16_t)(k ? -x : x);
        r->pillar[k].y = (int16_t)(k ? -y : y);
    }
    r->npillars = (uint8_t)n;
}
static void ref_generate_core(RunMap *m, uint32_t seed) {
    memset(m, 0, sizeof(*m));
    m->seed = seed;
    uint32_t s = seed ^ 0x9e3779b9u;
    ref_rnd(&s);
    m->nrooms = RUN_ROOMS_MIN + ref_rnd_n(&s, RUN_CORE_MAX - RUN_ROOMS_MIN + 1);
    int mid = m->nrooms - 2, L = 0;
    int sizes[RUN_ROOMS_MAX];
    if (mid == 2) { sizes[L++] = 2; }
    else if (mid == 3) { int f = ref_rnd_n(&s, 2); sizes[L++] = f ? 2 : 1; sizes[L++] = f ? 1 : 2; }
    else { if (ref_rnd_n(&s, 2)) { sizes[L++] = 2; sizes[L++] = 2; } else { sizes[L++] = 1; sizes[L++] = 2; sizes[L++] = 1; } }
    m->nlayers = L + 2;
    m->layer_size[0] = 1;
    for (int i = 0; i < L; i++) m->layer_size[i + 1] = sizes[i];
    m->layer_size[L + 1] = 1;
    int first[RUN_ROOMS_MAX], id = 0;
    for (int l = 0; l < m->nlayers; l++) {
        first[l] = id;
        for (int k = 0; k < m->layer_size[l]; k++, id++) {
            Room *r = &m->room[id];
            r->layer = (uint8_t)l; r->slot = (uint8_t)k; r->depth = (uint8_t)l;
            r->type = l == 0 ? ROOM_START : l == m->nlayers - 1 ? ROOM_EXIT : ROOM_COMBAT;
        }
    }
    int shop = 1 + ref_rnd_n(&s, mid);
    m->room[shop].type = ROOM_SHOP;
    int elite = -1;
    for (int tries = 0; tries < 16 && elite < 0; tries++) {
        int c = 1 + ref_rnd_n(&s, mid);
        if (c != shop && (m->room[c].depth * 2 >= L + 1 || tries >= 8)) elite = c;
    }
    if (elite < 0) elite = shop == 1 ? 2 : 1;
    m->room[elite].type = ROOM_ELITE;
    for (int l = 0; l + 1 < m->nlayers; l++) {
        int a = m->layer_size[l], b = m->layer_size[l + 1];
        if (a == 2 && b == 2) {
            ref_link(m, first[l], first[l + 1]);
            ref_link(m, first[l] + 1, first[l + 1] + 1);
            if (ref_rnd_n(&s, 2)) {
                int from = ref_rnd_n(&s, 2);
                ref_link(m, first[l] + from, first[l + 1] + 1 - from);
            }
        } else {
            for (int i = 0; i < a; i++)
                for (int j = 0; j < b; j++) ref_link(m, first[l] + i, first[l + 1] + j);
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
        ref_rnd(&rs);
        if (R->type == ROOM_START) R->hw = R->hh = 180;
        else if (R->type == ROOM_EXIT) R->hw = R->hh = 230;
        else {
            R->hw = (int16_t)(RUN_ROOM_HALF_MIN + 10 * ref_rnd_n(&rs, (RUN_ROOM_HALF_MAX - RUN_ROOM_HALF_MIN) / 10 + 1));
            R->hh = (int16_t)(RUN_ROOM_HALF_MIN + 10 * ref_rnd_n(&rs, (RUN_ROOM_HALF_MAX - RUN_ROOM_HALF_MIN) / 10 + 1));
        }
        ref_place_doors(m, R, &rs, 0);
        ref_place_pillars(R, &rs);
        ref_build_waves(R, ncombat, &rs);
        R->seed = rs;
    }
}
static int ref_core_end(const RunMap *m, int l, int side) {
    int best = -1;
    for (int r = 0; r < m->nrooms; r++) {
        const Room *R = &m->room[r];
        if (R->layer != l || runmap_is_vendor(R->type)) continue;
        if (best < 0 || (side ? R->slot > m->room[best].slot : R->slot < m->room[best].slot)) best = r;
    }
    return best;
}
static void ref_generate(RunMap *m, uint32_t seed) {
    static RunMap c;
    ref_generate_core(&c, seed);
    uint32_t s = seed * 0x2545F491u ^ 0x5EED1E55u;
    ref_rnd(&s);
    int L = c.nlayers - 2;
    int nv = 1 + ref_rnd_n(&s, RUN_VENDORS_MAX);
    if (nv > L) nv = L;
    int layers[RUN_ROOMS_MAX], kinds[3] = { ROOM_CLINIC, ROOM_WEAPONS, ROOM_BLACKMARKET };
    for (int i = 0; i < L; i++) layers[i] = i + 1;
    for (int i = 0; i < nv; i++) {
        int j = i + ref_rnd_n(&s, L - i), t = layers[i]; layers[i] = layers[j]; layers[j] = t;
        int k = i + ref_rnd_n(&s, 3 - i);
        t = kinds[i]; kinds[i] = kinds[k]; kinds[k] = t;
    }
    int vtype[RUN_ROOMS_MAX] = { 0 }, vside[RUN_ROOMS_MAX] = { 0 }, vroom[RUN_ROOMS_MAX];
    for (int i = 0; i < nv; i++) { vtype[layers[i]] = kinds[i]; vside[layers[i]] = ref_rnd_n(&s, 2); }
    memset(m, 0, sizeof(*m));
    m->seed = seed;
    m->nlayers = c.nlayers;
    int map[RUN_ROOMS_MAX], id = 0;
    for (int l = 0; l < c.nlayers; l++) {
        int slot = 0;
        vroom[l] = -1;
        m->layer_size[l] = c.layer_size[l] + (vtype[l] != 0);
        for (int pass = 0; pass < 3; pass++) {
            if (pass != 1) {
                if (!vtype[l] || vside[l] != pass / 2) continue;
                Room *V = &m->room[id];
                uint32_t vs = seed * 2654435761u + (uint32_t)(64 + l) * 40503u + 29u;
                ref_rnd(&vs);
                V->type = (uint8_t)vtype[l];
                V->layer = V->depth = (uint8_t)l;
                V->slot = (uint8_t)slot++;
                V->tier = (uint8_t)runmap_tier(l, c.nlayers - 1);
                V->hw = (int16_t)(RUN_ROOM_HALF_MIN + 10 * ref_rnd_n(&vs, (RUN_ROOM_HALF_MAX - RUN_ROOM_HALF_MIN) / 10 + 1));
                V->hh = (int16_t)(RUN_ROOM_HALF_MIN + 10 * ref_rnd_n(&vs, (RUN_ROOM_HALF_MAX - RUN_ROOM_HALF_MIN) / 10 + 1));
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
        ref_link(m, ref_core_end(m, l - 1, vside[l]), v);
        ref_link(m, v, ref_core_end(m, l + 1, vside[l]));
    }
    for (int r = 0; r < m->nrooms; r++) {
        uint32_t ds = m->room[r].seed ^ 0xD00Bu;
        ref_place_doors(m, &m->room[r], &ds, !runmap_is_vendor(m->room[r].type));
    }
}

TEST(room_tpl_without_templates_the_map_is_byte_for_byte_the_old_one) {
    static RunMap a, b;
    int bad = 0, bad_core = 0;
    runmap_set_templates(NULL, 0);                 /* an empty table: count 0 */
    static const RoomTemplate none[1];
    runmap_set_templates(none, 0);
    EXPECT_EQ(runmap_template_count(), 0);
    for (uint32_t s = 0; s < 3000; s++) {
        uint32_t seed = s < 64 ? s : tseed(s);
        runmap_generate(&a, seed);
        ref_generate(&b, seed);
        for (int r = 0; r < RUN_ROOMS_MAX; r++) b.room[r].tpl = r < b.nrooms ? RUN_TPL_NONE : 0;
        bad += memcmp(&a, &b, sizeof(a)) != 0;
        runmap_generate_core(&a, seed);
        ref_generate_core(&b, seed);
        for (int r = 0; r < RUN_ROOMS_MAX; r++) b.room[r].tpl = r < b.nrooms ? RUN_TPL_NONE : 0;
        bad_core += memcmp(&a, &b, sizeof(a)) != 0;
    }
    runmap_set_templates(NULL, 0);                 /* back to the generated table */
    EXPECT_EQ(bad, 0);
    EXPECT_EQ(bad_core, 0);
    EXPECT_EQ(runmap_template_count(), g_room_template_count);
}

TEST(room_tpl_a_template_that_cannot_host_the_doors_is_skipped) {
    static RoomTemplate t[1];
    t[0] = base_tpl((1u << ROOM_TYPE_COUNT) - 1);  /* every type, so a peaceful one: no pillars */
    t[0].ndoors[0] = t[0].ndoors[1] = 1;           /* one door per wall: only the vendor rooms keep one (D28) */
    t[0].door[0][0] = t[0].door[1][0] = 0;
    runmap_set_templates(t, 1);
    runmap_set_template_pct(100);
    static RunMap m;
    int bad = 0, some = 0;
    for (uint32_t s = 0; s < 800; s++) {
        runmap_generate(&m, tseed(s) + 5u);
        for (int r = 0; r < m.nrooms; r++) {
            const Room *R = &m.room[r];
            int nw[2] = { 0, 0 };
            for (int d = 0; d < R->ndoors; d++) nw[R->door[d].wall]++;
            if (R->tpl == RUN_TPL_NONE) continue;
            some++;
            if (nw[0] > 1 || nw[1] > 1) bad++;
            bad += room_follows_template(&m, r);
        }
    }
    runmap_set_template_pct(-1);
    runmap_set_templates(NULL, 0);
    EXPECT_EQ(bad, 0);
    EXPECT(some > 0);
}

/* ------------------------------------------------------------------ decor and spawns */

static int find_tpl_room(RunMap *m, uint32_t *seed, int want_props, int want_spawns, int type) {
    for (uint32_t s = 1; s < 5000; s++) {
        runmap_generate(m, tseed(s));
        for (int r = 0; r < m->nrooms; r++) {
            const RoomTemplate *t = runmap_template(m->room[r].tpl);
            if (!t || (type >= 0 && m->room[r].type != type)) continue;
            if (want_props && !t->nprops) continue;
            if (want_spawns && !t->nspawns) continue;
            *seed = tseed(s);
            return r;
        }
    }
    return -1;
}

TEST(room_tpl_props_replace_the_street_dressing) {
    static RunMap m;
    int checked = 0;
    for (uint32_t s = 1; s < 400; s++) {
        runmap_generate(&m, tseed(s));
        for (int r = 0; r < m.nrooms; r++) {
            const Room *R = &m.room[r];
            const RoomTemplate *t = runmap_template(R->tpl);
            if (!t || !t->nprops) continue;
            DecorItem d[DECOR_MAX];
            int n = decor_layout(R, d, DECOR_MAX), vendor = runmap_peaceful(R->type) ? (R->type == ROOM_BLACKMARKET ? 3 : 2) : 0;
            EXPECT_EQ(n, 4 * R->npillars + vendor + t->nprops);       /* stacks, the vendor, the template's props: nothing else */
            for (int k = 0; k < t->nprops && 4 * R->npillars + vendor + k < n; k++) {
                const DecorItem *q = &d[4 * R->npillars + vendor + k];
                EXPECT(strcmp(q->name, t->prop[k].sprite) == 0);
                EXPECT(q->x == (float)t->prop[k].x && q->y == (float)t->prop[k].y && q->h == (float)t->prop[k].h);
                EXPECT_EQ(q->npc, 0);
            }
            checked++;
        }
    }
    EXPECT(checked > 50);
    EXPECT(DECOR_MAX >= 4 * RUN_PILLARS_MAX + 3 + RUN_TPL_PROPS_MAX);
}

static Game s_tg;

TEST(room_tpl_spawn_points_place_the_waves) {
    static RunMap m;
    uint32_t seed = 0;
    int r = find_tpl_room(&m, &seed, 0, 1, ROOM_COMBAT);
    EXPECT(r >= 0);
    if (r < 0) return;
    combat_tuning_reset();
    game_init(&s_tg);
    run_start(&s_tg, seed);
    EXPECT_EQ(s_tg.run.map.room[r].tpl, m.room[r].tpl);
    run_debug_enter(&s_tg, r);
    const RoomTemplate *t = runmap_template(m.room[r].tpl);
    int n = 0, near = 0;
    for (int i = 0; i < s_tg.cb.n; i++) {
        const Actor *a = &s_tg.cb.a[i];
        if (i == s_tg.player || !a->alive) continue;
        n++;
        float best = 1e9f;
        for (int k = 0; k < t->nspawns; k++) {
            float dx = a->x - t->spawn[k].x, dy = a->y - t->spawn[k].y, d = sqrtf(dx * dx + dy * dy);
            if (d < best) best = d;
        }
        near += best <= 40.0f;
    }
    EXPECT(n > 0);
    EXPECT_EQ(near, n);
}

/* ------------------------------------------------------------------ bots */

TEST(room_tpl_bots_still_finish_runs_with_a_template_in_every_room_that_fits) {
    runmap_set_template_pct(100);
    int stalled = 0, ended = 0, tpl_rooms = 0;
    for (int policy = BOT_MELEE; policy <= BOT_GUN; policy++)
        for (uint32_t s = 0; s < 40; s++) {
            combat_tuning_reset();
            game_init(&s_tg);
            run_start(&s_tg, 9001u + s * 77u);
            Bot b;
            memset(&b, 0, sizeof(b));
            b.target = -1;
            b.policy = policy;
            unsigned prev = 0;
            int room = -1, room_frames = 0, done = 0;
            for (int f = 0; f < 60 * 60 * 25 && !done; f++) {
                int lx, ly;
                unsigned h = bot_play(&b, &s_tg, &lx, &ly);
                game_update(&s_tg, h, h & ~prev, lx, ly);
                prev = h;
                if (s_tg.run.room != room) {
                    room = s_tg.run.room; room_frames = 0;
                    tpl_rooms += s_tg.run.map.room[room].tpl != RUN_TPL_NONE;
                }
                if (++room_frames > 60 * 60 * 6) {   /* 6 minutes in one room: stuck */
                    const Room *R = &s_tg.run.map.room[room];
                    const Actor *pl = &s_tg.cb.a[s_tg.player];
                    printf("  STALL policy %d seed %u room %d type %d tpl %s phase %d wave %d/%d alive %d at (%.0f, %.0f) screen %d\n", policy, 9001u + s * 77u, room, R->type,
                           runmap_template(R->tpl) ? runmap_template(R->tpl)->name : "-", s_tg.run.phase, s_tg.run.wave, R->nwaves, game_enemies_alive(&s_tg), (double)pl->x, (double)pl->y, s_tg.pf.screen);
                    for (int i = 0; i < s_tg.cb.n; i++) if (i != s_tg.player && s_tg.cb.a[i].alive) printf("   enemy %d kind %d at (%.0f, %.0f) hover %d\n", i, s_tg.ai.b[i].kind, (double)s_tg.cb.a[i].x, (double)s_tg.cb.a[i].y, s_tg.cb.a[i].hover);
                    stalled++; done = 1;
                }
                if (s_tg.run.phase == RP_WON || s_tg.run.phase == RP_DEAD) { ended++; done = 1; }
            }
        }
    runmap_set_template_pct(-1);
    printf("  bots with templates: %d runs ended, %d stalled, %d template rooms entered\n", ended, stalled, tpl_rooms);
    EXPECT_EQ(stalled, 0);
    EXPECT_EQ(ended, 80);
    EXPECT(tpl_rooms >= 80);
}
