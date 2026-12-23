/* B21 vendors in the game (R93-R95 in docs/PROGRESSION_SPEC.md 12): entering a vendor room, the
 * vendor screen through pads like a player (tabs, rows, buy, equip, upgrade, sell), the effects on
 * the player's Actor, sounds, and the two game-side rules Schnelllader and Blutcode. */
#include <string.h>
#include "test.h"
#include "game/game.h"
#include "combat/weapons.h"
#include "audio/synth.h"

static Game s_g;
static unsigned s_prev;
static void pad(unsigned held) { game_update(&s_g, held, held & ~s_prev, 128, 128); s_prev = held; }
static void idle(int n) { for (int i = 0; i < n; i++) pad(0); }
static void tap(unsigned b) { pad(b); pad(0); }
static Actor *P(void) { return &s_g.cb.a[s_g.player]; }
static Progress *PR(void) { return &s_g.pf.p; }
static const Room *cur(void) { return &s_g.run.map.room[s_g.run.room]; }

/* a run whose map holds a room of this type; the player enters it and stands at its vendor */
static int at_vendor(RoomType type, int credits) {
    for (uint32_t seed = 1; seed < 200; seed++) {
        combat_tuning_reset();
        game_init(&s_g);
        s_prev = 0;
        run_start(&s_g, seed);
        int r = run_find_room(&s_g, type, 0);
        if (r < 0) continue;
        run_debug_enter(&s_g, r);
        idle(2);
        P()->x = PF_MERCHANT_X; P()->y = PF_MERCHANT_Y + 20;
        PR()->credits = credits;
        return r;
    }
    return -1;
}
static int sfx_has(int id) {
    for (int i = 0; i < s_g.nsfx; i++) if (s_g.sfx[i] == id) return 1;
    return 0;
}
/* taps and records whether the frame emitted the sound */
static int tap_sfx(unsigned b, int id) {
    pad(b);
    int got = sfx_has(id);
    pad(0);
    return got;
}
static int row_of(VendorRowKind kind, int id) {
    VendorRow rows[32];
    int n = pf_vendor_rows(&s_g, s_g.pf.vendor, s_g.pf.tab, rows, 32);
    for (int k = 0; k < n; k++) if (rows[k].kind == kind && rows[k].id == id) return k;
    return -1;
}
static void select_row(int k) {
    for (int i = 0; i < 40 && s_g.pf.sel != k; i++) tap(PAD_DOWN);
}

TEST(vendor_room_is_peaceful_and_greets) {
    static const RoomType k[3] = { ROOM_CLINIC, ROOM_WEAPONS, ROOM_BLACKMARKET };
    for (int i = 0; i < 3; i++) {
        int visits = 0;
        int r = at_vendor(k[i], 0);
        EXPECT(r > 0);
        if (r < 0) continue;
        visits = s_g.run.shop_visits;
        EXPECT_EQ(cur()->type, k[i]);
        EXPECT_EQ(game_enemies_alive(&s_g), 0);
        EXPECT(run_doors_open(&s_g));
        EXPECT(visits >= 1);
        EXPECT(pf_near_merchant(&s_g));
        EXPECT(s_g.banner != 0);
        if (s_g.banner) EXPECT(strcmp(s_g.banner, pf_vendor_title(k[i])) == 0);   /* B21 picture test: not "ROOM CLEAR" */
        EXPECT(strcmp(pf_vendor_npc(k[i]), "MERCHANT") != 0);
        EXPECT(strcmp(pf_vendor_title(k[i]), "SHOP") != 0);
    }
    EXPECT(strcmp(pf_vendor_npc(ROOM_CLINIC), "CYBERDOC") == 0);
    EXPECT(strcmp(pf_vendor_npc(ROOM_BLACKMARKET), "FIXER") == 0);
    EXPECT(strcmp(pf_vendor_npc(ROOM_SHOP), "MERCHANT") == 0);
}

