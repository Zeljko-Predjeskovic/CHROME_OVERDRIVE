/* B21: the gang leader boss (COMBAT_SPEC 24, V69-V77; RUN_SPEC 14, R76-R80). */
#include "progress/progress.h"
#include <math.h>
#include <string.h>
#include "test.h"
#include "audio/synth.h"
#include "combat/combat.h"
#include "combat/ai.h"
#include "game/anim.h"
#include "game/boss.h"
#include "game/game.h"
#include "core/pak.h"

static Game s_g;
static Combat s_c;
static Intent s_in[CB_MAX_ACTORS];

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
/* a boss in the wave arena with nothing else around, the player 120 E away and out of harm */
static int boss_alone(void) {
    combat_tuning_reset();
    game_init(&s_g);
    for (int i = 0; i < s_g.cb.n; i++) if (i != s_g.player) s_g.cb.a[i].alive = 0;
    s_g.cb.a[s_g.player].hp = s_g.cb.a[s_g.player].hp_max = 100000;
    int id = game_spawn(&s_g, AI_BOSS, 0, -120, 5);
    return id;
}

TEST(boss_kind_is_appended_after_the_swarm) {
    EXPECT_EQ(AI_BOSS, AI_SWARM + 1);
    EXPECT_EQ(AI_KIND_COUNT, AI_BOSS + 1);
    EXPECT_EQ((int)sizeof(((RoomWave *)0)->n), AI_KIND_COUNT);
}

/* spec 9 for every boss attack: white >= 14 frames, red >= 24, red area (360) >= 40, laser >= 30 */
TEST(boss_attacks_keep_the_signal_minimums) {
    const Moveset *m[3] = { &g_boss_p1, &g_boss_p2, &g_boss_p3 };
    int red = 0, area = 0, white = 0;
    for (int p = 0; p < 3; p++)
        for (int a = ACT_LIGHT1; a <= ACT_DASH_ATTACK; a++) {
            const ActionDef *d = &m[p]->act[a];
            if (!d->startup && !d->active && !d->recovery) continue;
            if (d->flags & AF_UNPARRYABLE) {
                red++;
                EXPECT(d->startup >= 24);
                if (d->arc >= 360.0f) { area++; EXPECT(d->startup >= 40); }
            } else {
                white++;
                EXPECT(d->startup >= 14);
            }
            EXPECT(!m[p]->act[ACT_DASH].active);         /* the boss never dashes */
        }
    EXPECT(red >= 4 && area >= 2 && white >= 8);
    EXPECT(g_boss_cannon.aim >= 30);
    for (int p = 0; p < BOSS_PHASES; p++) EXPECT(g_boss_phase[p].moves == m[p]);
    EXPECT(g_boss_phase[0].gun == 0 && g_boss_phase[1].gun == &g_boss_cannon && g_boss_phase[2].gun == &g_boss_cannon);
}

/* V70: a charge stands through its wind-up, then covers its step in the active frames */
TEST(boss_charge_stands_still_then_lunges) {
    combat_tuning_reset();
    combat_init(&s_c);
    combat_add(&s_c, &g_katana, 0, 1000, 1000, 400, 0);
    int b = combat_add(&s_c, &g_boss_p1, 1, 1000, 1000, 0, 0);
    memset(s_in, 0, sizeof(s_in));
    s_in[b].pressed = IN_HEAVY; s_in[b].mx = 1;
    combat_step(&s_c, s_in);
    memset(s_in, 0, sizeof(s_in));
    const ActionDef *d = &g_boss_p1.act[ACT_HEAVY];
    EXPECT_EQ(s_c.a[b].act, ACT_HEAVY);
    for (int f = 1; f < d->startup; f++) combat_step(&s_c, s_in);
    EXPECT(fabsf(s_c.a[b].x) < 0.01f);                   /* the whole wind-up in place */
    for (int f = 0; f < d->active; f++) combat_step(&s_c, s_in);
    EXPECT(fabsf(s_c.a[b].x - d->step) < 0.5f);          /* then the whole step */
}

