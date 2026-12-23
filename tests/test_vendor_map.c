/* B21 vendor rooms on the run map (R96-R100 in docs/RUN_SPEC.md 15): 1-2 vendor rooms per run, never
 * two of a type, each beside the rooms of a middle layer (an alternative, never forced), the fight
 * graph (core) exactly as before B21. */
#include <string.h>
#include "test.h"
#include "run/runmap.h"

#define SEEDS 2000

static uint32_t vseed(uint32_t s) { return s * 2246822519u + 3u; }

/* forward paths start -> exit; skip_vendors: only over core rooms */
static int fwd_paths(const RunMap *m, int r, int skip_vendors, int through) {
    if (r == runmap_exit(m)) return through < 0;
    int n = 0;
    for (int d = 0; d < m->room[r].ndoors; d++) {
        int t = m->room[r].door[d].to;
        if (m->room[t].depth <= m->room[r].depth) continue;
        if (skip_vendors && runmap_is_vendor(m->room[t].type)) continue;
        n += fwd_paths(m, t, skip_vendors, t == through ? -1 : through);
    }
    return n;
}

TEST(vendor_map_type_helpers) {
    EXPECT(ROOM_CLINIC > ROOM_EXIT && ROOM_BLACKMARKET < ROOM_TYPE_COUNT);
    EXPECT_EQ(ROOM_TYPE_COUNT, 8);
    for (int t = 0; t < ROOM_TYPE_COUNT; t++) {
        int v = t == ROOM_CLINIC || t == ROOM_WEAPONS || t == ROOM_BLACKMARKET;
        EXPECT_EQ(runmap_is_vendor(t), v);
        EXPECT_EQ(runmap_peaceful(t), v || t == ROOM_SHOP);
        EXPECT(strcmp(runmap_type_name((RoomType)t), "?") != 0);
        EXPECT_EQ(runmap_waves_for((RoomType)t, 1) == 0, runmap_peaceful(t));
        EXPECT_EQ(runmap_wave_budget((RoomType)t, 2, 0, 5) == 0, runmap_peaceful(t));
    }
    EXPECT(strcmp(runmap_type_name(ROOM_CLINIC), "CLINIC") == 0);
    EXPECT(strcmp(runmap_type_name(ROOM_WEAPONS), "WEAPONS") == 0);
    EXPECT(strcmp(runmap_type_name(ROOM_BLACKMARKET), "BLACK MARKET") == 0);
}

/* R96: one or two vendors, never two of a type, every type and both counts occur */
TEST(vendor_map_one_or_two_vendors_never_twice_a_type) {
    RunMap m;
    int bad = 0, count[3] = { 0 }, type[ROOM_TYPE_COUNT] = { 0 };
    for (uint32_t s = 0; s < SEEDS; s++) {
        runmap_generate(&m, vseed(s));
        int n = 0, seen[ROOM_TYPE_COUNT] = { 0 };
        for (int r = 0; r < m.nrooms; r++) {
            int t = m.room[r].type;
            if (!runmap_is_vendor(t)) continue;
            n++;
            if (seen[t]++) bad++;
            type[t]++;
        }
        if (n < 1 || n > RUN_VENDORS_MAX || n != runmap_vendor_count(&m)) bad++;
        else count[n]++;
        if (m.nrooms - n < RUN_ROOMS_MIN || m.nrooms - n > RUN_CORE_MAX) bad++;
    }
    EXPECT_EQ(bad, 0);
    EXPECT(count[1] > SEEDS / 5);
    EXPECT(count[2] > SEEDS / 5);
    for (int t = ROOM_CLINIC; t <= ROOM_BLACKMARKET; t++) EXPECT(type[t] > SEEDS / 3);
}

/* R97: a vendor shares its middle layer with core rooms, one vendor per layer; a way to the exit
 * leads past every vendor (never forced) and one leads through it (it can be chosen) */
TEST(vendor_map_vendors_are_alternatives_never_forced) {
    RunMap m;
    int bad = 0;
    for (uint32_t s = 0; s < SEEDS; s++) {
        runmap_generate(&m, vseed(s));
        int per_layer[RUN_ROOMS_MAX] = { 0 };
        for (int r = 0; r < m.nrooms; r++) {
            const Room *R = &m.room[r];
            if (!runmap_is_vendor(R->type)) continue;
            if (R->layer == 0 || R->layer >= m.nlayers - 1) bad++;          /* never start or exit layer */
            if (m.layer_size[R->layer] < 2) bad++;
            if (per_layer[R->layer]++) bad++;
            if (fwd_paths(&m, 0, 0, r) < 1) bad++;                          /* on a route */
            if (R->depth != R->layer) bad++;
            int back = 0, fwd = 0;
            for (int d = 0; d < R->ndoors; d++) {
                const Room *T = &m.room[R->door[d].to];
                if (runmap_is_vendor(T->type)) bad++;                       /* links only to core rooms */
                back += T->depth == R->depth - 1;
                fwd += T->depth == R->depth + 1;
            }
            if (back < 1 || fwd < 1) bad++;
        }
        if (fwd_paths(&m, 0, 1, -1) < 2) bad++;                             /* the core keeps 2+ routes */
    }
    EXPECT_EQ(bad, 0);
}

