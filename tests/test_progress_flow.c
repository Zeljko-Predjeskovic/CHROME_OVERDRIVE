/* B15: the progression in the run (R41-R55 in docs/PROGRESSION_SPEC.md 11), driven through
 * game_update with pad presses like a player. */
#include <math.h>
#include <string.h>
#include "test.h"
#include "game/game.h"
#include "combat/weapons.h"

static Game s_g;
static unsigned s_prev;
static void pad(unsigned held) { game_update(&s_g, held, held & ~s_prev, 128, 128); s_prev = held; }
static void idle(int n) { for (int i = 0; i < n; i++) pad(0); }
static void tap(unsigned b) { pad(b); pad(0); }
static Actor *P(void) { return &s_g.cb.a[s_g.player]; }
static Progress *PR(void) { return &s_g.pf.p; }
static const Room *cur(void) { return &s_g.run.map.room[s_g.run.room]; }
static void fresh_run(uint32_t seed) { combat_tuning_reset(); game_init(&s_g); s_prev = 0; run_start(&s_g, seed); }
static void kill_all(void) {
    for (int i = 0; i < s_g.cb.n; i++)
        if (i != s_g.player && s_g.cb.a[i].alive) s_g.cb.a[i].hp = 0, s_g.cb.a[i].alive = 0;
}
/* B17 (R58): rooms hold several waves; kills all but the last, which stands when this returns */
static void to_last_wave(void) {
    for (int f = 0; f < 1000 && s_g.run.wave < cur()->nwaves; f++) { kill_all(); idle(1); }
}
static void clear_room(void) {
    for (int f = 0; f < 1000 && s_g.run.phase != RP_OPEN && s_g.run.phase != RP_WON; f++) { kill_all(); idle(1); }
}
static int first_enemy(void) {
    for (int i = 0; i < s_g.cb.n; i++) if (i != s_g.player && s_g.cb.a[i].alive) return i;
    return -1;
}
/* combat events as if combat_step had emitted them */
static void deliver(void) {
    for (int k = 0; k < s_g.cb.nev; k++) game_feedback(&s_g, &s_g.cb.ev[k]);
    pf_events(&s_g);
    s_g.cb.nev = 0;
}
static void inject(CombatEventType t, int src, int dst) {
    s_g.cb.nev = 0;
    s_g.cb.ev[s_g.cb.nev++] = (CombatEvent){ t, src, dst, 0 };
    deliver();
}
static void inject_kill(int victim, int finisher) {
    s_g.cb.a[victim].hp = 0; s_g.cb.a[victim].alive = 0;
    s_g.cb.nev = 0;
    if (finisher) s_g.cb.ev[s_g.cb.nev++] = (CombatEvent){ EV_FINISHER, s_g.player, victim, 10 };
    s_g.cb.ev[s_g.cb.nev++] = (CombatEvent){ EV_DEATH, s_g.player, victim, 0 };
    deliver();
}
static int pickups_alive(void) {
    int n = 0;
    for (int k = 0; k < PF_PICKUP_MAX; k++) n += s_g.pf.pk[k].alive;
    return n;
}
/* the room of this type, reached along forward doors (rooms on the way are cleared) */
static int reach_fwd(int from, int target) {
    if (from == target) return 1;
    const Room *r = &s_g.run.map.room[from];
    for (int d = 0; d < r->ndoors; d++) {
        int t = r->door[d].to;
        if (s_g.run.map.room[t].depth > r->depth && reach_fwd(t, target)) return 1;
    }
    return 0;
}
static void through(int door) {
    const Room *r = cur();
    P()->x = r->door[door].pos;
    P()->y = r->door[door].wall == WALL_YNEG ? -r->hh + 1 : r->hh - 1;
    idle(2 * RUN_FADE + 2);
}
static void go_to_type(RoomType type) {
    int target = -1;
    for (int r = 0; r < s_g.run.map.nrooms; r++) if (s_g.run.map.room[r].type == type) target = r;
    for (int guard = 0; guard < 8 && s_g.run.room != target; guard++) {
        clear_room();
        const Room *r = cur();
        int pick = -1;
        for (int d = 0; d < r->ndoors && pick < 0; d++) {
            int t = r->door[d].to;
            if (s_g.run.map.room[t].depth > r->depth && reach_fwd(t, target)) pick = d;
        }
        if (pick < 0) return;
        through(pick);
    }
    clear_room();
}
/* stands at the merchant of the shop room with money */
static void at_merchant(uint32_t seed, int credits) {
    fresh_run(seed);
    go_to_type(ROOM_SHOP);
    idle(1);
    P()->x = PF_MERCHANT_X; P()->y = PF_MERCHANT_Y + 20;
    PR()->credits = credits;
}

