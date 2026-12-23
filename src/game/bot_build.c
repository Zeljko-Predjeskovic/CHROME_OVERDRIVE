/* Bot build policies and route (B17, R67, R68 in docs/RUN_SPEC.md 12). Pure C, reads only. */
#include "game/bot_build.h"
#include "game/game.h"

/* R68: what each build wants, 0 = never. BOT_FIRST rates everything alike (it takes card 0). */
static const uint8_t k_up[BOT_POLICY_COUNT][UP_COUNT] = {
    [BOT_FIRST] = { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 },
    /*               PARRY_HEAL SHOCK FIN_RAM EXT_MAG LONG_OD REFLECT KILL_EXT HEAVY_WAVE SHARP POISE DASH PLATING */
    [BOT_MELEE] = {  8,         4,    5,      0,      2,      1,      3,       9,         10,   9,    3,   6 },
    [BOT_GUN]   = {  3,         2,    3,      9,      4,      10,     3,       0,         5,    1,    6,   7 },
};
static const uint8_t k_imp[BOT_POLICY_COUNT][IMP_COUNT] = {
    [BOT_FIRST] = { 1, 1, 1, 1, 1, 1 },
    /*               WEAKSPOT DATA SCYTHE SUBDERMAL PHANTOM REFLEX */
    [BOT_MELEE] = {  6,       0,   10,    5,        2,      8 },
    [BOT_GUN]   = {  7,       10,  0,     6,        3,      5 },
};
static const uint8_t k_wpn[BOT_POLICY_COUNT][PW_COUNT] = {
    [BOT_FIRST] = { 1, 1, 1, 1 },
    [BOT_MELEE] = { 1, 1, 10, 0 },
    [BOT_GUN]   = { 1, 1, 0, 10 },
};
#define WANT_IMPLANT 5          /* a build buys implants it rates at least this */

static int pol(int policy) { return policy >= 0 && policy < BOT_POLICY_COUNT ? policy : BOT_FIRST; }

int bot_upgrade_score(int policy, int u) { return u >= 0 && u < UP_COUNT ? k_up[pol(policy)][u] : 0; }
int bot_implant_score(int policy, int i) { return i >= 0 && i < IMP_COUNT ? k_imp[pol(policy)][i] : 0; }
int bot_weapon_score(int policy, int w) { return w >= 0 && w < PW_COUNT ? k_wpn[pol(policy)][w] : 0; }

int bot_offer_choice(int policy, const Progress *p) {
    if (pol(policy) == BOT_FIRST) return 0;
    int best = 0;
    for (int k = 1; k < p->offer_n; k++)
        if (bot_upgrade_score(policy, p->offer[k]) > bot_upgrade_score(policy, p->offer[best])) best = k;
    return best;
}

int bot_shop_wants(int policy, const Progress *p, const Actor *pl, int slot) {
    if (slot < 0 || slot >= SHOP_SLOTS) return 0;
    const ItemRef *it = &p->shop.item[slot];
    if (it->type == ITEM_NONE || p->shop.sold[slot] || p->credits < p->shop.price[slot]) return 0;
    switch (it->type) {
    case ITEM_MEDKIT:  return pl->hp <= pl->hp_max - MEDKIT_HEAL / 2;
    case ITEM_RAMCHIP: return pl->ram < pl->ram_max;
    case ITEM_UPCHIP:  return 1;
    case ITEM_WEAPON:  return pol(policy) == BOT_FIRST || bot_weapon_score(policy, it->id) > 1;
    case ITEM_IMPLANT: return pol(policy) == BOT_FIRST || bot_implant_score(policy, it->id) >= WANT_IMPLANT;
    default:           return 0;
    }
}

/* the best owned, wanted implant that is not in yet and can go in (its slot free or held by a worse
 * one, capacity after the swap); returns the row to press: the worse occupant first */
int bot_cyber_row(int policy, const Progress *p) {
    int best = -1;
    for (int i = 0; i < IMP_COUNT; i++) {
        int sc = bot_implant_score(policy, i);
        if (!(p->implants_owned & (1u << i)) || sc <= 0) continue;
        CyberSlot s = g_implants[i].slot;
        int occ = p->installed[s];
        if (occ == i) continue;
        if (occ >= 0 && bot_implant_score(policy, occ) >= sc) continue;
        int cap = progress_capacity_used(p) - (occ >= 0 ? g_implants[occ].cost : 0) + g_implants[i].cost;
        if (cap > progress_capacity(p)) continue;   /* B21: with the clinic's bonus */
        if (best < 0 || sc > bot_implant_score(policy, best)) best = i;
    }
    if (best < 0) return -1;
    int occ = p->installed[g_implants[best].slot];
    return occ >= 0 ? occ : best;
}

