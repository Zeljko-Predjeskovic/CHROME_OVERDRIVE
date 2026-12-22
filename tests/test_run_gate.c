/* Phase 2 gate proxy (B15, R55): the bot plays whole runs headless (game_update with bot input,
 * no PSP) over many seeds. Every run must end at the exit or in death without stalling, and the
 * progression must show up: XP, level-ups, the shop, credits. Prints the average run length. */
#include <math.h>
#include <string.h>
#include "test.h"
#include "game/game.h"
#include "game/bot.h"

#define GATE_SEEDS      16
#define GATE_MAX_FRAMES (60 * 60 * 25)    /* 25 minutes: a run that long counts as stalled */
#define GATE_STALL      (60 * 20)         /* 20 s in which nothing changes */

static Game s_g;

static uint32_t signature(const Game *g) {
    const Actor *p = &g->cb.a[g->player];
    uint32_t h = 2166136261u;
#define MIX(v) (h = (h ^ (uint32_t)(v)) * 16777619u)
    MIX((int)(p->x * 4)); MIX((int)(p->y * 4)); MIX(p->hp); MIX(p->act); MIX(p->ram);
    MIX(g->run.room); MIX(g->run.phase); MIX(g->run.wave);
    MIX(g->pf.screen); MIX(g->pf.sel); MIX(g->pf.tab); MIX(g->pf.p.credits); MIX(g->pf.p.xp);
    for (int i = 0; i < g->cb.n; i++)
        if (i != g->player && g->cb.a[i].alive) { MIX(i); MIX(g->cb.a[i].hp); MIX((int)(g->cb.a[i].x * 4)); MIX((int)(g->cb.a[i].y * 4)); }
#undef MIX
    return h;
}

typedef struct { int frames, won, died, stalled, levelups, xp, credits, shop, offers, pickups, bought, rooms; } RunResult;

static RunResult play_run(uint32_t seed) {
    RunResult r;
    memset(&r, 0, sizeof(r));
    combat_tuning_reset();
    game_init(&s_g);
    run_start(&s_g, seed);
    Bot b;
    memset(&b, 0, sizeof(b));
    b.target = -1;
    unsigned prev = 0;
    uint32_t sig = 0;
    int same = 0;
    for (int f = 0; f < GATE_MAX_FRAMES; f++) {
        int lx, ly;
        unsigned h = bot_play(&b, &s_g, &lx, &ly);
        game_update(&s_g, h, h & ~prev, lx, ly);
        prev = h;
        if (s_g.run.phase == RP_WON || s_g.run.phase == RP_DEAD) {
            r.won = s_g.run.phase == RP_WON;
            r.died = !r.won;
            r.frames = f + 1;
            break;
        }
        uint32_t s = signature(&s_g);
        same = s == sig ? same + 1 : 0;
        sig = s;
        if (same > GATE_STALL) { r.stalled = 1; r.frames = f + 1; break; }
    }
    if (!r.won && !r.died && !r.stalled) { r.stalled = 1; r.frames = GATE_MAX_FRAMES; }
    r.levelups = s_g.pf.levelups;
    r.xp = s_g.pf.p.xp;
    r.credits = s_g.pf.credits_earned;
    r.shop = s_g.pf.shop_opened;
    r.offers = s_g.pf.offers_taken;
    r.pickups = s_g.pf.pickups_taken;
    r.bought = s_g.pf.bought;
    for (int i = 0; i < s_g.run.map.nrooms; i++) r.rooms += s_g.run.visited[i];
    return r;
}

TEST(gate_bot_takes_the_first_card_and_leaves_the_shop) {
    combat_tuning_reset();
    game_init(&s_g);
    run_start(&s_g, 3);
    for (int i = 0; i < s_g.cb.n; i++) if (i != s_g.player) s_g.cb.a[i].alive = 0;
    progress_add_xp(&s_g.pf.p, progress_level_threshold(2));
    Bot b;
    memset(&b, 0, sizeof(b));
    unsigned prev = 0;
    int offered = 0, first = -1;
    for (int f = 0; f < 200 && !s_g.pf.offers_taken; f++) {
        if (s_g.pf.screen == PF_OFFER && !offered) { offered = 1; first = s_g.pf.p.offer[0]; }
        int lx, ly;
        unsigned h = bot_play(&b, &s_g, &lx, &ly);
        game_update(&s_g, h, h & ~prev, lx, ly);
        prev = h;
    }
    EXPECT(offered);
    EXPECT_EQ(s_g.pf.offers_taken, 1);
    EXPECT(first >= 0 && s_g.pf.p.stacks[first] == 1);
    EXPECT_EQ(s_g.pf.screen, PF_NONE);
}

TEST(gate_bot_plays_whole_runs_without_stalling) {
    RunResult sum;
    memset(&sum, 0, sizeof(sum));
    long long frames = 0;
    int with_levelup = 0, with_shop = 0;
    for (int k = 0; k < GATE_SEEDS; k++) {
        RunResult r = play_run(1000u + 7919u * (uint32_t)k);
        frames += r.frames;
        sum.won += r.won; sum.died += r.died; sum.stalled += r.stalled;
        sum.levelups += r.levelups; sum.xp += r.xp; sum.credits += r.credits; sum.shop += r.shop;
        sum.offers += r.offers; sum.pickups += r.pickups; sum.bought += r.bought; sum.rooms += r.rooms;
        with_levelup += r.levelups > 0;
        with_shop += r.shop > 0;
        if (r.stalled) printf("  gate: seed %u stalled after %d frames in room %d\n", 1000u + 7919u * (unsigned)k, r.frames, s_g.run.room);
    }
    printf("  gate: %d runs, %d won, %d died, %d stalled; avg %.1f min, %.1f rooms, %.1f level-ups, %.0f XP, %.0f CR earned, %d shop visits, %d bought, %d pickups\n",
           GATE_SEEDS, sum.won, sum.died, sum.stalled, (double)frames / GATE_SEEDS / 3600.0, (double)sum.rooms / GATE_SEEDS,
           (double)sum.levelups / GATE_SEEDS, (double)sum.xp / GATE_SEEDS, (double)sum.credits / GATE_SEEDS, sum.shop, sum.bought, sum.pickups);
    EXPECT_EQ(sum.stalled, 0);
    EXPECT_EQ(sum.won + sum.died, GATE_SEEDS);
    EXPECT(sum.won > 0);
    EXPECT(with_levelup >= GATE_SEEDS / 2);
    EXPECT(sum.offers > 0);
    EXPECT(with_shop > 0);
    EXPECT(sum.credits > 0);
    EXPECT(sum.pickups > 0);
}
