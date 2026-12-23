/* B21 vendor rules (src/progress/vendor.c, R81-R95 in docs/PROGRESSION_SPEC.md 12): Chromeklinik,
 * Waffenhaendler, Black Market. Offers, prices, effects, drawbacks, no purchase without credits. */
#include <string.h>
#include "test.h"
#include "progress/progress.h"

static Progress s_v;

static void fresh(int credits) {
    progress_init(&s_v, 99);
    s_v.credits = credits;
}

/* a failed purchase changes nothing at all */
#define EXPECT_UNCHANGED(call, want) do { Progress keep_ = s_v; EXPECT_EQ((call), (want)); \
    EXPECT(memcmp(&keep_, &s_v, sizeof(s_v)) == 0); } while (0)

/* ------------------------------------------------------------------ clinic */

TEST(vendor_clinic_tier_upgrade_prices_and_rules) {
    fresh(1000);
    EXPECT_EQ(vendor_tier_price(&s_v, IMP_SUBDERMAL), PRICE_TIER_MK2);
    EXPECT_UNCHANGED(vendor_upgrade_tier(&s_v, IMP_SUBDERMAL), VEND_NOT_OWNED);
    EXPECT_UNCHANGED(vendor_upgrade_tier(&s_v, IMP_COUNT), VEND_BAD);
    EXPECT_UNCHANGED(vendor_upgrade_tier(&s_v, -1), VEND_BAD);
    s_v.implants_owned |= 1u << IMP_SUBDERMAL;
    EXPECT_EQ(vendor_upgrade_tier(&s_v, IMP_SUBDERMAL), VEND_OK);
    EXPECT_EQ(s_v.imp_tier[IMP_SUBDERMAL], 1);
    EXPECT_EQ(s_v.credits, 1000 - PRICE_TIER_MK2);
    EXPECT_EQ(vendor_tier_price(&s_v, IMP_SUBDERMAL), PRICE_TIER_MK3);
    EXPECT_EQ(vendor_upgrade_tier(&s_v, IMP_SUBDERMAL), VEND_OK);
    EXPECT_EQ(s_v.imp_tier[IMP_SUBDERMAL], IMP_TIER_MAX);
    EXPECT_EQ(vendor_tier_price(&s_v, IMP_SUBDERMAL), 0);
    EXPECT_UNCHANGED(vendor_upgrade_tier(&s_v, IMP_SUBDERMAL), VEND_MAXED);
    EXPECT_EQ(s_v.credits, 1000 - PRICE_TIER_MK2 - PRICE_TIER_MK3);
    /* not enough credits */
    s_v.implants_owned |= 1u << IMP_DATA_OPTIK;
    s_v.credits = PRICE_TIER_MK2 - 1;
    EXPECT_UNCHANGED(vendor_upgrade_tier(&s_v, IMP_DATA_OPTIK), VEND_NO_CREDITS);
    s_v.credits = PRICE_TIER_MK2;
    EXPECT_EQ(vendor_upgrade_tier(&s_v, IMP_DATA_OPTIK), VEND_OK);
    EXPECT_EQ(s_v.credits, 0);
}