TEST(vendor_screen_opens_with_cross_and_navigates_like_the_shop) {
    EXPECT(at_vendor(ROOM_WEAPONS, 0) > 0);
    EXPECT(tap_sfx(PAD_CROSS, SFX_MENU_OK));
    EXPECT_EQ(s_g.pf.screen, PF_VENDOR);
    EXPECT_EQ(s_g.pf.vendor, ROOM_WEAPONS);
    EXPECT_EQ(s_g.pf.tab, 0);
    EXPECT_EQ(s_g.pf.sel, 0);
    EXPECT_EQ(s_g.pf.shop_opened, 1);
    EXPECT(P()->act != ACT_DASH);
    uint32_t cf = s_g.cb.frame;
    VendorRow rows[32];
    int n = pf_vendor_rows(&s_g, ROOM_WEAPONS, 0, rows, 32);
    EXPECT_EQ(n, PW_COUNT);
    EXPECT(tap_sfx(PAD_DOWN, SFX_MENU_MOVE));
    EXPECT_EQ(s_g.pf.sel, 1);
    tap(PAD_UP); tap(PAD_UP);                                  /* wraps */
    EXPECT_EQ(s_g.pf.sel, n - 1);
    EXPECT(tap_sfx(PAD_R, SFX_MENU_MOVE));
    EXPECT_EQ(s_g.pf.tab, 1);
    EXPECT_EQ(s_g.pf.sel, 0);                                  /* a tab starts on its first row */
    EXPECT_EQ(pf_vendor_rows(&s_g, ROOM_WEAPONS, 1, rows, 32), WM_COUNT);
    tap(PAD_R);
    EXPECT_EQ(s_g.pf.tab, 0);                                  /* two tabs, wrapping */
    EXPECT_EQ(s_g.cb.frame, cf);                               /* the screen freezes the game */
    tap(PAD_CIRCLE);
    EXPECT_EQ(s_g.pf.screen, PF_NONE);
    for (int t = 0; t < PF_VENDOR_TABS; t++)
        for (int v = ROOM_CLINIC; v <= ROOM_BLACKMARKET; v++) EXPECT(pf_vendor_tab_name(v, t) != 0);
}

TEST(vendor_clinic_installs_swaps_upgrades_heals_and_expands) {
    EXPECT(at_vendor(ROOM_CLINIC, 1000) > 0);
    PR()->implants_owned = (1u << IMP_SUBDERMAL) | (1u << IMP_SCYTHE_ARMS);
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.pf.vendor, ROOM_CLINIC);
    select_row(row_of(VR_IMPLANT, IMP_SUBDERMAL));
    EXPECT(tap_sfx(PAD_CROSS, SFX_MENU_OK));                   /* install */
    EXPECT_EQ(PR()->installed[SLOT_KOERPER], IMP_SUBDERMAL);
    EXPECT_EQ(P()->hp_max, 110);
    select_row(row_of(VR_IMPLANT, IMP_SCYTHE_ARMS));
    tap(PAD_CROSS);                                            /* the clinic swaps in one press */
    EXPECT_EQ(PR()->installed[SLOT_KOERPER], IMP_SCYTHE_ARMS);
    EXPECT_EQ(P()->hp_max, 100);
    EXPECT(P()->mods.flags & AMF_ARM_BLADE);
    EXPECT(tap_sfx(PAD_SQUARE, SFX_BUY));                      /* [] upgrades to Mk II */
    EXPECT_EQ(PR()->imp_tier[IMP_SCYTHE_ARMS], 1);
    EXPECT_EQ(PR()->credits, 1000 - PRICE_TIER_MK2);
    EXPECT_EQ(P()->mods.poise_dmg_pct, 25);
    tap(PAD_CROSS);                                            /* X on the installed one removes it */
    EXPECT_EQ(PR()->installed[SLOT_KOERPER], IMP_NONE);
    select_row(row_of(VR_IMPLANT, IMP_REFLEX_TUNER));
    int cr = PR()->credits;
    tap(PAD_SQUARE);                                           /* not owned: a message, no charge */
    EXPECT_EQ(PR()->credits, cr);
    EXPECT(s_g.pf.msg != 0);
    tap(PAD_R);                                                /* CARE */
    EXPECT_EQ(row_of(VR_HEAL, 0), 0);
    EXPECT_EQ(row_of(VR_CAPACITY, 0), 1);
    P()->hp = 40;
    EXPECT(tap_sfx(PAD_CROSS, SFX_BUY));
    EXPECT_EQ(P()->hp, P()->hp_max);
    EXPECT_EQ(PR()->credits, cr - 60);
    tap(PAD_DOWN);
    tap(PAD_CROSS);
    EXPECT_EQ(progress_capacity(PR()), PROG_CAPACITY + CLINIC_CAP_BONUS);
    cr = PR()->credits;
    tap(PAD_CROSS);                                            /* once per run */
    EXPECT_EQ(PR()->credits, cr);
    EXPECT_EQ(s_g.pf.bought, 3);
}