/* V71: no hit takes the boss below the floor of its phase */
TEST(boss_damage_stops_at_the_phase_floor) {
    combat_tuning_reset();
    combat_init(&s_c);
    int p = combat_add(&s_c, &g_katana, 0, 1000, 1000, 0, 0);
    int b = combat_add(&s_c, &g_boss_p1, 1, 100, 1000, 20, 0);
    s_c.a[b].hp_floor = 95;
    memset(s_in, 0, sizeof(s_in));
    s_in[p].pressed = s_in[p].held = IN_LIGHT; s_in[p].mx = 1;
    for (int f = 0; f < 12; f++) { combat_step(&s_c, s_in); memset(s_in, 0, sizeof(s_in)); }
    EXPECT_EQ(combat_count(&s_c, EV_HIT), 1);
    EXPECT_EQ(s_c.a[b].hp, 95);
    EXPECT(s_c.a[b].alive);
    s_c.a[b].hp_floor = 0;                               /* the last phase has none */
    s_c.a[b].hp = 5;
    s_in[p].pressed = s_in[p].held = IN_LIGHT; s_in[p].mx = 1;
    for (int f = 0; f < 40; f++) { combat_step(&s_c, s_in); memset(s_in, 0, sizeof(s_in)); }
    EXPECT(!s_c.a[b].alive);
}

TEST(boss_spawns_with_phase_1_stats) {
    int id = boss_alone();
    EXPECT(id >= 0);
    const Actor *a = &s_g.cb.a[id];
    EXPECT_EQ(s_g.ai.b[id].kind, AI_BOSS);
    EXPECT_EQ(a->hp, BOSS_HP);
    EXPECT_EQ(a->poise_max, BOSS_POISE * FX_ONE);
    EXPECT(a->moves == &g_boss_p1);
    EXPECT(a->gun == 0);
    EXPECT(a->elite);
    EXPECT_EQ(a->hp_floor, boss_phase_floor(0, BOSS_HP));
    EXPECT_EQ(boss_phase_floor(0, 900), 594);
    EXPECT_EQ(boss_phase_floor(1, 900), 297);
    EXPECT_EQ(boss_phase_floor(2, 900), 0);
    EXPECT_EQ(a->hack_resist, BOSS_HACK_RESIST);
    EXPECT_EQ(a->finisher_pct, BOSS_FINISHER);
    EXPECT(a->hurt == BOSS_HURT);
    EXPECT_EQ(boss_active(&s_g), id);
    EXPECT_EQ(boss_phase(&s_g), 0);
    EXPECT(s_g.banner && strcmp(s_g.banner, BOSS_NAME) == 0);
}

/* V74: at the floor: roar (invulnerable, frozen), banner, sounds, then the phase's adds */
TEST(boss_phase_change_roars_then_calls_its_gang) {
    int id = boss_alone();
    Actor *a = &s_g.cb.a[id];
    a->hp = a->hp_floor;
    idle(1);
    EXPECT_EQ(boss_phase(&s_g), 1);
    EXPECT(boss_roaring(&s_g));
    EXPECT(has_sfx(SFX_BOSS_ROAR));
    EXPECT(s_g.banner && strcmp(s_g.banner, "PHASE 2") == 0);
    EXPECT(a->moves == &g_boss_p2);
    EXPECT(a->gun == &g_boss_cannon);
    EXPECT_EQ(a->act, ACT_RECOIL);
    EXPECT(a->od_invuln > 0);
    EXPECT_EQ(a->poise, a->poise_max);
    EXPECT_EQ(a->hp_floor, boss_phase_floor(1, a->hp_max));
    EXPECT_EQ(count_kind(AI_STREET_PUNK), 0);
    int hp = a->hp, heard = 0;
    for (int f = 0; f < BOSS_ROAR + 2; f++) {
        a->hp = hp;
        idle(1);
        heard |= has_sfx(SFX_BOSS_PHASE);
    }
    EXPECT(heard);
    EXPECT(!boss_roaring(&s_g));
    EXPECT_EQ(count_kind(AI_STREET_PUNK), g_boss_phase[1].adds);
    EXPECT_EQ(s_g.boss.called, g_boss_phase[1].adds);
}

/* V74: nothing hurts it while it roars */
TEST(boss_roar_is_invulnerable) {
    int id = boss_alone();
    Actor *a = &s_g.cb.a[id];
    Actor *p = &s_g.cb.a[s_g.player];
    a->hp = a->hp_floor;
    idle(1);
    int hp = a->hp;
    p->x = a->x; p->y = a->y + 20; p->face_x = 0; p->face_y = -1;
    for (int f = 0; f < 30; f++) game_update(&s_g, PAD_SQUARE, (f % 6) == 0 ? PAD_SQUARE : 0, 128, 0);
    EXPECT_EQ(a->hp, hp);
    EXPECT(boss_roaring(&s_g));
}

