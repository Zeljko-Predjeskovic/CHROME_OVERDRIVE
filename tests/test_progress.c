/* Run progression (docs/PROGRESSION_SPEC.md, R1-R20): XP, offers, loot, merchant, cyberware,
 * PlayerMods fold, save/restore. */
#include <string.h>
#include "test.h"
#include "progress/progress.h"

static Progress s_p;

/* ---------------- XP and levels */

TEST(prog_xp_per_enemy_kind) {
    EXPECT_EQ(progress_xp_for_kill(AI_STREET_PUNK), 10);
    EXPECT_EQ(progress_xp_for_kill(AI_GUNSLINGER), 14);
    EXPECT_EQ(progress_xp_for_kill(AI_DRONE), 12);
    EXPECT_EQ(progress_xp_for_kill(AI_RAZOR), 60);
    EXPECT_EQ(progress_xp_for_kill(AI_NONE), 0);
    progress_init(&s_p, 1);
    EXPECT_EQ(progress_on_kill(&s_p, AI_STREET_PUNK, 0), 10);
    EXPECT_EQ(progress_on_kill(&s_p, AI_STREET_PUNK, 1), 10 + PROG_XP_FINISHER);
    EXPECT_EQ(s_p.xp, 25);
}

/* B17: R66 (70 + 40 x (L - 1)) replaces R3 (40 + 20 x (L - 1)) */
TEST(prog_level_curve_thresholds) {
    EXPECT_EQ(progress_xp_to_next(1), 70);
    EXPECT_EQ(progress_xp_to_next(2), 110);
    EXPECT_EQ(progress_xp_to_next(9), 390);
    EXPECT_EQ(progress_xp_to_next(19), 790);
    EXPECT_EQ(progress_xp_to_next(PROG_MAX_LEVEL), 0);
    EXPECT_EQ(progress_level_threshold(1), 0);
    EXPECT_EQ(progress_level_threshold(2), 70);
    EXPECT_EQ(progress_level_threshold(3), 180);
    EXPECT_EQ(progress_level_threshold(5), 520);
    EXPECT_EQ(progress_level_threshold(10), 2070);
    EXPECT_EQ(progress_level_threshold(20), 8170);
    for (int l = 1; l < PROG_MAX_LEVEL; l++)
        EXPECT_EQ(progress_level_threshold(l + 1) - progress_level_threshold(l), progress_xp_to_next(l));
}

TEST(prog_level_up_exactly_at_threshold_and_queues) {
    progress_init(&s_p, 1);
    EXPECT_EQ(s_p.level, 1);
    EXPECT_EQ(progress_add_xp(&s_p, progress_level_threshold(2) - 1), 0);
    EXPECT_EQ(s_p.level, 1);
    EXPECT_EQ(progress_add_xp(&s_p, 1), 1);
    EXPECT_EQ(s_p.level, 2);
    EXPECT_EQ(s_p.pending, 1);
    /* one big chunk crosses several levels: each one queues an offer */
    EXPECT_EQ(progress_add_xp(&s_p, progress_level_threshold(5) - progress_level_threshold(2)), 3);   /* level 5 */
    EXPECT_EQ(s_p.level, 5);
    EXPECT_EQ(s_p.pending, 4);
}

TEST(prog_level_caps_at_20) {
    progress_init(&s_p, 1);
    EXPECT_EQ(progress_add_xp(&s_p, 100000), PROG_MAX_LEVEL - 1);
    EXPECT_EQ(s_p.level, PROG_MAX_LEVEL);
    EXPECT_EQ(progress_add_xp(&s_p, 100000), 0);
    EXPECT_EQ(s_p.level, PROG_MAX_LEVEL);
}

/* ---------------- offers */

TEST(prog_upgrade_pool_has_8_to_12) {
    EXPECT(UP_COUNT >= 8 && UP_COUNT <= 12);
    int flags = 0;
    for (int i = 0; i < UP_COUNT; i++) {
        EXPECT(g_upgrades[i].max_stacks >= 1);
        EXPECT(g_upgrades[i].name && g_upgrades[i].desc);
        flags += g_upgrades[i].rarity != RAR_COMMON;
    }
    EXPECT(flags >= 4);   /* not all plain commons */
}

static int offer_distinct(const Progress *p) {
    for (int a = 0; a < p->offer_n; a++)
        for (int b = a + 1; b < p->offer_n; b++)
            if (p->offer[a] == p->offer[b]) return 0;
    return 1;
}

TEST(prog_offer_is_three_distinct_upgrades) {
    for (uint32_t seed = 1; seed < 500; seed++) {
        progress_init(&s_p, seed);
        progress_add_xp(&s_p, progress_level_threshold(2));
        EXPECT_EQ(progress_roll_offer(&s_p), 3);
        EXPECT_EQ(s_p.offer_n, 3);
        EXPECT_EQ(s_p.pending, 0);
        EXPECT(offer_distinct(&s_p));
        for (int k = 0; k < 3; k++) EXPECT(s_p.offer[k] < UP_COUNT);
    }
}

