/* Run mode (B14, ROADMAP Phase 2; R21-R40 in docs/RUN_SPEC.md): the run map generator, the
 * room flow in game.c / run_flow.c and the meta progression save. */
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include "test.h"
#include "game/game.h"

#define SEEDS 2000

/* ------------------------------------------------------------------ run map */

static int reach(const RunMap *m, int from, uint8_t *seen) {
    int stack[RUN_ROOMS_MAX * RUN_DOORS_MAX + 1], top = 0, n = 0;
    memset(seen, 0, RUN_ROOMS_MAX);
    stack[top++] = from;
    seen[from] = 1;
    while (top) {
        int r = stack[--top];
        n++;
        for (int d = 0; d < m->room[r].ndoors; d++) {
            int t = m->room[r].door[d].to;
            if (t >= 0 && t < m->nrooms && !seen[t]) { seen[t] = 1; stack[top++] = t; }
        }
    }
    return n;
}

/* simple paths start -> exit that always go one room deeper (B21: over the core, the vendor rooms
 * of R76 add their own routes and have tests in test_vendor_map.c) */
static int routes(const RunMap *m, int r) {
    if (r == runmap_exit(m)) return 1;
    int n = 0;
    for (int d = 0; d < m->room[r].ndoors; d++) {
        int t = m->room[r].door[d].to;
        if (m->room[t].depth > m->room[r].depth && !runmap_is_vendor(m->room[t].type)) n += routes(m, t);
    }
    return n;
}

TEST(runmap_has_4_to_6_rooms_and_every_count_occurs) {
    RunMap m;
    int seen[RUN_CORE_MAX + 1] = { 0 }, bad = 0;
    for (uint32_t s = 0; s < SEEDS; s++) {
        runmap_generate(&m, s * 7919u + 1u);
        int core = m.nrooms - runmap_vendor_count(&m);   /* B21: the vendor rooms come on top (R76) */
        if (core < RUN_ROOMS_MIN || core > RUN_CORE_MAX || m.nrooms > RUN_ROOMS_MAX) bad++;
        else seen[core]++;
    }
    EXPECT_EQ(bad, 0);
    for (int n = RUN_ROOMS_MIN; n <= RUN_CORE_MAX; n++) EXPECT(seen[n] > SEEDS / 6);
}

TEST(runmap_is_connected_and_the_exit_is_reachable) {
    RunMap m;
    uint8_t seen[RUN_ROOMS_MAX];
    int bad = 0, back = 0;
    for (uint32_t s = 0; s < SEEDS; s++) {
        runmap_generate(&m, s);
        if (reach(&m, 0, seen) != m.nrooms || !seen[runmap_exit(&m)]) bad++;
        for (int r = 0; r < m.nrooms; r++)          /* every door has its way back */
            for (int d = 0; d < m.room[r].ndoors; d++)
                if (!runmap_connected(&m, m.room[r].door[d].to, r)) back++;
    }
    EXPECT_EQ(bad, 0);
    EXPECT_EQ(back, 0);
}

TEST(runmap_room_types_one_start_shop_elite_exit) {
    RunMap m;
    int bad = 0, combat_seen = 0;
    for (uint32_t s = 0; s < SEEDS; s++) {
        runmap_generate(&m, s ^ 0x5a5a5a5au);
        int cnt[ROOM_TYPE_COUNT] = { 0 };
        for (int r = 0; r < m.nrooms; r++) cnt[m.room[r].type]++;
        if (cnt[ROOM_START] != 1 || cnt[ROOM_SHOP] != 1 || cnt[ROOM_ELITE] != 1 || cnt[ROOM_EXIT] != 1) bad++;
        if (m.room[0].type != ROOM_START || m.room[runmap_exit(&m)].type != ROOM_EXIT) bad++;
        if (cnt[ROOM_COMBAT] != m.nrooms - 4 - runmap_vendor_count(&m)) bad++;   /* B21: vendors on top */
        combat_seen += cnt[ROOM_COMBAT];
        for (int r = 1; r < runmap_exit(&m); r++)   /* depth: start 0 < middle < exit */
            if (m.room[r].depth < 1 || m.room[r].depth >= m.room[runmap_exit(&m)].depth) bad++;
    }
    EXPECT_EQ(bad, 0);
    EXPECT(combat_seen > 0);
}