TEST(vendor_weapons_buy_equip_and_mods_reach_the_actor) {
    EXPECT(at_vendor(ROOM_WEAPONS, PRICE_DEALER_WEAPON + g_wmods[WM_DRUM].price)) ;
    tap(PAD_CROSS);
    select_row(row_of(VR_WEAPON, PW_RANGED2));
    EXPECT(tap_sfx(PAD_CROSS, SFX_BUY));
    EXPECT(PR()->weapons_owned & (1u << PW_RANGED2));
    EXPECT(P()->gun == &g_shotgun);                            /* in hand at once */
    EXPECT_EQ(PR()->credits, g_wmods[WM_DRUM].price);
    EXPECT(pf_vendor_row_done(&s_g, (VendorRow){ VR_WEAPON, PW_RANGED2 }));
    select_row(row_of(VR_WEAPON, PW_PISTOL));
    EXPECT(tap_sfx(PAD_CROSS, SFX_MENU_OK));                   /* owned: back in hand for free */
    EXPECT(P()->gun == &g_pistol);
    EXPECT_EQ(PR()->credits, g_wmods[WM_DRUM].price);
    select_row(row_of(VR_WEAPON, PW_MELEE2));
    tap(PAD_CROSS);                                            /* no money: nothing */
    EXPECT(!(PR()->weapons_owned & (1u << PW_MELEE2)));
    EXPECT(s_g.pf.msg != 0);
    tap(PAD_R);
    int mag = combat_mag(P());
    select_row(row_of(VR_MOD, WM_DRUM));
    tap(PAD_CROSS);
    EXPECT_EQ(combat_mag(P()), mag + 4);
    EXPECT_EQ(PR()->credits, 0);
    EXPECT_EQ(s_g.pf.bought, 2);
    /* the hammer from the dealer goes into the 2nd melee slot and into the hand */
    EXPECT(at_vendor(ROOM_WEAPONS, PRICE_DEALER_WEAPON) > 0);
    tap(PAD_CROSS);
    select_row(row_of(VR_WEAPON, PW_MELEE2));
    tap(PAD_CROSS);
    EXPECT(P()->melee[1] == &g_mono_hammer);
    EXPECT(P()->moves == &g_mono_hammer);
    select_row(row_of(VR_WEAPON, PW_KATANA));
    tap(PAD_CROSS);
    EXPECT(P()->moves == &g_katana);
    EXPECT(P()->melee[1] == &g_mono_hammer);                   /* still owned in slot 2 */
}