/* ------------------------------------------------------------------ run start */

TEST(pf_run_start_gives_a_fresh_progress_with_the_run_seed) {
    fresh_run(42);
    Progress ref;
    progress_init(&ref, 42);
    EXPECT_EQ(PR()->level, 1);
    EXPECT_EQ(PR()->xp, 0);
    EXPECT_EQ(PR()->credits, 0);
    EXPECT_EQ(PR()->rng_offer, ref.rng_offer);
    EXPECT_EQ(PR()->rng_loot, ref.rng_loot);
    EXPECT_EQ(PR()->rng_shop, ref.rng_shop);
    EXPECT_EQ(s_g.pf.screen, PF_NONE);
    EXPECT_EQ(P()->ram_max, PF_BASE_RAM);
}

TEST(pf_death_resets_progress_and_the_new_run_has_the_new_seed) {
    fresh_run(77);
    int e = first_enemy();
    EXPECT(e >= 0);
    inject_kill(e, 0);
    PR()->installed[SLOT_KOERPER] = IMP_SUBDERMAL;
    PR()->implants_owned = 1u << IMP_SUBDERMAL;
    pf_apply(&s_g);
    EXPECT_EQ(P()->hp_max, 110);
    EXPECT(PR()->xp > 0 && PR()->credits > 0);
    uint32_t kills = s_g.run.meta.total_kills;
    P()->hp = 0; P()->alive = 0;
    idle(1);
    EXPECT_EQ(s_g.run.phase, RP_DEAD);
    EXPECT_EQ(s_g.run.meta.total_kills, kills + 1);     /* meta still counts the kill */
    idle(RUN_DEAD_FRAMES + 1);
    EXPECT_EQ(s_g.mode, GAME_MODE_HUB);                 /* B21: the hideout, then the terminal's next run */
    uint32_t seed = run_next_seed(77);
    run_start(&s_g, seed);
    EXPECT_EQ(s_g.run.seed, seed);
    Progress ref;
    progress_init(&ref, seed);
    EXPECT_EQ(PR()->xp, 0);
    EXPECT_EQ(PR()->credits, 0);
    EXPECT_EQ(PR()->implants_owned, 0);
    EXPECT_EQ(PR()->rng_loot, ref.rng_loot);
    EXPECT_EQ(P()->hp_max, 100);
    EXPECT_EQ(s_g.pf.levelups, 0);
    EXPECT_EQ(s_g.pf.credits_earned, 0);
    EXPECT_EQ(pickups_alive(), 0);
}

TEST(pf_waves_mode_has_no_progression) {
    combat_tuning_reset();
    game_init(&s_g);
    s_prev = 0;
    int e = first_enemy();
    s_g.cb.a[e].x = P()->x; s_g.cb.a[e].y = P()->y - 14; s_g.cb.a[e].hp = 1;
    P()->face_x = 0; P()->face_y = -1;
    for (int f = 0; f < 40 && s_g.cb.a[e].alive; f++) pad(f % 4 < 2 ? PAD_SQUARE : 0);
    EXPECT(!s_g.cb.a[e].alive);
    EXPECT_EQ(PR()->xp, 0);
}

/* ------------------------------------------------------------------ XP */

