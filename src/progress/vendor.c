/* B21 vendors: Chromeklinik, Waffenhaendler, Black Market (docs/PROGRESSION_SPEC.md R81-R95).
 * Pure C, deterministic (the box rolls p->rng_shop). Every purchase checks everything first and
 * changes nothing when it fails. The effects are folded in progress_mods(); what the combat core
 * cannot do itself (faster reload, Blutcode) the game does in progress_flow.c. */
#include "progress/progress.h"

/* R87 */
const VendorWare g_wmods[WM_COUNT] = {
    [WM_EDGE]        = { "Keramik-Schliff",   "+10 % Schaden (Klinge und Kugel)",       110 },
    [WM_IMPACT]      = { "Wuchtkern",         "+20 % Haltungsschaden",                   100 },
    [WM_DRUM]        = { "Trommelmagazin XL", "+4 Schuss im Magazin",                     90 },
    [WM_SPEEDLOADER] = { "Schnelllader",      "Nachladen dauert 40 % kuerzer",               100 },
    [WM_HOLLOW]      = { "Hohlspitz",         "+10 % Krit-Chance",                       120 },
};

/* R89: strong, with a drawback that stays for the run */
const VendorWare g_curses[CU_COUNT] = {
    [CU_BERSERK]    = { "Berserker-Chip", "+30 % Schaden, aber -20 max. HP",                       120 },
    [CU_ADRENALINE] = { "Adrenalin-Pumpe", "+15 % Tempo, +1 Dash; Overdrive verbraucht 30 % mehr", 110 },
    [CU_BLOODCODE]  = { "Blutcode",        "Fehlt RAM, zahlt der Hack mit HP (4 HP je RAM)",          90 },
};

static int pay(Progress *p, int price) {
    if (p->credits < price) return 0;
    p->credits -= price;
    return 1;
}

int progress_capacity(const Progress *p) { return PROG_CAPACITY + (p->cap_bonus == CLINIC_CAP_BONUS ? CLINIC_CAP_BONUS : 0); }

/* R81: one press at the clinic: the slot's old implant comes out, the new one goes in */
CwResult progress_swap(Progress *p, ImplantId id) {
    if ((int)id < 0 || id >= IMP_COUNT) return CW_BAD_ID;
    if (!(p->implants_owned & (1u << id))) return CW_NOT_OWNED;
    CyberSlot s = g_implants[id].slot;
    int occ = p->installed[s];
    if (occ == (int)id) return CW_OK;
    int used = progress_capacity_used(p) - (occ >= 0 && occ < IMP_COUNT ? g_implants[occ].cost : 0);
    if (used + g_implants[id].cost > progress_capacity(p)) return CW_NO_CAPACITY;
    p->installed[s] = (int8_t)id;
    return CW_OK;
}

void vendor_visit(Progress *p) { p->box_used = 0; }

/* ------------------------------------------------------------------ clinic (R81-R84) */

int vendor_tier_price(const Progress *p, int i) {
    if (i < 0 || i >= IMP_COUNT || p->imp_tier[i] >= IMP_TIER_MAX) return 0;
    return p->imp_tier[i] == 0 ? PRICE_TIER_MK2 : PRICE_TIER_MK3;
}

VendResult vendor_upgrade_tier(Progress *p, int i) {
    if (i < 0 || i >= IMP_COUNT) return VEND_BAD;
    if (!(p->implants_owned & (1u << i))) return VEND_NOT_OWNED;
    if (p->imp_tier[i] >= IMP_TIER_MAX) return VEND_MAXED;
    if (!pay(p, vendor_tier_price(p, i))) return VEND_NO_CREDITS;
    p->imp_tier[i]++;
    return VEND_OK;
}

int vendor_heal_price(int hp, int hp_max) {
    int miss = hp_max - hp;
    if (miss <= 0) return 0;
    return miss < CLINIC_HEAL_MIN ? CLINIC_HEAL_MIN : miss;
}

VendResult vendor_heal(Progress *p, int *hp, int hp_max) {
    int price = vendor_heal_price(*hp, hp_max);
    if (price <= 0) return VEND_FULL_HP;
    if (!pay(p, price)) return VEND_NO_CREDITS;
    *hp = hp_max;
    return VEND_OK;
}

VendResult vendor_buy_capacity(Progress *p) {
    if (p->cap_bonus) return VEND_OWNED;
    if (!pay(p, PRICE_CAPACITY)) return VEND_NO_CREDITS;
    p->cap_bonus = CLINIC_CAP_BONUS;
    return VEND_OK;
}