/* ------------------------------------------------------------------ route (R67) */

#define ROUTE_SHOP_CREDITS 100   /* a last shop visit is worth the walk from this many credits */

/* breadth-first over all doors (both ways): distance in rooms and the first door from `from` */
static void bfs(const RunMap *m, int from, int dist[RUN_ROOMS_MAX], int first[RUN_ROOMS_MAX]) {
    int q[RUN_ROOMS_MAX], h = 0, t = 0;
    for (int i = 0; i < RUN_ROOMS_MAX; i++) { dist[i] = -1; first[i] = -1; }
    dist[from] = 0;
    q[t++] = from;
    while (h < t) {
        int r = q[h++];
        const Room *R = &m->room[r];
        for (int d = 0; d < R->ndoors; d++) {
            int n = R->door[d].to;
            if (n < 0 || n >= m->nrooms || dist[n] >= 0) continue;
            dist[n] = dist[r] + 1;
            first[n] = r == from ? d : first[r];
            q[t++] = n;
        }
    }
}

int bot_door_towards(const Game *g, int target) {
    const RunMap *m = &g->run.map;
    if (target < 0 || target >= m->nrooms || target == g->run.room) return -1;
    int dist[RUN_ROOMS_MAX], first[RUN_ROOMS_MAX];
    bfs(m, g->run.room, dist, first);
    return first[target];
}

#define ROUTE_VENDOR_CREDITS 130  /* B21: a vendor is worth the detour from this many credits */

static int pick_for(int policy, const struct Game *g, int v, int *tab, int *square);

/* policy < 0: any vendor with credits; else only one where the policy would buy something */
static int route(const Game *g, int final_shop_done, int policy) {
    const RunMap *m = &g->run.map;
    int dist[RUN_ROOMS_MAX], first[RUN_ROOMS_MAX];
    bfs(m, g->run.room, dist, first);
    int ex = runmap_exit(m), shop = -1, best = -1;
    for (int r = 0; r < m->nrooms; r++) {
        if (m->room[r].type == ROOM_SHOP) { shop = r; continue; }
        if (r == ex || g->run.cleared[r] || dist[r] < 0) continue;
        int vend = runmap_is_vendor(m->room[r].type);   /* B21 (R95): a vendor only with credits to spend */
        int t, q;
        if (vend && (g->pf.p.credits < ROUTE_VENDOR_CREDITS ||
                     (policy >= 0 && pick_for(policy, g, m->room[r].type, &t, &q) < 0))) continue;
        if (best < 0 || dist[r] < dist[best] ||
            (dist[r] == dist[best] && (vend > runmap_is_vendor(m->room[best].type) ||
                                      (vend == runmap_is_vendor(m->room[best].type) && m->room[r].depth < m->room[best].depth))))
            best = r;
    }
    if (best >= 0) return best;
    if (shop >= 0 && !final_shop_done && g->pf.p.credits >= ROUTE_SHOP_CREDITS) return shop;
    return ex;
}
int bot_route_target(const Game *g, int final_shop_done) { return route(g, final_shop_done, -1); }
int bot_route_target_policy(const Game *g, int final_shop_done, int policy) { return route(g, final_shop_done, policy); }

/* ------------------------------------------------------------------ vendors (B21, R95) */

#define BOX_SPARE 300             /* the box is a gamble: only with this much left over */
#define HEAL_BELOW_PCT 60         /* the clinic patches up below this much HP */

static const int8_t k_mods[BOT_POLICY_COUNT][4] = {
    [BOT_FIRST] = { -1, -1, -1, -1 },
    [BOT_MELEE] = { WM_EDGE, WM_IMPACT, -1, -1 },
    [BOT_GUN]   = { WM_DRUM, WM_SPEEDLOADER, WM_HOLLOW, -1 },
};

/* the index of (kind, id) in the tab's rows, or -1 */
static int row_index(const struct Game *g, int v, int tab, VendorRowKind kind, int id) {
    VendorRow r[UP_COUNT + IMP_COUNT];
    int n = pf_vendor_rows(g, v, tab, r, UP_COUNT + IMP_COUNT);
    for (int k = 0; k < n; k++) if (r[k].kind == kind && r[k].id == id) return k;
    return -1;
}