/* V71: the finisher works only on a staggered boss and takes BOSS_FINISHER % of its HP */
TEST(boss_finisher_takes_a_small_share) {
    int id = boss_alone();
    Actor *a = &s_g.cb.a[id];
    Actor *p = &s_g.cb.a[s_g.player];
    p->x = a->x; p->y = a->y + 20; p->face_x = 0; p->face_y = -1;
    cb_stagger(&s_g.cb, id, BOSS_STAGGER);
    int hp = a->hp;
    game_update(&s_g, PAD_SQUARE, PAD_SQUARE, 128, 128);
    for (int f = 0; f < 10; f++) idle(1);
    EXPECT_EQ(combat_count(&s_g.cb, EV_FINISHER), 1);
    EXPECT_EQ(hp - a->hp, BOSS_HP * BOSS_FINISHER / 100);
    EXPECT(a->alive);
}

/* V75: quickhacks do half on it */
TEST(boss_quickhacks_do_half) {
    int id = boss_alone();
    Actor *a = &s_g.cb.a[id];
    Actor *p = &s_g.cb.a[s_g.player];
    p->x = a->x; p->y = a->y + 60;
    p->ram = p->ram_max = 10;
    int hp = a->hp;
    Intent in[CB_MAX_ACTORS];
    memset(in, 0, sizeof(in));
    in[s_g.player].pressed = IN_HACK;
    in[s_g.player].hack = HACK_SHORT_CIRCUIT;
    in[s_g.player].hack_at = (int8_t)(id + 1);
    s_g.ai.b[id].kind = AI_NONE;                  /* hold it still */
    combat_step(&s_g.cb, in);
    memset(in, 0, sizeof(in));
    for (int f = 0; f < 200 && combat_count(&s_g.cb, EV_HACK_DONE) == 0; f++) combat_step(&s_g.cb, in);
    EXPECT_EQ(combat_count(&s_g.cb, EV_HACK_DONE), 1);
    int dmg = hp - a->hp;
    a->hack_resist = 0;                           /* the same hack on a plain target */
    a->hp = hp;
    in[s_g.player].pressed = IN_HACK;
    in[s_g.player].hack = HACK_SHORT_CIRCUIT;
    in[s_g.player].hack_at = (int8_t)(id + 1);
    p->ram = 10;
    combat_step(&s_g.cb, in);
    memset(in, 0, sizeof(in));
    for (int f = 0; f < 200 && combat_count(&s_g.cb, EV_HACK_DONE) == 1; f++) combat_step(&s_g.cb, in);
    int full = hp - a->hp;
    EXPECT(dmg > 0);
    EXPECT(full >= 2 * dmg - 1 && full <= 2 * dmg + 1);
    /* a status from a hack runs half as long */
    a->hack_resist = BOSS_HACK_RESIST;
    in[s_g.player].pressed = IN_HACK;
    in[s_g.player].hack = HACK_WEAPON_BLOCK;
    in[s_g.player].hack_at = (int8_t)(id + 1);
    p->ram = 10;
    combat_step(&s_g.cb, in);
    memset(in, 0, sizeof(in));
    for (int f = 0; f < 200 && combat_count(&s_g.cb, EV_HACK_DONE) == 2; f++) combat_step(&s_g.cb, in);
    int left = combat_status_left(a, ST_WEAPON_BLOCKED);
    EXPECT(left > 0 && left <= g_status[ST_WEAPON_BLOCKED].duration / 2);
}

