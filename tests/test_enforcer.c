/* The miniboss "Enforcer" (COMBAT_SPEC 25, V78-V84; RUN_SPEC 17, R101-R105) and the boss's
 * reward (R80, now decided in R104). */
#include <math.h>
#include <string.h>
#include "test.h"
#include "audio/synth.h"
#include "combat/combat.h"
#include "combat/ai.h"
#include "core/pak.h"
#include "game/anim.h"
#include "game/boss.h"
#include "game/game.h"
#include "progress/progress.h"
#include "run/runmap.h"

#define SEEDS 400

static Game s_g;

static void idle(int n) { for (int i = 0; i < n; i++) game_update(&s_g, 0, 0, 128, 128); }
static int count_kind(AiKind k) {
    int n = 0;
    for (int i = 0; i < s_g.cb.n; i++) n += s_g.cb.a[i].alive && i != s_g.player && s_g.ai.b[i].kind == k;
    return n;
}
static int has_sfx(int id) {
    for (int k = 0; k < s_g.nsfx; k++) if (s_g.sfx[k] == id) return 1;
    return 0;
}
/* an Enforcer in the wave arena with nothing else around, the player 120 E away and out of harm */
static int enforcer_alone(void) {
    combat_tuning_reset();
    game_init(&s_g);
    for (int i = 0; i < s_g.cb.n; i++) if (i != s_g.player) s_g.cb.a[i].alive = 0;
    s_g.cb.a[s_g.player].hp = s_g.cb.a[s_g.player].hp_max = 100000;
    return game_spawn(&s_g, AI_ENFORCER, 0, -120, 5);
}

TEST(enforcer_kind_is_appended_after_the_boss) {
    EXPECT_EQ(AI_ENFORCER, AI_BOSS + 1);
    EXPECT_EQ(AI_KIND_COUNT, AI_ENFORCER + 1);
    EXPECT_EQ((int)sizeof(((RoomWave *)0)->n), AI_KIND_COUNT);
    EXPECT(g_enemy[AI_ENFORCER].id && strcmp(g_enemy[AI_ENFORCER].id, "enforcer") == 0);
}

/* V79, V80: the combo is white (parryable, >= 14 frames), the charge red with a lunge (>= 24),
 * the slam a red area all around (>= 40); no dash, no gun */
TEST(enforcer_attacks_keep_the_signal_minimums) {
    const Moveset *m = &g_enforcer;
    for (int a = ACT_LIGHT1; a <= ACT_LIGHT2; a++) {
        const ActionDef *d = &m->act[a];
        EXPECT(d->active > 0);
        EXPECT(!(d->flags & AF_UNPARRYABLE));
        EXPECT(d->startup >= 14);
    }
    const ActionDef *ch = &m->act[ACT_HEAVY], *sl = &m->act[ACT_HEAVY_COMBO];
    EXPECT((ch->flags & AF_UNPARRYABLE) && (ch->flags & AF_LUNGE) && (ch->flags & AF_SUPERARMOR));
    EXPECT(ch->startup >= 24 && ch->step >= 100.0f && ch->arc < 360.0f);
    EXPECT((sl->flags & AF_UNPARRYABLE) && (sl->flags & AF_SUPERARMOR) && !(sl->flags & AF_LUNGE));
    EXPECT(sl->startup >= 40 && sl->arc >= 360.0f && sl->range >= 60.0f);
    EXPECT(!m->act[ACT_LIGHT3].active && !m->act[ACT_DASH].active && !m->act[ACT_DASH_ATTACK].active);
    EXPECT(m->act[ACT_FINISHER].recovery > 0);           /* it can be finished like anybody */
}