/* an owned, wanted implant that is not in, whose slot is free or held by a worse one, and that
 * does not fit now but would with the clinic's +4 capacity */
static int wants_capacity(int policy, const Progress *p) {
    if (p->cap_bonus) return 0;
    for (int i = 0; i < IMP_COUNT; i++) {
        int sc = bot_implant_score(policy, i);
        if (!(p->implants_owned & (1u << i)) || sc < WANT_IMPLANT) continue;
        int occ = p->installed[g_implants[i].slot];
        if (occ == i || (occ >= 0 && bot_implant_score(policy, occ) >= sc)) continue;
        int cap = progress_capacity_used(p) - (occ >= 0 ? g_implants[occ].cost : 0) + g_implants[i].cost;
        if (cap > progress_capacity(p) && cap <= progress_capacity(p) + CLINIC_CAP_BONUS) return 1;
    }
    return 0;
}

static int clinic_pick(int policy, const struct Game *g, int *tab, int *square) {
    const Progress *p = &g->pf.p;
    const Actor *a = &g->cb.a[g->player];
    int heal = vendor_heal_price(a->hp, a->hp_max);
    if (heal > 0 && a->hp * 100 < a->hp_max * HEAL_BELOW_PCT && p->credits >= heal) {
        *tab = 1;
        return row_index(g, ROOM_CLINIC, 1, VR_HEAL, 0);
    }
    int row = bot_cyber_row(policy, p);                 /* install / swap: free */
    if (row >= 0) return row_index(g, ROOM_CLINIC, 0, VR_IMPLANT, row);
    if (p->credits >= PRICE_CAPACITY && wants_capacity(policy, p)) {
        *tab = 1;
        return row_index(g, ROOM_CLINIC, 1, VR_CAPACITY, 0);
    }
    int best = -1;                                      /* the tier of the best implant in */
    for (int s = 0; s < SLOT_COUNT; s++) {
        int i = p->installed[s];
        if (i < 0 || bot_implant_score(policy, i) <= 0) continue;
        int price = vendor_tier_price(p, i);
        if (price <= 0 || price > p->credits) continue;
        if (best < 0 || bot_implant_score(policy, i) > bot_implant_score(policy, best)) best = i;
    }
    if (best < 0) return -1;
    *square = 1;
    return row_index(g, ROOM_CLINIC, 0, VR_IMPLANT, best);
}

static int weapons_pick(int policy, const struct Game *g, int *tab) {
    const Progress *p = &g->pf.p;
    int w = -1;
    for (int i = 0; i < PW_COUNT; i++)
        if (bot_weapon_score(policy, i) > 1 && (w < 0 || bot_weapon_score(policy, i) > bot_weapon_score(policy, w))) w = i;
    if (w >= 0) {
        VendorRow r = { VR_WEAPON, (int8_t)w };
        int price = pf_vendor_row_price(g, r);
        if (price > 0 ? p->credits >= price : !pf_vendor_row_done(g, r)) return row_index(g, ROOM_WEAPONS, 0, VR_WEAPON, w);
    }
    for (int k = 0; k < 4; k++) {
        int m = k_mods[pol(policy)][k];
        if (m < 0) break;
        if (!((p->wmods >> m) & 1) && p->credits >= g_wmods[m].price) {
            *tab = 1;
            return row_index(g, ROOM_WEAPONS, 1, VR_MOD, m);
        }
    }
    return -1;
}

static int pick_for(int policy, const struct Game *g, int v, int *tab, int *square) {
    *tab = 0; *square = 0;
    if (pol(policy) == BOT_FIRST) return -1;
    if (v == ROOM_CLINIC) return clinic_pick(policy, g, tab, square);
    if (v == ROOM_WEAPONS) return weapons_pick(policy, g, tab);
    if (v == ROOM_BLACKMARKET && !g->pf.p.box_used && g->pf.p.credits >= PRICE_BOX + BOX_SPARE)
        return row_index(g, ROOM_BLACKMARKET, 0, VR_BOX, 0);
    return -1;
}

int bot_vendor_pick(int policy, const struct Game *g, int *tab, int *square) {
    return pick_for(policy, g, g->run.map.room[g->run.room].type, tab, square);
}
