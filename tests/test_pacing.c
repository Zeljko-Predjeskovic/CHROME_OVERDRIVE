/* B17 pacing (R56-R70 in docs/RUN_SPEC.md 12): areas with several waves, rising budgets, a
 * difficulty tier from the relative depth, an elite fight and a two-Razor finale; the bot's
 * build policies (melee / gun) for the gate test. */
#include <stdlib.h>
#include <string.h>
#include "test.h"
#include "run/runmap.h"
#include "game/game.h"
#include "game/bot.h"

#define SEEDS 2000

static Game s_pg;

static uint32_t seed_of(uint32_t s) { return s * 2654435761u + 99u; }

TEST(pacing_tier_runs_from_0_at_the_start_to_4_at_the_exit) {
    EXPECT_EQ(runmap_tier(0, 2), 0);
    EXPECT_EQ(runmap_tier(1, 2), 2);
    EXPECT_EQ(runmap_tier(2, 2), 4);
    EXPECT_EQ(runmap_tier(1, 3), 1);
    EXPECT_EQ(runmap_tier(2, 3), 3);
    EXPECT_EQ(runmap_tier(3, 3), 4);
    EXPECT_EQ(runmap_tier(1, 4), 1);
    EXPECT_EQ(runmap_tier(2, 4), 2);
    EXPECT_EQ(runmap_tier(3, 4), 3);
    RunMap m;
    int bad = 0;
    for (uint32_t s = 0; s < SEEDS; s++) {
        runmap_generate(&m, seed_of(s));
        if (m.room[0].tier != 0 || m.room[runmap_exit(&m)].tier != RUN_TIER_MAX) bad++;
        for (int a = 0; a < m.nrooms; a++)
            for (int b = 0; b < m.nrooms; b++)
                if (m.room[a].depth < m.room[b].depth && m.room[a].tier >= m.room[b].tier) bad++;
    }
    EXPECT_EQ(bad, 0);
}

TEST(pacing_every_area_holds_several_waves) {
    /* R58: start 5, combat 5, elite 5, exit 6; a map without combat rooms gives start and elite one more */
    EXPECT_EQ(runmap_waves_for(ROOM_SHOP, 1), 0);
    EXPECT_EQ(runmap_waves_for(ROOM_START, 1), 5);
    EXPECT_EQ(runmap_waves_for(ROOM_START, 0), 6);
    EXPECT_EQ(runmap_waves_for(ROOM_ELITE, 2), 5);
    EXPECT_EQ(runmap_waves_for(ROOM_ELITE, 0), 6);
    EXPECT_EQ(runmap_waves_for(ROOM_COMBAT, 1), 5);
    EXPECT_EQ(runmap_waves_for(ROOM_COMBAT, 2), 5);
    EXPECT_EQ(runmap_waves_for(ROOM_EXIT, 0), 6);
    EXPECT_EQ(runmap_waves_for(ROOM_EXIT, 2), 6);
    RunMap m;
    int bad = 0, lo = 1000, hi = 0;
    for (uint32_t s = 0; s < SEEDS; s++) {
        runmap_generate(&m, seed_of(s));
        int ncombat = 0, total = 0;
        for (int r = 0; r < m.nrooms; r++) ncombat += m.room[r].type == ROOM_COMBAT;
        for (int r = 0; r < m.nrooms; r++) {
            const Room *R = &m.room[r];
            if (R->nwaves != runmap_waves_for((RoomType)R->type, ncombat)) bad++;
            if (!runmap_peaceful(R->type) && (R->nwaves < 3 || R->nwaves > RUN_WAVES_MAX)) bad++;
            if (R->type == ROOM_COMBAT && R->nwaves > 5) bad++;   /* a combat area: 3-5 encounters */
            total += R->nwaves;
        }
        if (total < lo) lo = total;
        if (total > hi) hi = total;
    }
    EXPECT_EQ(bad, 0);
    EXPECT_EQ(lo, 18);                               /* a 4-room map: 6 + 6 + 6 */
    EXPECT_EQ(hi, 26);                               /* a 6-room map: 5 + 5 + 5 + 5 + 6 */
}