/* ------------------------------------------------------------------ weapons dealer (R85-R88) */

int vendor_weapon_price(const Progress *p, int w) {
    if (w < 0 || w >= PW_COUNT || (p->weapons_owned & (1u << w))) return 0;
    return PRICE_DEALER_WEAPON;
}

VendResult vendor_buy_weapon(Progress *p, int w) {
    if (w < 0 || w >= PW_COUNT) return VEND_BAD;
    if (p->weapons_owned & (1u << w)) return VEND_OWNED;
    if (!pay(p, PRICE_DEALER_WEAPON)) return VEND_NO_CREDITS;
    p->weapons_owned |= (uint8_t)(1u << w);
    return VEND_OK;
}

VendResult vendor_buy_mod(Progress *p, int m) {
    if (m < 0 || m >= WM_COUNT) return VEND_BAD;
    if (p->wmods & (1u << m)) return VEND_OWNED;
    if (!pay(p, g_wmods[m].price)) return VEND_NO_CREDITS;
    p->wmods |= (uint8_t)(1u << m);
    return VEND_OK;
}

/* ------------------------------------------------------------------ black market (R89-R92) */

VendResult vendor_buy_curse(Progress *p, int c) {
    if (c < 0 || c >= CU_COUNT) return VEND_BAD;
    if (p->curses & (1u << c)) return VEND_OWNED;
    if (!pay(p, g_curses[c].price)) return VEND_NO_CREDITS;
    p->curses |= (uint8_t)(1u << c);
    return VEND_OK;
}

static int roll(uint32_t *s, int n) { return n > 0 ? (int)(progress_rand(s) % (uint32_t)n) : 0; }

/* R90: 25 % implant, 20 % upgrade chip, 10 % weapon, 25 % 30-150 CR, 20 % nothing; an item the
 * player owns already pays credits. Always three draws: the stream stays in step. */
VendResult vendor_open_box(Progress *p, ItemRef *got, int *credits, BoxOutcome *outcome) {
    if (p->box_used) return VEND_USED;
    if (!pay(p, PRICE_BOX)) return VEND_NO_CREDITS;
    p->box_used = 1;
    uint32_t *s = &p->rng_shop;
    int r = roll(s, 100), pick = roll(s, 64), cr = 30 + roll(s, 121);
    ItemRef it = { ITEM_NONE, 0 };
    int pay_out = 0;
    BoxOutcome o;
    if (r < 25) {
        o = BOX_IMPLANT;
        int c[IMP_COUNT], n = 0;
        for (int i = 0; i < IMP_COUNT; i++) if (!(p->implants_owned & (1u << i))) c[n++] = i;
        if (n) { it.type = ITEM_IMPLANT; it.id = (int8_t)c[pick % n]; p->implants_owned |= (uint8_t)(1u << it.id); }
        else pay_out = BOX_DUP_IMPLANT_CR;
    } else if (r < 45) {
        o = BOX_UPCHIP;
        it.type = ITEM_UPCHIP;
        p->pending++;
    } else if (r < 55) {
        o = BOX_WEAPON;
        int c[PW_COUNT], n = 0;
        for (int i = PW_MELEE2; i < PW_COUNT; i++) if (!(p->weapons_owned & (1u << i))) c[n++] = i;
        if (n) { it.type = ITEM_WEAPON; it.id = (int8_t)c[pick % n]; p->weapons_owned |= (uint8_t)(1u << it.id); }
        else pay_out = BOX_DUP_WEAPON_CR;
    } else if (r < 80) {
        o = BOX_CREDITS;
        pay_out = cr;
    } else {
        o = BOX_NOTHING;
    }
    p->credits += pay_out;
    if (got) *got = it;
    if (credits) *credits = pay_out;
    if (outcome) *outcome = o;
    return VEND_OK;
}

int vendor_sell_price(int u) {
    if (u < 0 || u >= UP_COUNT) return 0;
    Rarity r = g_upgrades[u].rarity;
    return r == RAR_EPIC ? SELL_EPIC : r == RAR_RARE ? SELL_RARE : SELL_COMMON;
}

VendResult vendor_sell_upgrade(Progress *p, int u) {
    if (u < 0 || u >= UP_COUNT) return VEND_BAD;
    if (p->stacks[u] == 0) return VEND_NOT_OWNED;
    p->stacks[u]--;
    p->credits += vendor_sell_price(u);
    return VEND_OK;
}