/* V76: the gang keeps coming until the phase's gang is spent; the boss's death ends it */
TEST(boss_gang_refills_up_to_the_phase_total_then_flees_at_its_death) {
    int id = boss_alone();
    Actor *a = &s_g.cb.a[id];
    a->hp = a->hp_floor;
    idle(BOSS_ROAR + 3);
    const BossPhaseDef *d = &g_boss_phase[1];
    for (int f = 0; f < 20000 && s_g.boss.called < d->gang; f++) {
        for (int i = 0; i < s_g.cb.n; i++)       /* kill one add a second */
            if (f % 60 == 0 && i != s_g.player && i != id && s_g.cb.a[i].alive) { s_g.cb.a[i].hp = 0; s_g.cb.a[i].alive = 0; break; }
        a->hp = a->hp_floor + 1;                 /* the boss stays in phase 2 */
        idle(1);
        EXPECT(count_kind(AI_STREET_PUNK) <= BOSS_ADDS_MAX);
    }
    EXPECT_EQ(s_g.boss.called, d->gang);
    for (int f = 0; f < 600; f++) {
        for (int i = 0; i < s_g.cb.n; i++)
            if (i != s_g.player && i != id && s_g.cb.a[i].alive) { s_g.cb.a[i].hp = 0; s_g.cb.a[i].alive = 0; }
        idle(1);
    }
    EXPECT_EQ(count_kind(AI_STREET_PUNK), 0);    /* spent: no more */
    EXPECT_EQ(s_g.boss.called, d->gang);
    idle(1);
    s_g.boss.called = 0;                          /* two more adds, then the boss falls */
    a->hp = a->hp_floor + 1;
    for (int f = 0; f < d->refill_every + 5; f++) idle(1);
    EXPECT(count_kind(AI_STREET_PUNK) > 0);
    a->hp = 0; a->alive = 0;
    idle(1);
    EXPECT_EQ(count_kind(AI_STREET_PUNK), 0);
    EXPECT(s_g.boss.defeated);
    EXPECT_EQ(boss_active(&s_g), -1);
}

/* V72: phase 1 charges from range and chains up close; phase 2 shoots from range */
TEST(boss_ai_uses_the_moves_of_its_phase) {
    int seen[3][ACT_COUNT];
    memset(seen, 0, sizeof(seen));
    for (int ph = 0; ph < 3; ph++)
        for (int dist = 0; dist < 2; dist++) {
            int id = boss_alone();
            Actor *a = &s_g.cb.a[id];
            Actor *p = &s_g.cb.a[s_g.player];
            if (ph > 0) {                         /* straight into phase ph, no gang */
                for (int k = 1; k <= ph; k++) { a->hp = a->hp_floor; idle(1); s_g.boss.roar = 1; idle(1); }
                for (int i = 0; i < s_g.cb.n; i++) if (i != s_g.player && i != id) s_g.cb.a[i].alive = 0;
                s_g.boss.called = g_boss_phase[ph].gang;
            }
            EXPECT_EQ(boss_phase(&s_g), ph);
            ActionId was = ACT_IDLE;
            for (int f = 0; f < 1800; f++) {
                float want = dist ? 150.0f : 30.0f;   /* the player holds the distance */
                float dx = p->x - a->x, dy = p->y - a->y, l = sqrtf(dx * dx + dy * dy);
                if (l > 0.01f) { p->x = a->x + dx / l * want; p->y = a->y + dy / l * want; }
                if (fabsf(p->x) > 200 || fabsf(p->y) > 200) { p->x = 0; p->y = 0; a->x = 0; a->y = dist ? -150.0f : -30.0f; }
                a->hp = a->hp_max;                     /* no phase change */
                p->hp = p->hp_max;
                idle(1);
                if (a->act != was) seen[ph][a->act] += a->act != ACT_IDLE;
                was = a->act;
            }
        }
    EXPECT(seen[0][ACT_HEAVY] > 0 && seen[0][ACT_LIGHT1] > 0 && seen[0][ACT_LIGHT3] > 0);
    EXPECT_EQ(seen[0][ACT_SHOOT], 0);                /* no gun in phase 1 */
    EXPECT(seen[1][ACT_SHOOT] > 0 && seen[1][ACT_HEAVY] > 0 && seen[1][ACT_LIGHT1] > 0);
    EXPECT(seen[2][ACT_SHOOT] > 0 && seen[2][ACT_HEAVY] > 0 && seen[2][ACT_HEAVY_COMBO] > 0);
}

