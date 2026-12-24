/* Loot, credits and the merchant (docs/PROGRESSION_SPEC.md R8-R13). Pure C, deterministic:
 * drops use p->rng_loot, the merchant p->rng_shop. */
#include <string.h>
#include "progress/progress.h"

/* The drop rows are <kind>.drop in data/enemies.json (g_enemy, sized by the kinds): credits min/max,
 * then RAM, HP, weapon, implant in percent. Punk 8-14 15 20 2 1, Gunslinger 10-18 20 15 4 1, drone
 * 12-20 35 5 0 3, Razor 60-90 100 100 25 20, swarm 20-32 50 10 0 5 (B20: a richer drone); B24 (R104):
 * boss 150-250 100 100 0 100 (a sure implant), Enforcer 100-150 100 100 30 30. A kind without a drop
 * row has an all-zero row and drops nothing. */
#define DUP_IMPLANT_CREDITS 50
#define DUP_WEAPON_CREDITS  25

static int roll(uint32_t *s, int n) { return n > 0 ? (int)(progress_rand(s) % (uint32_t)n) : 0; }

/* a random implant not owned yet, or -1 */
static int pick_new_implant(const Progress *p, uint32_t *s) {
    int c[IMP_COUNT], n = 0;
    for (int i = 0; i < IMP_COUNT; i++) if (!(p->implants_owned & (1u << i))) c[n++] = i;
    int r = roll(s, n ? n : 1);   /* draw even when nothing is left: drops stay in step */
    return n ? c[r] : -1;
}
static int pick_new_weapon(const Progress *p, uint32_t *s) {
    int c[PW_COUNT], n = 0;
    for (int i = PW_MELEE2; i < PW_COUNT; i++) if (!(p->weapons_owned & (1u << i))) c[n++] = i;
    int r = roll(s, n ? n : 1);
    return n ? c[r] : -1;
}

Drop progress_roll_drop(Progress *p, AiKind kind) {
    Drop d;
    memset(&d, 0, sizeof(d));
    if ((int)kind <= AI_NONE || kind >= AI_KIND_COUNT) return d;
    const EnemyDrop *r = &g_enemy[kind].drop;
    uint32_t *s = &p->rng_loot;
    /* always the same number of draws, whatever comes out: drops stay in step across a run */
    d.credits = r->credits_min + roll(s, r->credits_max - r->credits_min + 1);
    if (roll(s, 100) < r->ram_pct) d.ram = DROP_RAM;
    if (roll(s, 100) < r->hp_pct) d.hp = DROP_HP;
    int rare = roll(s, 100);
    if (rare < r->weapon_pct) {
        int w = pick_new_weapon(p, s);
        if (w >= 0) { d.item.type = ITEM_WEAPON; d.item.id = (int8_t)w; }
        else d.credits += DUP_WEAPON_CREDITS;
    } else if (rare < r->weapon_pct + r->implant_pct) {
        int i = pick_new_implant(p, s);
        if (i >= 0) { d.item.type = ITEM_IMPLANT; d.item.id = (int8_t)i; }
        else d.credits += DUP_IMPLANT_CREDITS;
    }
    return d;
}

void progress_collect(Progress *p, const Drop *d) {
    p->credits += d->credits;
    if (d->item.type == ITEM_IMPLANT && d->item.id >= 0 && d->item.id < IMP_COUNT) {
        if (p->implants_owned & (1u << d->item.id)) p->credits += DUP_IMPLANT_CREDITS;
        else p->implants_owned |= (uint8_t)(1u << d->item.id);
    } else if (d->item.type == ITEM_WEAPON && d->item.id >= 0 && d->item.id < PW_COUNT) {
        if (p->weapons_owned & (1u << d->item.id)) p->credits += DUP_WEAPON_CREDITS;
        else p->weapons_owned |= (uint8_t)(1u << d->item.id);
    }
}

/* ---- merchant */
#define PRICE_MEDKIT  30
#define PRICE_RAMCHIP 25
#define PRICE_WEAPON  160
#define PRICE_UPCHIP  120
#define AREA_PCT      15      /* prices +15 % per area */
#define REROLL_BASE   20
#define REROLL_STEP   15

static int16_t scaled(const Progress *p, int base) {
    return (int16_t)(base * (100 + AREA_PCT * p->shop.area) / 100);
}

static void stock_special(Progress *p) {
    Shop *sh = &p->shop;
    uint32_t *s = &p->rng_shop;
    int imp = pick_new_implant(p, s);
    sh->item[2].type = imp >= 0 ? ITEM_IMPLANT : ITEM_NONE;
    sh->item[2].id = (int8_t)(imp >= 0 ? imp : 0);
    sh->price[2] = imp >= 0 ? scaled(p, g_implants[imp].price) : 0;
    int coin = roll(s, 2);
    int w = coin ? pick_new_weapon(p, s) : -1;
    if (w >= 0) { sh->item[3].type = ITEM_WEAPON; sh->item[3].id = (int8_t)w; sh->price[3] = scaled(p, PRICE_WEAPON); }
    else        { sh->item[3].type = ITEM_UPCHIP; sh->item[3].id = 0; sh->price[3] = scaled(p, PRICE_UPCHIP); }
    sh->sold[2] = sh->sold[3] = 0;
}

void progress_shop_open(Progress *p, int area) {
    Shop *sh = &p->shop;
    memset(sh, 0, sizeof(*sh));
    sh->area = (uint8_t)(area < 0 ? 0 : area > 15 ? 15 : area);
    sh->open = 1;
    sh->item[0].type = ITEM_MEDKIT;  sh->price[0] = scaled(p, PRICE_MEDKIT);
    sh->item[1].type = ITEM_RAMCHIP; sh->price[1] = scaled(p, PRICE_RAMCHIP);
    stock_special(p);
}

void progress_shop_close(Progress *p) { p->shop.open = 0; }

int progress_shop_reroll_cost(const Progress *p) { return REROLL_BASE + REROLL_STEP * p->shop.rerolls; }

int progress_shop_reroll(Progress *p) {
    if (!p->shop.open) return 0;
    int cost = progress_shop_reroll_cost(p);
    if (p->credits < cost) return 0;
    p->credits -= cost;
    if (p->shop.rerolls < 255) p->shop.rerolls++;
    stock_special(p);    /* medkit and RAM chip stay as they are (one each per visit) */
    return 1;
}

BuyResult progress_shop_buy(Progress *p, int slot, ItemRef *got) {
    Shop *sh = &p->shop;
    if (!sh->open) return BUY_CLOSED;
    if (slot < 0 || slot >= SHOP_SLOTS || sh->item[slot].type == ITEM_NONE) return BUY_EMPTY;
    if (sh->sold[slot]) return BUY_SOLD;
    if (p->credits < sh->price[slot]) return BUY_NO_CREDITS;
    p->credits -= sh->price[slot];
    sh->sold[slot] = 1;
    ItemRef it = sh->item[slot];
    if (it.type == ITEM_IMPLANT) p->implants_owned |= (uint8_t)(1u << it.id);
    else if (it.type == ITEM_WEAPON) p->weapons_owned |= (uint8_t)(1u << it.id);
    else if (it.type == ITEM_UPCHIP) p->pending++;
    if (got) *got = it;   /* medkit and RAM chip: the game applies MEDKIT_HEAL / RAMCHIP_RAM */
    return BUY_OK;
}