/* R82: every tier makes its implant stronger; Phantom's drawback shrinks */
TEST(vendor_clinic_tiers_strengthen_each_implant) {
    PlayerMods m0, m1, m2;
    for (int i = 0; i < IMP_COUNT; i++) {
        fresh(0);
        s_v.implants_owned = (uint8_t)(1u << i);
        EXPECT_EQ(progress_install(&s_v, (ImplantId)i), CW_OK);
        progress_mods(&s_v, &m0);
        s_v.imp_tier[i] = 1;
        progress_mods(&s_v, &m1);
        s_v.imp_tier[i] = 2;
        progress_mods(&s_v, &m2);
        EXPECT(memcmp(&m0, &m1, sizeof(m0)) != 0);
        EXPECT(memcmp(&m1, &m2, sizeof(m1)) != 0);
    }
    fresh(0);
    s_v.implants_owned = (1u << IMP_COUNT) - 1;
    s_v.cap_bonus = CLINIC_CAP_BONUS;                                  /* 4 + 6 + 3 = 13 needs the clinic's +4 */
    progress_install(&s_v, IMP_SUBDERMAL);
    progress_install(&s_v, IMP_OD_PHANTOM);
    progress_install(&s_v, IMP_WEAKSPOT_OPTIK);
    s_v.imp_tier[IMP_SUBDERMAL] = s_v.imp_tier[IMP_OD_PHANTOM] = s_v.imp_tier[IMP_WEAKSPOT_OPTIK] = 2;
    progress_mods(&s_v, &m2);
    EXPECT_EQ(m2.armor_bonus, 40);
    EXPECT_EQ(m2.max_hp_bonus, 20);
    EXPECT_EQ(m2.crit_pct_bonus, 20);
    EXPECT_EQ(m2.od_world_factor, PM_ONE * 9 / 100);
    EXPECT_EQ(m2.od_drain_mul, PM_ONE * 105 / 100);
    /* the tier of an implant that is not installed does nothing */
    progress_remove(&s_v, SLOT_KOERPER);
    progress_mods(&s_v, &m1);
    EXPECT_EQ(m1.armor_bonus, 0);
}

TEST(vendor_clinic_swap_replaces_the_slot_in_one_step) {
    fresh(0);
    s_v.implants_owned = 0xff & ((1u << IMP_COUNT) - 1);
    EXPECT_EQ(progress_swap(&s_v, IMP_DATA_OPTIK), CW_OK);            /* empty slot: a plain install */
    EXPECT_EQ(s_v.installed[SLOT_OPTIK], IMP_DATA_OPTIK);
    EXPECT_EQ(progress_swap(&s_v, IMP_WEAKSPOT_OPTIK), CW_OK);
    EXPECT_EQ(s_v.installed[SLOT_OPTIK], IMP_WEAKSPOT_OPTIK);
    EXPECT((s_v.implants_owned >> IMP_DATA_OPTIK) & 1);                /* the old one stays owned */
    /* capacity is counted after the swap: 3 + 5 + 4 = 12; Phantom (6) for Reflex (4) would be 14 */
    EXPECT_EQ(progress_swap(&s_v, IMP_SCYTHE_ARMS), CW_OK);
    EXPECT_EQ(progress_swap(&s_v, IMP_REFLEX_TUNER), CW_OK);
    Progress keep = s_v;
    EXPECT_EQ(progress_swap(&s_v, IMP_OD_PHANTOM), CW_NO_CAPACITY);
    EXPECT(memcmp(&keep, &s_v, sizeof(s_v)) == 0);
    s_v.implants_owned &= (uint8_t)~(1u << IMP_SUBDERMAL);
    EXPECT_EQ(progress_swap(&s_v, IMP_SUBDERMAL), CW_NOT_OWNED);
    EXPECT_EQ(progress_swap(&s_v, (ImplantId)IMP_COUNT), CW_BAD_ID);
    keep = s_v;
    EXPECT_EQ(progress_swap(&s_v, IMP_SCYTHE_ARMS), CW_OK);           /* already in: nothing changes */
    EXPECT(memcmp(&keep, &s_v, sizeof(s_v)) == 0);
}

TEST(vendor_clinic_capacity_once_per_run) {
    fresh(PRICE_CAPACITY - 1);
    EXPECT_EQ(progress_capacity(&s_v), PROG_CAPACITY);
    EXPECT_UNCHANGED(vendor_buy_capacity(&s_v), VEND_NO_CREDITS);
    s_v.credits = 2 * PRICE_CAPACITY;
    EXPECT_EQ(vendor_buy_capacity(&s_v), VEND_OK);
    EXPECT_EQ(s_v.credits, PRICE_CAPACITY);
    EXPECT_EQ(progress_capacity(&s_v), PROG_CAPACITY + CLINIC_CAP_BONUS);
    EXPECT_UNCHANGED(vendor_buy_capacity(&s_v), VEND_OWNED);
    /* 3 + 5 + 6 = 14 fits now */
    s_v.implants_owned = (1u << IMP_COUNT) - 1;
    EXPECT_EQ(progress_install(&s_v, IMP_WEAKSPOT_OPTIK), CW_OK);
    EXPECT_EQ(progress_install(&s_v, IMP_SCYTHE_ARMS), CW_OK);
    EXPECT_EQ(progress_install(&s_v, IMP_OD_PHANTOM), CW_OK);
    EXPECT_EQ(progress_capacity_used(&s_v), 14);
}