TEST(runmap_has_two_or_three_routes_to_the_exit) {
    RunMap m;
    int bad = 0, three = 0;
    for (uint32_t s = 0; s < SEEDS; s++) {
        runmap_generate(&m, s + 12345u);
        int n = routes(&m, 0);
        if (n < 2 || n > 3) bad++;
        three += n == 3;
    }
    EXPECT_EQ(bad, 0);
    EXPECT(three > 0);                                /* the cross link happens */
}

TEST(runmap_is_deterministic_by_seed) {
    RunMap a, b;
    int differ = 0;
    for (uint32_t s = 0; s < 200; s++) {
        runmap_generate(&a, s);
        runmap_generate(&b, s);
        EXPECT(memcmp(&a, &b, sizeof(a)) == 0);
        runmap_generate(&b, s + 1);
        differ += memcmp(&a, &b, sizeof(a)) != 0;
    }
    EXPECT_EQ(differ, 200);
}

TEST(runmap_doors_lie_on_walls_and_do_not_overlap) {
    RunMap m;
    int bad = 0;
    for (uint32_t s = 0; s < SEEDS; s++) {
        runmap_generate(&m, s * 31u);
        for (int r = 0; r < m.nrooms; r++) {
            const Room *R = &m.room[r];
            if (R->hw < RUN_ROOM_HALF_MIN || R->hw > RUN_ROOM_HALF_MAX || R->hh < RUN_ROOM_HALF_MIN || R->hh > RUN_ROOM_HALF_MAX) bad++;
            if (R->ndoors < 1 || R->ndoors > RUN_DOORS_MAX) bad++;
            for (int d = 0; d < R->ndoors; d++) {
                const RoomDoor *D = &R->door[d];
                if (abs(D->pos) > R->hw - RUN_DOOR_HALF - 8) bad++;
                /* deeper rooms are behind the far (-y) wall, shallower ones behind +y */
                int deeper = m.room[D->to].depth > R->depth;
                if (deeper != (D->wall == WALL_YNEG)) bad++;
                for (int e = d + 1; e < R->ndoors; e++)
                    if (R->door[e].wall == D->wall && abs(R->door[e].pos - D->pos) < 2 * RUN_DOOR_HALF + 16) bad++;
            }
        }
    }
    EXPECT_EQ(bad, 0);
}

TEST(runmap_pillars_stay_inside_and_off_the_entry_spots) {
    RunMap m;
    int bad = 0, some = 0;
    for (uint32_t s = 0; s < SEEDS; s++) {
        runmap_generate(&m, s * 131u + 7u);
        for (int r = 0; r < m.nrooms; r++) {
            const Room *R = &m.room[r];
            if (R->npillars > RUN_PILLARS_MAX) bad++;
            if (R->tpl != RUN_TPL_NONE) continue;          /* templates: tests/test_room_templates.c (D10) */
            if (R->npillars > RUN_PILLARS_GEN) bad++;
            some += R->npillars;
            for (int k = 0; k < R->npillars; k++) {
                const RoomPillar *P = &R->pillar[k];
                if (abs(P->x) > R->hw - RUN_PILLAR_HALF - 20) bad++;
                if (abs(P->y) > R->hh - RUN_ENTRY_IN - RUN_PILLAR_HALF - 20) bad++;   /* doors and entry free */
            }
            if (runmap_peaceful(R->type) && R->npillars) bad++;   /* B21: shop and vendors */
        }
    }
    EXPECT_EQ(bad, 0);
    EXPECT(some > 0);
}