TEST(pacing_razors_guard_the_elite_and_the_exit) {
    /* R61: elite = escorts, escorts, Razor + escorts; R62: exit = two waves, then a Razor in each of the last two */
    for (int n = 3; n <= 4; n++)
        for (int w = 0; w < n; w++) EXPECT_EQ(runmap_wave_razors(ROOM_ELITE, w, n), w == n - 1);
    for (int w = 0; w < 4; w++) EXPECT_EQ(runmap_wave_razors(ROOM_EXIT, w, 4), w >= 2);
    for (int w = 0; w < 5; w++) {
        EXPECT_EQ(runmap_wave_razors(ROOM_START, w, 5), 0);
        EXPECT_EQ(runmap_wave_razors(ROOM_COMBAT, w, 5), 0);
    }
    RunMap m;
    int bad = 0;
    for (uint32_t s = 0; s < SEEDS; s++) {
        runmap_generate(&m, seed_of(s));
        for (int r = 0; r < m.nrooms; r++) {
            const Room *R = &m.room[r];
            int razors = 0;
            for (int w = 0; w < R->nwaves; w++) {
                razors += R->wave[w].n[AI_RAZOR];
                if (R->wave[w].n[AI_RAZOR] > 1) bad++;          /* one Razor at a time */
            }
            /* R101 (B24): from tier 2 the Enforcer guards the elite room in the Razor's place */
            int enf = R->type == ROOM_ELITE && R->tier >= RUN_ENFORCER_TIER;
            int want = R->type == ROOM_ELITE ? !enf : R->type == ROOM_EXIT ? 2 : 0;
            if (razors != want) bad++;
            const RoomWave *last = &R->wave[R->nwaves - 1];
            if ((want || enf) && !last->n[AI_RAZOR] && !last->n[AI_ENFORCER]) bad++;   /* the last wave is the hardest */
        }
    }
    EXPECT_EQ(bad, 0);
}

