/* Run progression core: RNG, XP and levels, upgrade offers, PlayerMods fold, save/restore.
 * docs/PROGRESSION_SPEC.md (R1-R7, R18-R20). Pure C. */
#include <string.h>
#include "progress/progress.h"

/* R5: the upgrade pool. Values per stack are applied in progress_mods(). */
const UpgradeDef g_upgrades[UP_COUNT] = {
    [UP_PARRY_HEAL]     = {"Blutspiegel",    "Perfekte Parade heilt 5 HP",                 RAR_RARE,   2},
    [UP_SHOCK_TRAIL]    = {"Funkenspur",     "Dash hinterlaesst eine Schockspur (8 Schaden)", RAR_RARE, 2},
    [UP_FINISHER_RAM]   = {"Datenernte",     "Finisher gibt +2 RAM extra",                 RAR_COMMON, 2},
    [UP_EXT_MAG]        = {"Trommelmagazin", "Pistole +4 Schuss",                          RAR_COMMON, 3},
    [UP_LONG_OD]        = {"Kuehlkreislauf", "Overdrive verbraucht 20 % weniger",           RAR_COMMON, 2},
    [UP_BULLET_REFLECT] = {"Bullet Reflection", "Parierte Kugeln fliegen zurueck",         RAR_EPIC,   1},
    [UP_KILL_EXTEND]    = {"Blutrausch",     "Kill im Overdrive: +10 Energie extra",        RAR_RARE,   2},
    [UP_HEAVY_WAVE]     = {"Bodenbrecher",   "Voll geladener Schwerer: Schockwelle",        RAR_EPIC,   1},
    [UP_SHARP_EDGE]     = {"Monoschliff",    "+15 % Schaden",                               RAR_COMMON, 3},
    [UP_POISE_BREAKER]  = {"Brecher",        "+20 % Haltungsschaden",                       RAR_COMMON, 3},
    [UP_EXTRA_DASH]     = {"Zweiter Puls",   "+1 Dash-Ladung",                              RAR_EPIC,   1},
    [UP_PLATING]        = {"Chromhaut",      "+20 max. HP",                                 RAR_COMMON, 3},
};

uint32_t progress_rand(uint32_t *s) {
    uint32_t x = *s ? *s : 0x9E3779B9u;   /* a zero state would stay zero */
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return *s = x;
}

static uint32_t mix(uint32_t seed, uint32_t salt) {
    uint32_t x = seed * 2654435761u ^ salt;
    x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; x ^= x >> 16;
    return x ? x : salt;
}

void progress_init(Progress *p, uint32_t seed) {
    memset(p, 0, sizeof(*p));
    p->level = 1;
    for (int s = 0; s < SLOT_COUNT; s++) p->installed[s] = IMP_NONE;
    p->weapons_owned = (1u << PW_KATANA) | (1u << PW_PISTOL);
    p->rng_offer = mix(seed, 0x0FFE5u);
    p->rng_loot  = mix(seed, 0x1007u);
    p->rng_shop  = mix(seed, 0x5409u);
}

/* ---- XP (R1-R4) */
int progress_xp_for_kill(AiKind kind) {
    switch (kind) {
    case AI_STREET_PUNK: return 10;
    case AI_GUNSLINGER:  return 14;
    case AI_DRONE:       return 12;
    case AI_RAZOR:       return 60;
    case AI_SWARM:       return 24;          /* B20: two drones' worth */
    default:             return 0;
    }
}
int progress_xp_to_next(int level) {
    if (level < 1 || level >= PROG_MAX_LEVEL) return 0;
    return PROG_XP_BASE + PROG_XP_STEP * (level - 1);     /* B17, R66 (replaces R3's 40 + 20) */
}
int progress_level_threshold(int level) {
    if (level <= 1) return 0;
    if (level > PROG_MAX_LEVEL) level = PROG_MAX_LEVEL;
    return PROG_XP_BASE * (level - 1) + PROG_XP_STEP / 2 * (level - 1) * (level - 2);
}
int progress_add_xp(Progress *p, int xp) {
    if (xp <= 0) return 0;
    p->xp += xp;
    int ups = 0;
    while (p->level < PROG_MAX_LEVEL && p->xp >= progress_level_threshold(p->level + 1)) {
        p->level++;
        p->pending++;
        ups++;
    }
    return ups;
}
int progress_on_kill(Progress *p, AiKind kind, int by_finisher) {
    int xp = progress_xp_for_kill(kind) + (by_finisher ? PROG_XP_FINISHER : 0);
    progress_add_xp(p, xp);
    return xp;
}