/* V78, V81, V82: its body, its rules, the banner and the bar */
TEST(enforcer_spawns_with_its_stats_banner_and_bar) {
    int id = enforcer_alone();
    EXPECT(id >= 0);
    const Actor *a = &s_g.cb.a[id];
    EXPECT_EQ(s_g.ai.b[id].kind, AI_ENFORCER);
    EXPECT_EQ(a->hp, ENFORCER_HP);
    EXPECT_EQ(ENFORCER_HP, 400);
    EXPECT_EQ(a->poise_max, ENFORCER_POISE * FX_ONE);
    EXPECT(a->moves == &g_enforcer);
    EXPECT(a->gun == 0);
    EXPECT(a->elite);
    EXPECT_EQ(a->hp_floor, 0);
    EXPECT_EQ(a->stagger_frames, ENFORCER_STAGGER);
    EXPECT_EQ(a->hack_resist, ENFORCER_HACK_RESIST);
    EXPECT_EQ(ENFORCER_HACK_RESIST, 50);
    EXPECT_EQ(a->finisher_pct, ENFORCER_FINISHER);
    EXPECT(a->hurt == ENFORCER_HURT);
    EXPECT_EQ(a->od, 0);
    EXPECT_EQ(miniboss_active(&s_g), id);
    EXPECT_EQ(boss_active(&s_g), -1);                    /* not the boss: no phases, no gang */
    EXPECT(s_g.banner && strcmp(s_g.banner, ENFORCER_NAME) == 0);
    EXPECT(has_sfx(SFX_BOSS_ROAR));
    BossHud h;
    EXPECT(boss_hud(&s_g, &h));
    EXPECT(h.name && strcmp(h.name, ENFORCER_NAME) == 0);
    EXPECT_EQ(h.nticks, 0);
    EXPECT_EQ(h.nphases, 0);
    EXPECT(!h.roar);
    s_g.cb.a[id].hp = ENFORCER_HP / 4;
    boss_hud(&s_g, &h);
    EXPECT(fabsf(h.hp - 0.25f) < 0.01f);
    s_g.cb.a[id].hp = 0; s_g.cb.a[id].alive = 0;
    idle(1);
    EXPECT(!boss_hud(&s_g, &h));
    EXPECT_EQ(miniboss_active(&s_g), -1);
    EXPECT(has_sfx(SFX_BOSS_PHASE));                     /* its fall (the arena's next wave takes the banner) */
    EXPECT_EQ(s_g.boss.mini_down, 1);
}

/* V81: its poise breaks into a long stagger; the finisher takes a small share and never kills */
TEST(enforcer_poise_breaks_into_a_stagger_and_the_finisher_takes_a_share) {
    int id = enforcer_alone();
    Actor *a = &s_g.cb.a[id];
    Actor *p = &s_g.cb.a[s_g.player];
    s_g.ai.b[id].kind = AI_NONE;                         /* hold it still */
    a->poise = 1;
    p->x = a->x; p->y = a->y + 24; p->face_x = 0; p->face_y = -1;
    int staggered = 0;
    for (int f = 0; f < 20 && !staggered; f++) {
        game_update(&s_g, f == 0 ? PAD_SQUARE : 0, f == 0 ? PAD_SQUARE : 0, 128, 0);
        for (int k = 0; k < s_g.cb.nev; k++)
            if (s_g.cb.ev[k].type == EV_STAGGER && s_g.cb.ev[k].dst == id) { staggered = 1; EXPECT_EQ(s_g.cb.ev[k].amount, ENFORCER_STAGGER); }
    }
    EXPECT(staggered);
    EXPECT_EQ(a->act, ACT_STAGGER);
    s_g.ai.b[id].kind = AI_ENFORCER;
    idle(24);                                            /* the player's light is over, it still reels */
    EXPECT_EQ(a->act, ACT_STAGGER);
    int hp = a->hp;
    game_update(&s_g, PAD_SQUARE, PAD_SQUARE, 128, 0);
    for (int f = 0; f < 10; f++) idle(1);
    EXPECT_EQ(combat_count(&s_g.cb, EV_FINISHER), 1);
    EXPECT_EQ(hp - a->hp, ENFORCER_HP * ENFORCER_FINISHER / 100);
    EXPECT(a->alive);
}

/* V82: quickhacks do half on it, like on the boss */
TEST(enforcer_quickhacks_do_half) {
    int id = enforcer_alone();
    Actor *a = &s_g.cb.a[id];
    Actor *p = &s_g.cb.a[s_g.player];
    p->x = a->x; p->y = a->y + 60;
    p->ram = p->ram_max = 10;
    s_g.ai.b[id].kind = AI_NONE;
    int hp = a->hp;
    Intent in[CB_MAX_ACTORS];
    memset(in, 0, sizeof(in));
    in[s_g.player].pressed = IN_HACK;
    in[s_g.player].hack = HACK_SHORT_CIRCUIT;
    in[s_g.player].hack_at = (int8_t)(id + 1);
    combat_step(&s_g.cb, in);
    memset(in, 0, sizeof(in));
    for (int f = 0; f < 200 && combat_count(&s_g.cb, EV_HACK_DONE) == 0; f++) combat_step(&s_g.cb, in);
    EXPECT_EQ(combat_count(&s_g.cb, EV_HACK_DONE), 1);
    int dmg = hp - a->hp;
    a->hack_resist = 0;                                  /* the same hack on a plain target */
    a->hp = hp;
    p->ram = 10;
    in[s_g.player].pressed = IN_HACK;
    in[s_g.player].hack = HACK_SHORT_CIRCUIT;
    in[s_g.player].hack_at = (int8_t)(id + 1);
    combat_step(&s_g.cb, in);
    memset(in, 0, sizeof(in));
    for (int f = 0; f < 200 && combat_count(&s_g.cb, EV_HACK_DONE) == 1; f++) combat_step(&s_g.cb, in);
    int full = hp - a->hp;
    EXPECT(dmg > 0);
    EXPECT(full >= 2 * dmg - 1 && full <= 2 * dmg + 1);
}

