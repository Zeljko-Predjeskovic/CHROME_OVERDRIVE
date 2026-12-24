/* Phase 2 gate proxy (B15 R55, B17 R56/R69): the bot plays whole runs headless (game_update with
 * bot input, no PSP) over many seeds, once with the melee build policy and once with the gun build
 * policy (R68). Every run must end at the exit or in death without stalling; the won runs must last
 * long enough that the human estimate (R56) lands in 15-20 minutes; level-ups, credits and
 * purchases must fit the pacing targets; and the two policies must end with clearly different
 * builds. Prints the numbers per policy. */
#include <math.h>
#include <string.h>
#include "test.h"
#include "game/game.h"
#include "game/bot.h"
#include "game/boss.h"

#define GATE_SEEDS      32                /* per policy */
#define GATE_MAX_FRAMES (60 * 60 * 25)    /* 25 minutes: a run that long counts as stalled */
#define GATE_STALL      (60 * 20)         /* 20 s in which nothing changes */

/* R56: human time = HUMAN_FACTOR x bot time + time on the screens the bot clicks through at once */
#define HUMAN_FACTOR_X10   17             /* bot 3.5 s per punk kill vs tester 1 (B5 log) 6.1 s */
#define HUMAN_OFFER_S      5              /* reading three cards and picking one */
#define HUMAN_SHOP_S       30             /* one merchant visit */
#define BASIS_FRAMES       (60 * 243)     /* tester 1 played 4:03 */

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

typedef struct {
    int frames, won, died, stalled, levelups, xp, credits, shop, offers, pickups, bought, rooms, kills;
    PlayerMods mods;
    int8_t installed[SLOT_COUNT];
    int hammer, shotgun;           /* in hand at the end */
    int melee_stacks, gun_stacks;  /* upgrades of each build's signature set */
    int boss_reached, boss_frames, boss_phase, boss_kills;   /* B21: the boss fight in the exit room */
    int enf_reached, enf_beaten, enf_frames;                 /* R105: the Enforcer in the elite room */
} RunResult;

/* signature upgrades of the two builds (R68) */
static int melee_sig(const Progress *p) {
    return p->stacks[UP_SHARP_EDGE] + p->stacks[UP_POISE_BREAKER] + p->stacks[UP_HEAVY_WAVE] + p->stacks[UP_PARRY_HEAL];
}
static int gun_sig(const Progress *p) { return p->stacks[UP_EXT_MAG] + p->stacks[UP_BULLET_REFLECT]; }