TEST(pf_player_kill_through_combat_gives_xp_and_credits) {
    fresh_run(5);
    int e = first_enemy();
    for (int i = 0; i < s_g.cb.n; i++)             /* the others stand still far away */
        if (i != s_g.player && i != e) s_g.cb.a[i].alive = 0;
    AiKind kind = s_g.ai.b[e].kind;
    s_g.cb.a[e].x = P()->x; s_g.cb.a[e].y = P()->y - 14; s_g.cb.a[e].hp = 1;
    P()->face_x = 0; P()->face_y = -1;
    for (int f = 0; f < 40 && s_g.cb.a[e].alive; f++) pad(f % 4 < 2 ? PAD_SQUARE : 0);
    EXPECT(!s_g.cb.a[e].alive);
    EXPECT_EQ(PR()->xp, progress_xp_for_kill(kind));
    EXPECT(PR()->credits >= 8);
    EXPECT_EQ(s_g.pf.credits_earned, PR()->credits);
    int shown = 0;                                   /* "+N CR" floats over the body */
    for (int k = 0; k < PF_FLOAT_MAX; k++)
        if (s_g.pf.ft[k].age > 0 && strstr(s_g.pf.ft[k].text, "CR")) shown = 1;
    EXPECT(shown);
}

TEST(pf_only_the_players_kills_and_parries_count) {
    fresh_run(6);
    int e = first_enemy();
    s_g.cb.a[e].hp = 0; s_g.cb.a[e].alive = 0;
    inject(EV_DEATH, e == 1 ? 2 : 1, e);             /* another enemy (or a status of it) killed it */
    EXPECT_EQ(PR()->xp, 0);
    EXPECT_EQ(PR()->credits, 0);
    inject(EV_PERFECT_PARRY, s_g.player, e);
    EXPECT_EQ(PR()->xp, PROG_XP_PERFECT_PARRY);
    inject(EV_PERFECT_PARRY, e, s_g.player);         /* an enemy's parry: nothing */
    inject(EV_PARRY, s_g.player, e);                 /* a normal parry: nothing */
    EXPECT_EQ(PR()->xp, PROG_XP_PERFECT_PARRY);
}

TEST(pf_finisher_kill_adds_the_bonus) {
    fresh_run(8);
    int e = first_enemy();
    AiKind kind = s_g.ai.b[e].kind;
    inject_kill(e, 1);
    EXPECT_EQ(PR()->xp, progress_xp_for_kill(kind) + PROG_XP_FINISHER);
    int e2 = first_enemy();
    if (e2 >= 0) {                                   /* the mark does not stick to the next kill */
        int xp = PR()->xp;
        AiKind k2 = s_g.ai.b[e2].kind;
        inject_kill(e2, 0);
        EXPECT_EQ(PR()->xp - xp, progress_xp_for_kill(k2));
    }
}

/* ------------------------------------------------------------------ offers */

TEST(pf_offer_waits_for_the_quiet_room_and_freezes_the_fight) {
    fresh_run(12);
    progress_add_xp(PR(), progress_level_threshold(2));
    EXPECT_EQ(PR()->pending, 1);
    idle(PF_QUIET_FRAMES + 20);                      /* enemies alive: no offer */
    EXPECT_EQ(s_g.pf.screen, PF_NONE);
    to_last_wave();                                  /* B17: the start room has 5 waves (R58) */
    EXPECT_EQ(s_g.pf.screen, PF_NONE);               /* never between waves */
    kill_all();
    idle(1);
    EXPECT_EQ(s_g.run.phase, RP_OPEN);
    idle(PF_QUIET_FRAMES - 2);
    EXPECT_EQ(s_g.pf.screen, PF_NONE);               /* not at once: the room clear shows first */
    idle(3);
    EXPECT_EQ(s_g.pf.screen, PF_OFFER);
    EXPECT_EQ(PR()->offer_n, PROG_OFFER_N);
    /* frozen: a new enemy and the player do not move, the stick does nothing */
    int e = game_spawn(&s_g, AI_STREET_PUNK, P()->x + 30, P()->y, 1);
    float px = P()->x, py = P()->y, ex = s_g.cb.a[e].x, ey = s_g.cb.a[e].y;
    uint32_t cf = s_g.cb.frame;
    for (int i = 0; i < 30; i++) game_update(&s_g, 0, 0, 255, 128);
    EXPECT_EQ(s_g.cb.frame, cf);
    EXPECT(P()->x == px && P()->y == py);
    EXPECT(s_g.cb.a[e].x == ex && s_g.cb.a[e].y == ey);
    EXPECT_EQ(s_g.pf.screen, PF_OFFER);
    tap(PAD_CIRCLE);                                 /* no way out without a pick */
    tap(PAD_START); tap(PAD_START);
    EXPECT_EQ(s_g.pf.screen, PF_OFFER);
}