TEST(vendor_clinic_heal_costs_one_credit_per_hp) {
    EXPECT_EQ(vendor_heal_price(100, 100), 0);
    EXPECT_EQ(vendor_heal_price(95, 100), CLINIC_HEAL_MIN);
    EXPECT_EQ(vendor_heal_price(40, 100), 60);
    EXPECT_EQ(vendor_heal_price(0, 130), 130);
    fresh(59);
    int hp = 40;
    EXPECT_UNCHANGED(vendor_heal(&s_v, &hp, 100), VEND_NO_CREDITS);
    EXPECT_EQ(hp, 40);
    s_v.credits = 61;
    EXPECT_EQ(vendor_heal(&s_v, &hp, 100), VEND_OK);
    EXPECT_EQ(hp, 100);
    EXPECT_EQ(s_v.credits, 1);
    EXPECT_UNCHANGED(vendor_heal(&s_v, &hp, 100), VEND_FULL_HP);
}

/* ------------------------------------------------------------------ weapons dealer */

TEST(vendor_weapons_buy_and_own) {
    fresh(PRICE_DEALER_WEAPON - 1);
    EXPECT_EQ(vendor_weapon_price(&s_v, PW_KATANA), 0);                /* owned from the start */
    EXPECT_EQ(vendor_weapon_price(&s_v, PW_PISTOL), 0);
    EXPECT_EQ(vendor_weapon_price(&s_v, PW_MELEE2), PRICE_DEALER_WEAPON);
    EXPECT_EQ(vendor_weapon_price(&s_v, PW_RANGED2), PRICE_DEALER_WEAPON);
    EXPECT(PRICE_DEALER_WEAPON < 160);                                  /* cheaper than the merchant */
    EXPECT_UNCHANGED(vendor_buy_weapon(&s_v, PW_RANGED2), VEND_NO_CREDITS);
    EXPECT_UNCHANGED(vendor_buy_weapon(&s_v, PW_PISTOL), VEND_OWNED);
    EXPECT_UNCHANGED(vendor_buy_weapon(&s_v, PW_COUNT), VEND_BAD);
    s_v.credits = PRICE_DEALER_WEAPON;
    EXPECT_EQ(vendor_buy_weapon(&s_v, PW_RANGED2), VEND_OK);
    EXPECT((s_v.weapons_owned >> PW_RANGED2) & 1);
    EXPECT_EQ(s_v.credits, 0);
    EXPECT_EQ(vendor_weapon_price(&s_v, PW_RANGED2), 0);
}

TEST(vendor_weapons_mods_once_each_with_clear_effects) {
    for (int k = 0; k < WM_COUNT; k++) {
        EXPECT(g_wmods[k].name && g_wmods[k].desc && g_wmods[k].price >= 60 && g_wmods[k].price <= 200);
        for (int j = 0; j < k; j++) EXPECT(strcmp(g_wmods[j].name, g_wmods[k].name) != 0);
    }
    PlayerMods base, m;
    fresh(0);
    progress_mods(&s_v, &base);
    EXPECT_EQ(base.reload_pct, 0);
    fresh(1000);
    EXPECT_UNCHANGED(vendor_buy_mod(&s_v, WM_COUNT), VEND_BAD);
    int spent = 0;
    for (int k = 0; k < WM_COUNT; k++) {
        EXPECT_EQ(vendor_buy_mod(&s_v, k), VEND_OK);
        spent += g_wmods[k].price;
        EXPECT_UNCHANGED(vendor_buy_mod(&s_v, k), VEND_OWNED);
    }
    EXPECT_EQ(s_v.credits, 1000 - spent);
    progress_mods(&s_v, &m);
    EXPECT_EQ(m.damage_mul, PM_ONE * 110 / 100);                       /* Keramik-Schliff +10 % */
    EXPECT_EQ(m.poise_dmg_mul, PM_ONE * 120 / 100);                    /* Wuchtkern +20 % */
    EXPECT_EQ(m.pistol_mag_bonus, 4);                                  /* Trommel XL +4 */
    EXPECT_EQ(m.reload_pct, 40);                                       /* Schnelllader 40 % */
    EXPECT_EQ(m.crit_pct_bonus, 10);                                   /* Hohlspitz +10 % */
    fresh(g_wmods[WM_DRUM].price - 1);
    EXPECT_UNCHANGED(vendor_buy_mod(&s_v, WM_DRUM), VEND_NO_CREDITS);
}