/* V80: up close it chains its white combo and ends it in the slam; from range it charges; never a
 * shot or a dash */
TEST(enforcer_ai_combos_slams_and_charges) {
    int seen[2][ACT_COUNT];
    memset(seen, 0, sizeof(seen));
    for (int dist = 0; dist < 2; dist++) {
        int id = enforcer_alone();
        Actor *a = &s_g.cb.a[id];
        Actor *p = &s_g.cb.a[s_g.player];
        ActionId was = ACT_IDLE;
        for (int f = 0; f < 2400; f++) {
            float want = dist ? 140.0f : 30.0f;
            float dx = p->x - a->x, dy = p->y - a->y, l = sqrtf(dx * dx + dy * dy);
            if (l > 0.01f) { p->x = a->x + dx / l * want; p->y = a->y + dy / l * want; }
            if (fabsf(p->x) > 200 || fabsf(p->y) > 200) { p->x = 0; p->y = 0; a->x = 0; a->y = -want; }
            a->hp = a->hp_max;
            p->hp = p->hp_max;
            idle(1);
            if (a->act != was) seen[dist][a->act] += a->act != ACT_IDLE;
            was = a->act;
        }
    }
    EXPECT(seen[0][ACT_LIGHT1] > 0 && seen[0][ACT_LIGHT2] > 0 && seen[0][ACT_HEAVY_COMBO] > 0);
    EXPECT(seen[1][ACT_HEAVY] > 0);
    for (int d = 0; d < 2; d++) EXPECT(seen[d][ACT_SHOOT] == 0 && seen[d][ACT_DASH] == 0);
}

/* R101: from tier 2 the elite room's guard is the Enforcer instead of the Razor; nowhere else;
 * the budget stays (it costs the Razor's 5 points) */
TEST(enforcer_guards_the_elite_room_from_tier_2) {
    RunMap m;
    int bad = 0, with = 0, without = 0;
    for (uint32_t s = 0; s < SEEDS; s++) {
        runmap_generate(&m, s * 2654435761u + 7u);
        for (int r = 0; r < m.nrooms; r++) {
            const Room *R = &m.room[r];
            int enf = runmap_room_enforcers(R), razors = 0;
            for (int w = 0; w < R->nwaves; w++) razors += R->wave[w].n[AI_RAZOR];
            if (R->type == ROOM_ELITE && R->tier >= RUN_ENFORCER_TIER) {
                with++;
                if (enf != 1 || razors != 0 || R->wave[R->nwaves - 1].n[AI_ENFORCER] != 1) bad++;
            } else {
                if (enf != 0) bad++;
                if (R->type == ROOM_ELITE) { without++; if (razors != 1) bad++; }
            }
            if (runmap_room_cost(R) != runmap_room_budget(R)) bad++;
        }
    }
    EXPECT_EQ(RUN_ENFORCER_TIER, 2);
    EXPECT_EQ(bad, 0);
    EXPECT(with > SEEDS / 2);                            /* most runs meet it: the elite prefers the deeper half */
    EXPECT(without > 0);
    EXPECT_EQ(runmap_kind_cost(AI_ENFORCER), runmap_kind_cost(AI_RAZOR));
    EXPECT_EQ(runmap_wave_enforcers(ROOM_ELITE, 2, 4, 5), 1);
    EXPECT_EQ(runmap_wave_enforcers(ROOM_ELITE, 2, 3, 5), 0);
    EXPECT_EQ(runmap_wave_enforcers(ROOM_ELITE, 1, 4, 5), 0);
    EXPECT_EQ(runmap_wave_enforcers(ROOM_EXIT, 4, 5, 6), 0);
    EXPECT_EQ(runmap_wave_enforcers(ROOM_COMBAT, 3, 4, 5), 0);
}