TEST(pf_no_offer_between_two_waves_or_right_after_a_spawn) {
    fresh_run(23);
    int target = -1;                                 /* a room with two waves */
    for (int r = 0; r < s_g.run.map.nrooms; r++) if (s_g.run.map.room[r].nwaves > 1) target = r;
    EXPECT(target >= 0);
    if (target < 0) return;
    for (int guard = 0; guard < 8 && s_g.run.room != target; guard++) {
        clear_room();
        int pick = -1;
        for (int d = 0; d < cur()->ndoors && pick < 0; d++)
            if (s_g.run.map.room[cur()->door[d].to].depth > cur()->depth && reach_fwd(cur()->door[d].to, target)) pick = d;
        if (pick < 0) break;
        through(pick);
    }
    EXPECT_EQ(s_g.run.room, target);
    progress_add_xp(PR(), progress_level_threshold(2));
    kill_all();
    idle(RUN_WAVE_PAUSE - 2);                        /* the pause between the waves is longer than the quiet time */
    EXPECT(RUN_WAVE_PAUSE > PF_QUIET_FRAMES + 2);
    EXPECT_EQ(s_g.pf.screen, PF_NONE);
    fresh_run(23);                                   /* the start room, cleared and quiet for a while */
    clear_room();
    idle(PF_QUIET_FRAMES + 5);
    EXPECT_EQ(s_g.run.phase, RP_OPEN);
    EXPECT_EQ(s_g.pf.screen, PF_NONE);               /* nothing pending: no offer */
    s_g.dbg.spawn = 0;
    tap(PAD_SELECT);                                 /* debug menu: spawn a punk in the quiet room */
    for (int i = 0; i < DBG_SPAWN; i++) tap(PAD_DOWN);
    tap(PAD_CROSS);
    PR()->pending = 1;
    tap(PAD_SELECT);
    EXPECT_EQ(s_g.pf.screen, PF_NONE);               /* someone to fight: not quiet any more */
    idle(PF_QUIET_FRAMES + 5);
    EXPECT_EQ(s_g.pf.screen, PF_NONE);
}

TEST(pf_pick_with_left_right_and_cross_applies_the_upgrade) {
    fresh_run(14);
    clear_room();
    progress_add_xp(PR(), progress_level_threshold(3));   /* two level-ups: two offers in a row */
    idle(PF_QUIET_FRAMES + 2);
    EXPECT_EQ(s_g.pf.screen, PF_OFFER);
    EXPECT_EQ(s_g.pf.sel, 0);
    PR()->offer[0] = UP_PLATING; PR()->offer[1] = UP_SHARP_EDGE; PR()->offer[2] = UP_POISE_BREAKER;
    tap(PAD_RIGHT);
    EXPECT_EQ(s_g.pf.sel, 1);
    tap(PAD_LEFT); tap(PAD_LEFT);                    /* wraps to the last card */
    EXPECT_EQ(s_g.pf.sel, 2);
    tap(PAD_RIGHT); tap(PAD_RIGHT);
    EXPECT_EQ(s_g.pf.sel, 1);
    tap(PAD_CROSS);
    EXPECT_EQ(PR()->stacks[UP_SHARP_EDGE], 1);
    EXPECT_EQ(P()->mods.damage_pct, 15);
    EXPECT_EQ(s_g.pf.offers_taken, 1);
    EXPECT_EQ(s_g.pf.screen, PF_OFFER);              /* the second level-up follows at once */
    EXPECT_EQ(s_g.pf.sel, 0);
    PR()->offer[0] = UP_PLATING;
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.pf.screen, PF_NONE);
    EXPECT_EQ(P()->hp_max, 120);
    EXPECT_EQ(PR()->pending, 0);
}

/* hit damage of one light attack on a fresh Street Punk in front of the player */
static int light_damage(void) {
    int e = game_spawn(&s_g, AI_STREET_PUNK, P()->x, P()->y - 14, 3);
    s_g.cb.a[e].hp = s_g.cb.a[e].hp_max = 100;
    P()->face_x = 0; P()->face_y = -1;
    for (int f = 0; f < 30 && s_g.cb.a[e].hp == 100; f++) pad(f < 2 ? PAD_SQUARE : 0);
    return 100 - s_g.cb.a[e].hp;
}