TEST(vendor_blackmarket_curse_box_and_sell) {
    EXPECT(at_vendor(ROOM_BLACKMARKET, 1000) > 0);
    PR()->stacks[UP_PLATING] = 1;
    PR()->stacks[UP_SHARP_EDGE] = 2;
    pf_apply(&s_g);
    int hp_max = P()->hp_max;
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.pf.vendor, ROOM_BLACKMARKET);
    select_row(row_of(VR_CURSE, CU_BERSERK));
    tap(PAD_CROSS);
    EXPECT(PR()->curses & (1u << CU_BERSERK));
    EXPECT_EQ(P()->hp_max, hp_max - 20);                       /* the drawback reaches the actor */
    EXPECT_EQ(P()->mods.damage_pct, 30 + 30);
    select_row(row_of(VR_BOX, 0));
    int cr = PR()->credits;
    tap(PAD_CROSS);
    EXPECT(PR()->box_used);
    EXPECT(s_g.pf.msg != 0);
    EXPECT(PR()->credits <= cr - PRICE_BOX + 150);
    cr = PR()->credits;
    tap(PAD_CROSS);                                            /* one box per visit */
    EXPECT_EQ(PR()->credits, cr);
    tap(PAD_R);                                                /* SELL: one row per owned upgrade */
    VendorRow rows[32];
    int n = pf_vendor_rows(&s_g, ROOM_BLACKMARKET, 1, rows, 32), owned = 0;
    for (int u = 0; u < UP_COUNT; u++) owned += PR()->stacks[u] > 0;
    EXPECT_EQ(n, owned);
    select_row(row_of(VR_SELL, UP_PLATING));
    hp_max = P()->hp_max;
    EXPECT(tap_sfx(PAD_CROSS, SFX_BUY));
    EXPECT_EQ(PR()->stacks[UP_PLATING], 0);
    EXPECT_EQ(PR()->credits, cr + SELL_COMMON);
    EXPECT_EQ(P()->hp_max, hp_max - 20);
    EXPECT_EQ(pf_vendor_rows(&s_g, ROOM_BLACKMARKET, 1, rows, 32), n - 1);
    EXPECT(s_g.pf.sel < n - 1);                                /* the cursor stays on the list */
}

TEST(vendor_rows_have_names_prices_and_long_lists_scroll) {
    EXPECT(at_vendor(ROOM_BLACKMARKET, 0) > 0);
    for (int u = 0; u < UP_COUNT; u++) PR()->stacks[u] = 1;
    tap(PAD_CROSS);
    tap(PAD_R);
    VendorRow rows[32];
    int n = pf_vendor_rows(&s_g, ROOM_BLACKMARKET, 1, rows, 32);
    EXPECT_EQ(n, UP_COUNT);
    for (int k = 0; k < n - 1; k++) tap(PAD_DOWN);
    EXPECT_EQ(s_g.pf.sel, n - 1);
    EXPECT(s_g.pf.top > 0 && s_g.pf.sel >= s_g.pf.top && s_g.pf.sel < s_g.pf.top + PF_VENDOR_VISIBLE);
    tap(PAD_DOWN);
    EXPECT_EQ(s_g.pf.sel, 0);
    EXPECT_EQ(s_g.pf.top, 0);
    for (int v = ROOM_CLINIC; v <= ROOM_BLACKMARKET; v++)
        for (int t = 0; t < PF_VENDOR_TABS; t++) {
            int m = pf_vendor_rows(&s_g, v, t, rows, 32);
            for (int k = 0; k < m; k++) {
                EXPECT(pf_vendor_row_name(rows[k]) && pf_vendor_row_name(rows[k])[0]);
                EXPECT(pf_vendor_row_desc(rows[k]) != 0);
                EXPECT(pf_vendor_row_price(&s_g, rows[k]) >= 0);
            }
        }
    /* nothing affordable without credits: buying keeps everything */
    tap(PAD_L);
    PR()->credits = 0;
    Progress keep = *PR();
    for (int k = 0; k < CU_COUNT + 1; k++) { tap(PAD_CROSS); tap(PAD_DOWN); }
    EXPECT(memcmp(&keep, PR(), sizeof(keep)) == 0);
}