TEST(prog_offer_needs_a_pending_level_and_does_not_reroll) {
    progress_init(&s_p, 7);
    EXPECT_EQ(progress_roll_offer(&s_p), 0);
    EXPECT_EQ(s_p.credits, 0);
    progress_add_xp(&s_p, progress_level_threshold(3));   /* two level-ups */
    EXPECT_EQ(progress_roll_offer(&s_p), 3);
    uint8_t first[3]; memcpy(first, s_p.offer, 3);
    EXPECT_EQ(progress_roll_offer(&s_p), 3);        /* still the same card set on screen */
    EXPECT(memcmp(first, s_p.offer, 3) == 0);
    EXPECT_EQ(s_p.pending, 1);
    EXPECT_EQ(progress_pick(&s_p, 3), 0);           /* out of range */
    EXPECT_EQ(progress_pick(&s_p, 1), 1);
    EXPECT_EQ(s_p.stacks[first[1]], 1);
    EXPECT_EQ(s_p.offer_n, 0);
    EXPECT_EQ(progress_pick(&s_p, 0), 0);           /* nothing on screen */
}

TEST(prog_offers_are_deterministic_by_seed) {
    Progress a, b;
    int differ = 0;
    for (uint32_t seed = 10; seed < 60; seed++) {
        progress_init(&a, seed); progress_init(&b, seed);
        progress_add_xp(&a, 1000); progress_add_xp(&b, 1000);
        for (int r = 0; r < 6; r++) {
            progress_roll_offer(&a); progress_roll_offer(&b);
            EXPECT(memcmp(a.offer, b.offer, 3) == 0);
            progress_pick(&a, r % 3); progress_pick(&b, r % 3);
        }
        Progress c; progress_init(&c, seed + 1000); progress_add_xp(&c, progress_level_threshold(2)); progress_roll_offer(&c);
        progress_init(&a, seed); progress_add_xp(&a, progress_level_threshold(2)); progress_roll_offer(&a);
        differ += memcmp(a.offer, c.offer, 3) != 0;
    }
    EXPECT(differ > 30);   /* other seeds give other offers */
}

TEST(prog_loot_does_not_shift_offers) {
    Progress a, b;
    progress_init(&a, 99); progress_init(&b, 99);
    for (int i = 0; i < 20; i++) progress_roll_drop(&b, AI_STREET_PUNK);
    progress_add_xp(&a, 40); progress_add_xp(&b, 40);
    progress_roll_offer(&a); progress_roll_offer(&b);
    EXPECT(memcmp(a.offer, b.offer, 3) == 0);
}

TEST(prog_maxed_upgrades_are_never_offered_and_pool_runs_dry) {
    progress_init(&s_p, 3);
    int total = 0;
    for (int i = 0; i < UP_COUNT; i++) total += g_upgrades[i].max_stacks;
    progress_add_xp(&s_p, 1000000);
    s_p.pending = total + 2;
    int picks = 0, guard = 0;
    while (picks < total && guard++ < 200) {
        int n = progress_roll_offer(&s_p);
        EXPECT(n >= 1);
        EXPECT(offer_distinct(&s_p));
        for (int k = 0; k < n; k++) EXPECT(s_p.stacks[s_p.offer[k]] < g_upgrades[s_p.offer[k]].max_stacks);
        progress_pick(&s_p, 0);
        picks++;
    }
    for (int i = 0; i < UP_COUNT; i++) EXPECT_EQ(s_p.stacks[i], g_upgrades[i].max_stacks);
    /* exhausted: the level-up turns into credits */
    EXPECT_EQ(s_p.pending, 2);
    EXPECT_EQ(progress_roll_offer(&s_p), 0);
    EXPECT_EQ(s_p.credits, PROG_EMPTY_OFFER_CREDITS);
    EXPECT_EQ(s_p.pending, 1);
}

TEST(prog_short_pool_offers_fewer_cards) {
    progress_init(&s_p, 5);
    for (int i = 0; i < UP_COUNT; i++) s_p.stacks[i] = (uint8_t)g_upgrades[i].max_stacks;
    s_p.stacks[UP_SHARP_EDGE] = 0;
    s_p.stacks[UP_PLATING] = 0;
    s_p.pending = 1;
    EXPECT_EQ(progress_roll_offer(&s_p), 2);
    EXPECT(offer_distinct(&s_p));
    EXPECT((s_p.offer[0] == UP_SHARP_EDGE || s_p.offer[0] == UP_PLATING) &&
           (s_p.offer[1] == UP_SHARP_EDGE || s_p.offer[1] == UP_PLATING));
}

TEST(prog_rarity_weights_hold_over_many_seeds) {
    /* first card of the first offer: P(upgrade) = its weight / sum of weights */
    int count[UP_COUNT] = {0};
    const int N = 20000;
    int wsum = 0;
    for (int i = 0; i < UP_COUNT; i++)
        wsum += g_upgrades[i].rarity == RAR_COMMON ? RARITY_W_COMMON
              : g_upgrades[i].rarity == RAR_RARE ? RARITY_W_RARE : RARITY_W_EPIC;
    for (int s = 0; s < N; s++) {
        progress_init(&s_p, (uint32_t)s * 2654435761u + 1);
        s_p.pending = 1;
        progress_roll_offer(&s_p);
        count[s_p.offer[0]]++;
    }
    int rar[3] = {0}, exp_rar[3] = {0};
    for (int i = 0; i < UP_COUNT; i++) {
        int w = g_upgrades[i].rarity == RAR_COMMON ? RARITY_W_COMMON
              : g_upgrades[i].rarity == RAR_RARE ? RARITY_W_RARE : RARITY_W_EPIC;
        int expect = N * w / wsum;
        EXPECT(count[i] > expect * 80 / 100 && count[i] < expect * 120 / 100);
        rar[g_upgrades[i].rarity] += count[i];
        exp_rar[g_upgrades[i].rarity] += expect;
    }
    for (int r = 0; r < 3; r++) EXPECT(rar[r] > exp_rar[r] * 90 / 100 && rar[r] < exp_rar[r] * 110 / 100);
    EXPECT(rar[RAR_COMMON] > rar[RAR_RARE] && rar[RAR_RARE] > rar[RAR_EPIC]);
}