TEST(pf_damage_upgrade_raises_hit_damage) {
    fresh_run(15);
    clear_room();
    idle(2);
    int base = light_damage();
    fresh_run(15);
    clear_room();
    PR()->stacks[UP_SHARP_EDGE] = 3;
    pf_apply(&s_g);
    idle(2);
    int up = light_damage();
    EXPECT(base > 0);
    EXPECT_EQ(up, (base * 145 + 50) / 100);       /* +45 %, rounded like combat.c */
}

TEST(pf_mag_and_rule_upgrades_reach_the_actor_and_debug_rules_stay) {
    fresh_run(16);
    clear_room();
    int mag = combat_mag(P());
    PR()->stacks[UP_EXT_MAG] = 1;
    PR()->stacks[UP_PARRY_HEAL] = 1;
    pf_apply(&s_g);
    EXPECT_EQ(combat_mag(P()), mag + 4);              /* B16 maps pistol_mag_bonus */
    EXPECT(P()->mods.flags & AMF_PARRY_HEAL);
    s_g.dbg.rules = 2;                               /* debug UPGRADE RULES: shock trail */
    run_start(&s_g, 17);                             /* new_run sets the debug flag, run start applies progress */
    EXPECT(P()->mods.flags & AMF_SHOCK_TRAIL);
    EXPECT(!(P()->mods.flags & AMF_PARRY_HEAL));     /* the old run's upgrade is gone */
    PR()->stacks[UP_PARRY_HEAL] = 1;
    pf_apply(&s_g);
    EXPECT(P()->mods.flags & AMF_SHOCK_TRAIL);       /* both now */
    EXPECT(P()->mods.flags & AMF_PARRY_HEAL);
    PR()->stacks[UP_PARRY_HEAL] = 0;
    pf_apply(&s_g);
    EXPECT(!(P()->mods.flags & AMF_PARRY_HEAL));
    EXPECT(P()->mods.flags & AMF_SHOCK_TRAIL);
    s_g.dbg.rules = 0;
}

/* ------------------------------------------------------------------ loot */

TEST(pf_drops_lie_on_the_floor_and_are_collected) {
    fresh_run(21);
    clear_room();
    int e = game_spawn(&s_g, AI_RAZOR, P()->x + 60, P()->y, 9);   /* Razor: RAM and HP always drop */
    float ex = s_g.cb.a[e].x, ey = s_g.cb.a[e].y;
    inject_kill(e, 0);
    EXPECT(pickups_alive() >= 2);
    for (int k = 0; k < PF_PICKUP_MAX; k++)
        if (s_g.pf.pk[k].alive) EXPECT(fabsf(s_g.pf.pk[k].x - ex) <= PF_PICKUP_SPREAD + 0.01f && fabsf(s_g.pf.pk[k].y - ey) <= PF_PICKUP_SPREAD + 0.01f);
    idle(5);
    EXPECT(pickups_alive() >= 2);                    /* 60 E away: they wait */
    P()->hp = 50; P()->ram = 1;
    int n = pickups_alive();
    P()->x = ex; P()->y = ey;                        /* inside the magnet: they fly over */
    idle((int)PF_PICKUP_SPREAD * 2);
    EXPECT_EQ(P()->hp, 50 + DROP_HP);
    EXPECT_EQ(P()->ram, 1 + DROP_RAM);
    EXPECT(pickups_alive() < n);
    EXPECT(s_g.pf.pickups_taken >= 2);
}

TEST(pf_drops_at_a_wall_stay_inside_the_room) {
    fresh_run(26);
    clear_room();
    float hw = (float)cur()->hw, hh = (float)cur()->hh;
    int e = game_spawn(&s_g, AI_RAZOR, hw - 1, -hh + 1, 9);
    inject_kill(e, 0);
    EXPECT(pickups_alive() >= 2);
    for (int k = 0; k < PF_PICKUP_MAX; k++)
        if (s_g.pf.pk[k].alive) EXPECT(fabsf(s_g.pf.pk[k].x) <= hw - 6 + 0.01f && fabsf(s_g.pf.pk[k].y) <= hh - 6 + 0.01f);
}