/* R87: the Schnelllader makes the reload 40 % shorter (the combat core does not know it) */
static int reload_frames(int speedloader) {
    EXPECT(at_vendor(ROOM_WEAPONS, 0) > 0);
    if (speedloader) PR()->wmods |= 1u << WM_SPEEDLOADER;
    pf_apply(&s_g);
    P()->ammo = 0;
    P()->reload = P()->gun->reload * FX_ONE;
    int f = 0;
    for (; f < 400 && P()->reload > 0; f++) idle(1);
    return f;
}
TEST(vendor_speedloader_shortens_the_reload) {
    int plain = reload_frames(0), fast = reload_frames(1);
    EXPECT(plain > 30);
    EXPECT(fast * 100 <= plain * 64 && fast * 100 >= plain * 56);
    EXPECT_EQ(P()->ammo, combat_mag(P()));
}

/* R91: Blutcode: a hack without RAM pays the missing RAM with HP and starts on the next frame */
TEST(vendor_bloodcode_pays_hacks_with_hp) {
    EXPECT(at_vendor(ROOM_BLACKMARKET, 0) > 0);
    int e = game_spawn(&s_g, AI_STREET_PUNK, P()->x + 30, P()->y, 5);
    EXPECT(e >= 0);
    PR()->curses |= 1u << CU_BLOODCODE;
    pf_apply(&s_g);
    P()->ram = 1;
    P()->hp = 50;
    P()->hack_req = HACK_WEAPON_BLOCK;                          /* 3 RAM */
    P()->hack_req_at = (uint8_t)(e + 1);
    s_g.cb.nev = 0;
    s_g.cb.ev[s_g.cb.nev++] = (CombatEvent){ EV_HACK_FAIL, s_g.player, e, HACK_FAIL_NO_RAM };
    pf_events(&s_g);
    EXPECT_EQ(P()->hp, 50 - 2 * BLOOD_HP_PER_RAM);
    EXPECT_EQ(P()->ram, 3);
    idle(2);
    EXPECT(P()->hack == HACK_WEAPON_BLOCK);                     /* the upload runs */
    /* never below 1 HP: too little blood, no hack */
    P()->hack = HACK_NONE;
    P()->ram = 0;
    P()->hp = 12;
    s_g.cb.nev = 0;
    s_g.cb.ev[s_g.cb.nev++] = (CombatEvent){ EV_HACK_FAIL, s_g.player, e, HACK_FAIL_NO_RAM };
    pf_events(&s_g);
    EXPECT_EQ(P()->hp, 12);
    EXPECT_EQ(P()->ram, 0);
    /* without the curse nothing happens */
    PR()->curses = 0;
    pf_apply(&s_g);
    P()->hp = 50;
    s_g.cb.nev = 0;
    s_g.cb.ev[s_g.cb.nev++] = (CombatEvent){ EV_HACK_FAIL, s_g.player, e, HACK_FAIL_NO_RAM };
    pf_events(&s_g);
    EXPECT_EQ(P()->hp, 50);
}

TEST(vendor_visit_resets_the_box_and_leaving_closes_the_screen) {
    int r = at_vendor(ROOM_BLACKMARKET, 500);
    EXPECT(r > 0);
    PR()->box_used = 1;
    run_debug_enter(&s_g, r);                                  /* a new visit */
    idle(1);
    EXPECT_EQ(PR()->box_used, 0);
    P()->x = PF_MERCHANT_X; P()->y = PF_MERCHANT_Y + PF_SHOP_REACH + 30;
    idle(1);
    EXPECT(!pf_near_merchant(&s_g));
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.pf.screen, PF_NONE);
}

/* ------------------------------------------------------------------ R95: the test bot at the vendors */
#include "game/bot.h"

/* the row the bot picks, as (kind, id); kind VR_NONE = it leaves */
static VendorRow bot_pick(int policy, int *tab, int *square) {
    *tab = 0; *square = 0;
    int k = bot_vendor_pick(policy, &s_g, tab, square);
    if (k < 0) return (VendorRow){ VR_NONE, 0 };
    VendorRow rows[UP_COUNT + IMP_COUNT];
    int n = pf_vendor_rows(&s_g, s_g.run.map.room[s_g.run.room].type, *tab, rows, UP_COUNT + IMP_COUNT);
    EXPECT(k < n);
    return k < n ? rows[k] : (VendorRow){ VR_NONE, 0 };
}