/* B17: R59 (wave budgets by tier) replaces the room budgets of R30; the point costs stay */
TEST(runmap_enemy_budget_rises_with_depth) {
    for (int t = 1; t < RUN_TIER_MAX; t++) {
        for (int w = 0; w < 3; w++) {
            EXPECT(runmap_wave_budget(ROOM_COMBAT, t + 1, w, 4) > runmap_wave_budget(ROOM_COMBAT, t, w, 4));
            if (w < 2) EXPECT(runmap_wave_budget(ROOM_EXIT, t + 1, w, 4) > runmap_wave_budget(ROOM_EXIT, t, w, 4));
            EXPECT(runmap_wave_budget(ROOM_EXIT, t + 1, w, 4) >= runmap_wave_budget(ROOM_EXIT, t, w, 4));
            EXPECT_EQ(runmap_wave_budget(ROOM_SHOP, t, w, 0), 0);
        }
        EXPECT(runmap_wave_budget(ROOM_ELITE, t, 2, 3) > runmap_wave_budget(ROOM_COMBAT, t, 2, 4));   /* the Razor */
        EXPECT(runmap_wave_budget(ROOM_EXIT, t, 3, 4) > runmap_wave_budget(ROOM_COMBAT, t, 3, 4));
    }
    EXPECT(runmap_wave_budget(ROOM_START, 0, 0, 3) > 0);
    EXPECT(runmap_wave_budget(ROOM_START, 0, 0, 3) < runmap_wave_budget(ROOM_COMBAT, 1, 0, 4));
    EXPECT_EQ(runmap_kind_cost(AI_STREET_PUNK), 1);
    EXPECT(runmap_kind_cost(AI_RAZOR) > runmap_kind_cost(AI_GUNSLINGER));
}

TEST(runmap_waves_spend_the_budget_with_kinds_by_depth) {
    RunMap m;
    int bad = 0, guns = 0, drones = 0;
    for (uint32_t s = 0; s < SEEDS; s++) {
        runmap_generate(&m, s * 2654435761u);
        for (int r = 0; r < m.nrooms; r++) {
            const Room *R = &m.room[r];
            if (runmap_room_cost(R) != runmap_room_budget(R)) bad++;
            if (runmap_peaceful(R->type) != (R->nwaves == 0)) bad++;   /* B21: shop and vendors */
            int razors = 0;
            for (int w = 0; w < R->nwaves; w++) {
                const RoomWave *W = &R->wave[w];
                int n = runmap_wave_count(W);
                if (n < 1 || n > RUN_WAVE_ENEMIES) bad++;
                if (W->n[AI_GUNSLINGER] && R->tier < 1) bad++;   /* B17, R60: by tier, not depth */
                if (W->n[AI_DRONE] && R->tier < 2) bad++;
                razors += W->n[AI_RAZOR];
                guns += W->n[AI_GUNSLINGER];
                drones += W->n[AI_DRONE];
            }
            int enf = runmap_room_enforcers(R);              /* B24, R101: the Enforcer from tier 2 */
            int want = R->type == ROOM_ELITE ? !enf : R->type == ROOM_EXIT ? 2 : 0;   /* B17, R61/R62 */
            if (enf != (R->type == ROOM_ELITE && R->tier >= RUN_ENFORCER_TIER)) bad++;
            if (razors != want) bad++;
            if (want && !R->wave[R->nwaves - 1].n[AI_RAZOR]) bad++;   /* the boss stand-in comes last */
            if (enf && !R->wave[R->nwaves - 1].n[AI_ENFORCER]) bad++;
        }
    }
    EXPECT_EQ(bad, 0);
    EXPECT(guns > 0);
    EXPECT(drones > 0);
}

/* ------------------------------------------------------------------ meta progression */

TEST(meta_roundtrip_keeps_every_field) {
    MetaState a, b;
    meta_fresh(&a);
    a.total_kills = 123456; a.runs = 7; a.wins = 2; a.best_depth = 4; a.unlocks = META_UNLOCK_OD_START;
    uint8_t buf[META_BYTES];
    EXPECT_EQ(meta_serialize(&a, buf, sizeof(buf)), META_BYTES);
    memset(&b, 0x55, sizeof(b));
    EXPECT_EQ(meta_deserialize(&b, buf, META_BYTES), 1);
    EXPECT(memcmp(&a, &b, sizeof(a)) == 0);
    EXPECT_EQ(meta_serialize(&a, buf, META_BYTES - 1), 0);    /* too small: nothing written */
}