TEST(pf_hp_and_ram_pickups_wait_while_full_and_vanish) {
    fresh_run(22);
    clear_room();
    s_g.pf.pk[0] = (Pickup){ P()->x, P()->y, PF_PICKUP_LIFE, 1, PK_HP, DROP_HP, { ITEM_NONE, 0 } };
    idle(3);
    EXPECT(s_g.pf.pk[0].alive);                      /* full HP: it stays */
    P()->hp = P()->hp_max - 5;
    idle(1);
    EXPECT(!s_g.pf.pk[0].alive);
    EXPECT_EQ(P()->hp, P()->hp_max);                 /* capped */
    s_g.pf.pk[1] = (Pickup){ P()->x + 120, P()->y, PF_PICKUP_LIFE, 1, PK_RAM, DROP_RAM, { ITEM_NONE, 0 } };
    idle(PF_PICKUP_LIFE - 1);
    EXPECT(s_g.pf.pk[1].alive);
    idle(2);
    EXPECT(!s_g.pf.pk[1].alive);
}

TEST(pf_weapon_and_implant_items) {
    fresh_run(24);
    clear_room();
    int slot = -1;
    EXPECT_EQ(pf_weapon_of(PW_MELEE2, &slot), WPN_MONO_HAMMER);
    EXPECT_EQ(slot, 1);
    EXPECT_EQ(pf_weapon_of(PW_RANGED2, &slot), WPN_SHOTGUN);
    EXPECT_EQ(pf_weapon_of(PW_KATANA, &slot), WPN_KATANA);
    EXPECT_EQ(slot, 0);
    EXPECT_EQ(pf_weapon_of(PW_PISTOL, &slot), WPN_PISTOL);
    EXPECT_EQ(pf_weapon_of(PW_COUNT, &slot), WPN_NONE);
    /* a hammer on the floor: walk over it, it goes into the 2nd melee slot */
    s_g.pf.pk[0] = (Pickup){ P()->x, P()->y, -1, 1, PK_ITEM, 0, { ITEM_WEAPON, PW_MELEE2 } };
    idle(1);
    EXPECT(!s_g.pf.pk[0].alive);
    EXPECT(P()->melee[1] == &g_mono_hammer);
    EXPECT(PR()->weapons_owned & (1u << PW_MELEE2));
    /* a shotgun replaces the pistol in hand (R48) */
    s_g.pf.pk[0] = (Pickup){ P()->x, P()->y, -1, 1, PK_ITEM, 0, { ITEM_WEAPON, PW_RANGED2 } };
    idle(1);
    EXPECT(P()->gun == &g_shotgun);
    EXPECT_EQ(P()->ammo, g_shotgun.mag);
    /* an implant goes into the owned list, not into a slot */
    s_g.pf.pk[0] = (Pickup){ P()->x, P()->y, -1, 1, PK_ITEM, 0, { ITEM_IMPLANT, IMP_REFLEX_TUNER } };
    idle(1);
    EXPECT(PR()->implants_owned & (1u << IMP_REFLEX_TUNER));
    EXPECT_EQ(PR()->installed[SLOT_NERVEN], IMP_NONE);
    /* items never vanish */
    s_g.pf.pk[2] = (Pickup){ P()->x + 150, P()->y, -1, 1, PK_ITEM, 0, { ITEM_IMPLANT, IMP_DATA_OPTIK } };
    idle(PF_PICKUP_LIFE + 10);
    EXPECT(s_g.pf.pk[2].alive);
}

TEST(pf_items_left_behind_are_taken_along_ram_and_hp_are_lost) {
    fresh_run(25);
    clear_room();
    s_g.pf.pk[0] = (Pickup){ 100, 0, -1, 1, PK_ITEM, 0, { ITEM_IMPLANT, IMP_SUBDERMAL } };
    s_g.pf.pk[1] = (Pickup){ -100, 0, PF_PICKUP_LIFE, 1, PK_HP, DROP_HP, { ITEM_NONE, 0 } };
    P()->hp = 10;
    through(0);
    EXPECT(s_g.run.room != 0);
    EXPECT(PR()->implants_owned & (1u << IMP_SUBDERMAL));
    EXPECT_EQ(P()->hp, 10);
    EXPECT_EQ(pickups_alive(), 0);
}