/* R76: the exit room holds the boss and nothing else; its death wins the run */
TEST(boss_exit_room_is_the_boss_arena_and_its_death_wins) {
    combat_tuning_reset();
    game_init(&s_g);
    run_start(&s_g, 31);
    int ex = runmap_exit(&s_g.run.map);
    run_debug_enter(&s_g, ex);
    EXPECT_EQ(game_enemies_alive(&s_g), 1);
    EXPECT_EQ(count_kind(AI_BOSS), 1);
    int id = boss_active(&s_g);
    EXPECT(id >= 0);
    const Room *r = &s_g.run.map.room[ex];
    EXPECT_EQ(s_g.cb.a[id].hp_max, (BOSS_HP * runmap_tier_hp_pct(r->tier) + 50) / 100);   /* R77 */
    EXPECT_EQ(s_g.cb.a[id].hp_floor, boss_phase_floor(0, s_g.cb.a[id].hp_max));
    for (int f = 0; f < 3 * RUN_WAVE_PAUSE; f++) idle(1);
    EXPECT_EQ(game_enemies_alive(&s_g), 1);       /* no waves come */
    EXPECT_EQ(s_g.run.phase, RP_FIGHT);
    s_g.cb.a[id].hp = 0; s_g.cb.a[id].alive = 0;
    idle(1);
    EXPECT_EQ(s_g.run.phase, RP_WON);
    EXPECT_EQ(s_g.run.meta.wins, 1);
}

/* a new room or a new run forgets the boss */
TEST(boss_state_resets_with_a_new_run) {
    int id = boss_alone();
    EXPECT(id >= 0);
    game_new_run(&s_g);
    EXPECT_EQ(boss_active(&s_g), -1);
    EXPECT_EQ(s_g.boss.actor, -1);
    EXPECT(!s_g.boss.defeated);
    idle(2);
    EXPECT(!s_g.boss.defeated);
}

/* ------------------------------------------------------------ V77: the art of each phase */
typedef struct { const char *name; int dir, n; } BossFake;
static const BossFake *s_bf;
static int boss_frames(void *ctx, const char *name, int dir) {
    (void)ctx;
    for (const BossFake *f = s_bf; f && f->name; f++)
        if (f->dir == dir && strcmp(f->name, name) == 0) return f->n;
    return 0;
}
static const BossFake k_boss_art[] = {
    { "boss_p1_idle", PAK_DIR_E, 4 }, { "boss_p1_walk", PAK_DIR_E, 6 }, { "boss_p1_attack_a", PAK_DIR_E, 6 },
    { "boss_p1_attack_c", PAK_DIR_E, 6 }, { "boss_p1_phase", PAK_DIR_E, 8 },
    { "boss_p2_idle", PAK_DIR_E, 4 }, { "boss_p2_attack_c", PAK_DIR_E, 6 }, { "boss_p2_phase", PAK_DIR_E, 8 },
    { "boss_p3_attack_a", PAK_DIR_E, 6 },
    { 0, 0, 0 },
};
static AnimPick boss_pick(ActionId act, int phase, int roar) {
    Actor a;
    memset(&a, 0, sizeof(a));
    a.alive = 1; a.moves = g_boss_phase[phase].moves; a.melee[0] = a.moves;
    a.act = act; a.frame = 1; a.face_x = 1; a.lock = -1;
    AnimCtx c;
    memset(&c, 0, sizeof(c));
    c.set = ANIM_SET_BOSS; c.dead_t = -1; c.phase = phase; c.roar = roar;
    AnimPick p;
    memset(&p, 0, sizeof(p));
    s_bf = k_boss_art;
    if (!anim_pick(&a, &c, 1.0f, 0.0f, boss_frames, 0, &p)) p.name[0] = 0;
    return p;
}

TEST(boss_anim_picks_the_set_of_its_phase_with_p1_as_fallback) {
    EXPECT(strcmp(boss_pick(ACT_IDLE, 0, 0).name, "boss_p1_idle") == 0);
    EXPECT(strcmp(boss_pick(ACT_IDLE, 1, 0).name, "boss_p2_idle") == 0);
    EXPECT(strcmp(boss_pick(ACT_HEAVY, 1, 0).name, "boss_p2_attack_c") == 0);
    EXPECT(strcmp(boss_pick(ACT_LIGHT1, 1, 0).name, "boss_p1_attack_a") == 0);   /* p2 has no attack_a: p1's */
    EXPECT(strcmp(boss_pick(ACT_LIGHT1, 2, 0).name, "boss_p3_attack_a") == 0);
    EXPECT(strcmp(boss_pick(ACT_IDLE, 2, 0).name, "boss_p1_idle") == 0);         /* no p3 idle: p1's */
}

TEST(boss_anim_roar_plays_the_phase_animation) {
    AnimPick p = boss_pick(ACT_RECOIL, 1, 1);
    EXPECT(strcmp(p.name, "boss_p2_phase") == 0);
    EXPECT_EQ(p.key, AK_PHASE);
    EXPECT_EQ(p.frame, 0);
    p = boss_pick(ACT_RECOIL, 1, BOSS_ROAR);                 /* the roar's last frame: the last picture */
    EXPECT_EQ(p.frame, 7);
    p = boss_pick(ACT_RECOIL, 2, 1);                         /* no p3 phase art: p1's */
    EXPECT(strcmp(p.name, "boss_p1_phase") == 0);
}