/* R98: vendor rooms are peaceful: no waves, no pillars, a size like the shop's, tier by depth */
TEST(vendor_map_vendor_rooms_are_peaceful) {
    RunMap m;
    int bad = 0;
    for (uint32_t s = 0; s < SEEDS; s++) {
        runmap_generate(&m, vseed(s) ^ 0x1234u);
        int ex = runmap_exit(&m);
        for (int r = 0; r < m.nrooms; r++) {
            const Room *R = &m.room[r];
            if (!runmap_is_vendor(R->type)) continue;
            if (R->nwaves || R->npillars) bad++;
            if (R->hw < RUN_ROOM_HALF_MIN || R->hw > RUN_ROOM_HALF_MAX || R->hh < RUN_ROOM_HALF_MIN || R->hh > RUN_ROOM_HALF_MAX) bad++;
            if (R->tier != runmap_tier(R->depth, m.room[ex].depth)) bad++;
        }
    }
    EXPECT_EQ(bad, 0);
}

/* R99: at most 3 doors on a wall, spread like the 2-door walls; every door has its way back */
TEST(vendor_map_walls_hold_at_most_three_doors) {
    RunMap m;
    int bad = 0, three = 0;
    for (uint32_t s = 0; s < SEEDS; s++) {
        runmap_generate(&m, vseed(s) + 77u);
        for (int r = 0; r < m.nrooms; r++) {
            const Room *R = &m.room[r];
            int nw[2] = { 0, 0 };
            for (int d = 0; d < R->ndoors; d++) {
                nw[R->door[d].wall]++;
                if (!runmap_connected(&m, R->door[d].to, r)) bad++;
                for (int e = d + 1; e < R->ndoors; e++) if (R->door[e].to == R->door[d].to) bad++;   /* one door per neighbour */
            }
            if (nw[0] > RUN_WALL_DOORS || nw[1] > RUN_WALL_DOORS) bad++;
            three += nw[0] == 3 || nw[1] == 3;
            /* doors on a wall follow the slots of the rooms behind them (left to right = minimap) */
            for (int d = 0; d < R->ndoors; d++)
                for (int e = 0; e < R->ndoors; e++)
                    if (R->door[d].wall == R->door[e].wall && R->door[d].pos < R->door[e].pos &&
                        m.room[R->door[d].to].slot > m.room[R->door[e].to].slot) bad++;
        }
    }
    EXPECT_EQ(bad, 0);
    EXPECT(three > 0);
}

/* R96: the core is the B20 map: stripping the vendors gives runmap_generate_core room for room
 * (type, depth, size, pillars, waves, seed) and the same links */
TEST(vendor_map_core_is_unchanged) {
    RunMap m, c;
    int bad = 0;
    for (uint32_t s = 0; s < SEEDS; s++) {
        runmap_generate(&m, vseed(s));
        runmap_generate_core(&c, vseed(s));
        if (runmap_vendor_count(&c) != 0 || c.nrooms != m.nrooms - runmap_vendor_count(&m)) { bad++; continue; }
        int map[RUN_ROOMS_MAX], k = 0;
        for (int r = 0; r < m.nrooms; r++) map[r] = runmap_is_vendor(m.room[r].type) ? -1 : k++;
        for (int r = 0; r < m.nrooms; r++) {
            if (map[r] < 0) continue;
            const Room *A = &m.room[r], *B = &c.room[map[r]];
            if (A->type != B->type || A->depth != B->depth || A->tier != B->tier || A->hw != B->hw || A->hh != B->hh) bad++;
            if (A->npillars != B->npillars || memcmp(A->pillar, B->pillar, sizeof(A->pillar)) != 0) bad++;
            if (A->nwaves != B->nwaves || memcmp(A->wave, B->wave, sizeof(A->wave)) != 0 || A->seed != B->seed) bad++;
            int core_doors = 0;
            for (int d = 0; d < A->ndoors; d++) {
                int t = A->door[d].to;
                if (map[t] < 0) continue;
                core_doors++;
                if (!runmap_connected(&c, map[r], map[t])) bad++;
            }
            if (core_doors != B->ndoors) bad++;
        }
    }
    EXPECT_EQ(bad, 0);
}