/* ------------------------------------------------------------------ shop */

TEST(pf_shop_opens_at_the_merchant_with_cross) {
    at_merchant(29, 0);
    EXPECT_EQ(cur()->type, ROOM_SHOP);
    EXPECT(PR()->shop.open);                         /* stock rolled on entering */
    EXPECT_EQ(s_g.pf.screen, PF_NONE);
    EXPECT(pf_near_merchant(&s_g));
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.pf.screen, PF_SHOP);
    EXPECT(P()->act != ACT_DASH);                    /* X went to the merchant, not to a dash */
    uint32_t cf = s_g.cb.frame;
    float px = P()->x;
    for (int i = 0; i < 20; i++) game_update(&s_g, 0, 0, 255, 128);
    EXPECT_EQ(s_g.cb.frame, cf);                     /* the shop freezes the game too */
    EXPECT(P()->x == px);
    EXPECT_EQ(s_g.pf.shop_opened, 1);
    tap(PAD_CIRCLE);
    EXPECT_EQ(s_g.pf.screen, PF_NONE);
    P()->y = PF_MERCHANT_Y + PF_SHOP_REACH + 30;     /* too far: X is a dash again */
    idle(2);
    EXPECT(!pf_near_merchant(&s_g));
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.pf.screen, PF_NONE);
}

TEST(pf_shop_buy_and_reroll_through_pads) {
    at_merchant(29, 500);
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.pf.tab, PF_TAB_SHOP);
    EXPECT_EQ(s_g.pf.sel, 0);
    P()->hp = 30;
    int price = PR()->shop.price[0];
    tap(PAD_CROSS);                                  /* medkit */
    EXPECT_EQ(P()->hp, 30 + MEDKIT_HEAL);
    EXPECT_EQ(PR()->credits, 500 - price);
    EXPECT(PR()->shop.sold[0]);
    int cr = PR()->credits;
    tap(PAD_CROSS);                                  /* sold: nothing */
    EXPECT_EQ(PR()->credits, cr);
    tap(PAD_DOWN);
    EXPECT_EQ(s_g.pf.sel, 1);
    P()->ram = 2;
    tap(PAD_CROSS);                                  /* RAM chip */
    EXPECT_EQ(P()->ram, 2 + RAMCHIP_RAM);
    cr = PR()->credits;
    int cost = progress_shop_reroll_cost(PR());
    tap(PAD_SQUARE);
    EXPECT_EQ(PR()->credits, cr - cost);
    EXPECT_EQ(PR()->shop.rerolls, 1);
    PR()->credits = 0;
    tap(PAD_DOWN);
    tap(PAD_CROSS);                                  /* no money: a message, nothing sold */
    EXPECT(!PR()->shop.sold[2]);
    EXPECT(s_g.pf.msg != 0);
    EXPECT_EQ(s_g.pf.bought, 2);
}

TEST(pf_upgrade_chip_opens_an_offer_after_the_shop) {
    at_merchant(31, 500);
    PR()->shop.item[3].type = ITEM_UPCHIP;
    PR()->shop.price[3] = 120;
    PR()->shop.sold[3] = 0;
    tap(PAD_CROSS);
    tap(PAD_DOWN); tap(PAD_DOWN); tap(PAD_DOWN);
    EXPECT_EQ(s_g.pf.sel, 3);
    tap(PAD_CROSS);
    EXPECT_EQ(PR()->pending, 1);
    EXPECT_EQ(s_g.pf.screen, PF_SHOP);
    tap(PAD_CIRCLE);
    idle(PF_QUIET_FRAMES + 2);
    EXPECT_EQ(s_g.pf.screen, PF_OFFER);
}

TEST(pf_bought_weapon_is_equipped) {
    at_merchant(33, 500);
    PR()->shop.item[3] = (ItemRef){ ITEM_WEAPON, PW_MELEE2 };
    PR()->shop.price[3] = 160;
    PR()->shop.sold[3] = 0;
    tap(PAD_CROSS);
    tap(PAD_UP);                                     /* wraps to the last slot */
    EXPECT_EQ(s_g.pf.sel, 3);
    tap(PAD_CROSS);
    EXPECT(P()->melee[1] == &g_mono_hammer);
}