TEST(meta_corrupt_short_or_foreign_save_gives_a_fresh_state) {
    MetaState a, b, fresh;
    meta_fresh(&fresh);
    meta_fresh(&a);
    a.total_kills = 99; a.runs = 3; a.unlocks = META_UNLOCK_OD_START;
    uint8_t buf[META_BYTES], bad[META_BYTES];
    meta_serialize(&a, buf, sizeof(buf));
    int accepted = 0;
    for (int i = 0; i < META_BYTES; i++)
        for (int bit = 0; bit < 8; bit++) {
            memcpy(bad, buf, sizeof(buf));
            bad[i] ^= (uint8_t)(1u << bit);
            memset(&b, 0x55, sizeof(b));
            accepted += meta_deserialize(&b, bad, META_BYTES);
            if (memcmp(&b, &fresh, sizeof(b)) != 0) accepted++;
        }
    EXPECT_EQ(accepted, 0);
    EXPECT_EQ(meta_deserialize(&b, buf, META_BYTES - 1), 0);
    EXPECT_EQ(meta_deserialize(&b, 0, 0), 0);
    EXPECT(memcmp(&b, &fresh, sizeof(b)) == 0);
    memset(bad, 0, sizeof(bad));
    EXPECT_EQ(meta_deserialize(&b, bad, META_BYTES), 0);      /* all zero is no save */
}

static uint32_t fnv(const uint8_t *p, int n) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; }
    return h;
}

TEST(meta_other_version_or_magic_is_rejected_even_with_a_good_checksum) {
    MetaState a, b;
    meta_fresh(&a);
    a.total_kills = 77;
    uint8_t buf[META_BYTES];
    meta_serialize(&a, buf, sizeof(buf));
    EXPECT(buf[0] == 'C' && buf[4] == META_VERSION && buf[8] == 77);
    const int S = META_BYTES - 4;                      /* B23 (v3): the checksum is FNV-1a of every byte before it */
    uint32_t h = fnv(buf, S);
    EXPECT(buf[S] == (uint8_t)h && buf[S + 3] == (uint8_t)(h >> 24));
    buf[4] = META_VERSION + 1;
    h = fnv(buf, S);
    buf[S] = (uint8_t)h; buf[S + 1] = (uint8_t)(h >> 8); buf[S + 2] = (uint8_t)(h >> 16); buf[S + 3] = (uint8_t)(h >> 24);
    EXPECT_EQ(meta_deserialize(&b, buf, META_BYTES), 0);
    EXPECT_EQ(b.total_kills, 0);
    buf[4] = META_VERSION; buf[0] = 'X';
    h = fnv(buf, S);
    buf[S] = (uint8_t)h; buf[S + 1] = (uint8_t)(h >> 8); buf[S + 2] = (uint8_t)(h >> 16); buf[S + 3] = (uint8_t)(h >> 24);
    EXPECT_EQ(meta_deserialize(&b, buf, META_BYTES), 0);
}

TEST(meta_unlock_after_40_total_kills) {
    MetaState m;
    meta_fresh(&m);
    EXPECT_EQ(m.total_kills + m.runs + m.wins + m.unlocks, 0);
    EXPECT_EQ(meta_end_run(&m, 25, 0, 2), 0);
    EXPECT(!meta_has(&m, META_UNLOCK_OD_START));
    EXPECT_EQ(meta_end_run(&m, META_UNLOCK_KILLS - 25 - 1, 0, 1), 0);
    EXPECT(!meta_has(&m, META_UNLOCK_OD_START));
    EXPECT_EQ(meta_end_run(&m, 1, 1, 5), META_UNLOCK_OD_START);
    EXPECT(meta_has(&m, META_UNLOCK_OD_START));
    EXPECT_EQ(meta_end_run(&m, 10, 0, 1), 0);                 /* only new unlocks are reported */
    EXPECT_EQ(m.total_kills, META_UNLOCK_KILLS + 10);
    EXPECT_EQ(m.runs, 4);
    EXPECT_EQ(m.wins, 1);
    EXPECT_EQ(m.best_depth, 5);
}

/* ------------------------------------------------------------------ room flow */