/* ---- offers (R5-R7) */
static int rarity_weight(Rarity r) {
    return r == RAR_COMMON ? RARITY_W_COMMON : r == RAR_RARE ? RARITY_W_RARE : RARITY_W_EPIC;
}

int progress_roll_offer(Progress *p) {
    if (p->offer_n) return p->offer_n;
    if (p->pending <= 0) return 0;
    p->pending--;
    int cand[UP_COUNT], w[UP_COUNT], n = 0, total = 0;
    for (int i = 0; i < UP_COUNT; i++)
        if (p->stacks[i] < g_upgrades[i].max_stacks) {
            cand[n] = i;
            w[n] = rarity_weight(g_upgrades[i].rarity);
            total += w[n++];
        }
    if (n == 0) { p->credits += PROG_EMPTY_OFFER_CREDITS; return 0; }
    int k = 0;
    while (k < PROG_OFFER_N && n > 0) {
        int r = (int)(progress_rand(&p->rng_offer) % (uint32_t)total), j = 0;
        while (r >= w[j]) r -= w[j++];
        p->offer[k++] = (uint8_t)cand[j];
        total -= w[j];
        cand[j] = cand[n - 1]; w[j] = w[n - 1]; n--;   /* without replacement */
    }
    p->offer_n = (uint8_t)k;
    return k;
}

int progress_pick(Progress *p, int index) {
    if (index < 0 || index >= p->offer_n) return 0;
    int id = p->offer[index];
    if (p->stacks[id] < g_upgrades[id].max_stacks) p->stacks[id]++;
    p->offer_n = 0;
    memset(p->offer, 0, sizeof(p->offer));
    return 1;
}

/* ---- PlayerMods fold (R18, R19) */
static int32_t pct_mul(int pct) {
    if (pct < -100) pct = -100;
    return (int32_t)(PM_ONE * (100 + pct) / 100);
}
static int32_t clamp32(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

void progress_mods(const Progress *p, PlayerMods *m) {
    const uint8_t *st = p->stacks;
    memset(m, 0, sizeof(*m));
    int dmg = 15 * st[UP_SHARP_EDGE];
    int poise = 20 * st[UP_POISE_BREAKER];
    int move = 0, drain = -20 * st[UP_LONG_OD], gain = 0;
    m->od_world_factor = PM_ONE / 4;           /* COMBAT_SPEC 8.1 */
    m->ram_regen_mul = PM_ONE;
    m->max_hp_bonus = 20 * st[UP_PLATING];
    m->pistol_mag_bonus = 4 * st[UP_EXT_MAG];
    m->dash_charge_bonus = st[UP_EXTRA_DASH];
    m->parry_heal = 5 * st[UP_PARRY_HEAL];
    m->finisher_ram_bonus = 2 * st[UP_FINISHER_RAM];
    m->od_kill_bonus = 10 * st[UP_KILL_EXTEND];
    m->dash_trail_dmg = 8 * st[UP_SHOCK_TRAIL];
    if (m->parry_heal) m->flags |= PMF_PARRY_HEAL;
    if (m->dash_trail_dmg) m->flags |= PMF_SHOCK_TRAIL;
    if (st[UP_BULLET_REFLECT]) m->flags |= PMF_BULLET_REFLECT;
    if (st[UP_HEAVY_WAVE]) m->flags |= PMF_HEAVY_WAVE;

    /* B21 (R82): the clinic's tier t (Mk I = 0 .. Mk III = 2) strengthens the installed implant */
    for (int s = 0; s < SLOT_COUNT; s++) {
        int id = p->installed[s], t = id >= 0 && id < IMP_COUNT ? p->imp_tier[id] : 0;
        if (t > IMP_TIER_MAX) t = IMP_TIER_MAX;
        switch (id) {
        case IMP_WEAKSPOT_OPTIK: m->crit_pct_bonus += 10 + 5 * t; m->flags |= PMF_WEAKSPOTS; break;
        case IMP_DATA_OPTIK:     m->ram_max_bonus += 4 + 2 * t; m->ram_regen_mul = PM_ONE * (150 + 25 * t) / 100; break;
        case IMP_SCYTHE_ARMS:    poise += 15 + 10 * t; m->flags |= PMF_ARM_BLADE; break;
        case IMP_SUBDERMAL:      m->armor_bonus += 20 + 10 * t; m->max_hp_bonus += 10 + 5 * t; move -= 5; break;
        case IMP_OD_PHANTOM:     m->od_world_factor = PM_ONE * (15 - 3 * t) / 100; drain += 25 - 10 * t; break;
        case IMP_REFLEX_TUNER:   m->parry_window_bonus += t ? 2 : 1; m->crit_pct_bonus += t == 2 ? 5 : 0; break;
        default: break;
        }
    }
    /* B21 weapon mods (R87) and curses (R89) */
    uint8_t wm = p->wmods, cu = p->curses;
    if (wm & (1u << WM_EDGE)) dmg += 10;
    if (wm & (1u << WM_IMPACT)) poise += 20;
    if (wm & (1u << WM_DRUM)) m->pistol_mag_bonus += 4;
    if (wm & (1u << WM_SPEEDLOADER)) m->reload_pct = 40;
    if (wm & (1u << WM_HOLLOW)) m->crit_pct_bonus += 10;
    if (cu & (1u << CU_BERSERK)) { dmg += 30; m->max_hp_bonus -= 20; }
    if (cu & (1u << CU_ADRENALINE)) { move += 15; m->dash_charge_bonus += 1; drain += 30; }
    if (cu & (1u << CU_BLOODCODE)) m->flags |= PMF_BLOOD_HACK;
    m->damage_mul    = clamp32(pct_mul(dmg), PM_ONE, PM_DAMAGE_MAX);
    m->poise_dmg_mul = clamp32(pct_mul(poise), PM_ONE, PM_POISE_MAX);
    m->move_mul      = clamp32(pct_mul(move), PM_MOVE_MIN, PM_MOVE_MAX);
    m->od_drain_mul  = clamp32(pct_mul(drain), PM_DRAIN_MIN, 2 * PM_ONE);
    m->od_gain_mul   = pct_mul(gain);
    m->crit_pct_bonus = clampi(m->crit_pct_bonus, 0, PM_CRIT_MAX);
    m->max_hp_bonus = clampi(m->max_hp_bonus, PM_MAX_HP_MIN, PM_MAX_HP_MAX);
    m->parry_window_bonus = clampi(m->parry_window_bonus, 0, PM_PARRY_WIN_MAX);
}

/* ---- save / restore (R20). Layout, little-endian, PROG_SAVE_SIZE bytes:
 *  0 version | 1 level | 2 xp u32 | 6 credits u32 | 10 pending | 11 stacks[12] | 23 offer_n |
 * 24 offer[3] | 27 implants_owned | 28 installed[3] | 31 weapons_owned | 32 rng_offer | 36 rng_loot |
 * 40 rng_shop | 44 shop items (type,id)x4 | 52 prices u16 x4 | 60 sold bits | 61 rerolls | 62 area |
 * 63 open | B21 (version 2): 64 imp_tier[6] | 70 cap_bonus | 71 wmods | 72 curses | 73 box_used |
 * 74..79 zero */
static void put32(uint8_t *b, uint32_t v) { b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); b[2] = (uint8_t)(v >> 16); b[3] = (uint8_t)(v >> 24); }
static uint32_t get32(const uint8_t *b) { return b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }

int progress_serialize(const Progress *p, uint8_t *b, int cap) {
    if (cap < PROG_SAVE_SIZE) return 0;
    memset(b, 0, PROG_SAVE_SIZE);
    b[0] = PROG_SAVE_VERSION;
    b[1] = (uint8_t)p->level;
    put32(b + 2, (uint32_t)p->xp);
    put32(b + 6, (uint32_t)p->credits);
    b[10] = (uint8_t)p->pending;
    memcpy(b + 11, p->stacks, UP_COUNT);
    b[23] = p->offer_n;
    for (int k = 0; k < p->offer_n && k < PROG_OFFER_N; k++) b[24 + k] = p->offer[k];
    b[27] = p->implants_owned;
    for (int s = 0; s < SLOT_COUNT; s++) b[28 + s] = (uint8_t)p->installed[s];
    b[31] = p->weapons_owned;
    put32(b + 32, p->rng_offer);
    put32(b + 36, p->rng_loot);
    put32(b + 40, p->rng_shop);
    for (int i = 0; i < SHOP_SLOTS; i++) {
        b[44 + 2 * i] = p->shop.item[i].type;
        b[45 + 2 * i] = (uint8_t)p->shop.item[i].id;
        b[52 + 2 * i] = (uint8_t)p->shop.price[i];
        b[53 + 2 * i] = (uint8_t)((uint16_t)p->shop.price[i] >> 8);
        if (p->shop.sold[i]) b[60] |= (uint8_t)(1u << i);
    }
    b[61] = p->shop.rerolls;
    b[62] = p->shop.area;
    b[63] = p->shop.open;
    memcpy(b + 64, p->imp_tier, IMP_COUNT);
    b[70] = p->cap_bonus;
    b[71] = p->wmods;
    b[72] = p->curses;
    b[73] = p->box_used;
    return PROG_SAVE_SIZE;
}