TEST(vendor_bot_clinic_heals_installs_expands_and_upgrades) {
    int tab, sq;
    EXPECT(at_vendor(ROOM_CLINIC, 400) >= 0);
    P()->hp = P()->hp_max / 3;                          /* hurt: patch up first */
    VendorRow r = bot_pick(BOT_MELEE, &tab, &sq);
    EXPECT(r.kind == VR_HEAL && tab == 1 && !sq);
    P()->hp = P()->hp_max;
    PR()->implants_owned = (uint8_t)(1u << IMP_SCYTHE_ARMS);   /* an owned build implant goes in */
    r = bot_pick(BOT_MELEE, &tab, &sq);
    EXPECT(r.kind == VR_IMPLANT && r.id == IMP_SCYTHE_ARMS && tab == 0 && !sq);
    EXPECT_EQ(progress_install(PR(), IMP_SCYTHE_ARMS), CW_OK);
    r = bot_pick(BOT_MELEE, &tab, &sq);                 /* in: its tier goes up with [] */
    EXPECT(r.kind == VR_IMPLANT && r.id == IMP_SCYTHE_ARMS && tab == 0 && sq);
    /* gun build: Subdermal (4) + Phantom (6) in, Daten-Optik (3) would make 13 > 12: capacity first */
    memset(PR()->installed, -1, sizeof(PR()->installed));
    PR()->implants_owned = (uint8_t)((1u << IMP_DATA_OPTIK) | (1u << IMP_SUBDERMAL) | (1u << IMP_OD_PHANTOM));
    PR()->installed[SLOT_KOERPER] = IMP_SUBDERMAL;
    PR()->installed[SLOT_NERVEN] = IMP_OD_PHANTOM;
    PR()->credits = 400;
    EXPECT(progress_capacity_used(PR()) + g_implants[IMP_DATA_OPTIK].cost > progress_capacity(PR()));
    r = bot_pick(BOT_GUN, &tab, &sq);
    EXPECT(r.kind == VR_CAPACITY && tab == 1);
    PR()->cap_bonus = CLINIC_CAP_BONUS;                 /* then it goes in */
    r = bot_pick(BOT_GUN, &tab, &sq);
    EXPECT(r.kind == VR_IMPLANT && r.id == IMP_DATA_OPTIK && tab == 0 && !sq);
    PR()->installed[SLOT_OPTIK] = IMP_DATA_OPTIK;
    r = bot_pick(BOT_GUN, &tab, &sq);                   /* the best one in gets the tier */
    EXPECT(r.kind == VR_IMPLANT && r.id == IMP_DATA_OPTIK && sq);
    PR()->credits = 60;                                 /* poor: leaves */
    r = bot_pick(BOT_MELEE, &tab, &sq);
    EXPECT(r.kind == VR_NONE);
    EXPECT(bot_pick(BOT_FIRST, &tab, &sq).kind == VR_NONE);   /* the B15 bot does not use vendors */
}

TEST(vendor_bot_weapons_buys_its_build_weapon_then_its_mods) {
    int tab, sq;
    EXPECT(at_vendor(ROOM_WEAPONS, 400) >= 0);
    VendorRow r = bot_pick(BOT_MELEE, &tab, &sq);
    EXPECT(r.kind == VR_WEAPON && r.id == PW_MELEE2 && tab == 0);
    r = bot_pick(BOT_GUN, &tab, &sq);
    EXPECT(r.kind == VR_WEAPON && r.id == PW_RANGED2 && tab == 0);
    PR()->weapons_owned |= (uint8_t)((1u << PW_MELEE2) | (1u << PW_RANGED2));
    r = bot_pick(BOT_MELEE, &tab, &sq);                 /* owned, not in hand: equip */
    EXPECT(r.kind == VR_WEAPON && r.id == PW_MELEE2);
    weapon_equip(P(), WPN_MONO_HAMMER, 1); P()->melee_slot = 1; P()->moves = P()->melee[1];
    weapon_equip(P(), WPN_SHOTGUN, 0);
    r = bot_pick(BOT_MELEE, &tab, &sq);
    EXPECT(r.kind == VR_MOD && r.id == WM_EDGE && tab == 1);
    r = bot_pick(BOT_GUN, &tab, &sq);
    EXPECT(r.kind == VR_MOD && r.id == WM_DRUM && tab == 1);
    PR()->wmods = (uint8_t)((1u << WM_EDGE) | (1u << WM_IMPACT));
    EXPECT(bot_pick(BOT_MELEE, &tab, &sq).kind == VR_NONE);   /* its mods are in */
    PR()->credits = 50;
    EXPECT(bot_pick(BOT_GUN, &tab, &sq).kind == VR_NONE);
}

