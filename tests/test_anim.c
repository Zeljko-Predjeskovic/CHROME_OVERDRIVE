/* Sprite animation selection (src/game/anim.c, B18): action -> animation name and frame,
 * facing -> screen direction with mirroring, fallbacks when art is missing. */
#include <string.h>
#include "test.h"
#include "core/pak.h"
#include "game/anim.h"

/* a fake pak: (name, dir, frames) */
typedef struct { const char *name; int dir, n; } FakeSprite;
static const FakeSprite *s_fake;
static int fake_frames(void *ctx, const char *name, int dir) {
    (void)ctx;
    for (const FakeSprite *f = s_fake; f && f->name; f++)
        if (f->dir == dir && strcmp(f->name, name) == 0) return f->n;
    return 0;
}
static const FakeSprite k_all_e[] = {
    { "player_idle", PAK_DIR_E, 4 }, { "player_run", PAK_DIR_E, 6 }, { "player_dash", PAK_DIR_E, 3 },
    { "player_katana_light1", PAK_DIR_E, 4 }, { "player_katana_light2", PAK_DIR_E, 4 },
    { "player_katana_light3", PAK_DIR_E, 5 }, { "player_katana_heavy", PAK_DIR_E, 6 },
    { "player_hammer_light1", PAK_DIR_E, 5 }, { "player_hammer_light2", PAK_DIR_E, 5 },
    { "player_hammer_heavy", PAK_DIR_E, 7 }, { "player_guard", PAK_DIR_E, 2 }, { "player_shoot", PAK_DIR_E, 3 },
    { "player_hit", PAK_DIR_E, 2 }, { "player_stagger", PAK_DIR_E, 4 }, { "player_hack", PAK_DIR_E, 3 },
    { "player_finisher_katana", PAK_DIR_E, 8 }, { "player_death", PAK_DIR_S, 6 }, { "player_death", PAK_DIR_E, 6 },
    { "punk_idle", PAK_DIR_E, 4 }, { "punk_attack", PAK_DIR_E, 5 }, { "punk_run", PAK_DIR_E, 6 },
    { "gunslinger_aim", PAK_DIR_E, 2 }, { "gunslinger_shoot", PAK_DIR_E, 3 }, { "gunslinger_idle", PAK_DIR_E, 4 },
    { "drone_fly", PAK_DIR_E, 4 }, { "drone_low", PAK_DIR_E, 2 }, { "drone_shoot", PAK_DIR_E, 3 },
    { "razor_idle", PAK_DIR_E, 4 }, { "razor_od", PAK_DIR_E, 2 },
    { "miniboss_attack_a", PAK_DIR_E, 6 }, { "miniboss_attack_b", PAK_DIR_E, 6 }, { "miniboss_attack_c", PAK_DIR_E, 6 },
    { "miniboss_walk", PAK_DIR_E, 6 },
    { "boss_p1_attack_b", PAK_DIR_E, 6 }, { "boss_p1_phase", PAK_DIR_E, 8 }, { "boss_p1_idle", PAK_DIR_E, 4 },
    { 0, 0, 0 },
};

static Actor s_a;
static AnimCtx s_c;
static void actor(const Moveset *m, ActionId act, int frame) {
    memset(&s_a, 0, sizeof(s_a));
    s_a.alive = 1; s_a.is_player = 1; s_a.moves = m; s_a.melee[0] = m;
    s_a.act = act; s_a.frame = frame; s_a.face_x = 1; s_a.lock = -1;
    memset(&s_c, 0, sizeof(s_c));
    s_c.set = ANIM_SET_PLAYER; s_c.dead_t = -1;
}
static AnimPick s_p;
static const FakeSprite k_only_s[] = { { "player_idle", PAK_DIR_S, 4 }, { 0, 0, 0 } };
static int pick(void) { s_fake = k_all_e; return anim_pick(&s_a, &s_c, 1.0f, 0.0f, fake_frames, 0, &s_p); }