/* ---------------- loot */

TEST(prog_drops_always_pay_credits_in_range) {
    static const int lo[] = {0, 8, 10, 12, 60}, hi[] = {0, 14, 18, 20, 90};
    progress_init(&s_p, 11);
    for (int k = AI_STREET_PUNK; k <= AI_RAZOR; k++) {
        int mn = 1 << 30, mx = 0;
        for (int i = 0; i < 2000; i++) {
            Drop d = progress_roll_drop(&s_p, (AiKind)k);
            if (d.credits < mn) mn = d.credits;
            if (d.credits > mx) mx = d.credits;
        }
        EXPECT_EQ(mn, lo[k]);
        EXPECT_EQ(mx, hi[k]);
    }
}

TEST(prog_drop_table_rates) {
    /* percent: RAM, HP, weapon, implant per kind (R9) */
    static const int ram[] = {0, 15, 20, 35, 100}, hp[] = {0, 20, 15, 5, 100};
    static const int wpn[] = {0, 2, 4, 0, 25}, imp[] = {0, 1, 1, 3, 20};
    const int N = 20000;
    for (int k = AI_STREET_PUNK; k <= AI_RAZOR; k++) {
        progress_init(&s_p, 1234 + (uint32_t)k);
        int nr = 0, nh = 0, nw = 0, ni = 0;
        for (int i = 0; i < N; i++) {
            Drop d = progress_roll_drop(&s_p, (AiKind)k);
            if (d.ram) { nr++; EXPECT_EQ(d.ram, DROP_RAM); }
            if (d.hp)  { nh++; EXPECT_EQ(d.hp, DROP_HP); }
            nw += d.item.type == ITEM_WEAPON;
            ni += d.item.type == ITEM_IMPLANT;
        }
        int tol = N / 100 + 30;   /* about 1 percent point */
        EXPECT(nr > N * ram[k] / 100 - tol && nr < N * ram[k] / 100 + tol);
        EXPECT(nh > N * hp[k] / 100 - tol && nh < N * hp[k] / 100 + tol);
        EXPECT(nw >= N * wpn[k] / 100 - tol && nw <= N * wpn[k] / 100 + tol);
        EXPECT(ni >= N * imp[k] / 100 - tol && ni <= N * imp[k] / 100 + tol);
        if (wpn[k] == 0) EXPECT_EQ(nw, 0);
    }
}

TEST(prog_rare_drops_are_new_items_or_credits) {
    progress_init(&s_p, 77);
    int got_w = 0, got_i = 0;
    for (int i = 0; i < 400; i++) {
        Drop d = progress_roll_drop(&s_p, AI_RAZOR);
        if (d.item.type == ITEM_WEAPON) {
            EXPECT(d.item.id == PW_MELEE2 || d.item.id == PW_RANGED2);
            EXPECT(!(s_p.weapons_owned & (1u << d.item.id)));
            got_w++;
        }
        if (d.item.type == ITEM_IMPLANT) {
            EXPECT(d.item.id >= 0 && d.item.id < IMP_COUNT);
            EXPECT(!(s_p.implants_owned & (1u << d.item.id)));
            got_i++;
        }
        progress_collect(&s_p, &d);
    }
    EXPECT(got_w == 2 && got_i == IMP_COUNT);
    EXPECT_EQ(s_p.weapons_owned, (1u << PW_KATANA) | (1u << PW_PISTOL) | (1u << PW_MELEE2) | (1u << PW_RANGED2));
    EXPECT_EQ(s_p.implants_owned, (1u << IMP_COUNT) - 1);
    /* everything owned: a rare roll pays credits instead */
    int big = 0;
    for (int i = 0; i < 200; i++) {
        Drop d = progress_roll_drop(&s_p, AI_RAZOR);
        EXPECT_EQ(d.item.type, ITEM_NONE);
        big += d.credits > 90;
    }
    EXPECT(big > 40);
}

TEST(prog_collect_adds_credits_and_items_once) {
    progress_init(&s_p, 1);
    Drop d = {12, DROP_RAM, 0, {ITEM_IMPLANT, IMP_SUBDERMAL}};
    progress_collect(&s_p, &d);
    EXPECT_EQ(s_p.credits, 12);
    EXPECT(s_p.implants_owned & (1u << IMP_SUBDERMAL));
    progress_collect(&s_p, &d);   /* the same implant again: worth credits */
    EXPECT_EQ(s_p.credits, 12 + 12 + 50);
    Drop w = {0, 0, 0, {ITEM_WEAPON, PW_MELEE2}};
    progress_collect(&s_p, &w);
    EXPECT(s_p.weapons_owned & (1u << PW_MELEE2));
    progress_collect(&s_p, &w);
    EXPECT_EQ(s_p.credits, 12 + 12 + 50 + 25);
}

/* ---------------- merchant */