/* ------------------------------------------------------------------ black market */

TEST(vendor_blackmarket_curses_bring_their_drawback) {
    PlayerMods m;
    fresh(1000);
    EXPECT_UNCHANGED(vendor_buy_curse(&s_v, CU_COUNT), VEND_BAD);
    EXPECT_EQ(vendor_buy_curse(&s_v, CU_BERSERK), VEND_OK);
    EXPECT_EQ(s_v.credits, 1000 - g_curses[CU_BERSERK].price);
    EXPECT_UNCHANGED(vendor_buy_curse(&s_v, CU_BERSERK), VEND_OWNED);
    progress_mods(&s_v, &m);
    EXPECT_EQ(m.damage_mul, PM_ONE * 130 / 100);
    EXPECT_EQ(m.max_hp_bonus, -20);                                    /* the drawback */
    s_v.stacks[UP_PLATING] = 2;                                        /* +40 plating: +20 in all */
    progress_mods(&s_v, &m);
    EXPECT_EQ(m.max_hp_bonus, 20);
    fresh(1000);
    EXPECT_EQ(vendor_buy_curse(&s_v, CU_ADRENALINE), VEND_OK);
    progress_mods(&s_v, &m);
    EXPECT_EQ(m.move_mul, PM_ONE * 115 / 100);
    EXPECT_EQ(m.dash_charge_bonus, 1);
    EXPECT_EQ(m.od_drain_mul, PM_ONE * 130 / 100);                     /* the drawback */
    fresh(1000);
    EXPECT_EQ(vendor_buy_curse(&s_v, CU_BLOODCODE), VEND_OK);
    progress_mods(&s_v, &m);
    EXPECT(m.flags & PMF_BLOOD_HACK);
    fresh(g_curses[CU_BLOODCODE].price - 1);
    EXPECT_UNCHANGED(vendor_buy_curse(&s_v, CU_BLOODCODE), VEND_NO_CREDITS);
    /* the minimum holds whatever comes */
    fresh(0);
    s_v.curses = 0xff & ((1u << CU_COUNT) - 1);
    progress_mods(&s_v, &m);
    EXPECT(m.max_hp_bonus >= PM_MAX_HP_MIN);
}