TEST(anim_spread_lines_the_windup_up_with_the_startup) {
    /* katana light 1: startup 5, active 3, recovery 14; 4 frames: 1 wind-up, 1 strike, 2 recovery */
    EXPECT_EQ(anim_spread(1, 5, 3, 22, 4, 1, 1), 0);
    EXPECT_EQ(anim_spread(5, 5, 3, 22, 4, 1, 1), 0);    /* last startup frame: still winding up */
    EXPECT_EQ(anim_spread(6, 5, 3, 22, 4, 1, 1), 1);    /* first active frame: the strike */
    EXPECT_EQ(anim_spread(8, 5, 3, 22, 4, 1, 1), 1);
    EXPECT_EQ(anim_spread(9, 5, 3, 22, 4, 1, 1), 2);
    EXPECT_EQ(anim_spread(15, 5, 3, 22, 4, 1, 1), 2);
    EXPECT_EQ(anim_spread(16, 5, 3, 22, 4, 1, 1), 3);
    EXPECT_EQ(anim_spread(22, 5, 3, 22, 4, 1, 1), 3);
    /* katana heavy: 6 frames, 2 charge frames over startup 16, 2 strike over active 5, 2 recovery */
    EXPECT_EQ(anim_spread(8, 16, 5, 45, 6, 2, 2), 0);
    EXPECT_EQ(anim_spread(9, 16, 5, 45, 6, 2, 2), 1);
    EXPECT_EQ(anim_spread(16, 16, 5, 45, 6, 2, 2), 1);  /* held while charging (frame stays at 16) */
    EXPECT_EQ(anim_spread(17, 16, 5, 45, 6, 2, 2), 2);
    EXPECT_EQ(anim_spread(20, 16, 5, 45, 6, 2, 2), 3);
    EXPECT_EQ(anim_spread(22, 16, 5, 45, 6, 2, 2), 4);
    EXPECT_EQ(anim_spread(45, 16, 5, 45, 6, 2, 2), 5);
}

TEST(anim_spread_without_phases_and_in_range_always) {
    EXPECT_EQ(anim_spread(1, 0, 0, 60, 4, 0, 0), 0);
    EXPECT_EQ(anim_spread(16, 0, 0, 60, 4, 0, 0), 1);
    EXPECT_EQ(anim_spread(60, 0, 0, 60, 4, 0, 0), 3);
    EXPECT_EQ(anim_spread(99, 0, 0, 60, 4, 0, 0), 3);    /* past the end: hold the last frame */
    EXPECT_EQ(anim_spread(5, 5, 3, 22, 1, 1, 1), 0);
    int bad = 0;
    for (int n = 1; n <= 8; n++)
        for (int w = 0; w <= 3; w++)
            for (int k = 0; k <= 3; k++)
                for (int S = 0; S <= 12; S += 3)
                    for (int A = 0; A <= 6; A += 2) {
                        int total = S + A + 7, prev = 0;
                        for (int f = 0; f <= total + 2; f++) {
                            int i = anim_spread(f, S, A, total, n, w, k);
                            if (i < 0 || i >= n || i < prev) bad++;   /* in range and never backwards */
                            prev = i;
                        }
                    }
    EXPECT_EQ(bad, 0);
}