TEST(pacing_wave_budgets_rise_inside_an_area_and_with_the_tier) {
    /* R60: crowds grow with the tier: 4 bodies at tier 0-1, 5 at 2-3, 6 at 4; shooters 2 per tier */
    EXPECT_EQ(runmap_wave_bodies(0), 4);
    EXPECT_EQ(runmap_wave_bodies(1), 4);
    EXPECT_EQ(runmap_wave_bodies(2), 5);
    EXPECT_EQ(runmap_wave_bodies(3), 5);
    EXPECT_EQ(runmap_wave_bodies(4), 6);
    EXPECT_EQ(runmap_wave_shooters(0, 0), 0);
    EXPECT_EQ(runmap_wave_shooters(1, 0), 2);
    EXPECT_EQ(runmap_wave_shooters(2, 0), 4);
    EXPECT_EQ(runmap_wave_shooters(3, 1), 4);       /* 5 bodies, one is the Razor */
    EXPECT_EQ(runmap_wave_shooters(4, 0), 6);
    static const RoomType k_types[] = { ROOM_START, ROOM_COMBAT, ROOM_ELITE, ROOM_EXIT };
    for (unsigned t = 0; t < sizeof(k_types) / sizeof(k_types[0]); t++) {
        RoomType ty = k_types[t];
        for (int tier = 0; tier <= RUN_TIER_MAX; tier++) {
            int n = 5;
            for (int w = 0; w < n; w++) {
                int rz = runmap_wave_razors(ty, w, n);
                int b = runmap_wave_budget(ty, tier, w, n) - 5 * rz;   /* escorts */
                EXPECT(b >= 1);
                EXPECT(b <= runmap_wave_bodies(tier) - rz + runmap_wave_shooters(tier, rz));   /* always fits */
                if (w > 0 && !rz && !runmap_wave_razors(ty, w - 1, n))
                    EXPECT(runmap_wave_budget(ty, tier, w, n) >= runmap_wave_budget(ty, tier, w - 1, n));
                if (tier > 0) EXPECT(runmap_wave_budget(ty, tier, w, n) >= runmap_wave_budget(ty, tier - 1, w, n));
            }
        }
    }
    /* pinned values (R59): escorts 3 + 2 x tier + wave, capped by what the bodies carry */
    EXPECT_EQ(runmap_wave_budget(ROOM_START, 0, 0, 5), 3);
    EXPECT_EQ(runmap_wave_budget(ROOM_START, 0, 2, 5), 4);         /* 4 punks at most */
    EXPECT_EQ(runmap_wave_budget(ROOM_COMBAT, 1, 0, 5), 5);
    EXPECT_EQ(runmap_wave_budget(ROOM_COMBAT, 1, 4, 5), 6);        /* 2 shooters + 2 punks */
    EXPECT_EQ(runmap_wave_budget(ROOM_COMBAT, 2, 0, 5), 7);
    EXPECT_EQ(runmap_wave_budget(ROOM_COMBAT, 2, 3, 5), 9);
    EXPECT_EQ(runmap_wave_budget(ROOM_COMBAT, 3, 1, 5), 10);
    EXPECT_EQ(runmap_wave_budget(ROOM_ELITE, 2, 4, 5), 5 + 8);     /* Razor + 4 bodies, all shooters */
    EXPECT_EQ(runmap_wave_budget(ROOM_EXIT, 4, 0, 6), 11);
    EXPECT_EQ(runmap_wave_budget(ROOM_EXIT, 4, 5, 6), 5 + 10);
    EXPECT_EQ(runmap_wave_budget(ROOM_SHOP, 2, 0, 0), 0);
    /* the rooms of real maps spend exactly their budget; kinds come with the tier (R60) */
    RunMap m;
    int bad = 0, rises = 0, guns = 0, drones = 0;
    for (uint32_t s = 0; s < SEEDS; s++) {
        runmap_generate(&m, seed_of(s));
        for (int r = 0; r < m.nrooms; r++) {
            const Room *R = &m.room[r];
            if (runmap_room_cost(R) != runmap_room_budget(R)) bad++;
            for (int w = 0; w < R->nwaves; w++) {
                const RoomWave *W = &R->wave[w];
                int c = runmap_wave_count(W);
                if (c < 1 || c > runmap_wave_bodies(R->tier)) bad++;
                if (W->n[AI_GUNSLINGER] + W->n[AI_DRONE] > runmap_wave_shooters(R->tier, W->n[AI_RAZOR])) bad++;
                /* B20, R72: capped drones became punks; the points they leave are dropped, nothing else */
                if (runmap_wave_cost(W) + W->dropped != runmap_wave_budget((RoomType)R->type, R->tier, w, R->nwaves)) bad++;
                if (W->dropped && R->tier < 2) bad++;
                if (W->n[AI_GUNSLINGER] && R->tier < 1) bad++;
                if (W->n[AI_DRONE] && R->tier < 2) bad++;
                if (w > 0 && runmap_wave_cost(W) > runmap_wave_cost(&R->wave[w - 1])) rises++;
                guns += W->n[AI_GUNSLINGER];
                drones += W->n[AI_DRONE];
            }
        }
    }
    EXPECT_EQ(bad, 0);
    EXPECT(rises > SEEDS);
    EXPECT(guns > 0 && drones > 0);
}