static Game s_g;
static void idle(int n) { for (int i = 0; i < n; i++) game_update(&s_g, 0, 0, 128, 128); }
static void tapb(unsigned b) { game_update(&s_g, b, b, 128, 128); game_update(&s_g, 0, 0, 128, 128); }
static Actor *P(void) { return &s_g.cb.a[s_g.player]; }
static const Room *cur(void) { return &s_g.run.map.room[s_g.run.room]; }
static void kill_all(void) {
    for (int i = 0; i < s_g.cb.n; i++)
        if (i != s_g.player && s_g.cb.a[i].alive) s_g.cb.a[i].hp = 0, s_g.cb.a[i].alive = 0;
}
/* kills every wave of the room until its doors open (or the run is won) */
/* B17 (R58): rooms hold several waves; kills all but the last, which stands when this returns */
static void to_last_wave(void) {
    for (int f = 0; f < 1000 && s_g.run.wave < cur()->nwaves; f++) { kill_all(); idle(1); }
}
static void clear_room(void) {
    for (int f = 0; f < 1000 && s_g.run.phase != RP_OPEN && s_g.run.phase != RP_WON; f++) { kill_all(); idle(1); }
}
/* stands in the door's opening against the wall for one frame */
static void step_into(int door) {
    const Room *r = cur();
    P()->x = r->door[door].pos;
    P()->y = r->door[door].wall == WALL_YNEG ? -r->hh + 1 : r->hh - 1;
    idle(1);
}
static void through(int door) { step_into(door); idle(2 * RUN_FADE + 1); }
static void go_to(int target) {   /* along forward doors; the map is layered, so this always arrives */
    for (int guard = 0; guard < 8 && s_g.run.room != target; guard++) {
        clear_room();
        const Room *r = cur();
        int pick = -1;
        for (int d = 0; d < r->ndoors; d++) {
            uint8_t seen[RUN_ROOMS_MAX];
            int t = r->door[d].to;
            if (s_g.run.map.room[t].depth <= r->depth) continue;
            if (t == target) { pick = d; break; }
            /* a deeper room from which the target is reachable going deeper */
            RunMap fwd = s_g.run.map;
            for (int q = 0; q < fwd.nrooms; q++) {          /* keep only forward doors */
                int k = 0;
                for (int e = 0; e < fwd.room[q].ndoors; e++)
                    if (fwd.room[fwd.room[q].door[e].to].depth > fwd.room[q].depth) fwd.room[q].door[k++] = fwd.room[q].door[e];
                fwd.room[q].ndoors = (uint8_t)k;
            }
            reach(&fwd, t, seen);
            if (seen[target] && pick < 0) pick = d;
        }
        if (pick < 0) return;
        through(pick);
    }
}
static int count_kind(AiKind k) {
    int n = 0;
    for (int i = 0; i < s_g.cb.n; i++) n += i != s_g.player && s_g.cb.a[i].alive && s_g.ai.b[i].kind == k;
    return n;
}
static void fresh_run(uint32_t seed) { game_init(&s_g); run_start(&s_g, seed); }

TEST(run_game_init_stays_in_wave_mode) {
    game_init(&s_g);
    EXPECT_EQ(s_g.mode, GAME_MODE_WAVES);
    EXPECT_EQ(game_enemies_alive(&s_g), WAVE_FIRST);
}

TEST(run_starts_in_the_start_room_with_locked_doors) {
    fresh_run(42);
    RunMap m;
    runmap_generate(&m, 42);
    EXPECT_EQ(s_g.mode, GAME_MODE_RUN);
    EXPECT_EQ(s_g.run.seed, 42);
    EXPECT(memcmp(&m, &s_g.run.map, sizeof(m)) == 0);
    EXPECT_EQ(s_g.run.room, 0);
    EXPECT_EQ(s_g.run.phase, RP_FIGHT);
    EXPECT(!run_doors_open(&s_g));
    EXPECT_EQ(game_enemies_alive(&s_g), runmap_wave_count(&m.room[0].wave[0]));
    EXPECT_EQ(P()->hp, P()->hp_max);
    EXPECT(fabsf(P()->y) <= cur()->hh && fabsf(P()->x) <= cur()->hw);
    EXPECT(cur()->hw < ARENA_HALF);
    P()->x = 1000; P()->y = -1000;                    /* the room walls, not the 230 E arena, hold */
    idle(1);
    EXPECT(fabsf(P()->x - (float)cur()->hw) < 0.01f);
    EXPECT(fabsf(P()->y + (float)cur()->hh) < 0.01f);
}

