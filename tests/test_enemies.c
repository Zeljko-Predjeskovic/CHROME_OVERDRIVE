/* Editor D17: the enemy table (data/enemies.json -> src/gen/enemies_gen.c). A guard against the
 * JSON drifting by accident: a handful of spec values, and that the game really reads the table. */
#include <string.h>
#include "test.h"
#include "gen/enemies_gen.h"
#include "combat/ai.h"
#include "combat/combat.h"
#include "progress/progress.h"
#include "run/runmap.h"
#include "game/boss.h"
#include "game/game.h"

TEST(enemy_table_has_a_row_per_ai_kind) {
    EXPECT_EQ(sizeof(g_enemy) / sizeof(g_enemy[0]), AI_KIND_COUNT);
    EXPECT_EQ(ENEMY_BOSS_PHASES, AI_BOSS_STAGES);
    EXPECT_EQ(ENEMY_BOSS_PHASES, BOSS_PHASES);
    EXPECT(g_enemy[AI_NONE].id == 0);                   /* AI_NONE: an all-zero row */
    EXPECT_EQ(g_enemy[AI_NONE].body.hp, 0);
    EXPECT_EQ(g_enemy[AI_NONE].rewards.xp, 0);
    static const char *const ids[AI_KIND_COUNT] = { 0, "punk", "gunslinger", "drone", "razor", "swarm", "boss", "enforcer" };
    for (int k = AI_STREET_PUNK; k < AI_KIND_COUNT; k++) {
        EXPECT(g_enemy[k].id && strcmp(g_enemy[k].id, ids[k]) == 0);
        EXPECT(g_enemy[k].name && g_enemy[k].name[0]);
        EXPECT(g_enemy[k].body.hp > 0);
    }
}

/* COMBAT_SPEC 11, 17-19, 24; PROGRESSION_SPEC R1; RUN_SPEC R30: today's values */
TEST(enemy_table_holds_the_spec_values) {
    EXPECT_EQ(g_enemy[AI_STREET_PUNK].body.hp, 40);
    EXPECT_EQ(g_enemy[AI_STREET_PUNK].body.poise, 30);
    EXPECT_EQ(g_enemy[AI_STREET_PUNK].body.react, 20);
    EXPECT_EQ(g_enemy[AI_GUNSLINGER].body.hp, 35);
    EXPECT_EQ(g_enemy[AI_GUNSLINGER].body.poise, 25);
    EXPECT_EQ(g_enemy[AI_GUNSLINGER].gun.burst, 3);
    EXPECT_EQ(g_enemy[AI_GUNSLINGER].gun.aim_frames, 30);
    EXPECT(g_enemy[AI_GUNSLINGER].ranged.keep_near == 120.0f && g_enemy[AI_GUNSLINGER].ranged.keep_far == 180.0f);
    EXPECT_EQ(g_enemy[AI_GUNSLINGER].gunslinger.ram, 4);
    EXPECT_EQ(g_enemy[AI_DRONE].body.hp, 30);
    EXPECT_EQ(g_enemy[AI_DRONE].body.poise, 0);
    EXPECT_EQ(g_enemy[AI_DRONE].drone.fire_period, 90);
    EXPECT_EQ(g_enemy[AI_RAZOR].body.hp, 120);
    EXPECT_EQ(g_enemy[AI_RAZOR].body.poise, 80);
    EXPECT_EQ(g_enemy[AI_RAZOR].razor.parry_pct, 30);
    EXPECT_EQ(g_enemy[AI_RAZOR].razor.od_frames, 90);
    EXPECT_EQ(g_enemy[AI_RAZOR].razor.od_every, 1200);
    EXPECT_EQ(g_enemy[AI_SWARM].body.hp, 70);
    EXPECT_EQ(g_enemy[AI_SWARM].swarm.fire_period, 150);
    EXPECT_EQ(g_enemy[AI_BOSS].body.hp, 1500);
    EXPECT_EQ(g_enemy[AI_BOSS].boss.hack_resist, 50);
    EXPECT_EQ(g_enemy[AI_BOSS].phases[0].hp_pct, 66);
    EXPECT_EQ(g_enemy[AI_BOSS].phases[1].hp_pct, 33);
    EXPECT_EQ(g_enemy[AI_BOSS].phases[2].hp_pct, 0);
    static const int xp[AI_KIND_COUNT] = { 0, 10, 14, 12, 60, 24, 250, 120 };   /* R104: boss and Enforcer pay */
    static const int cost[AI_KIND_COUNT] = { 0, 1, 2, 2, 5, 2, 0, 5 };    /* R101: the Enforcer takes the Razor's place */
    for (int k = 0; k < AI_KIND_COUNT; k++) {
        EXPECT_EQ(g_enemy[k].rewards.xp, xp[k]);
        EXPECT_EQ(g_enemy[k].rewards.run_cost, cost[k]);
    }
    EXPECT_EQ(g_enemy[AI_RAZOR].drop.weapon_pct, 25);
    EXPECT_EQ(g_enemy[AI_BOSS].drop.credits_min, 150);   /* R104 (was R80: nothing) */
    EXPECT_EQ(g_enemy[AI_BOSS].drop.implant_pct, 100);
    EXPECT_EQ(g_enemy[AI_ENFORCER].body.hp, 400);
    EXPECT_EQ(g_enemy[AI_ENFORCER].phases[0].hp_pct, 0);
}