/* R63: deeper enemies take longer: +45 % HP per tier; B20, R75: +50 % (fewer drones made runs shorter) */
TEST(pacing_enemy_hp_grows_with_the_tier) {
    EXPECT_EQ(runmap_tier_hp_pct(0), 100);
    EXPECT_EQ(runmap_tier_hp_pct(1), 150);
    EXPECT_EQ(runmap_tier_hp_pct(4), 300);
    EXPECT_EQ(runmap_tier_hp_pct(9), 300);
    EXPECT_EQ(runmap_tier_hp_pct(-1), 100);
    /* in the game: the exit's enemies stand with the tier-4 HP */
    combat_tuning_reset();
    game_init(&s_pg);
    run_start(&s_pg, 77);
    int checked = 0;
    for (int i = 0; i < s_pg.cb.n; i++)
        if (i != s_pg.player && s_pg.cb.a[i].alive) { EXPECT_EQ(s_pg.cb.a[i].hp, s_pg.cb.a[i].hp_max); checked++; }
    EXPECT(checked > 0);
    s_pg.run.map.room[0].tier = 4;                   /* the next wave as if this were the exit */
    for (int f = 0; f < 400 && s_pg.run.wave < 2; f++) {
        for (int i = 0; i < s_pg.cb.n; i++) if (i != s_pg.player) s_pg.cb.a[i].alive = 0;
        game_update(&s_pg, 0, 0, 128, 128);
    }
    int found = 0, n = s_pg.cb.n;
    for (int i = 0; i < n; i++) {
        const Actor *a = &s_pg.cb.a[i];
        if (i == s_pg.player || !a->alive) continue;
        int j = game_spawn(&s_pg, s_pg.ai.b[i].kind, 0, 0, 1);   /* the same kind outside a wave: spec HP */
        EXPECT(j >= 0);
        if (j < 0) continue;
        int base = s_pg.cb.a[j].hp_max;
        s_pg.cb.a[j].alive = 0;
        EXPECT_EQ(a->hp_max, (base * 300 + 50) / 100);
        EXPECT_EQ(a->hp, a->hp_max);
        found++;
    }
    EXPECT(found > 0);
}

/* R64: clearing an area heals half the HP bar, at most to the full bar */
TEST(pacing_clearing_an_area_heals) {
    combat_tuning_reset();
    game_init(&s_pg);
    run_start(&s_pg, 5);
    Actor *p = &s_pg.cb.a[s_pg.player];
    for (int f = 0; f < 2000 && s_pg.run.phase != RP_OPEN; f++) {
        for (int i = 0; i < s_pg.cb.n; i++) if (i != s_pg.player) s_pg.cb.a[i].alive = 0;
        p->hp = 20;
        game_update(&s_pg, 0, 0, 128, 128);
    }
    EXPECT_EQ(s_pg.run.phase, RP_OPEN);
    EXPECT_EQ(p->hp, 20 + p->hp_max * RUN_CLEAR_HEAL_PCT / 100);
    EXPECT_EQ(RUN_CLEAR_HEAL_PCT, 50);
    EXPECT_EQ(RUN_WAVE_PAUSE, 90);                   /* R65: a breath between two waves */
    for (int f = 0; f < 60; f++) game_update(&s_pg, 0, 0, 128, 128);
    EXPECT_EQ(p->hp, 20 + p->hp_max / 2);            /* once per area, not every frame */
    int e = game_debug_spawn(&s_pg, AI_STREET_PUNK);  /* a debug spawn shuts the doors; its kill heals nothing */
    EXPECT(e >= 0);
    game_update(&s_pg, 0, 0, 128, 128);
    EXPECT_EQ(s_pg.run.phase, RP_FIGHT);
    int hp = p->hp;
    s_pg.cb.a[e].alive = 0;
    for (int f = 0; f < 5; f++) game_update(&s_pg, 0, 0, 128, 128);
    EXPECT_EQ(s_pg.run.phase, RP_OPEN);
    EXPECT_EQ(p->hp, hp);
}

TEST(pacing_a_run_holds_about_80_to_130_enemies) {
    RunMap m;
    long long sum = 0;
    int lo = 1000, hi = 0;
    for (uint32_t s = 0; s < SEEDS; s++) {
        runmap_generate(&m, seed_of(s));
        int n = 0;
        for (int r = 0; r < m.nrooms; r++)
            for (int w = 0; w < m.room[r].nwaves; w++) n += runmap_wave_count(&m.room[r].wave[w]);
        sum += n;
        if (n < lo) lo = n;
        if (n > hi) hi = n;
    }
    double avg = (double)sum / SEEDS;
    printf("  pacing: enemies per run avg %.1f, min %d, max %d\n", avg, lo, hi);
    EXPECT(avg >= 90 && avg <= 120);
    EXPECT(lo >= 75);
    EXPECT(hi <= 140);
}

/* ------------------------------------------------------------------ bot build policies (R68) */

static void offer3(Progress *p, int a, int b, int c) {
    p->offer[0] = (uint8_t)a; p->offer[1] = (uint8_t)b; p->offer[2] = (uint8_t)c; p->offer_n = 3;
}