TEST(run_spawns_the_kinds_of_the_wave_list) {
    int checked = 0;
    for (uint32_t s = 1; s < 40 && checked < 5; s++) {
        fresh_run(s);
        int t = -1;
        for (int r = 0; r < s_g.run.map.nrooms; r++) if (s_g.run.map.room[r].type == ROOM_ELITE) t = r;
        go_to(t);
        if (s_g.run.room != t) continue;
        const RoomWave *w = &cur()->wave[0];
        for (int k = AI_STREET_PUNK; k <= AI_RAZOR; k++) EXPECT_EQ(count_kind((AiKind)k), w->n[k]);
        /* B17, R61: the Razor comes in the last wave; B24, R101: from tier 2 the Enforcer in its place */
        const RoomWave *last = &cur()->wave[cur()->nwaves - 1];
        EXPECT_EQ(last->n[AI_RAZOR] + last->n[AI_ENFORCER], 1);
        EXPECT_EQ(last->n[AI_ENFORCER], cur()->tier >= RUN_ENFORCER_TIER);
        checked++;
    }
    EXPECT_EQ(checked, 5);
}

TEST(run_clearing_the_room_opens_its_doors) {
    fresh_run(7);
    to_last_wave();
    EXPECT_EQ(s_g.run.phase, RP_FIGHT);
    kill_all();
    idle(1);
    EXPECT_EQ(s_g.run.phase, RP_OPEN);
    EXPECT(run_doors_open(&s_g));
    EXPECT(s_g.run.cleared[0]);
}

TEST(run_locked_door_does_not_let_the_player_through) {
    fresh_run(9);
    step_into(0);
    idle(2 * RUN_FADE + 2);
    EXPECT_EQ(s_g.run.room, 0);
    EXPECT(s_g.run.phase == RP_FIGHT);
    EXPECT(fabsf(P()->y) <= cur()->hh);                   /* the wall holds */
}

TEST(run_door_moves_to_the_next_room_and_keeps_resources) {
    fresh_run(11);
    clear_room();
    P()->hp = 57; P()->ram = 3; P()->od = 40 * FX_ONE; P()->ammo = 2;
    int to = cur()->door[0].to;
    step_into(0);
    EXPECT_EQ(s_g.run.phase, RP_FADE_OUT);
    int hp = P()->hp, ram = P()->ram, ammo = P()->ammo;
    int32_t od = P()->od;
    idle(RUN_FADE);
    EXPECT_EQ(s_g.run.room, to);
    EXPECT_EQ(s_g.run.phase, RP_FADE_IN);
    idle(RUN_FADE);
    EXPECT(s_g.run.phase == RP_FIGHT || s_g.run.phase == RP_OPEN);
    EXPECT_EQ(P()->hp, hp); EXPECT_EQ(P()->ram, ram); EXPECT_EQ(P()->ammo, ammo); EXPECT_EQ(P()->od, od);
    EXPECT_EQ(hp, 57);
    /* the player stands just inside the door back to the room it came from */
    int back = runmap_door_to(cur(), 0);
    EXPECT(back >= 0);
    EXPECT(fabsf(P()->x - (float)cur()->door[back].pos) < 1);
    EXPECT(fabsf(fabsf(P()->y) - (float)(cur()->hh - RUN_ENTRY_IN)) < 1);
    EXPECT(s_g.run.visited[to]);
}

TEST(run_combat_is_frozen_during_the_fade) {
    fresh_run(13);
    clear_room();
    step_into(0);
    uint32_t f = s_g.cb.frame;
    idle(2 * RUN_FADE - 1);
    EXPECT_EQ(s_g.cb.frame, f);
}

TEST(run_cleared_room_stays_cleared) {
    fresh_run(17);
    clear_room();
    through(0);
    clear_room();                                    /* the next room (a shop opens at once) */
    int back = runmap_door_to(cur(), 0);
    EXPECT(back >= 0);
    through(back);
    EXPECT_EQ(s_g.run.room, 0);
    EXPECT_EQ(game_enemies_alive(&s_g), 0);
    EXPECT_EQ(s_g.run.phase, RP_OPEN);
}

