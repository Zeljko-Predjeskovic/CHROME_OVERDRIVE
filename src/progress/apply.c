#include "progress/apply.h"

static int16_t pct_of(int32_t mul) {   /* x1.25 -> +25, rounded half away from zero */
    int32_t d = (mul - PM_ONE) * 100;
    return (int16_t)((d + (d < 0 ? -PM_ONE / 2 : PM_ONE / 2)) / PM_ONE);
}

void progress_apply_mods(const PlayerMods *pm, Actor *a) {
    ActorMods m = {0};
    m.damage_pct = pct_of(pm->damage_mul);
    m.poise_dmg_pct = pct_of(pm->poise_dmg_mul);
    m.move_pct = pct_of(pm->move_mul);
    m.od_gain_pct = pct_of(pm->od_gain_mul);
    m.max_hp_bonus = (int16_t)pm->max_hp_bonus;
    m.ram_max_bonus = (int16_t)pm->ram_max_bonus;
    m.crit_pct_bonus = (int16_t)pm->crit_pct_bonus;
    combat_set_mods(a, &m);
}