TEST(anim_dir_eight_sectors_and_mirror) {
    int m;
    EXPECT_EQ(anim_dir(0, 1, &m), PAK_DIR_S);   EXPECT_EQ(m, 0);
    EXPECT_EQ(anim_dir(1, 1, &m), PAK_DIR_SE);  EXPECT_EQ(m, 0);
    EXPECT_EQ(anim_dir(1, 0, &m), PAK_DIR_E);   EXPECT_EQ(m, 0);
    EXPECT_EQ(anim_dir(1, -1, &m), PAK_DIR_NE); EXPECT_EQ(m, 0);
    EXPECT_EQ(anim_dir(0, -1, &m), PAK_DIR_N);  EXPECT_EQ(m, 0);
    EXPECT_EQ(anim_dir(-1, -1, &m), PAK_DIR_NE); EXPECT_EQ(m, 1);   /* nw = mirrored ne */
    EXPECT_EQ(anim_dir(-1, 0, &m), PAK_DIR_E);  EXPECT_EQ(m, 1);    /* w */
    EXPECT_EQ(anim_dir(-1, 1, &m), PAK_DIR_SE); EXPECT_EQ(m, 1);    /* sw */
    EXPECT_EQ(anim_dir(1, 0.40f, &m), PAK_DIR_E);    /* sector borders at 22.5 degrees */
    EXPECT_EQ(anim_dir(1, 0.43f, &m), PAK_DIR_SE);
    EXPECT_EQ(anim_dir(0.40f, 1, &m), PAK_DIR_S);
    EXPECT_EQ(anim_dir(-0.40f, -1, &m), PAK_DIR_N);   EXPECT_EQ(m, 0);
    EXPECT_EQ(anim_dir(0, 0, &m), PAK_DIR_S);
}

TEST(anim_dir_fallback_tries_the_neighbours) {
    EXPECT_EQ(anim_dir_fallback(PAK_DIR_NE, 0), PAK_DIR_NE);
    EXPECT_EQ(anim_dir_fallback(PAK_DIR_NE, 1), PAK_DIR_E);
    EXPECT_EQ(anim_dir_fallback(PAK_DIR_N, 1), PAK_DIR_NE);
    EXPECT_EQ(anim_dir_fallback(PAK_DIR_SE, 1), PAK_DIR_E);
    EXPECT_EQ(anim_dir_fallback(PAK_DIR_S, 5), 0);
    int seen[PAK_DIRS] = { 0 };
    for (int k = 0; k < 5; k++) seen[anim_dir_fallback(PAK_DIR_SE, k)]++;
    for (int d = PAK_DIR_S; d <= PAK_DIR_N; d++) EXPECT_EQ(seen[d], 1);   /* every direction once */
}