TEST(vendor_blackmarket_box_once_per_visit_deterministic) {
    Progress a, b;
    progress_init(&a, 7); progress_init(&b, 7);
    a.credits = b.credits = PRICE_BOX - 1;
    ItemRef got; int cr; BoxOutcome o;
    Progress keep = a;
    EXPECT_EQ(vendor_open_box(&a, &got, &cr, &o), VEND_NO_CREDITS);
    EXPECT(memcmp(&keep, &a, sizeof(a)) == 0);
    a.credits = b.credits = 500;
    ItemRef g2; int c2; BoxOutcome o2;
    EXPECT_EQ(vendor_open_box(&a, &got, &cr, &o), VEND_OK);
    EXPECT_EQ(vendor_open_box(&b, &g2, &c2, &o2), VEND_OK);
    EXPECT_EQ(o, o2); EXPECT_EQ(cr, c2); EXPECT_EQ(got.type, g2.type); EXPECT_EQ(got.id, g2.id);
    keep = a;
    EXPECT_EQ(vendor_open_box(&a, &got, &cr, &o), VEND_USED);
    EXPECT(memcmp(&keep, &a, sizeof(a)) == 0);
    vendor_visit(&a);
    EXPECT_EQ(a.box_used, 0);
    /* over many seeds every outcome happens; what it pays is in the box's rules */
    int seen[5] = { 0 }, bad = 0;
    long paid = 0;
    for (uint32_t s = 1; s <= 2000; s++) {
        progress_init(&a, s);
        a.credits = PRICE_BOX;
        int pending = a.pending;
        if (vendor_open_box(&a, &got, &cr, &o) != VEND_OK || o > BOX_UPCHIP) { bad++; continue; }
        seen[o]++;
        paid += cr;
        if (a.credits != cr) bad++;
        switch (o) {
        case BOX_NOTHING: if (cr || got.type != ITEM_NONE) bad++; break;
        case BOX_CREDITS: if (cr < 30 || cr > 150 || got.type != ITEM_NONE) bad++; break;
        case BOX_IMPLANT: if (got.type != ITEM_IMPLANT || !((a.implants_owned >> got.id) & 1)) bad++; break;
        case BOX_WEAPON:  if (got.type != ITEM_WEAPON || !((a.weapons_owned >> got.id) & 1) || got.id < PW_MELEE2) bad++; break;
        case BOX_UPCHIP:  if (got.type != ITEM_UPCHIP || a.pending != pending + 1) bad++; break;
        }
    }
    EXPECT_EQ(bad, 0);
    for (int k = 0; k < 5; k++) EXPECT(seen[k] > 100);
    EXPECT(paid / 2000 < PRICE_BOX);                                   /* the house wins on credits */
    /* owning everything turns items into credits */
    progress_init(&a, 3);
    a.implants_owned = (1u << IMP_COUNT) - 1;
    a.weapons_owned = (1u << PW_COUNT) - 1;
    for (uint32_t s = 0; s < 300; s++) {
        a.credits = PRICE_BOX; a.box_used = 0;
        vendor_open_box(&a, &got, &cr, &o);
        if (o == BOX_IMPLANT && (cr != BOX_DUP_IMPLANT_CR || got.type != ITEM_NONE)) bad++;
        if (o == BOX_WEAPON && (cr != BOX_DUP_WEAPON_CR || got.type != ITEM_NONE)) bad++;
    }
    EXPECT_EQ(bad, 0);
}

TEST(vendor_blackmarket_sells_upgrades_back) {
    EXPECT_EQ(vendor_sell_price(UP_PLATING), SELL_COMMON);
    EXPECT_EQ(vendor_sell_price(UP_PARRY_HEAL), SELL_RARE);
    EXPECT_EQ(vendor_sell_price(UP_HEAVY_WAVE), SELL_EPIC);
    EXPECT_EQ(vendor_sell_price(UP_COUNT), 0);
    fresh(0);
    EXPECT_UNCHANGED(vendor_sell_upgrade(&s_v, UP_PLATING), VEND_NOT_OWNED);
    EXPECT_UNCHANGED(vendor_sell_upgrade(&s_v, -1), VEND_BAD);
    s_v.stacks[UP_PLATING] = 2;
    s_v.stacks[UP_HEAVY_WAVE] = 1;
    EXPECT_EQ(vendor_sell_upgrade(&s_v, UP_PLATING), VEND_OK);
    EXPECT_EQ(s_v.stacks[UP_PLATING], 1);
    EXPECT_EQ(vendor_sell_upgrade(&s_v, UP_HEAVY_WAVE), VEND_OK);
    EXPECT_EQ(s_v.stacks[UP_HEAVY_WAVE], 0);
    EXPECT_EQ(s_v.credits, SELL_COMMON + SELL_EPIC);
    PlayerMods m;
    progress_mods(&s_v, &m);
    EXPECT_EQ(m.max_hp_bonus, 20);
    EXPECT(!(m.flags & PMF_HEAVY_WAVE));
}