TEST(prog_shop_stock_from_seed) {
    Progress a, b;
    progress_init(&a, 500); progress_init(&b, 500);
    progress_shop_open(&a, 0); progress_shop_open(&b, 0);
    EXPECT(memcmp(&a.shop, &b.shop, sizeof(Shop)) == 0);
    EXPECT_EQ(a.shop.item[0].type, ITEM_MEDKIT);
    EXPECT_EQ(a.shop.item[1].type, ITEM_RAMCHIP);
    EXPECT_EQ(a.shop.item[2].type, ITEM_IMPLANT);
    EXPECT(a.shop.item[3].type == ITEM_WEAPON || a.shop.item[3].type == ITEM_UPCHIP);
    EXPECT_EQ(a.shop.price[0], 30);
    EXPECT_EQ(a.shop.price[1], 25);
    EXPECT_EQ(a.shop.price[2], g_implants[a.shop.item[2].id].price);
    EXPECT_EQ(a.shop.price[3], a.shop.item[3].type == ITEM_WEAPON ? 160 : 120);
    /* deeper areas cost more: +15 % per area */
    progress_init(&b, 500);
    progress_shop_open(&b, 2);
    EXPECT_EQ(b.shop.price[0], 39);
    EXPECT_EQ(b.shop.price[1], 32);
    /* both special kinds show up across seeds; implants are always ones not owned */
    int w = 0, u = 0;
    for (uint32_t s = 1; s < 200; s++) {
        progress_init(&a, s);
        a.implants_owned = 1u << IMP_OD_PHANTOM;
        progress_shop_open(&a, 0);
        EXPECT(a.shop.item[2].id != IMP_OD_PHANTOM);
        w += a.shop.item[3].type == ITEM_WEAPON;
        u += a.shop.item[3].type == ITEM_UPCHIP;
    }
    EXPECT(w > 50 && u > 50);
}

TEST(prog_shop_buy_needs_credits_and_sells_once) {
    progress_init(&s_p, 42);
    ItemRef got;
    EXPECT_EQ(progress_shop_buy(&s_p, 0, &got), BUY_CLOSED);
    progress_shop_open(&s_p, 0);
    s_p.credits = 29;
    EXPECT_EQ(progress_shop_buy(&s_p, 0, &got), BUY_NO_CREDITS);
    EXPECT_EQ(s_p.credits, 29);
    s_p.credits = 30;
    EXPECT_EQ(progress_shop_buy(&s_p, 0, &got), BUY_OK);
    EXPECT_EQ(got.type, ITEM_MEDKIT);
    EXPECT_EQ(s_p.credits, 0);
    EXPECT_EQ(progress_shop_buy(&s_p, 0, &got), BUY_SOLD);
    EXPECT_EQ(progress_shop_buy(&s_p, 4, &got), BUY_EMPTY);
    EXPECT_EQ(progress_shop_buy(&s_p, -1, &got), BUY_EMPTY);
    /* implant goes to the owned list */
    s_p.credits = 1000;
    int id = s_p.shop.item[2].id;
    EXPECT_EQ(progress_shop_buy(&s_p, 2, &got), BUY_OK);
    EXPECT(s_p.implants_owned & (1u << id));
    EXPECT_EQ(s_p.credits, 1000 - g_implants[id].price);
    progress_shop_close(&s_p);
    EXPECT_EQ(progress_shop_buy(&s_p, 1, &got), BUY_CLOSED);
}

TEST(prog_shop_upchip_and_weapon_purchase) {
    int seen_chip = 0, seen_wpn = 0;
    for (uint32_t s = 1; s < 40 && !(seen_chip && seen_wpn); s++) {
        progress_init(&s_p, s);
        progress_shop_open(&s_p, 0);
        s_p.credits = 500;
        ItemRef got;
        ItemRef it = s_p.shop.item[3];
        EXPECT_EQ(progress_shop_buy(&s_p, 3, &got), BUY_OK);
        if (it.type == ITEM_UPCHIP) { seen_chip = 1; EXPECT_EQ(s_p.pending, 1); EXPECT_EQ(progress_roll_offer(&s_p), 3); }
        if (it.type == ITEM_WEAPON) { seen_wpn = 1; EXPECT(s_p.weapons_owned & (1u << it.id)); }
    }
    EXPECT(seen_chip && seen_wpn);
}

TEST(prog_shop_reroll_costs_more_each_time) {
    progress_init(&s_p, 8);
    progress_shop_open(&s_p, 0);
    EXPECT_EQ(progress_shop_reroll_cost(&s_p), 20);
    s_p.credits = 19;
    EXPECT_EQ(progress_shop_reroll(&s_p), 0);
    EXPECT_EQ(s_p.credits, 19);
    s_p.credits = 1000;
    ItemRef got;
    EXPECT_EQ(progress_shop_buy(&s_p, 0, &got), BUY_OK);     /* medkit sold */
    EXPECT_EQ(progress_shop_buy(&s_p, 2, &got), BUY_OK);     /* implant sold */
    int c0 = s_p.credits;
    EXPECT_EQ(progress_shop_reroll(&s_p), 1);
    EXPECT_EQ(s_p.credits, c0 - 20);
    EXPECT_EQ(progress_shop_reroll_cost(&s_p), 35);
    EXPECT(s_p.shop.sold[0]);              /* consumables are not restocked */
    EXPECT(!s_p.shop.sold[2] && !s_p.shop.sold[3]);
    EXPECT(s_p.shop.item[2].id != got.id || s_p.shop.item[2].type != ITEM_IMPLANT);
    EXPECT_EQ(progress_shop_reroll(&s_p), 1);
    EXPECT_EQ(s_p.credits, c0 - 20 - 35);
    /* a new visit starts at the base cost again */
    progress_shop_close(&s_p);
    progress_shop_open(&s_p, 1);
    EXPECT_EQ(progress_shop_reroll_cost(&s_p), 20);
    /* rerolls are deterministic from the seed */
    Progress a, b;
    progress_init(&a, 9); progress_init(&b, 9);
    progress_shop_open(&a, 0); progress_shop_open(&b, 0);
    a.credits = b.credits = 100;
    progress_shop_reroll(&a); progress_shop_reroll(&b);
    EXPECT(memcmp(&a.shop, &b.shop, sizeof(Shop)) == 0);
}