TEST(pf_cyberware_tab_installs_and_removes) {
    at_merchant(35, 0);
    PR()->implants_owned = (1u << IMP_SUBDERMAL) | (1u << IMP_SCYTHE_ARMS) | (1u << IMP_DATA_OPTIK);
    tap(PAD_CROSS);
    tap(PAD_R);
    EXPECT_EQ(s_g.pf.tab, PF_TAB_CYBER);
    EXPECT_EQ(s_g.pf.sel, 0);
    for (int k = 0; k < IMP_SUBDERMAL; k++) tap(PAD_DOWN);
    tap(PAD_CROSS);                                  /* install the sub-dermal armor */
    EXPECT_EQ(PR()->installed[SLOT_KOERPER], IMP_SUBDERMAL);
    EXPECT_EQ(P()->hp_max, 110);
    EXPECT_EQ(P()->mods.max_hp_bonus, 10);
    tap(PAD_UP);                                     /* Scythe arms: the Koerper slot is taken */
    tap(PAD_CROSS);
    EXPECT_EQ(PR()->installed[SLOT_KOERPER], IMP_SUBDERMAL);
    EXPECT(s_g.pf.msg != 0);
    tap(PAD_DOWN);
    tap(PAD_CROSS);                                  /* X on an installed one removes it */
    EXPECT_EQ(PR()->installed[SLOT_KOERPER], IMP_NONE);
    EXPECT_EQ(P()->hp_max, 100);
    EXPECT(PR()->implants_owned & (1u << IMP_SUBDERMAL));
    for (int k = 0; k < IMP_COUNT; k++) if (s_g.pf.sel != IMP_DATA_OPTIK) tap(PAD_UP);
    EXPECT_EQ(s_g.pf.sel, IMP_DATA_OPTIK);
    tap(PAD_CROSS);                                  /* the data optics raise the RAM maximum (R53) */
    EXPECT_EQ(P()->ram_max, PF_BASE_RAM + 4);
    for (int k = 0; k < IMP_COUNT; k++) if (s_g.pf.sel != IMP_REFLEX_TUNER) tap(PAD_DOWN);
    tap(PAD_CROSS);                                  /* not owned: nothing */
    EXPECT_EQ(PR()->installed[SLOT_NERVEN], IMP_NONE);
    tap(PAD_L);
    EXPECT_EQ(s_g.pf.tab, PF_TAB_SHOP);
    tap(PAD_R);
    EXPECT_EQ(s_g.pf.sel, 0);                        /* a tab starts on its first row */
    tap(PAD_CROSS);                                  /* row 0: weak point optics, not owned */
    EXPECT_EQ(PR()->installed[SLOT_OPTIK], IMP_DATA_OPTIK);
    tap(PAD_CIRCLE);
    EXPECT_EQ(s_g.pf.screen, PF_NONE);
}

TEST(pf_removing_data_optics_caps_the_ram) {
    at_merchant(37, 0);
    PR()->implants_owned = 1u << IMP_DATA_OPTIK;
    progress_install(PR(), IMP_DATA_OPTIK);
    pf_apply(&s_g);
    P()->ram = P()->ram_max;
    EXPECT_EQ(P()->ram, PF_BASE_RAM + 4);
    progress_remove(PR(), SLOT_OPTIK);
    pf_apply(&s_g);
    EXPECT_EQ(P()->ram_max, PF_BASE_RAM);
    EXPECT_EQ(P()->ram, PF_BASE_RAM);
    pf_apply(&s_g);                                  /* applying twice changes nothing */
    EXPECT_EQ(P()->ram_max, PF_BASE_RAM);
}

TEST(pf_leaving_the_shop_room_closes_the_stock) {
    at_merchant(39, 0);
    EXPECT(PR()->shop.open);
    int back = -1;
    for (int d = 0; d < cur()->ndoors; d++) if (s_g.run.map.room[cur()->door[d].to].depth > cur()->depth) back = d;
    through(back);
    EXPECT(!PR()->shop.open);
    EXPECT_EQ(s_g.pf.shop_room, -1);
}