TEST(pacing_policies_take_different_cards) {
    Progress p;
    progress_init(&p, 5);
    offer3(&p, UP_EXT_MAG, UP_SHARP_EDGE, UP_BULLET_REFLECT);
    EXPECT_EQ(bot_offer_choice(BOT_FIRST, &p), 0);
    EXPECT_EQ(bot_offer_choice(BOT_MELEE, &p), 1);
    EXPECT_EQ(bot_offer_choice(BOT_GUN, &p), 2);
    offer3(&p, UP_PLATING, UP_HEAVY_WAVE, UP_EXT_MAG);
    EXPECT_EQ(bot_offer_choice(BOT_MELEE, &p), 1);
    EXPECT_EQ(bot_offer_choice(BOT_GUN, &p), 2);
    offer3(&p, UP_POISE_BREAKER, UP_PARRY_HEAL, UP_LONG_OD);
    EXPECT_EQ(bot_offer_choice(BOT_MELEE, &p), 0);
    p.offer_n = 2;                                   /* only the cards on screen count */
    offer3(&p, UP_LONG_OD, UP_PLATING, UP_EXT_MAG);
    p.offer_n = 2;
    EXPECT_EQ(bot_offer_choice(BOT_GUN, &p), 1);
    /* the signature pieces of each build */
    EXPECT(bot_upgrade_score(BOT_MELEE, UP_HEAVY_WAVE) > bot_upgrade_score(BOT_MELEE, UP_EXT_MAG));
    EXPECT(bot_upgrade_score(BOT_MELEE, UP_PARRY_HEAL) > bot_upgrade_score(BOT_MELEE, UP_BULLET_REFLECT));
    EXPECT(bot_upgrade_score(BOT_GUN, UP_EXT_MAG) > bot_upgrade_score(BOT_GUN, UP_HEAVY_WAVE));
    EXPECT(bot_upgrade_score(BOT_GUN, UP_BULLET_REFLECT) > bot_upgrade_score(BOT_GUN, UP_POISE_BREAKER));
    EXPECT(bot_implant_score(BOT_MELEE, IMP_SCYTHE_ARMS) > bot_implant_score(BOT_MELEE, IMP_DATA_OPTIK));
    EXPECT(bot_implant_score(BOT_GUN, IMP_DATA_OPTIK) > bot_implant_score(BOT_GUN, IMP_SCYTHE_ARMS));
    EXPECT_EQ(bot_implant_score(BOT_GUN, IMP_SCYTHE_ARMS), 0);
    EXPECT_EQ(bot_implant_score(BOT_MELEE, IMP_DATA_OPTIK), 0);
    EXPECT(bot_weapon_score(BOT_MELEE, PW_MELEE2) > 0 && bot_weapon_score(BOT_MELEE, PW_RANGED2) == 0);
    EXPECT(bot_weapon_score(BOT_GUN, PW_RANGED2) > 0 && bot_weapon_score(BOT_GUN, PW_MELEE2) == 0);
}

TEST(pacing_policies_buy_their_own_pieces) {
    Progress p;
    progress_init(&p, 9);
    progress_shop_open(&p, 0);
    p.credits = 1000;
    Actor pl;
    memset(&pl, 0, sizeof(pl));
    pl.hp = pl.hp_max = 100; pl.ram = pl.ram_max = 10;
    p.shop.item[2] = (ItemRef){ ITEM_IMPLANT, IMP_SCYTHE_ARMS }; p.shop.price[2] = 200;
    p.shop.item[3] = (ItemRef){ ITEM_WEAPON, PW_RANGED2 };       p.shop.price[3] = 160;
    EXPECT(bot_shop_wants(BOT_MELEE, &p, &pl, 2));
    EXPECT(!bot_shop_wants(BOT_MELEE, &p, &pl, 3));
    EXPECT(!bot_shop_wants(BOT_GUN, &p, &pl, 2));
    EXPECT(bot_shop_wants(BOT_GUN, &p, &pl, 3));
    EXPECT(!bot_shop_wants(BOT_GUN, &p, &pl, 0));     /* full HP: no medkit */
    pl.hp = 40;
    EXPECT(bot_shop_wants(BOT_GUN, &p, &pl, 0));
    p.credits = 100;                                  /* too poor for the implant */
    EXPECT(!bot_shop_wants(BOT_MELEE, &p, &pl, 2));
    p.credits = 1000;
    p.shop.sold[2] = 1;
    EXPECT(!bot_shop_wants(BOT_MELEE, &p, &pl, 2));
    p.shop.item[3] = (ItemRef){ ITEM_UPCHIP, 0 }; p.shop.price[3] = 120;
    EXPECT(bot_shop_wants(BOT_MELEE, &p, &pl, 3) && bot_shop_wants(BOT_GUN, &p, &pl, 3));
}

