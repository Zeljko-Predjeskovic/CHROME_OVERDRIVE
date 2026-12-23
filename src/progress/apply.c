/* PlayerMods (progress.h, fixed point and run values) -> ActorMods (combat.h, percent and flat
 * bonuses). Every field and flag is mapped (B16, COMBAT_SPEC 22); the caps of PROGRESSION_SPEC
 * R19 are enforced here again, so no source can push the combat core past them. A multiplier of
 * 0 counts as "not set" (x1.0). */
#include "progress/apply.h"

static int16_t pct_of(int32_t mul) {   /* x1.25 -> +25, rounded half away from zero; 0 = not set */
    if (mul <= 0) return 0;
    int32_t d = (mul - PM_ONE) * 100;
    return (int16_t)((d + (d < 0 ? -PM_ONE / 2 : PM_ONE / 2)) / PM_ONE);
}
static int16_t clampi(int v, int lo, int hi) { return (int16_t)(v < lo ? lo : v > hi ? hi : v); }
static int pct_cap(int32_t mul_cap) { return pct_of(mul_cap); }

void progress_apply_mods(const PlayerMods *pm, Actor *a) {
    ActorMods m = {0};
    m.damage_pct = clampi(pct_of(pm->damage_mul), -100, pct_cap(PM_DAMAGE_MAX));
    m.poise_dmg_pct = clampi(pct_of(pm->poise_dmg_mul), -100, pct_cap(PM_POISE_MAX));
    m.move_pct = clampi(pct_of(pm->move_mul), pct_cap(PM_MOVE_MIN), pct_cap(PM_MOVE_MAX));
    m.od_gain_pct = clampi(pct_of(pm->od_gain_mul), -100, 1000);
    m.od_drain_pct = clampi(pct_of(pm->od_drain_mul), pct_cap(PM_DRAIN_MIN), 1000);
    m.ram_regen_pct = clampi(pct_of(pm->ram_regen_mul), -90, 1000);
    /* world factor in the carrier's own Overdrive: 0 = the spec's 0.25 (PM_ONE == FX_ONE) */
    int w = pm->od_world_factor;
    m.od_world_fx = (w <= 0 || w == PM_ONE / 4) ? 0 : clampi(w, 1, FX_ONE);
    m.max_hp_bonus = clampi(pm->max_hp_bonus, PM_MAX_HP_MIN, PM_MAX_HP_MAX);   /* B21: a curse lowers it (R89) */
    m.ram_max_bonus = clampi(pm->ram_max_bonus, 0, 1000);
    m.crit_pct_bonus = clampi(pm->crit_pct_bonus, 0, PM_CRIT_MAX);
    m.armor_bonus = clampi(pm->armor_bonus, 0, 1000);
    m.mag_bonus = clampi(pm->pistol_mag_bonus, 0, 1000);
    m.dash_bonus = clampi(pm->dash_charge_bonus, 0, 8);
    m.parry_bonus = clampi(pm->parry_window_bonus, 0, PM_PARRY_WIN_MAX);
    m.parry_heal = clampi(pm->parry_heal, 0, 1000);
    m.finisher_ram = clampi(pm->finisher_ram_bonus, 0, 1000);
    m.od_kill_bonus = clampi(pm->od_kill_bonus, 0, 1000);
    m.trail_dmg = clampi(pm->dash_trail_dmg, 0, 1000);
    static const struct { uint32_t pmf; uint16_t amf; } k_flags[] = {
        { PMF_PARRY_HEAL, AMF_PARRY_HEAL }, { PMF_SHOCK_TRAIL, AMF_SHOCK_TRAIL },
        { PMF_BULLET_REFLECT, AMF_BULLET_REFLECT }, { PMF_HEAVY_WAVE, AMF_HEAVY_WAVE },
        { PMF_WEAKSPOTS, AMF_WEAKSPOTS }, { PMF_ARM_BLADE, AMF_ARM_BLADE },
    };
    for (unsigned k = 0; k < sizeof(k_flags) / sizeof(k_flags[0]); k++)
        if (pm->flags & k_flags[k].pmf) m.flags |= k_flags[k].amf;
    combat_set_mods(a, &m);
}