TEST(vendor_bot_blackmarket_opens_the_box_when_rich_takes_no_curse) {
    int tab, sq;
    EXPECT(at_vendor(ROOM_BLACKMARKET, 400) >= 0);
    VendorRow r = bot_pick(BOT_GUN, &tab, &sq);
    EXPECT(r.kind == VR_BOX && tab == 0);
    PR()->box_used = 1;
    EXPECT(bot_pick(BOT_GUN, &tab, &sq).kind == VR_NONE);
    PR()->box_used = 0; PR()->credits = 100;
    EXPECT(bot_pick(BOT_MELEE, &tab, &sq).kind == VR_NONE);
}

/* the whole visit through pads: walks in, buys the hammer, fits a mod, leaves the screen and room */
TEST(vendor_bot_plays_a_visit_through_the_pad) {
    int room = at_vendor(ROOM_WEAPONS, 260);
    EXPECT(room >= 0);
    P()->x = 0; P()->y = 40;
    Bot b;
    memset(&b, 0, sizeof(b));
    b.target = -1;
    b.policy = BOT_MELEE;
    int opened = 0, f;
    for (f = 0; f < 1500 && s_g.run.room == room; f++) {
        int lx, ly;
        unsigned h = bot_play(&b, &s_g, &lx, &ly);
        game_update(&s_g, h, h & ~s_prev, lx, ly);
        s_prev = h;
        opened |= s_g.pf.screen == PF_VENDOR;
    }
    EXPECT(opened);
    EXPECT((PR()->weapons_owned >> PW_MELEE2) & 1);
    EXPECT(P()->moves == &g_mono_hammer);
    EXPECT((PR()->wmods >> WM_EDGE) & 1);
    EXPECT_EQ(s_g.pf.shop_opened, 1);                  /* once per visit */
    EXPECT(s_g.run.room != room);                       /* and on through a door */
}

TEST(vendor_bot_route_takes_a_vendor_only_with_credits) {
    for (uint32_t seed = 1; seed < 60; seed++) {
        combat_tuning_reset();
        game_init(&s_g);
        run_start(&s_g, seed);
        const RunMap *m = &s_g.run.map;
        int v = -1;
        for (int r = 0; r < m->nrooms; r++) if (runmap_is_vendor(m->room[r].type)) { v = r; break; }
        if (v < 0) continue;
        int layer = m->room[v].depth;
        /* standing in the core room just before the vendor's layer, everything before cleared */
        int from = -1;
        for (int r = 0; r < m->nrooms; r++) {
            if (m->room[r].depth < layer) s_g.run.cleared[r] = 1;
            if (m->room[r].depth == layer - 1 && !runmap_is_vendor(m->room[r].type)) {
                for (int d = 0; d < m->room[r].ndoors; d++) if (m->room[r].door[d].to == v) from = r;
            }
        }
        if (from < 0) continue;
        s_g.run.room = from;
        s_g.pf.p.credits = 60;
        EXPECT(bot_route_target(&s_g, 0) != v);
        s_g.pf.p.credits = 300;
        EXPECT_EQ(bot_route_target(&s_g, 0), v);
        s_g.run.cleared[v] = 1;                         /* visited: never again */
        EXPECT(bot_route_target(&s_g, 0) != v);
    }
}