TEST(anim_timing_maps_every_action) {
    AnimTiming t;
    actor(&g_katana, ACT_LIGHT1, 3); anim_timing(&s_a, &s_c, &t);
    EXPECT_EQ(t.key, AK_LIGHT1); EXPECT_EQ(t.startup, 5); EXPECT_EQ(t.active, 3); EXPECT_EQ(t.total, 22); EXPECT_EQ(t.frame, 3);
    actor(&g_katana, ACT_HEAVY_COMBO, 1); anim_timing(&s_a, &s_c, &t); EXPECT_EQ(t.key, AK_HEAVY_COMBO); EXPECT_EQ(t.startup, 10);   /* B24: its own key */
    actor(&g_katana, ACT_LIGHT3, 1); anim_timing(&s_a, &s_c, &t); EXPECT_EQ(t.key, AK_LIGHT3);
    actor(&g_katana, ACT_DASH, 1); anim_timing(&s_a, &s_c, &t); EXPECT_EQ(t.key, AK_DASH); EXPECT_EQ(t.total, 20);
    actor(&g_katana, ACT_DASH_ATTACK, 1); anim_timing(&s_a, &s_c, &t); EXPECT_EQ(t.key, AK_DASH_ATTACK);
    actor(&g_katana, ACT_GUARD_WHIFF, 1); anim_timing(&s_a, &s_c, &t); EXPECT_EQ(t.key, AK_GUARD);
    actor(&g_katana, ACT_GUARD, 7); anim_timing(&s_a, &s_c, &t); EXPECT_EQ(t.key, AK_GUARD);
    actor(&g_katana, ACT_RECOIL, 2); s_a.act_len = 12 * FX_ONE; anim_timing(&s_a, &s_c, &t);
    EXPECT_EQ(t.key, AK_HIT); EXPECT_EQ(t.total, 12);
    actor(&g_katana, ACT_STAGGER, 2); s_a.act_len = 30 * FX_ONE; anim_timing(&s_a, &s_c, &t);
    EXPECT_EQ(t.key, AK_STAGGER); EXPECT_EQ(t.total, 30);
    actor(&g_katana, ACT_FINISHER, 2); s_a.act_len = 40 * FX_ONE; anim_timing(&s_a, &s_c, &t); EXPECT_EQ(t.key, AK_FINISHER);
    actor(&g_katana, ACT_SWITCH, 2); anim_timing(&s_a, &s_c, &t); EXPECT_EQ(t.key, AK_SWITCH); EXPECT_EQ(t.total, SWITCH_FRAMES);
    actor(&g_katana, ACT_ARM_BLADE, 2); anim_timing(&s_a, &s_c, &t);
    EXPECT_EQ(t.key, AK_ARM_BLADE); EXPECT_EQ(t.startup, g_arm_blade.startup);
    actor(&g_katana, ACT_SHOOT, 2); s_a.gun = &g_pistol; anim_timing(&s_a, &s_c, &t);
    EXPECT_EQ(t.key, AK_SHOOT); EXPECT_EQ(t.startup, g_pistol.startup); EXPECT_EQ(t.total, combat_gun_frames(&g_pistol));
    actor(&g_punk_knife, ACT_SHOOT, 5); s_a.gun = &g_jackal_pistol; anim_timing(&s_a, &s_c, &t);
    EXPECT_EQ(t.key, AK_AIM);                                   /* laser phase (spec 9) */
    actor(&g_katana, ACT_IDLE, 0); anim_timing(&s_a, &s_c, &t); EXPECT_EQ(t.key, AK_IDLE);
    s_c.moving = 1; anim_timing(&s_a, &s_c, &t); EXPECT_EQ(t.key, AK_MOVE);
    s_a.hack = HACK_WEAPON_BLOCK; anim_timing(&s_a, &s_c, &t); EXPECT_EQ(t.key, AK_HACK);
    actor(&g_katana, ACT_IDLE, 0); s_c.parry_t = 10; anim_timing(&s_a, &s_c, &t); EXPECT_EQ(t.key, AK_PARRY);
    actor(&g_katana, ACT_LIGHT1, 3); s_c.dead_t = 7; anim_timing(&s_a, &s_c, &t);
    EXPECT_EQ(t.key, AK_DEATH); EXPECT_EQ(t.frame, 8);
    actor(&g_punk_knife, ACT_IDLE, 0); s_a.hover = 1; s_a.low_left = 30 * FX_ONE; anim_timing(&s_a, &s_c, &t);
    EXPECT_EQ(t.key, AK_FLY_LOW);
    s_a.low_left = 0; anim_timing(&s_a, &s_c, &t); EXPECT_EQ(t.key, AK_IDLE);
    actor(&g_katana, ACT_IDLE, 0); s_c.od_warn = 1; anim_timing(&s_a, &s_c, &t); EXPECT_EQ(t.key, AK_OD);
}

TEST(anim_pick_player_katana_and_hammer_sets) {
    actor(&g_katana, ACT_LIGHT1, 6);
    EXPECT(pick());
    EXPECT(strcmp(s_p.name, "player_katana_light1") == 0);
    EXPECT_EQ(s_p.frame, 1); EXPECT_EQ(s_p.n, 4); EXPECT_EQ(s_p.dir, PAK_DIR_E); EXPECT_EQ(s_p.mirror, 0);
    actor(&g_katana, ACT_HEAVY, 16); s_a.charge = 20 * FX_ONE;
    EXPECT(pick()); EXPECT(strcmp(s_p.name, "player_katana_heavy") == 0); EXPECT_EQ(s_p.frame, 1);
    actor(&g_mono_hammer, ACT_LIGHT1, 1);
    EXPECT(pick()); EXPECT(strcmp(s_p.name, "player_hammer_light1") == 0); EXPECT_EQ(s_p.frame, 0);
    actor(&g_mono_hammer, ACT_LIGHT3, 1);            /* the hammer has no third light: its second */
    EXPECT(pick()); EXPECT(strcmp(s_p.name, "player_hammer_light2") == 0);
    actor(&g_mono_hammer, ACT_HEAVY, 30);
    EXPECT(pick()); EXPECT(strcmp(s_p.name, "player_hammer_heavy") == 0);
    actor(&g_katana, ACT_FINISHER, 40); s_a.act_len = 40 * FX_ONE;
    EXPECT(pick()); EXPECT(strcmp(s_p.name, "player_finisher_katana") == 0); EXPECT_EQ(s_p.frame, 7);
}