TEST(prog_shop_without_implants_left_shows_empty_slot) {
    progress_init(&s_p, 8);
    s_p.implants_owned = (1u << IMP_COUNT) - 1;
    progress_shop_open(&s_p, 0);
    EXPECT_EQ(s_p.shop.item[2].type, ITEM_NONE);
    s_p.credits = 999;
    ItemRef got;
    EXPECT_EQ(progress_shop_buy(&s_p, 2, &got), BUY_EMPTY);
    EXPECT_EQ(s_p.credits, 999);
}

/* ---------------- cyberware */

TEST(prog_six_implants_two_per_slot) {
    EXPECT_EQ(IMP_COUNT, 6);
    EXPECT_EQ(SLOT_COUNT, 3);
    int per[SLOT_COUNT] = {0};
    for (int i = 0; i < IMP_COUNT; i++) { per[g_implants[i].slot]++; EXPECT(g_implants[i].cost > 0); }
    for (int s = 0; s < SLOT_COUNT; s++) EXPECT_EQ(per[s], 2);
    /* the capacity cannot hold the three most expensive (one per slot) */
    int worst = 0;
    for (int s = 0; s < SLOT_COUNT; s++) {
        int m = 0;
        for (int i = 0; i < IMP_COUNT; i++) if ((int)g_implants[i].slot == s && g_implants[i].cost > m) m = g_implants[i].cost;
        worst += m;
    }
    EXPECT(worst > PROG_CAPACITY);
}

TEST(prog_install_rules) {
    progress_init(&s_p, 1);
    for (int s = 0; s < SLOT_COUNT; s++) EXPECT_EQ(s_p.installed[s], IMP_NONE);
    EXPECT_EQ(progress_install(&s_p, IMP_SCYTHE_ARMS), CW_NOT_OWNED);
    EXPECT_EQ(progress_install(&s_p, (ImplantId)IMP_COUNT), CW_BAD_ID);
    EXPECT_EQ(progress_install(&s_p, (ImplantId)-1), CW_BAD_ID);
    s_p.implants_owned = (1u << IMP_COUNT) - 1;
    EXPECT_EQ(progress_install(&s_p, IMP_SCYTHE_ARMS), CW_OK);
    EXPECT_EQ(s_p.installed[SLOT_KOERPER], IMP_SCYTHE_ARMS);
    EXPECT(progress_has_implant(&s_p, IMP_SCYTHE_ARMS));
    EXPECT_EQ(progress_install(&s_p, IMP_SUBDERMAL), CW_SLOT_TAKEN);
    EXPECT_EQ(progress_install(&s_p, IMP_SCYTHE_ARMS), CW_SLOT_TAKEN);
    EXPECT_EQ(progress_install(&s_p, IMP_WEAKSPOT_OPTIK), CW_OK);     /* 5 + 3 = 8 */
    EXPECT_EQ(progress_capacity_used(&s_p), 8);
    EXPECT_EQ(progress_install(&s_p, IMP_OD_PHANTOM), CW_NO_CAPACITY); /* 8 + 6 = 14 > 12 */
    EXPECT_EQ(s_p.installed[SLOT_NERVEN], IMP_NONE);
    EXPECT_EQ(progress_install(&s_p, IMP_REFLEX_TUNER), CW_OK);       /* 12, exactly full */
    EXPECT_EQ(progress_capacity_used(&s_p), PROG_CAPACITY);
    /* remove: the implant stays owned and frees its capacity */
    EXPECT_EQ(progress_remove(&s_p, SLOT_KOERPER), CW_OK);
    EXPECT_EQ(progress_remove(&s_p, SLOT_KOERPER), CW_EMPTY);
    EXPECT_EQ(progress_remove(&s_p, (CyberSlot)SLOT_COUNT), CW_BAD_ID);
    EXPECT(!progress_has_implant(&s_p, IMP_SCYTHE_ARMS));
    EXPECT(s_p.implants_owned & (1u << IMP_SCYTHE_ARMS));
    EXPECT_EQ(progress_capacity_used(&s_p), 7);
    EXPECT_EQ(progress_install(&s_p, IMP_SUBDERMAL), CW_OK);          /* 11 */
}

/* ---------------- PlayerMods */

TEST(prog_mods_neutral_at_start) {
    PlayerMods m;
    progress_init(&s_p, 1);
    progress_mods(&s_p, &m);
    EXPECT_EQ(m.damage_mul, PM_ONE);
    EXPECT_EQ(m.poise_dmg_mul, PM_ONE);
    EXPECT_EQ(m.move_mul, PM_ONE);
    EXPECT_EQ(m.od_gain_mul, PM_ONE);
    EXPECT_EQ(m.od_drain_mul, PM_ONE);
    EXPECT_EQ(m.od_world_factor, PM_ONE / 4);
    EXPECT_EQ(m.ram_regen_mul, PM_ONE);
    EXPECT_EQ(m.max_hp_bonus + m.ram_max_bonus + m.crit_pct_bonus + m.armor_bonus + m.pistol_mag_bonus +
              m.dash_charge_bonus + m.parry_window_bonus + m.parry_heal + m.finisher_ram_bonus +
              m.od_kill_bonus + m.dash_trail_dmg, 0);
    EXPECT_EQ(m.flags, 0);
}