#define PROG_MAX_CREDITS 9999999
#define PROG_MAX_PENDING 64
#define PROG_MAX_AREA 15

static int item_ok(ItemRef it) {
    switch (it.type) {
    case ITEM_NONE: case ITEM_MEDKIT: case ITEM_RAMCHIP: case ITEM_UPCHIP: return it.id == 0;
    case ITEM_IMPLANT: return it.id >= 0 && it.id < IMP_COUNT;
    case ITEM_WEAPON:  return it.id >= 0 && it.id < PW_COUNT;
    default: return 0;
    }
}

int progress_deserialize(Progress *out, const uint8_t *b, int len) {
    if (len < PROG_SAVE_SIZE || b[0] != PROG_SAVE_VERSION) return 0;
    Progress p;
    memset(&p, 0, sizeof(p));
    p.level = b[1];
    p.xp = (int)get32(b + 2);
    p.credits = (int)get32(b + 6);
    p.pending = b[10];
    if (p.level < 1 || p.level > PROG_MAX_LEVEL) return 0;
    if (p.xp < progress_level_threshold(p.level)) return 0;
    if (p.level < PROG_MAX_LEVEL && p.xp >= progress_level_threshold(p.level + 1)) return 0;
    if (p.credits < 0 || p.credits > PROG_MAX_CREDITS || p.pending > PROG_MAX_PENDING) return 0;
    for (int i = 0; i < UP_COUNT; i++) {
        p.stacks[i] = b[11 + i];
        if (p.stacks[i] > g_upgrades[i].max_stacks) return 0;
    }
    p.offer_n = b[23];
    if (p.offer_n > PROG_OFFER_N) return 0;
    for (int k = 0; k < PROG_OFFER_N; k++) {
        p.offer[k] = b[24 + k];
        if (k < p.offer_n ? p.offer[k] >= UP_COUNT : p.offer[k] != 0) return 0;
        for (int j = 0; j < k && k < p.offer_n; j++) if (p.offer[j] == p.offer[k]) return 0;
    }
    p.implants_owned = b[27];
    if (p.implants_owned >> IMP_COUNT) return 0;
    for (int i = 0; i < IMP_COUNT; i++) {          /* B21: tiers only on owned implants */
        p.imp_tier[i] = b[64 + i];
        if (p.imp_tier[i] > IMP_TIER_MAX || (p.imp_tier[i] && !(p.implants_owned & (1u << i)))) return 0;
    }
    p.cap_bonus = b[70];
    p.wmods = b[71];
    p.curses = b[72];
    p.box_used = b[73];
    if ((p.cap_bonus && p.cap_bonus != CLINIC_CAP_BONUS) || (p.wmods >> WM_COUNT) || (p.curses >> CU_COUNT) || p.box_used > 1) return 0;
    for (int k = 74; k < PROG_SAVE_SIZE; k++) if (b[k]) return 0;
    int used = 0;
    for (int s = 0; s < SLOT_COUNT; s++) {
        p.installed[s] = (int8_t)b[28 + s];
        int id = p.installed[s];
        if (id == IMP_NONE) continue;
        if (id < 0 || id >= IMP_COUNT || (int)g_implants[id].slot != s) return 0;
        if (!(p.implants_owned & (1u << id))) return 0;
        used += g_implants[id].cost;
    }
    if (used > progress_capacity(&p)) return 0;
    p.weapons_owned = b[31];
    if (p.weapons_owned >> PW_COUNT) return 0;
    p.rng_offer = get32(b + 32);
    p.rng_loot = get32(b + 36);
    p.rng_shop = get32(b + 40);
    for (int i = 0; i < SHOP_SLOTS; i++) {
        p.shop.item[i].type = b[44 + 2 * i];
        p.shop.item[i].id = (int8_t)b[45 + 2 * i];
        if (!item_ok(p.shop.item[i])) return 0;
        p.shop.price[i] = (int16_t)(b[52 + 2 * i] | b[53 + 2 * i] << 8);
        if (p.shop.price[i] < 0) return 0;
        p.shop.sold[i] = (uint8_t)((b[60] >> i) & 1);
    }
    if (b[60] >> SHOP_SLOTS) return 0;
    p.shop.rerolls = b[61];
    p.shop.area = b[62];
    p.shop.open = b[63];
    if (p.shop.area > PROG_MAX_AREA || p.shop.open > 1) return 0;
    *out = p;
    return PROG_SAVE_SIZE;
}