TEST(run_room_waves_follow_each_other) {
    fresh_run(23);
    int elite = run_find_room(&s_g, ROOM_ELITE, 0);   /* B21: the exit is the boss's arena now (R76) */
    go_to(elite);
    EXPECT_EQ(s_g.run.room, elite);
    const Room *r = cur();
    EXPECT_EQ(game_enemies_alive(&s_g), runmap_wave_count(&r->wave[0]));
    kill_all();
    idle(1);
    EXPECT_EQ(s_g.run.phase, RP_FIGHT);              /* more to come: doors stay shut */
    idle(RUN_WAVE_PAUSE);
    EXPECT_EQ(game_enemies_alive(&s_g), runmap_wave_count(&r->wave[1]));
    EXPECT_EQ(count_kind(AI_RAZOR), r->wave[1].n[AI_RAZOR]);   /* B17, R61: the Razor comes with the last wave */
}

TEST(run_shop_room_is_peaceful_and_calls_the_hook) {
    fresh_run(29);
    int shop = -1;
    for (int r = 0; r < s_g.run.map.nrooms; r++) if (s_g.run.map.room[r].type == ROOM_SHOP) shop = r;
    go_to(shop);
    EXPECT_EQ(s_g.run.room, shop);
    EXPECT_EQ(game_enemies_alive(&s_g), 0);
    EXPECT_EQ(s_g.run.shop_visits, 1);
    idle(RUN_FADE + 1);
    EXPECT_EQ(s_g.run.phase, RP_OPEN);
}

TEST(run_clearing_the_exit_wins_and_counts_in_meta) {
    fresh_run(31);
    go_to(runmap_exit(&s_g.run.map));
    s_g.kills = 12;
    clear_room();
    EXPECT_EQ(s_g.run.phase, RP_WON);
    EXPECT_EQ(s_g.run.meta.wins, 1);
    EXPECT_EQ(s_g.run.meta.runs, 1);
    EXPECT_EQ(s_g.run.meta.total_kills, 12);
    EXPECT(s_g.run.meta_dirty);
    tapb(PAD_CROSS);                                 /* too early: the results stay */
    EXPECT_EQ(s_g.run.phase, RP_WON);
    idle(RUN_WON_MIN);
    tapb(PAD_CROSS);
    EXPECT_EQ(s_g.mode, GAME_MODE_HUB);              /* B21 (H21): X goes to the hideout */
    run_start(&s_g, run_next_seed(31));
    EXPECT_EQ(s_g.run.room, 0);
    EXPECT_EQ(s_g.run.phase, RP_FIGHT);
    EXPECT_EQ(s_g.run.meta.wins, 1);                 /* meta survives the new run */
}

TEST(run_death_goes_to_the_hub_and_the_next_run_is_fresh) {
    fresh_run(37);
    clear_room();
    through(0);
    P()->hp = 0; P()->alive = 0;
    idle(1);
    EXPECT_EQ(s_g.run.phase, RP_DEAD);
    EXPECT_EQ(s_g.run.meta.runs, 1);
    EXPECT(s_g.run.meta_dirty);
    idle(RUN_DEAD_FRAMES - 2);
    EXPECT_EQ(s_g.run.phase, RP_DEAD);
    idle(2);
    EXPECT_EQ(s_g.mode, GAME_MODE_HUB);              /* B21 (H21): the hideout, then the terminal */
    run_start(&s_g, run_next_seed(37));
    EXPECT_EQ(s_g.run.room, 0);
    EXPECT_EQ(s_g.run.phase, RP_FIGHT);
    EXPECT(s_g.run.seed != 37);
    EXPECT_EQ(s_g.run.seed, run_next_seed(37));
    RunMap m;
    runmap_generate(&m, run_next_seed(37));
    EXPECT(memcmp(&m, &s_g.run.map, sizeof(m)) == 0);
    EXPECT(P()->alive);
    EXPECT_EQ(P()->hp, P()->hp_max);
    EXPECT_EQ(s_g.kills, 0);
    EXPECT(!s_g.run.cleared[0]);
    EXPECT_EQ(game_enemies_alive(&s_g), runmap_wave_count(&m.room[0].wave[0]));
}