/* R102: in the run it comes with the elite's last wave, with the tier's HP, and shows its bar */
TEST(enforcer_comes_with_the_elite_rooms_last_wave) {
    uint32_t seed = 0;
    int elite = -1;
    for (uint32_t s = 1; s < 200 && elite < 0; s++) {
        combat_tuning_reset();
        game_init(&s_g);
        run_start(&s_g, s);
        int e = run_find_room(&s_g, ROOM_ELITE, 0);
        if (e >= 0 && s_g.run.map.room[e].tier >= RUN_ENFORCER_TIER) { seed = s; elite = e; }
    }
    EXPECT(elite >= 0);
    if (elite < 0) return;
    (void)seed;
    s_g.cb.a[s_g.player].hp = s_g.cb.a[s_g.player].hp_max = 100000;
    run_debug_enter(&s_g, elite);
    const Room *r = &s_g.run.map.room[elite];
    int met = -1;
    for (int f = 0; f < 20000 && met < 0; f++) {
        if (count_kind(AI_ENFORCER) == 0) {              /* clear the escorts' waves */
            for (int i = 0; i < s_g.cb.n; i++)
                if (i != s_g.player && s_g.cb.a[i].alive) { s_g.cb.a[i].hp = 0; s_g.cb.a[i].alive = 0; }
        } else {
            met = miniboss_active(&s_g);
        }
        s_g.cb.a[s_g.player].hp = 100000;
        idle(1);
    }
    EXPECT(met >= 0);
    if (met < 0) return;
    EXPECT_EQ(s_g.run.wave, r->nwaves);                  /* the last wave */
    EXPECT_EQ(s_g.cb.a[met].hp_max, (ENFORCER_HP * runmap_tier_hp_pct(r->tier) + 50) / 100);
    EXPECT_EQ(count_kind(AI_RAZOR), 0);
    BossHud h;
    EXPECT(boss_hud(&s_g, &h) && h.name && strcmp(h.name, ENFORCER_NAME) == 0);
}

/* kills a lone enemy `id` with the player's blade in a run room; returns the XP and credits it paid */
static void kill_in_run(int id, int *xp, int *cr) {
    Actor *p = &s_g.cb.a[s_g.player];
    p->hp = p->hp_max = 100000;
    int xp0 = s_g.pf.p.xp, cr0 = s_g.pf.p.credits;
    s_g.cb.a[id].hp = 1;
    s_g.cb.a[id].hp_floor = 0;
    for (int f = 0; f < 60 && s_g.cb.a[id].alive; f++) {
        p->x = s_g.cb.a[id].x; p->y = s_g.cb.a[id].y + 20;
        p->face_x = 0; p->face_y = -1;
        s_g.cb.a[id].od_invuln = 0;
        game_update(&s_g, (f % 8) == 0 ? PAD_SQUARE : 0, (f % 8) == 0 ? PAD_SQUARE : 0, 128, 0);
    }
    EXPECT(!s_g.cb.a[id].alive);
    idle(30);                                            /* nothing pays twice */
    *xp = s_g.pf.p.xp - xp0;
    *cr = s_g.pf.p.credits - cr0;
}

/* R80 / R104: the boss's kill pays its XP and its drop, once */
TEST(boss_kill_pays_xp_and_loot_once) {
    combat_tuning_reset();
    game_init(&s_g);
    run_start(&s_g, 31);
    run_debug_enter(&s_g, runmap_exit(&s_g.run.map));
    int id = boss_active(&s_g);
    EXPECT(id >= 0);
    if (id < 0) return;
    s_g.boss.phase = BOSS_PHASES - 1;
    int xp, cr, items0 = __builtin_popcount(s_g.pf.p.implants_owned) + __builtin_popcount(s_g.pf.p.weapons_owned);
    kill_in_run(id, &xp, &cr);
    EXPECT_EQ(g_enemy[AI_BOSS].rewards.xp, 250);
    EXPECT(xp == progress_xp_for_kill(AI_BOSS) || xp == progress_xp_for_kill(AI_BOSS) + PROG_XP_FINISHER);
    EXPECT(cr >= g_enemy[AI_BOSS].drop.credits_min && cr <= g_enemy[AI_BOSS].drop.credits_max + 50);
    EXPECT(g_enemy[AI_BOSS].drop.credits_min >= 150);
    EXPECT_EQ(g_enemy[AI_BOSS].drop.implant_pct, 100);
    int items = __builtin_popcount(s_g.pf.p.implants_owned) + __builtin_popcount(s_g.pf.p.weapons_owned);
    EXPECT(items == items0 + 1 || cr > g_enemy[AI_BOSS].drop.credits_max);   /* the implant, straight in */
    EXPECT(s_g.boss.defeated);
    EXPECT_EQ(s_g.run.phase, RP_WON);
}