/* every price is in reach of a run (about 1500 CR earned per won run in the B20 gate) */
TEST(vendor_prices_fit_the_income) {
    int total = PRICE_TIER_MK2 + PRICE_TIER_MK3 + PRICE_CAPACITY + 2 * PRICE_DEALER_WEAPON + PRICE_BOX;
    for (int k = 0; k < WM_COUNT; k++) total += g_wmods[k].price;
    for (int k = 0; k < CU_COUNT; k++) {
        total += g_curses[k].price;
        EXPECT(g_curses[k].name && g_curses[k].desc && g_curses[k].price >= 60 && g_curses[k].price <= 200);
    }
    EXPECT(total > 1500);                                              /* no run buys everything */
    EXPECT(PRICE_BOX < PRICE_TIER_MK2 && PRICE_TIER_MK2 < PRICE_TIER_MK3);
}

/* ------------------------------------------------------------------ save */

TEST(vendor_state_survives_the_save) {
    Progress a, b;
    progress_init(&a, 11);
    a.implants_owned = (1u << IMP_SUBDERMAL) | (1u << IMP_DATA_OPTIK);
    a.imp_tier[IMP_SUBDERMAL] = 2;
    a.imp_tier[IMP_DATA_OPTIK] = 1;
    a.cap_bonus = CLINIC_CAP_BONUS;
    a.wmods = (1u << WM_DRUM) | (1u << WM_HOLLOW);
    a.curses = 1u << CU_BLOODCODE;
    a.box_used = 1;
    uint8_t buf[PROG_SAVE_SIZE];
    EXPECT_EQ(progress_serialize(&a, buf, sizeof(buf)), PROG_SAVE_SIZE);
    EXPECT_EQ(PROG_SAVE_VERSION, 2);
    memset(&b, 0, sizeof(b));
    EXPECT_EQ(progress_deserialize(&b, buf, PROG_SAVE_SIZE), PROG_SAVE_SIZE);
    EXPECT(memcmp(a.imp_tier, b.imp_tier, IMP_COUNT) == 0);
    EXPECT_EQ(b.cap_bonus, a.cap_bonus);
    EXPECT_EQ(b.wmods, a.wmods);
    EXPECT_EQ(b.curses, a.curses);
    EXPECT_EQ(b.box_used, 1);
    /* broken vendor state is rejected */
    Progress x = a;
    x.imp_tier[IMP_SUBDERMAL] = 3;
    progress_serialize(&x, buf, sizeof(buf));
    EXPECT_EQ(progress_deserialize(&b, buf, PROG_SAVE_SIZE), 0);
    x = a;
    x.imp_tier[IMP_SCYTHE_ARMS] = 1;                                   /* not owned */
    progress_serialize(&x, buf, sizeof(buf));
    EXPECT_EQ(progress_deserialize(&b, buf, PROG_SAVE_SIZE), 0);
    x = a;
    x.cap_bonus = 3;
    progress_serialize(&x, buf, sizeof(buf));
    EXPECT_EQ(progress_deserialize(&b, buf, PROG_SAVE_SIZE), 0);
    x = a;
    x.wmods = 0x80;
    progress_serialize(&x, buf, sizeof(buf));
    EXPECT_EQ(progress_deserialize(&b, buf, PROG_SAVE_SIZE), 0);
    x = a;
    x.curses = 0x80;
    progress_serialize(&x, buf, sizeof(buf));
    EXPECT_EQ(progress_deserialize(&b, buf, PROG_SAVE_SIZE), 0);
    /* 14 capacity used is fine with the clinic's bonus, not without */
    x = a;
    x.implants_owned = (1u << IMP_COUNT) - 1;
    x.installed[SLOT_OPTIK] = IMP_WEAKSPOT_OPTIK;
    x.installed[SLOT_KOERPER] = IMP_SCYTHE_ARMS;
    x.installed[SLOT_NERVEN] = IMP_OD_PHANTOM;
    progress_serialize(&x, buf, sizeof(buf));
    EXPECT_EQ(progress_deserialize(&b, buf, PROG_SAVE_SIZE), PROG_SAVE_SIZE);
    x.cap_bonus = 0;
    progress_serialize(&x, buf, sizeof(buf));
    EXPECT_EQ(progress_deserialize(&b, buf, PROG_SAVE_SIZE), 0);
}