TEST(pacing_policies_install_their_cyberware_and_swap_out_worse) {
    Progress p;
    progress_init(&p, 3);
    p.implants_owned = 0x3f;                          /* all six */
    EXPECT_EQ(bot_cyber_row(BOT_MELEE, &p), IMP_SCYTHE_ARMS);
    EXPECT_EQ(bot_cyber_row(BOT_GUN, &p), IMP_DATA_OPTIK);
    p.installed[SLOT_OPTIK] = IMP_WEAKSPOT_OPTIK;     /* the gun build wants Daten-Optik there: remove first */
    p.installed[SLOT_KOERPER] = IMP_SUBDERMAL;
    p.installed[SLOT_NERVEN] = IMP_REFLEX_TUNER;
    EXPECT_EQ(bot_cyber_row(BOT_GUN, &p), IMP_WEAKSPOT_OPTIK);
    p.installed[SLOT_OPTIK] = IMP_DATA_OPTIK;
    EXPECT_EQ(bot_cyber_row(BOT_GUN, &p), -1);        /* its build is complete */
    EXPECT_EQ(bot_cyber_row(BOT_MELEE, &p), IMP_SUBDERMAL);   /* the melee build wants Scythe-Arme in the body slot */
    /* capacity: Subdermal (4) + Phantom (6) = 10, Daten-Optik (3) would make 13: the gun build first
     * takes Phantom out for its Reflex-Tuner (4) */
    progress_init(&p, 3);
    p.implants_owned = 0x3f;
    p.installed[SLOT_KOERPER] = IMP_SUBDERMAL;
    p.installed[SLOT_NERVEN] = IMP_OD_PHANTOM;
    EXPECT_EQ(bot_cyber_row(BOT_GUN, &p), IMP_OD_PHANTOM);
    p.implants_owned = (uint8_t)((1u << IMP_DATA_OPTIK) | (1u << IMP_SUBDERMAL) | (1u << IMP_OD_PHANTOM));
    EXPECT_EQ(bot_cyber_row(BOT_GUN, &p), -1);        /* nothing better owned: Daten-Optik does not fit */
    /* never over capacity: Scythe (5) + Reflex (4) + Weakspot (3) = 12 fits, the swap order keeps it legal */
    progress_init(&p, 3);
    p.implants_owned = 0x3f;
    for (int k = 0; k < 8; k++) {
        int row = bot_cyber_row(BOT_MELEE, &p);
        if (row < 0) break;
        CyberSlot s = g_implants[row].slot;
        if (p.installed[s] == row) progress_remove(&p, s);
        else EXPECT_EQ(progress_install(&p, (ImplantId)row), CW_OK);
        EXPECT(progress_capacity_used(&p) <= PROG_CAPACITY);
    }
    EXPECT_EQ(p.installed[SLOT_KOERPER], IMP_SCYTHE_ARMS);
    EXPECT_EQ(p.installed[SLOT_NERVEN], IMP_REFLEX_TUNER);
    EXPECT_EQ(p.installed[SLOT_OPTIK], IMP_WEAKSPOT_OPTIK);
    EXPECT_EQ(bot_cyber_row(BOT_MELEE, &p), -1);
}