static RunResult play_run(uint32_t seed, int policy) {
    RunResult r;
    memset(&r, 0, sizeof(r));
    combat_tuning_reset();
    game_init(&s_g);
    run_start(&s_g, seed);
    Bot b;
    memset(&b, 0, sizeof(b));
    b.target = -1;
    b.policy = policy;
    unsigned prev = 0;
    uint32_t sig = 0;
    int same = 0, enf = 0;
    for (int f = 0; f < GATE_MAX_FRAMES; f++) {
        int lx, ly;
        unsigned h = bot_play(&b, &s_g, &lx, &ly);
        int kills0 = s_g.kills;
        game_update(&s_g, h, h & ~prev, lx, ly);
        prev = h;
        int enf_now = miniboss_active(&s_g) >= 0;          /* R105: the Enforcer's fight */
        if (enf_now) { r.enf_reached = 1; r.enf_frames++; }
        if (enf && !enf_now && s_g.cb.a[s_g.player].alive) r.enf_beaten = 1;
        enf = enf_now;
        if (s_g.run.room == runmap_exit(&s_g.run.map) && s_g.run.phase != RP_FADE_IN) {   /* B21: the boss fight */
            r.boss_reached = 1;
            r.boss_frames += s_g.run.phase == RP_FIGHT;
            r.boss_kills += s_g.kills - kills0;
            if (s_g.boss.phase > r.boss_phase) r.boss_phase = s_g.boss.phase;
        }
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
    const Actor *p = &s_g.cb.a[s_g.player];
    r.levelups = s_g.pf.levelups;
    r.xp = s_g.pf.p.xp;
    r.credits = s_g.pf.credits_earned;
    r.shop = s_g.pf.shop_opened;
    r.offers = s_g.pf.offers_taken;
    r.pickups = s_g.pf.pickups_taken;
    r.bought = s_g.pf.bought;
    r.kills = s_g.kills;
    r.mods = s_g.pf.mods;
    memcpy(r.installed, s_g.pf.p.installed, sizeof(r.installed));
    r.hammer = p->moves == &g_mono_hammer;
    r.shotgun = p->gun == &g_shotgun;
    r.melee_stacks = melee_sig(&s_g.pf.p);
    r.gun_stacks = gun_sig(&s_g.pf.p);
    for (int i = 0; i < s_g.run.map.nrooms; i++) r.rooms += s_g.run.visited[i];
    return r;
}

/* the human estimate of one run in seconds (R56) */
static double human_s(const RunResult *r) {
    return (double)r->frames / 60.0 * HUMAN_FACTOR_X10 / 10.0 + HUMAN_OFFER_S * r->offers + HUMAN_SHOP_S * r->shop;
}

TEST(gate_bot_takes_the_first_card_and_leaves_the_shop) {
    combat_tuning_reset();
    game_init(&s_g);
    run_start(&s_g, 3);
    progress_add_xp(&s_g.pf.p, progress_level_threshold(2));
    Bot b;
    memset(&b, 0, sizeof(b));
    unsigned prev = 0;
    int offered = 0, first = -1;
    for (int f = 0; f < 2000 && !s_g.pf.offers_taken; f++) {
        for (int i = 0; i < s_g.cb.n; i++) if (i != s_g.player) s_g.cb.a[i].alive = 0;   /* B17: every wave of the start room */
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

/* R56: the basis of the human estimate. The bot plays the waves tester 1 played on the PSP in B5
 * (punks only, 3, 4, 5, 6, 6 ... per wave) for 4:03. Tester 1: 40 kills, 5 deaths = 6.1 s per kill.
 * If the bot's pace leaves this band, HUMAN_FACTOR_X10 must be measured again. */
TEST(gate_human_factor_basis_bot_pace_on_the_b5_waves) {
    double sum = 0;
    for (int policy = BOT_MELEE; policy <= BOT_GUN; policy++) {
        int kills = 0;
        for (int seed = 0; seed < 4; seed++) {
            combat_tuning_reset();
            game_init(&s_g);
            Bot b;
            memset(&b, 0, sizeof(b));
            b.target = -1;
            b.tick = (unsigned)seed * 7u;
            b.policy = policy;
            unsigned prev = 0;
            int lastwave = -1, lastk = 0;
            for (int f = 0; f < BASIS_FRAMES; f++) {
                if (s_g.wave != lastwave) {           /* B5 had punks only: swap the others for punks */
                    lastwave = s_g.wave;
                    int n = s_g.cb.n;
                    for (int i = 0; i < n; i++) {
                        Actor *a = &s_g.cb.a[i];
                        if (i == s_g.player || !a->alive || s_g.ai.b[i].kind == AI_STREET_PUNK) continue;
                        a->alive = 0;
                        game_spawn(&s_g, AI_STREET_PUNK, a->x, a->y, (uint32_t)i * 7u + (uint32_t)s_g.wave);
                    }
                }
                int lx, ly;
                unsigned h = bot_play(&b, &s_g, &lx, &ly);
                game_update(&s_g, h, h & ~prev, lx, ly);
                prev = h;
                if (s_g.kills > lastk) kills += s_g.kills - lastk;
                lastk = s_g.kills;
                if (s_g.state == GS_DEAD) lastwave = -1;   /* a death restarts at wave 1 */
            }
        }
        double s_per_kill = (double)BASIS_FRAMES / 60.0 * 4 / (kills ? kills : 1);
        printf("  gate basis: policy %d %.2f s per punk kill (tester 1: 6.08)\n", policy, s_per_kill);
        sum += s_per_kill;
    }
    double bot = sum / 2;
    EXPECT(bot >= 3.0 && bot <= 4.0);
    double factor = 243.0 / 40.0 / bot;            /* the measured factor */
    EXPECT(fabs(factor - HUMAN_FACTOR_X10 / 10.0) < 0.25);
}

/* the whole runs of both policies, played once and shared by the gate tests below */
static RunResult s_res[2][GATE_SEEDS];
static int s_res_done;
static void play_all(void) {
    if (s_res_done) return;
    for (int k = 0; k < 2; k++)
        for (int s = 0; s < GATE_SEEDS; s++) s_res[k][s] = play_run(1000u + 7919u * (uint32_t)s, BOT_MELEE + k);
    s_res_done = 1;
}

TEST(gate_two_build_policies_play_whole_runs_at_a_human_pace) {
    play_all();
    RunResult (*res)[GATE_SEEDS] = s_res;

    for (int k = 0; k < 2; k++) {
        int won = 0, died = 0, stalled = 0, buys = 0, levelups = 0, credits = 0, kills = 0, rooms = 0;
        double bot_min = 0, human_min = 0, all_min = 0;
        for (int s = 0; s < GATE_SEEDS; s++) {
            const RunResult *r = &res[k][s];
            died += r->died; stalled += r->stalled;
            all_min += r->frames / 3600.0;
            if (r->stalled) printf("  gate: policy %d seed %u stalled after %d frames\n", BOT_MELEE + k, 1000u + 7919u * (unsigned)s, r->frames);
            if (!r->won) continue;
            won++;
            bot_min += r->frames / 3600.0;
            human_min += human_s(r) / 60.0;
            buys += r->bought; levelups += r->levelups; credits += r->credits; kills += r->kills; rooms += r->rooms;
        }
        int w = won ? won : 1;
        printf("  gate: %s build: %d won, %d died, %d stalled; all runs avg %.1f min; won runs: bot %.1f min, human est. %.1f min, "
               "%.1f level-ups, %.0f CR, %.1f bought, %.0f kills, %.1f rooms\n",
               k ? "gun" : "melee", won, died, stalled, all_min / GATE_SEEDS, bot_min / w, human_min / w,
               (double)levelups / w, (double)credits / w, (double)buys / w, (double)kills / w, (double)rooms / w);
        EXPECT_EQ(stalled, 0);
        EXPECT_EQ(won + died, GATE_SEEDS);
        EXPECT(won * 100 >= GATE_SEEDS * 20);           /* both builds can finish runs: 20-90 % */
        EXPECT(won * 100 <= GATE_SEEDS * 90);
        EXPECT(bot_min / w >= 7.0 && bot_min / w <= 11.0);     /* R56 bot band */
        EXPECT(human_min / w >= 15.0 && human_min / w <= 20.0);
        EXPECT((double)levelups / w >= 6.0 && (double)levelups / w <= 10.0);
        EXPECT((double)buys / w >= 2.0);                /* enough credits for 2-3 purchases */
        EXPECT((double)kills / w >= 80.0);
    }

    /* R69: two clearly different builds at the end of the runs */
    int sig[2][2] = { { 0, 0 }, { 0, 0 } }, hammer[2] = { 0, 0 }, shotgun[2] = { 0, 0 };
    int arm[2] = { 0, 0 }, data[2] = { 0, 0 }, wave_or_heal[2] = { 0, 0 }, reflect_or_mag[2] = { 0, 0 };
    for (int k = 0; k < 2; k++)
        for (int s = 0; s < GATE_SEEDS; s++) {
            const RunResult *r = &res[k][s];
            sig[k][0] += r->melee_stacks;
            sig[k][1] += r->gun_stacks;
            hammer[k] += r->hammer;
            shotgun[k] += r->shotgun;
            arm[k] += (r->mods.flags & PMF_ARM_BLADE) != 0;
            data[k] += r->installed[SLOT_OPTIK] == IMP_DATA_OPTIK;
            wave_or_heal[k] += (r->mods.flags & (PMF_HEAVY_WAVE | PMF_PARRY_HEAL)) != 0;
            reflect_or_mag[k] += (r->mods.flags & PMF_BULLET_REFLECT) || r->mods.pistol_mag_bonus > 0;
        }
    printf("  gate builds: melee sig upgrades %.1f vs %.1f, gun sig %.1f vs %.1f; hammer %d/%d, shotgun %d/%d, arm blade %d/%d, "
           "Daten-Optik %d/%d, heavy wave or parry heal %d/%d, reflect or magazine %d/%d (melee/gun policy)\n",
           (double)sig[0][0] / GATE_SEEDS, (double)sig[1][0] / GATE_SEEDS, (double)sig[0][1] / GATE_SEEDS, (double)sig[1][1] / GATE_SEEDS,
           hammer[0], hammer[1], shotgun[0], shotgun[1], arm[0], arm[1], data[0], data[1], wave_or_heal[0], wave_or_heal[1],
           reflect_or_mag[0], reflect_or_mag[1]);
    EXPECT(sig[0][0] >= 3 * sig[1][0] + GATE_SEEDS);      /* melee upgrades: the melee build has far more */
    EXPECT(sig[1][1] >= 3 * sig[0][1] + GATE_SEEDS);      /* gun upgrades: the gun build has far more */
    /* B21 CI: 18/3 on the Mac, 13/2 with Linux glibc (libm rounding moves the runs): a clear majority
     * difference is the point, not one platform's exact count */
    EXPECT(wave_or_heal[0] >= GATE_SEEDS * 3 / 8 && wave_or_heal[0] > 3 * wave_or_heal[1]);
    EXPECT(reflect_or_mag[1] >= GATE_SEEDS / 2 && reflect_or_mag[1] > 2 * reflect_or_mag[0]);
    EXPECT_EQ(arm[1], 0);                                 /* the gun build never runs Scythe-Arme */
    EXPECT_EQ(data[0], 0);                                /* the melee build never runs Daten-Optik */
    EXPECT_EQ(hammer[1], 0);                              /* never the hammer in the gun build's hand */
    EXPECT(hammer[0] + arm[0] > 0);
    EXPECT(shotgun[1] + data[1] > 0);
}

/* B21 (R79): the boss in the exit room is beatable by both builds in a fair share of the runs that
 * reach it, every fight reaches its last phase or ends in a death, and none stalls; the fight lasts
 * about as long as the exit's six waves did (R78) */
TEST(gate_boss_is_beatable_by_both_builds_and_never_stalls) {
    play_all();
    for (int k = 0; k < 2; k++) {
        int reached = 0, won = 0, frames = 0, kills = 0, last_phase = 0, stalled = 0;
        for (int s = 0; s < GATE_SEEDS; s++) {
            const RunResult *r = &s_res[k][s];
            if (!r->boss_reached) continue;
            reached++;
            stalled += r->stalled;
            if (!r->won) continue;
            won++;
            frames += r->boss_frames;
            kills += r->boss_kills;
            last_phase += r->boss_phase == BOSS_PHASES - 1;
        }
        int w = won ? won : 1;
        printf("  gate boss: %s build: reached %d of %d runs, beat it %d times; won fights avg %.0f s (bot), %.1f kills\n",
               k ? "gun" : "melee", reached, GATE_SEEDS, won, frames / 60.0 / w, (double)kills / w);
        EXPECT(reached >= GATE_SEEDS / 4);               /* the runs get there */
        EXPECT_EQ(stalled, 0);
        EXPECT(won * 100 >= reached * 50);                /* beatable: at least half of the fights */
        EXPECT_EQ(last_phase, won);                       /* every beaten boss went through all three phases */
        EXPECT(frames / 60.0 / w >= 60.0 && frames / 60.0 / w <= 240.0);   /* R78: 1-4 bot minutes */
        EXPECT((double)kills / w >= 15.0);                /* its gang: about the exit's old waves */
    }
}

/* R105: the Enforcer guarding the elite room is beatable by both builds in at least half of the
 * runs that meet it, no fight with it stalls, and it lasts a miniboss's time (V84) */
TEST(gate_enforcer_is_beatable_by_both_builds_and_never_stalls) {
    play_all();
    for (int k = 0; k < 2; k++) {
        int reached = 0, beaten = 0, frames = 0, stalled = 0;
        for (int s = 0; s < GATE_SEEDS; s++) {
            const RunResult *r = &s_res[k][s];
            if (!r->enf_reached) continue;
            reached++;
            stalled += r->stalled;
            if (!r->enf_beaten) continue;
            beaten++;
            frames += r->enf_frames;
        }
        int w = beaten ? beaten : 1;
        printf("  gate enforcer: %s build: met it in %d of %d runs, beat it %d times; won fights avg %.0f s (bot)\n",
               k ? "gun" : "melee", reached, GATE_SEEDS, beaten, frames / 60.0 / w);
        EXPECT(reached >= GATE_SEEDS / 4);               /* the runs get there (as R79) */
        EXPECT_EQ(stalled, 0);
        EXPECT(beaten * 100 >= reached * 50);             /* beatable: at least half of the fights */
        EXPECT(frames / 60.0 / w >= 10.0 && frames / 60.0 / w <= 90.0);   /* V84: 10-90 bot seconds */
    }
}