TEST(anim_pick_loops_mirrors_and_falls_back) {
    actor(&g_katana, ACT_IDLE, 0);
    s_c.tick = 0; EXPECT(pick()); EXPECT(strcmp(s_p.name, "player_idle") == 0); EXPECT_EQ(s_p.frame, 0);
    s_c.tick = 9; pick(); EXPECT_EQ(s_p.frame, 1);
    s_c.tick = 32; pick(); EXPECT_EQ(s_p.frame, 0);   /* loops */
    s_c.moving = 1; pick(); EXPECT(strcmp(s_p.name, "player_run") == 0);
    s_fake = k_all_e;
    EXPECT(anim_pick(&s_a, &s_c, -1.0f, 0.1f, fake_frames, 0, &s_p));     /* facing screen-left */
    EXPECT_EQ(s_p.dir, PAK_DIR_E); EXPECT_EQ(s_p.mirror, 1);
    EXPECT(anim_pick(&s_a, &s_c, -1.0f, -1.0f, fake_frames, 0, &s_p));    /* nw: ne missing -> e, mirrored */
    EXPECT_EQ(s_p.dir, PAK_DIR_E); EXPECT_EQ(s_p.mirror, 1);
    actor(&g_katana, ACT_IDLE, 0); s_c.dead_t = 0;   /* death drawn only s and e; facing n */
    EXPECT(anim_pick(&s_a, &s_c, 0.0f, -1.0f, fake_frames, 0, &s_p));
    EXPECT(strcmp(s_p.name, "player_death") == 0); EXPECT_EQ(s_p.mirror, 0);
    EXPECT(s_p.dir == PAK_DIR_E || s_p.dir == PAK_DIR_S);
    EXPECT(anim_pick(&s_a, &s_c, -0.2f, 1.0f, fake_frames, 0, &s_p));   /* s, a little left: never mirrored */
    EXPECT_EQ(s_p.dir, PAK_DIR_S); EXPECT_EQ(s_p.mirror, 0);
    actor(&g_katana, ACT_IDLE, 0); s_fake = k_only_s;                  /* sw, only s drawn: not mirrored */
    EXPECT(anim_pick(&s_a, &s_c, -1.0f, 1.0f, fake_frames, 0, &s_p));
    EXPECT_EQ(s_p.dir, PAK_DIR_S); EXPECT_EQ(s_p.mirror, 0);
    s_c.dead_t = 500; pick(); EXPECT_EQ(s_p.frame, 5);               /* holds the last frame */
    actor(&g_katana, ACT_IDLE, 0); s_c.parry_t = 12;                  /* no parry art: guard */
    EXPECT(pick()); EXPECT(strcmp(s_p.name, "player_guard") == 0);
    actor(&g_katana, ACT_SWITCH, 1);                                  /* no switch art: idle */
    EXPECT(pick()); EXPECT(strcmp(s_p.name, "player_idle") == 0);
}