/* the bot walks the offer screen to its card */
static int bot_takes(int policy, int a, int b, int c) {
    combat_tuning_reset();
    game_init(&s_pg);
    run_start(&s_pg, 3);
    for (int i = 0; i < s_pg.cb.n; i++) if (i != s_pg.player) s_pg.cb.a[i].alive = 0;
    for (int f = 0; f < 2000 && s_pg.run.phase != RP_OPEN; f++) {
        for (int i = 0; i < s_pg.cb.n; i++) if (i != s_pg.player) s_pg.cb.a[i].alive = 0;
        game_update(&s_pg, 0, 0, 128, 128);
    }
    s_pg.pf.p.pending = 1;
    Bot bot;
    memset(&bot, 0, sizeof(bot));
    bot.policy = policy;
    unsigned prev = 0;
    for (int f = 0; f < 200 && !s_pg.pf.offers_taken; f++) {
        if (s_pg.pf.screen == PF_OFFER && s_pg.pf.p.offer_n == 3 && s_pg.pf.p.offer[0] != (uint8_t)a) offer3(&s_pg.pf.p, a, b, c);
        int lx, ly;
        unsigned h = bot_play(&bot, &s_pg, &lx, &ly);
        game_update(&s_pg, h, h & ~prev, lx, ly);
        prev = h;
    }
    for (int u = 0; u < UP_COUNT; u++) if (s_pg.pf.p.stacks[u]) return u;
    return -1;
}

TEST(pacing_bot_walks_the_offer_screen_to_its_card) {
    EXPECT_EQ(bot_takes(BOT_MELEE, UP_EXT_MAG, UP_LONG_OD, UP_SHARP_EDGE), UP_SHARP_EDGE);
    EXPECT_EQ(bot_takes(BOT_GUN, UP_SHARP_EDGE, UP_EXT_MAG, UP_LONG_OD), UP_EXT_MAG);
    EXPECT_EQ(bot_takes(BOT_FIRST, UP_LONG_OD, UP_EXT_MAG, UP_SHARP_EDGE), UP_LONG_OD);
}

/* R67: every fight room first (nearest), then the shop, then the exit */
TEST(pacing_bot_route_clears_every_area_then_shops_then_exits) {
    int maps = 0;
    for (uint32_t s = 1; s < 60; s++) {
        combat_tuning_reset();
        game_init(&s_pg);
        run_start(&s_pg, s);
        const RunMap *m = &s_pg.run.map;
        int ex = runmap_exit(m), shop = -1;
        for (int r = 0; r < m->nrooms; r++) if (m->room[r].type == ROOM_SHOP) shop = r;
        s_pg.run.cleared[0] = 1;
        int t = bot_route_target(&s_pg, 0);
        EXPECT(t != ex && t != shop && t != 0);
        EXPECT(m->room[t].type == ROOM_COMBAT || m->room[t].type == ROOM_ELITE);
        int d = bot_door_towards(&s_pg, t);
        EXPECT(d >= 0);
        for (int r = 0; r < m->nrooms; r++) if (r != ex) s_pg.run.cleared[r] = 1;
        s_pg.pf.p.credits = 300;
        EXPECT_EQ(bot_route_target(&s_pg, 0), shop);
        s_pg.pf.p.credits = 10;                      /* nothing to buy: straight on */
        EXPECT_EQ(bot_route_target(&s_pg, 0), ex);
        s_pg.pf.p.credits = 300;
        EXPECT_EQ(bot_route_target(&s_pg, 1), ex);
        /* every door leads one step closer, also backwards */
        for (int from = 0; from < m->nrooms; from++) {
            s_pg.run.room = from;
            for (int to = 0; to < m->nrooms; to++) {
                int dd = bot_door_towards(&s_pg, to);
                if (to == from) { EXPECT_EQ(dd, -1); continue; }
                EXPECT(dd >= 0);
                if (dd >= 0) {
                    int next = m->room[from].door[dd].to;
                    EXPECT(runmap_connected(m, from, next));
                }
                int at = from, steps = 0;             /* following the doors arrives, on a shortest way */
                for (; at != to && steps < RUN_ROOMS_MAX; steps++) {
                    s_pg.run.room = at;
                    int d2 = bot_door_towards(&s_pg, to);
                    if (d2 < 0) break;
                    at = m->room[at].door[d2].to;
                }
                EXPECT_EQ(at, to);
                EXPECT(steps <= abs(m->room[to].depth - m->room[from].depth) + 2);
                s_pg.run.room = from;
            }
        }
        maps++;
    }
    EXPECT(maps > 50);
}