TEST(prog_mods_each_upgrade_does_its_thing) {
    PlayerMods m;
    progress_init(&s_p, 1);
    s_p.stacks[UP_PARRY_HEAL] = 2;
    s_p.stacks[UP_SHOCK_TRAIL] = 1;
    s_p.stacks[UP_FINISHER_RAM] = 2;
    s_p.stacks[UP_EXT_MAG] = 3;
    s_p.stacks[UP_LONG_OD] = 2;
    s_p.stacks[UP_BULLET_REFLECT] = 1;
    s_p.stacks[UP_KILL_EXTEND] = 1;
    s_p.stacks[UP_HEAVY_WAVE] = 1;
    s_p.stacks[UP_SHARP_EDGE] = 3;
    s_p.stacks[UP_POISE_BREAKER] = 1;
    s_p.stacks[UP_EXTRA_DASH] = 1;
    s_p.stacks[UP_PLATING] = 2;
    progress_mods(&s_p, &m);
    EXPECT_EQ(m.parry_heal, 10);
    EXPECT(m.flags & PMF_PARRY_HEAL);
    EXPECT_EQ(m.dash_trail_dmg, 8);
    EXPECT(m.flags & PMF_SHOCK_TRAIL);
    EXPECT_EQ(m.finisher_ram_bonus, 4);
    EXPECT_EQ(m.pistol_mag_bonus, 12);
    EXPECT_EQ(m.od_drain_mul, PM_ONE * 60 / 100);
    EXPECT(m.flags & PMF_BULLET_REFLECT);
    EXPECT_EQ(m.od_kill_bonus, 10);
    EXPECT(m.flags & PMF_HEAVY_WAVE);
    EXPECT_EQ(m.damage_mul, PM_ONE * 145 / 100);   /* percents add up, they do not compound */
    EXPECT_EQ(m.poise_dmg_mul, PM_ONE * 120 / 100);
    EXPECT_EQ(m.dash_charge_bonus, 1);
    EXPECT_EQ(m.max_hp_bonus, 40);
    EXPECT(!(m.flags & (PMF_WEAKSPOTS | PMF_ARM_BLADE)));
}

TEST(prog_mods_implants_fold_with_upgrades) {
    PlayerMods m;
    progress_init(&s_p, 1);
    s_p.implants_owned = (1u << IMP_COUNT) - 1;
    progress_install(&s_p, IMP_WEAKSPOT_OPTIK);
    progress_install(&s_p, IMP_SUBDERMAL);
    progress_install(&s_p, IMP_REFLEX_TUNER);
    s_p.stacks[UP_PLATING] = 3;
    progress_mods(&s_p, &m);
    EXPECT_EQ(m.crit_pct_bonus, 10);
    EXPECT(m.flags & PMF_WEAKSPOTS);
    EXPECT_EQ(m.armor_bonus, 20);
    EXPECT_EQ(m.max_hp_bonus, 60 + 10);
    EXPECT_EQ(m.move_mul, PM_ONE * 95 / 100);
    EXPECT_EQ(m.parry_window_bonus, 1);
    EXPECT_EQ(m.od_world_factor, PM_ONE / 4);
    /* other loadout: data optics, scythe arms, Phantom core, with long overdrive */
    progress_remove(&s_p, SLOT_OPTIK); progress_remove(&s_p, SLOT_KOERPER); progress_remove(&s_p, SLOT_NERVEN);
    EXPECT_EQ(progress_install(&s_p, IMP_DATA_OPTIK), CW_OK);
    EXPECT_EQ(progress_install(&s_p, IMP_OD_PHANTOM), CW_OK);
    EXPECT_EQ(progress_install(&s_p, IMP_SCYTHE_ARMS), CW_NO_CAPACITY);   /* 3 + 6 + 5 */
    s_p.stacks[UP_LONG_OD] = 1;
    s_p.stacks[UP_POISE_BREAKER] = 2;
    progress_mods(&s_p, &m);
    EXPECT_EQ(m.ram_max_bonus, 4);
    EXPECT_EQ(m.ram_regen_mul, PM_ONE * 3 / 2);
    EXPECT_EQ(m.od_world_factor, PM_ONE * 15 / 100);
    EXPECT_EQ(m.od_drain_mul, PM_ONE * 105 / 100);   /* -20 % + 25 % */
    EXPECT_EQ(m.poise_dmg_mul, PM_ONE * 140 / 100);
    EXPECT(!(m.flags & PMF_ARM_BLADE));
    progress_remove(&s_p, SLOT_OPTIK);
    EXPECT_EQ(progress_install(&s_p, IMP_SCYTHE_ARMS), CW_OK);           /* 6 + 5 = 11 */
    progress_mods(&s_p, &m);
    EXPECT(m.flags & PMF_ARM_BLADE);
    EXPECT_EQ(m.poise_dmg_mul, PM_ONE * 155 / 100);
    EXPECT_EQ(m.ram_max_bonus, 0);
}

