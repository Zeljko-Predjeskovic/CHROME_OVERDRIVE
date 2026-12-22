/* progress_apply_mods: PlayerMods (fixed point) -> ActorMods (percent) */
#include <string.h>
#include "test.h"
#include "progress/apply.h"

TEST(apply_neutral_mods_change_nothing) {
    Combat c; combat_init(&c);
    combat_add(&c, &g_katana, 0, 100, 60, 0, 0);
    PlayerMods pm; memset(&pm, 0, sizeof(pm));
    pm.damage_mul = pm.poise_dmg_mul = pm.move_mul = pm.od_gain_mul = pm.od_drain_mul = pm.ram_regen_mul = PM_ONE;
    pm.od_world_factor = 64;
    progress_apply_mods(&pm, &c.a[0]);
    ActorMods zero; memset(&zero, 0, sizeof(zero));
    EXPECT(memcmp(&c.a[0].mods, &zero, sizeof(zero)) == 0);
    EXPECT_EQ(c.a[0].hp_max, 100);
}

TEST(apply_maps_multipliers_to_percent_and_bonuses) {
    Combat c; combat_init(&c);
    combat_add(&c, &g_katana, 0, 100, 60, 0, 0);
    PlayerMods pm; memset(&pm, 0, sizeof(pm));
    pm.damage_mul = PM_ONE + PM_ONE / 4; pm.poise_dmg_mul = PM_ONE; pm.move_mul = PM_ONE - PM_ONE / 20;
    pm.od_gain_mul = PM_ONE; pm.max_hp_bonus = 10; pm.crit_pct_bonus = 10;
    progress_apply_mods(&pm, &c.a[0]);
    EXPECT_EQ(c.a[0].mods.damage_pct, 25);
    EXPECT_EQ(c.a[0].mods.move_pct, -5);
    EXPECT_EQ(c.a[0].mods.crit_pct_bonus, 10);
    EXPECT_EQ(c.a[0].hp_max, 110);
}