/* the game reads the table, not its own copy */
TEST(enemy_table_is_what_the_game_uses) {
    for (int k = 0; k < AI_KIND_COUNT; k++) {
        EXPECT_EQ(progress_xp_for_kill((AiKind)k), g_enemy[k].rewards.xp);
        EXPECT_EQ(runmap_kind_cost((AiKind)k), g_enemy[k].rewards.run_cost);
    }
    EXPECT_EQ(g_jackal_pistol.aim, ENEMY_GUNSLINGER_GUN_AIM_FRAMES);
    EXPECT_EQ(g_jackal_pistol.burst, g_enemy[AI_GUNSLINGER].gun.burst);
    EXPECT_EQ(g_jackal_pistol.gap, g_enemy[AI_GUNSLINGER].gun.burst_gap);
    EXPECT_EQ(g_jackal_pistol.damage, g_enemy[AI_GUNSLINGER].gun.damage);
    EXPECT_EQ(g_drone_gun.aim, g_enemy[AI_DRONE].gun.aim_frames);
    EXPECT_EQ(g_drone_gun.damage, g_enemy[AI_DRONE].gun.damage);
    EXPECT_EQ(g_boss_cannon.burst, g_enemy[AI_BOSS].gun.burst);
    EXPECT_EQ(g_boss_cannon.aim, g_enemy[AI_BOSS].gun.aim_frames);
    EXPECT_EQ(ENEMY_PUNK_BODY_REACT, g_enemy[AI_STREET_PUNK].body.react);
    combat_tuning_reset();
    EXPECT_EQ(g_tune.punk_react, g_enemy[AI_STREET_PUNK].body.react);
    EXPECT(CB_DRONE_HURT == g_enemy[AI_DRONE].drone.hurt);
    EXPECT_EQ(CB_SWARM_DRONES, g_enemy[AI_SWARM].swarm.drones);
    EXPECT_EQ(boss_phase_floor(0, 1500), 1500 * g_enemy[AI_BOSS].phases[0].hp_pct / 100);
    for (int k = 0; k < BOSS_PHASES; k++) {
        const EnemyPhase *p = &g_enemy[AI_BOSS].phases[k];
        EXPECT_EQ(g_boss_phase[k].hp_pct, p->hp_pct);
        EXPECT_EQ(g_boss_phase[k].move_pct, p->move_pct);
        EXPECT_EQ(g_boss_phase[k].adds, p->adds);
        EXPECT_EQ(g_boss_phase[k].gang, p->gang);
        EXPECT_EQ(g_boss_phase[k].refill_every, p->refill_every);
    }

    static Game g;
    game_init(&g);
    for (int i = 0; i < g.cb.n; i++) if (i != g.player) g.cb.a[i].alive = 0;
    for (int k = AI_STREET_PUNK; k < AI_KIND_COUNT; k++) {
        int id = game_spawn(&g, (AiKind)k, 0, -150, 3);
        EXPECT(id >= 0);
        if (id < 0) continue;
        EXPECT_EQ(g.cb.a[id].hp_max, g_enemy[k].body.hp);
        EXPECT_EQ(g.cb.a[id].poise_max, g_enemy[k].body.poise * FX_ONE);
        if (k != AI_STREET_PUNK) EXPECT_EQ(g.ai.b[id].react, g_enemy[k].body.react);
        g.cb.a[id].alive = 0;
        g.ai.b[id].kind = AI_NONE;
    }
    EXPECT_EQ(g.cb.a[game_spawn(&g, AI_GUNSLINGER, 0, -150, 3)].ram_max, g_enemy[AI_GUNSLINGER].gunslinger.ram);
}