/* R104: the Enforcer's kill pays its XP and its drop, once */
TEST(enforcer_kill_pays_xp_and_loot_once) {
    combat_tuning_reset();
    game_init(&s_g);
    run_start(&s_g, 31);
    run_debug_enter(&s_g, 0);
    for (int i = 0; i < s_g.cb.n; i++) if (i != s_g.player) s_g.cb.a[i].alive = 0;
    int id = game_spawn(&s_g, AI_ENFORCER, 0, -60, 9);
    EXPECT(id >= 0);
    if (id < 0) return;
    int xp, cr;
    kill_in_run(id, &xp, &cr);
    EXPECT_EQ(g_enemy[AI_ENFORCER].rewards.xp, 120);
    EXPECT(xp == progress_xp_for_kill(AI_ENFORCER) || xp == progress_xp_for_kill(AI_ENFORCER) + PROG_XP_FINISHER);
    EXPECT(cr >= g_enemy[AI_ENFORCER].drop.credits_min && cr <= g_enemy[AI_ENFORCER].drop.credits_max + 50);
    EXPECT(g_enemy[AI_ENFORCER].drop.credits_min > g_enemy[AI_RAZOR].drop.credits_max);
}

/* V83: the art: the combo swings attack_a, the charge attack_b, the slam attack_c */
typedef struct { const char *name; int dir, n; } Fake;
static int fake_frames(void *ctx, const char *name, int dir) {
    for (const Fake *f = ctx; f->name; f++)
        if (f->dir == dir && strcmp(f->name, name) == 0) return f->n;
    return 0;
}
static const Fake k_art[] = {
    { "miniboss_idle", PAK_DIR_E, 4 }, { "miniboss_walk", PAK_DIR_E, 6 }, { "miniboss_attack_a", PAK_DIR_E, 6 },
    { "miniboss_attack_b", PAK_DIR_E, 6 }, { "miniboss_attack_c", PAK_DIR_E, 6 }, { "miniboss_hit", PAK_DIR_E, 2 },
    { "miniboss_stagger", PAK_DIR_E, 4 }, { "miniboss_death", PAK_DIR_E, 8 },
    { 0, 0, 0 },
};
static const char *pick(ActionId act, int dead_t) {
    static AnimPick p;
    Actor a;
    memset(&a, 0, sizeof(a));
    a.alive = 1; a.moves = &g_enforcer; a.melee[0] = a.moves;
    a.act = act; a.frame = 1; a.face_x = 1; a.lock = -1; a.act_len = 30 * FX_ONE;
    AnimCtx c;
    memset(&c, 0, sizeof(c));
    c.set = ANIM_SET_MINIBOSS; c.dead_t = dead_t;
    memset(&p, 0, sizeof(p));
    if (!anim_pick(&a, &c, 1.0f, 0.0f, fake_frames, (void *)k_art, &p)) return "";
    return p.name;
}

TEST(enforcer_anim_picks_its_attacks) {
    EXPECT(strcmp(pick(ACT_IDLE, -1), "miniboss_idle") == 0);
    EXPECT(strcmp(pick(ACT_LIGHT1, -1), "miniboss_attack_a") == 0);
    EXPECT(strcmp(pick(ACT_LIGHT2, -1), "miniboss_attack_a") == 0);
    EXPECT(strcmp(pick(ACT_HEAVY, -1), "miniboss_attack_b") == 0);
    EXPECT(strcmp(pick(ACT_HEAVY_COMBO, -1), "miniboss_attack_c") == 0);
    EXPECT(strcmp(pick(ACT_STAGGER, -1), "miniboss_stagger") == 0);
    EXPECT(strcmp(pick(ACT_RECOIL, -1), "miniboss_hit") == 0);
    EXPECT(strcmp(pick(ACT_IDLE, 5), "miniboss_death") == 0);
}