TEST(prog_mods_are_capped) {
    PlayerMods m;
    progress_init(&s_p, 1);
    /* stacks beyond the table (a future upgrade source) must still hit the caps */
    s_p.stacks[UP_SHARP_EDGE] = 20;
    s_p.stacks[UP_POISE_BREAKER] = 20;
    s_p.stacks[UP_LONG_OD] = 10;
    s_p.stacks[UP_PLATING] = 10;
    s_p.implants_owned = (1u << IMP_COUNT) - 1;
    progress_install(&s_p, IMP_SCYTHE_ARMS);
    progress_install(&s_p, IMP_WEAKSPOT_OPTIK);
    progress_install(&s_p, IMP_REFLEX_TUNER);
    progress_mods(&s_p, &m);
    EXPECT_EQ(m.damage_mul, PM_DAMAGE_MAX);
    EXPECT_EQ(m.poise_dmg_mul, PM_POISE_MAX);
    EXPECT_EQ(m.od_drain_mul, PM_DRAIN_MIN);
    EXPECT_EQ(m.max_hp_bonus, PM_MAX_HP_MAX);
    EXPECT(m.move_mul >= PM_MOVE_MIN && m.move_mul <= PM_MOVE_MAX);
    EXPECT(m.crit_pct_bonus <= PM_CRIT_MAX);
    EXPECT(m.parry_window_bonus <= PM_PARRY_WIN_MAX);
}

/* ---------------- save / restore */

static void busy_run(Progress *p, uint32_t seed) {
    progress_init(p, seed);
    for (int i = 0; i < 60; i++) {
        AiKind k = (AiKind)(AI_STREET_PUNK + i % 4);
        progress_on_kill(p, k, i % 5 == 0);
        Drop d = progress_roll_drop(p, k);
        progress_collect(p, &d);
    }
    progress_roll_offer(p);
    progress_pick(p, 1);
    progress_roll_offer(p);          /* leave one offer on screen */
    p->implants_owned |= (1u << IMP_DATA_OPTIK) | (1u << IMP_REFLEX_TUNER);
    progress_install(p, IMP_DATA_OPTIK);
    progress_install(p, IMP_REFLEX_TUNER);
    progress_shop_open(p, 3);
    p->credits += 500;
    ItemRef got;
    progress_shop_buy(p, 1, &got);
    progress_shop_reroll(p);
}

TEST(prog_save_roundtrip_restores_everything) {
    Progress a, b;
    busy_run(&a, 2024);
    uint8_t buf[PROG_SAVE_SIZE + 8];
    EXPECT_EQ(progress_serialize(&a, buf, PROG_SAVE_SIZE - 1), 0);
    int n = progress_serialize(&a, buf, sizeof(buf));
    EXPECT_EQ(n, PROG_SAVE_SIZE);
    EXPECT_EQ(buf[0], PROG_SAVE_VERSION);
    memset(&b, 0xAB, sizeof(b));
    EXPECT_EQ(progress_deserialize(&b, buf, n), PROG_SAVE_SIZE);
    EXPECT_EQ(b.level, a.level); EXPECT_EQ(b.xp, a.xp); EXPECT_EQ(b.credits, a.credits);
    EXPECT_EQ(b.pending, a.pending);
    EXPECT(memcmp(b.stacks, a.stacks, UP_COUNT) == 0);
    EXPECT_EQ(b.offer_n, a.offer_n);
    EXPECT(memcmp(b.offer, a.offer, a.offer_n) == 0);
    EXPECT_EQ(b.implants_owned, a.implants_owned);
    EXPECT(memcmp(b.installed, a.installed, SLOT_COUNT) == 0);
    EXPECT_EQ(b.weapons_owned, a.weapons_owned);
    EXPECT_EQ(b.rng_offer, a.rng_offer); EXPECT_EQ(b.rng_loot, a.rng_loot); EXPECT_EQ(b.rng_shop, a.rng_shop);
    EXPECT(memcmp(&b.shop, &a.shop, sizeof(Shop)) == 0);
    /* same future after the restore */
    PlayerMods ma, mb;
    progress_mods(&a, &ma); progress_mods(&b, &mb);
    EXPECT(memcmp(&ma, &mb, sizeof(ma)) == 0);
    progress_pick(&a, 0); progress_pick(&b, 0);
    progress_add_xp(&a, 500); progress_add_xp(&b, 500);
    progress_roll_offer(&a); progress_roll_offer(&b);
    EXPECT(memcmp(a.offer, b.offer, 3) == 0);
    Drop da = progress_roll_drop(&a, AI_RAZOR), db = progress_roll_drop(&b, AI_RAZOR);
    EXPECT(memcmp(&da, &db, sizeof(Drop)) == 0);
    /* serialising twice gives the same bytes */
    uint8_t buf2[PROG_SAVE_SIZE];
    busy_run(&a, 2024);
    progress_serialize(&a, buf2, sizeof(buf2));
    EXPECT(memcmp(buf, buf2, PROG_SAVE_SIZE) == 0);
}