TEST(anim_pick_enemy_sets) {
    actor(&g_punk_knife, ACT_LIGHT1, 16); s_a.is_player = 0; s_c.set = ANIM_SET_PUNK;
    EXPECT(pick()); EXPECT(strcmp(s_p.name, "punk_attack") == 0); EXPECT_EQ(s_p.frame, 1);   /* 2 wind-up frames */
    s_a.frame = 17; pick(); EXPECT_EQ(s_p.frame, 2);                                       /* the stab */
    s_a.act = ACT_LIGHT2; s_a.frame = 1; pick(); EXPECT(strcmp(s_p.name, "punk_attack") == 0);
    actor(&g_punk_knife, ACT_SHOOT, 4); s_a.is_player = 0; s_a.gun = &g_jackal_pistol; s_c.set = ANIM_SET_GUNSLINGER;
    EXPECT(pick()); EXPECT(strcmp(s_p.name, "gunslinger_aim") == 0);
    s_a.frame = g_jackal_pistol.aim + 2; pick(); EXPECT(strcmp(s_p.name, "gunslinger_shoot") == 0);
    actor(&g_punk_knife, ACT_IDLE, 0); s_a.is_player = 0; s_a.hover = 1; s_c.set = ANIM_SET_DRONE;
    EXPECT(pick()); EXPECT(strcmp(s_p.name, "drone_fly") == 0);
    s_a.low_left = 10 * FX_ONE; pick(); EXPECT(strcmp(s_p.name, "drone_low") == 0);
    actor(&g_katana, ACT_IDLE, 0); s_a.is_player = 0; s_c.set = ANIM_SET_RAZOR; s_c.od_warn = 1;
    EXPECT(pick()); EXPECT(strcmp(s_p.name, "razor_od") == 0);
    actor(&g_katana, ACT_LIGHT1, 1); s_a.is_player = 0; s_c.set = ANIM_SET_MINIBOSS;
    EXPECT(pick()); EXPECT(strcmp(s_p.name, "miniboss_attack_a") == 0);
    s_a.act = ACT_HEAVY; pick(); EXPECT(strcmp(s_p.name, "miniboss_attack_b") == 0);         /* B24 (V83): the charge */
    s_a.act = ACT_HEAVY_COMBO; pick(); EXPECT(strcmp(s_p.name, "miniboss_attack_c") == 0);   /* ... the ground slam */
    s_a.act = ACT_IDLE; s_c.moving = 1; pick(); EXPECT(strcmp(s_p.name, "miniboss_walk") == 0);
    actor(&g_katana, ACT_LIGHT2, 1); s_a.is_player = 0; s_c.set = ANIM_SET_BOSS;          /* phase 1 names */
    EXPECT(pick()); EXPECT(strcmp(s_p.name, "boss_p1_attack_b") == 0);
    s_a.act = ACT_STAGGER; s_a.act_len = 30 * FX_ONE; pick(); EXPECT(strcmp(s_p.name, "boss_p1_phase") == 0);  /* no stagger art */
    s_a.act = ACT_RECOIL; s_a.act_len = 12 * FX_ONE; pick(); EXPECT(strcmp(s_p.name, "boss_p1_phase") == 0);  /* no hit art */
    actor(&g_katana, ACT_LIGHT1, 1); s_a.is_player = 0; s_c.set = ANIM_SET_SHIELD;   /* no shield art at all */
    EXPECT(!pick());
}

#include "game/game.h"
static Game s_g;
TEST(anim_game_counts_the_parry_animation_of_the_parrier) {
    game_init(&s_g);
    CombatEvent e = { EV_PARRY, 1, 0, 0 };            /* src = who parried */
    game_feedback(&s_g, &e);
    EXPECT_EQ(s_g.parry_t[1], GAME_PARRY_ANIM);
    EXPECT_EQ(s_g.parry_t[0], 0);
    CombatEvent p = { EV_PERFECT_PARRY, 0, 1, 0 };
    game_feedback(&s_g, &p);
    EXPECT_EQ(s_g.parry_t[0], GAME_PARRY_ANIM);
    game_update(&s_g, 0, 0, 128, 128);
    EXPECT_EQ(s_g.parry_t[1], GAME_PARRY_ANIM - 1);
    for (int k = 0; k < 40; k++) game_update(&s_g, 0, 0, 128, 128);
    EXPECT_EQ(s_g.parry_t[1], 0);
}