/* R68: the policies also fight in their own way: the melee build takes the hammer in hand and uses
 * the arm blade, the gun build shoots a gunslinger that a melee bot would walk up to */
static void quiet_run(uint32_t seed) {
    combat_tuning_reset();
    game_init(&s_pg);
    run_start(&s_pg, seed);
    for (int i = 0; i < s_pg.cb.n; i++) if (i != s_pg.player) s_pg.cb.a[i].alive = 0;
}
static int bot_frames(Bot *b, int frames, int (*done)(void)) {
    unsigned prev = 0;
    for (int f = 0; f < frames; f++) {
        int lx, ly;
        unsigned h = bot_play(b, &s_pg, &lx, &ly);
        game_update(&s_pg, h, h & ~prev, lx, ly);
        prev = h;
        if (done()) return f + 1;
    }
    return 0;
}
static int hammer_in_hand(void) { return s_pg.cb.a[s_pg.player].moves == &g_mono_hammer; }
static int arm_blade_used(void) { return s_pg.cb.a[s_pg.player].act == ACT_ARM_BLADE; }
static int player_shot(void) { const Actor *p = &s_pg.cb.a[s_pg.player]; return p->ammo < combat_mag(p); }

TEST(pacing_policies_fight_in_their_own_way) {
    quiet_run(21);
    pf_give_item(&s_pg, (ItemRef){ ITEM_WEAPON, PW_MELEE2 });
    game_spawn(&s_pg, AI_STREET_PUNK, s_pg.cb.a[s_pg.player].x, s_pg.cb.a[s_pg.player].y - 120, 3);
    Bot b;
    memset(&b, 0, sizeof(b));
    b.policy = BOT_MELEE;
    EXPECT(!hammer_in_hand());
    EXPECT(bot_frames(&b, 60, hammer_in_hand) > 0);
    quiet_run(21);
    pf_give_item(&s_pg, (ItemRef){ ITEM_WEAPON, PW_MELEE2 });
    game_spawn(&s_pg, AI_STREET_PUNK, s_pg.cb.a[s_pg.player].x, s_pg.cb.a[s_pg.player].y - 120, 3);
    memset(&b, 0, sizeof(b));
    b.policy = BOT_GUN;                              /* the gun build keeps the katana */
    EXPECT_EQ(bot_frames(&b, 60, hammer_in_hand), 0);

    quiet_run(22);                                   /* Scythe-Arme in: the lunge closes the gap */
    s_pg.pf.p.implants_owned = (uint8_t)(1u << IMP_SCYTHE_ARMS);
    EXPECT_EQ(progress_install(&s_pg.pf.p, IMP_SCYTHE_ARMS), CW_OK);
    pf_apply(&s_pg);
    game_spawn(&s_pg, AI_STREET_PUNK, s_pg.cb.a[s_pg.player].x, s_pg.cb.a[s_pg.player].y - 120, 3);
    memset(&b, 0, sizeof(b));
    b.policy = BOT_MELEE;
    EXPECT(bot_frames(&b, 240, arm_blade_used) > 0);

    quiet_run(23);                                   /* a gunslinger 100 E away */
    const Actor *p = &s_pg.cb.a[s_pg.player];
    game_spawn(&s_pg, AI_GUNSLINGER, p->x, p->y - 100, 5);
    EXPECT(!player_shot());
    memset(&b, 0, sizeof(b));
    b.policy = BOT_GUN;
    EXPECT(bot_frames(&b, 30, player_shot) > 0);
    quiet_run(23);                                   /* the melee build walks up to it instead */
    game_spawn(&s_pg, AI_GUNSLINGER, p->x, p->y - 60, 5);
    memset(&b, 0, sizeof(b));
    b.policy = BOT_MELEE;
    EXPECT_EQ(bot_frames(&b, 30, player_shot), 0);
}