TEST(prog_save_rejects_bad_data_and_leaves_state) {
    Progress a, b;
    busy_run(&a, 31);
    uint8_t buf[PROG_SAVE_SIZE];
    progress_serialize(&a, buf, sizeof(buf));
    progress_init(&b, 5);
    Progress keep = b;
    EXPECT_EQ(progress_deserialize(&b, buf, PROG_SAVE_SIZE - 1), 0);   /* short */
    uint8_t bad[PROG_SAVE_SIZE];
    memcpy(bad, buf, sizeof(bad)); bad[0] = PROG_SAVE_VERSION + 1;
    EXPECT_EQ(progress_deserialize(&b, bad, PROG_SAVE_SIZE), 0);        /* unknown version */
    EXPECT(memcmp(&b, &keep, sizeof(b)) == 0);
    /* corrupt fields: level, an upgrade over its max, an implant in the wrong slot, over capacity */
    int rejected = 0;
    for (int off = 1; off < PROG_SAVE_SIZE; off++) {
        memcpy(bad, buf, sizeof(bad));
        bad[off] = 0xFF;
        Progress c = keep;
        if (progress_deserialize(&c, bad, PROG_SAVE_SIZE) == 0) {
            rejected++;
            EXPECT(memcmp(&c, &keep, sizeof(c)) == 0);
        }
    }
    EXPECT(rejected >= 20);
    memcpy(bad, buf, sizeof(bad));
    Progress c = keep;
    EXPECT_EQ(progress_deserialize(&c, bad, PROG_SAVE_SIZE), PROG_SAVE_SIZE);
}

TEST(prog_pick_never_goes_over_max) {
    progress_init(&s_p, 1);
    s_p.stacks[UP_EXTRA_DASH] = 1;              /* maxed */
    s_p.offer[0] = UP_EXTRA_DASH;               /* a stale offer, e.g. from an old save */
    s_p.offer_n = 1;
    EXPECT_EQ(progress_pick(&s_p, 0), 1);
    EXPECT_EQ(s_p.stacks[UP_EXTRA_DASH], 1);
}

TEST(prog_rare_roll_for_owned_items_pays_fixed_credits) {
    /* same seed, one run owns everything: every weapon roll pays +25, every implant roll +50 */
    Progress fresh, full;
    progress_init(&fresh, 4242); progress_init(&full, 4242);
    full.implants_owned = (1u << IMP_COUNT) - 1;
    full.weapons_owned = (1u << PW_COUNT) - 1;
    int nw = 0, ni = 0;
    for (int i = 0; i < 300; i++) {
        Drop a = progress_roll_drop(&fresh, AI_RAZOR), b = progress_roll_drop(&full, AI_RAZOR);
        EXPECT_EQ(b.item.type, ITEM_NONE);
        EXPECT_EQ(a.ram, b.ram);
        EXPECT_EQ(a.hp, b.hp);
        int extra = a.item.type == ITEM_WEAPON ? 25 : a.item.type == ITEM_IMPLANT ? 50 : 0;
        nw += a.item.type == ITEM_WEAPON;
        ni += a.item.type == ITEM_IMPLANT;
        EXPECT_EQ(b.credits, a.credits + extra);
    }
    EXPECT(nw > 30 && ni > 30);
}

TEST(prog_save_rejects_each_broken_rule) {
    Progress a;
    busy_run(&a, 77);
    uint8_t buf[PROG_SAVE_SIZE], bad[PROG_SAVE_SIZE];
    progress_serialize(&a, buf, sizeof(buf));
    Progress c;
    /* an upgrade stacked over its max */
    memcpy(bad, buf, sizeof(bad)); bad[11 + UP_EXTRA_DASH] = 2;
    EXPECT_EQ(progress_deserialize(&c, bad, PROG_SAVE_SIZE), 0);
    /* XP that does not fit the level (one level too low and too high) */
    Progress x = a;
    x.level = a.level + 1;
    progress_serialize(&x, bad, sizeof(bad));
    EXPECT_EQ(progress_deserialize(&c, bad, PROG_SAVE_SIZE), 0);
    x.level = a.level - 1;
    progress_serialize(&x, bad, sizeof(bad));
    EXPECT_EQ(progress_deserialize(&c, bad, PROG_SAVE_SIZE), 0);
    /* an implant in the wrong slot, not owned, or over the capacity */
    x = a;
    x.installed[SLOT_OPTIK] = IMP_SUBDERMAL;
    progress_serialize(&x, bad, sizeof(bad));
    EXPECT_EQ(progress_deserialize(&c, bad, PROG_SAVE_SIZE), 0);
    x = a;
    x.implants_owned = 0;
    progress_serialize(&x, bad, sizeof(bad));
    EXPECT_EQ(progress_deserialize(&c, bad, PROG_SAVE_SIZE), 0);
    x = a;
    x.implants_owned = (1u << IMP_COUNT) - 1;
    x.installed[SLOT_OPTIK] = IMP_WEAKSPOT_OPTIK;
    x.installed[SLOT_KOERPER] = IMP_SCYTHE_ARMS;
    x.installed[SLOT_NERVEN] = IMP_OD_PHANTOM;   /* 3 + 5 + 6 = 14 */
    progress_serialize(&x, bad, sizeof(bad));
    EXPECT_EQ(progress_deserialize(&c, bad, PROG_SAVE_SIZE), 0);
    x.installed[SLOT_NERVEN] = IMP_REFLEX_TUNER;  /* 12: fine */
    progress_serialize(&x, bad, sizeof(bad));
    EXPECT_EQ(progress_deserialize(&c, bad, PROG_SAVE_SIZE), PROG_SAVE_SIZE);
    /* a duplicate card in the offer */
    x = a;
    x.offer_n = 2; x.offer[0] = x.offer[1] = UP_PLATING;
    progress_serialize(&x, bad, sizeof(bad));
    EXPECT_EQ(progress_deserialize(&c, bad, PROG_SAVE_SIZE), 0);
}