/* ------------------------------------------------------------ the HUD bar and the drawing helpers */
TEST(boss_hud_reads_name_hp_and_phase_ticks) {
    BossHud h;
    combat_tuning_reset();
    game_init(&s_g);
    EXPECT(!boss_hud(&s_g, &h));                  /* no boss: no bar */
    int id = boss_alone();
    EXPECT(boss_hud(&s_g, &h));
    EXPECT(strcmp(h.name, BOSS_NAME) == 0);
    EXPECT(h.hp > 0.999f && h.hp <= 1.0f);
    EXPECT_EQ(h.phase, 0);
    EXPECT_EQ(h.nticks, BOSS_PHASES - 1);
    EXPECT(fabsf(h.tick[0] - 0.66f) < 0.001f && fabsf(h.tick[1] - 0.33f) < 0.001f);
    Actor *a = &s_g.cb.a[id];
    a->hp = a->hp_max / 2;
    boss_hud(&s_g, &h);
    EXPECT(fabsf(h.hp - 0.5f) < 0.01f);
    a->hp = a->hp_floor;
    idle(1);
    boss_hud(&s_g, &h);
    EXPECT_EQ(h.phase, 1);
    EXPECT(h.roar);
    EXPECT_EQ(boss_roar_frame(&s_g), 1);
    idle(9);
    EXPECT_EQ(boss_roar_frame(&s_g), 10);
    a->alive = 0;
    idle(1);
    EXPECT(!boss_hud(&s_g, &h));
    EXPECT_EQ(boss_roar_frame(&s_g), 0);
}

/* R80: the progress tables have no boss row: its kill rolls nothing (and never reads past them) */
TEST(boss_kill_gives_no_drop_until_the_tables_have_a_row) {
    combat_tuning_reset();
    game_init(&s_g);
    run_start(&s_g, 31);
    run_debug_enter(&s_g, runmap_exit(&s_g.run.map));
    int id = boss_active(&s_g);
    EXPECT(id >= 0);
    int cr = s_g.pf.p.credits, xp = s_g.pf.p.xp;
    s_g.cb.a[id].hp = 1;
    s_g.cb.a[id].hp_floor = 0;
    s_g.boss.phase = BOSS_PHASES - 1;
    Actor *p = &s_g.cb.a[s_g.player];
    p->x = s_g.cb.a[id].x; p->y = s_g.cb.a[id].y + 20;
    s_g.ai.b[id].kind = AI_BOSS;
    for (int f = 0; f < 40 && s_g.cb.a[id].alive; f++) {
        float dx = s_g.cb.a[id].x - p->x, dy = s_g.cb.a[id].y - p->y;
        p->face_x = dx; p->face_y = dy;
        Intent in[CB_MAX_ACTORS];
        memset(in, 0, sizeof(in));
        in[s_g.player].pressed = in[s_g.player].held = (f % 8) == 0 ? IN_LIGHT : 0;
        in[s_g.player].mx = dx; in[s_g.player].my = dy;
        game_update(&s_g, (f % 8) == 0 ? PAD_SQUARE : 0, (f % 8) == 0 ? PAD_SQUARE : 0, 128, 128);
    }
    EXPECT(!s_g.cb.a[id].alive);
    EXPECT_EQ(s_g.ai.b[id].kind, AI_NONE);
    EXPECT_EQ(s_g.pf.p.credits, cr);
    EXPECT_EQ(s_g.pf.p.xp, xp);
    EXPECT(s_g.boss.defeated);
}

/* B21 merge: the loot table is sized by AiKind, so a boss kill rolls an empty drop, never past the end */
TEST(loot_table_has_a_row_for_every_kind) {
    for (int k = AI_NONE + 1; k < AI_KIND_COUNT; k++) {
        Progress p;
        memset(&p, 0, sizeof(p));
        p.rng_loot = 12345u;
        Drop d = progress_roll_drop(&p, (AiKind)k);
        EXPECT(d.credits >= 0 && d.credits < 1000);
        if (k == AI_BOSS) EXPECT_EQ(d.credits, 0);
    }
}