TEST(run_unlock_after_40_kills_gives_overdrive_at_the_start) {
    fresh_run(41);
    EXPECT_EQ(P()->od, 0);
    s_g.run.meta.total_kills = META_UNLOCK_KILLS - 5;
    s_g.kills = 5;
    P()->hp = 0; P()->alive = 0;
    idle(1);
    EXPECT(meta_has(&s_g.run.meta, META_UNLOCK_OD_START));
    EXPECT_EQ(s_g.run.new_unlocks, META_UNLOCK_OD_START);
    idle(RUN_DEAD_FRAMES);
    EXPECT_EQ(s_g.mode, GAME_MODE_HUB);              /* B21: the next run starts from the hideout */
    run_start(&s_g, 42);
    EXPECT_EQ(s_g.run.phase, RP_FIGHT);
    EXPECT_EQ(P()->od, META_PERK_OD * FX_ONE);
}

TEST(run_room_walls_and_pillars_hold_the_player) {
    int tested = 0;
    for (uint32_t s = 1; s < 60 && !tested; s++) {
        fresh_run(s);
        go_to(runmap_exit(&s_g.run.map));
        const Room *r = cur();
        if (!r->npillars) continue;
        P()->x = (float)r->pillar[0].x; P()->y = (float)r->pillar[0].y + 2;
        idle(1);
        EXPECT(fabsf(P()->x - (float)r->pillar[0].x) >= RUN_PILLAR_HALF || fabsf(P()->y - (float)r->pillar[0].y) >= RUN_PILLAR_HALF);
        P()->x = 1000; P()->y = 30;
        idle(1);
        EXPECT(P()->x <= (float)r->hw);
        tested = 1;
    }
    EXPECT(tested);
}

TEST(run_debug_spawn_in_an_open_room_locks_the_doors) {
    fresh_run(43);
    clear_room();
    EXPECT(game_debug_spawn(&s_g, AI_STREET_PUNK) >= 0);
    idle(1);
    EXPECT_EQ(s_g.run.phase, RP_FIGHT);
    EXPECT(!run_doors_open(&s_g));
    kill_all();
    idle(1);
    EXPECT_EQ(s_g.run.phase, RP_OPEN);
}

TEST(run_debug_menu_switches_mode) {
    game_init(&s_g);
    tapb(PAD_SELECT);
    while (s_g.dbg.sel != DBG_MODE) tapb(PAD_DOWN);
    char line[48];
    game_menu_line(DBG_MODE, &s_g, line, sizeof(line));
    EXPECT(strstr(line, "WAVES") != 0);
    tapb(PAD_RIGHT);
    EXPECT_EQ(s_g.mode, GAME_MODE_RUN);
    EXPECT_EQ(s_g.run.room, 0);
    EXPECT(s_g.run.map.nrooms >= RUN_ROOMS_MIN);
    game_menu_line(DBG_MODE, &s_g, line, sizeof(line));
    EXPECT(strstr(line, "RUN") != 0);
    tapb(PAD_LEFT);
    EXPECT_EQ(s_g.mode, GAME_MODE_WAVES);
    EXPECT_EQ(s_g.wave, 1);
    EXPECT_EQ(game_enemies_alive(&s_g), WAVE_FIRST);
}

TEST(run_debug_enter_jumps_into_a_room_of_a_type) {
    static Game g;
    game_init(&g);
    run_start(&g, 4242u);
    int shop = run_find_room(&g, ROOM_SHOP, 0);
    EXPECT(shop > 0);
    run_debug_enter(&g, shop);
    EXPECT_EQ(g.run.room, shop);
    const Room *r = &g.run.map.room[shop];
    const Actor *p = &g.cb.a[g.player];
    EXPECT(p->alive);
    EXPECT(p->x > -r->hw && p->x < r->hw && p->y > -r->hh && p->y < r->hh);
    EXPECT_EQ(run_find_room(&g, ROOM_TYPE_COUNT, 0), -1);
}
