/* Progression in the run (B15, R41-R55 in docs/PROGRESSION_SPEC.md 11). Pure C, no PSP calls.
 * B21: the vendor screen of the Chromeklinik, the Waffenhaendler and the Black Market (R93-R95),
 * and the two vendor rules the combat core does not know: Schnelllader and Blutcode. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "audio/synth.h"
#include "game/game.h"
#include "combat/weapons.h"
#include "progress/apply.h"

#define C_CREDITS  0xff3cdcffu    /* RGBA(255, 220, 60): yellow */
#define C_GREEN    0xff78ff50u    /* RGBA(80, 255, 120) */
#define C_CYAN     0xffffe628u    /* RGBA(40, 230, 255) */
#define C_WHITE    0xffffffffu
#define RGBA_RED   0xff3c32ffu    /* RGBA(255, 50, 60) */

static Actor *player(Game *g) { return &g->cb.a[g->player]; }
static const Room *room_of(const Game *g) { return &g->run.map.room[g->run.room]; }

static void sfx(Game *g, int id) {
    for (int i = 0; i < g->nsfx; i++) if (g->sfx[i] == id) return;
    if (g->nsfx < GAME_SFX_MAX) g->sfx[g->nsfx++] = id;
}

static void float_text(Game *g, float x, float y, uint32_t color, const char *text) {
    ProgFlow *f = &g->pf;
    int k = 0, oldest = 0;
    for (; k < PF_FLOAT_MAX && f->ft[k].age > 0; k++)
        if (f->ft[k].age > f->ft[oldest].age) oldest = k;
    if (k == PF_FLOAT_MAX) k = oldest;                 /* full: the oldest gives way */
    FloatText *t = &f->ft[k];
    t->x = x; t->y = y; t->age = 1; t->color = color;
    snprintf(t->text, sizeof(t->text), "%s", text);
}

static void message(Game *g, const char *text) { g->pf.msg = text; g->pf.msg_frames = PF_MSG_FRAMES; }

/* ------------------------------------------------------------------ mods */

void pf_apply(Game *g) {
    ProgFlow *f = &g->pf;
    Actor *p = player(g);
    /* rule flags not set by the progression (debug menu UPGRADE RULES) stay on */
    uint16_t keep = (uint16_t)(p->mods.flags & ~f->flags_applied);
    progress_mods(&f->p, &f->mods);
    progress_apply_mods(&f->mods, p);    /* B16: also RAM max, magazine and dash charges (R53) */
    f->flags_applied = p->mods.flags;
    if (keep & ~p->mods.flags) {
        ActorMods m = p->mods;
        m.flags |= keep;
        combat_set_mods(p, &m);
    }
}

void pf_run_start(Game *g) {
    ProgFlow *f = &g->pf;
    memset(f, 0, sizeof(*f));
    progress_init(&f->p, g->run.seed);
    f->shop_room = -1;
    f->last_room = -1;
    pf_apply(g);
}

int pf_frozen(const Game *g) { return g->mode == GAME_MODE_RUN && g->pf.screen != PF_NONE; }

/* ------------------------------------------------------------------ items */

int pf_weapon_of(int w, int *slot) {
    *slot = 0;
    switch (w) {
    case PW_KATANA:  return WPN_KATANA;
    case PW_PISTOL:  return WPN_PISTOL;
    case PW_MELEE2:  *slot = 1; return WPN_MONO_HAMMER;   /* R48: the 2nd melee slot */
    case PW_RANGED2: return WPN_SHOTGUN;                  /* R48: replaces the gun in hand */
    default:         return WPN_NONE;
    }
}

void pf_give_item(Game *g, ItemRef it) {
    ProgFlow *f = &g->pf;
    Actor *p = player(g);
    switch (it.type) {
    case ITEM_MEDKIT:
        p->hp += MEDKIT_HEAL;
        if (p->hp > p->hp_max) p->hp = p->hp_max;
        break;
    case ITEM_RAMCHIP:                                   /* R52: RAM now, up to the maximum */
        p->ram += RAMCHIP_RAM;
        if (p->ram > p->ram_max) p->ram = p->ram_max;
        break;
    case ITEM_WEAPON:
    case ITEM_IMPLANT: {                                 /* owned now; a duplicate pays credits (R10) */
        int cr = f->p.credits;
        Drop d = { 0, 0, 0, it };
        progress_collect(&f->p, &d);
        f->credits_earned += f->p.credits - cr;
        int slot;
        WeaponId w = it.type == ITEM_WEAPON ? (WeaponId)pf_weapon_of(it.id, &slot) : WPN_NONE;
        if (w != WPN_NONE) weapon_equip(p, w, slot);     /* R48: in hand at once */
        break;
    }
    default: break;                                      /* ITEM_UPCHIP: progress_shop_buy added a pending */
    }
}

static const char *item_name(ItemRef it) {
    switch (it.type) {
    case ITEM_MEDKIT:  return "MEDKIT";
    case ITEM_RAMCHIP: return "RAM CHIP";
    case ITEM_UPCHIP:  return "UPGRADE CHIP";
    case ITEM_IMPLANT: return it.id >= 0 && it.id < IMP_COUNT ? g_implants[it.id].name : "?";
    case ITEM_WEAPON: {
        int slot;
        const WeaponDef *d = weapon_get((WeaponId)pf_weapon_of(it.id, &slot));
        return d ? d->name : "?";
    }
    default: return "-";
    }
}
const char *pf_item_name(ItemRef it) { return item_name(it); }

/* ------------------------------------------------------------------ kills, parries, drops */

static void spawn_pickup(Game *g, int kind, int amount, ItemRef it, float x, float y, int n) {
    ProgFlow *f = &g->pf;
    int k = 0;
    for (; k < PF_PICKUP_MAX && f->pk[k].alive; k++) {}
    if (k == PF_PICKUP_MAX) {                            /* full: the RAM/HP pickup closest to its end goes */
        int best = -1;
        for (int i = 0; i < PF_PICKUP_MAX; i++)
            if (f->pk[i].kind != PK_ITEM && (best < 0 || f->pk[i].life < f->pk[best].life)) best = i;
        if (best < 0) { if (kind == PK_ITEM) pf_give_item(g, it); return; }   /* 16 items: straight in */
        k = best;
    }
    /* around the body, inside the room */
    float a = 2.0943951f * (float)n + 0.7f, r = PF_PICKUP_SPREAD;
    x += r * cosf(a); y += r * sinf(a);
    const Room *rm = room_of(g);
    float hw = (float)rm->hw - 6, hh = (float)rm->hh - 6;
    x = x < -hw ? -hw : x > hw ? hw : x;
    y = y < -hh ? -hh : y > hh ? hh : y;
    f->pk[k] = (Pickup){ x, y, (int16_t)(kind == PK_ITEM ? -1 : PF_PICKUP_LIFE), 1, (uint8_t)kind, (int16_t)amount, it };
}

static void on_kill(Game *g, int victim, int finisher) {
    ProgFlow *f = &g->pf;
    AiKind kind = g->ai.b[victim].kind;
    if (kind == AI_NONE) return;
    int lv = f->p.level;
    progress_on_kill(&f->p, kind, finisher);
    if (f->p.level > lv) { f->levelups += f->p.level - lv; g->banner = "LEVEL UP"; g->banner_frames = 60; }
    Drop d = progress_roll_drop(&f->p, kind);
    const Actor *v = &g->cb.a[victim];
    char s[20];
    if (d.credits > 0) {                                 /* R44: credits go straight in */
        f->p.credits += d.credits;
        f->credits_earned += d.credits;
        snprintf(s, sizeof(s), "+%d CR", d.credits);
        float_text(g, v->x, v->y, C_CREDITS, s);
    }
    int n = 0;
    ItemRef none = { ITEM_NONE, 0 };
    if (d.ram) spawn_pickup(g, PK_RAM, d.ram, none, v->x, v->y, n++);
    if (d.hp) spawn_pickup(g, PK_HP, d.hp, none, v->x, v->y, n++);
    if (d.item.type != ITEM_NONE && kind == AI_BOSS) {   /* R104: the run ends with it: the item goes straight in */
        pf_give_item(g, d.item);
        pf_apply(g);
        float_text(g, v->x, v->y - 14, C_WHITE, item_name(d.item));
    } else if (d.item.type != ITEM_NONE) {
        spawn_pickup(g, PK_ITEM, 0, d.item, v->x, v->y, n++);
    }
}

/* R91: the missing RAM of the hack that failed costs BLOOD_HP_PER_RAM HP each (the player keeps
 * at least 1 HP); the press is buffered again, so the upload starts in the next step */
static void blood_hack(Game *g) {
    Actor *p = player(g);
    if (!(g->pf.mods.flags & PMF_BLOOD_HACK) || !p->alive) return;
    int h = p->hack_req;
    if (h <= HACK_NONE || h >= HACK_COUNT) return;
    int miss = g_hacks[h].ram - p->ram, cost = miss * BLOOD_HP_PER_RAM;
    if (miss <= 0 || p->hp - cost < 1) return;
    p->hp -= cost;
    p->ram += miss;
    p->buf_age[__builtin_ctz(IN_HACK)] = 1;
    char s[20];
    snprintf(s, sizeof(s), "-%d HP", cost);
    float_text(g, p->x, p->y, RGBA_RED, s);
}

void pf_events(Game *g) {
    uint8_t fin[CB_MAX_ACTORS];
    memset(fin, 0, sizeof(fin));
    for (int k = 0; k < g->cb.nev; k++) {
        const CombatEvent *e = &g->cb.ev[k];
        if (e->src != g->player || e->dst == g->player) continue;
        switch (e->type) {
        case EV_FINISHER:
            if (e->dst >= 0 && e->dst < CB_MAX_ACTORS) fin[e->dst] = 1;
            break;
        case EV_DEATH:
            if (e->dst >= 0 && e->dst < CB_MAX_ACTORS) on_kill(g, e->dst, fin[e->dst]);
            break;
        case EV_HACK_FAIL:                               /* B21, R91: Blutcode */
            if (e->amount == HACK_FAIL_NO_RAM) blood_hack(g);
            break;
        case EV_PERFECT_PARRY: {                         /* R2: +2 */
            int lv = g->pf.p.level;
            progress_add_xp(&g->pf.p, PROG_XP_PERFECT_PARRY);
            if (g->pf.p.level > lv) g->pf.levelups += g->pf.p.level - lv;
            break;
        }
        default: break;
        }
    }
}

/* walk over it; inside the magnet it flies to the player; RAM/HP wait while full (R45, R47) */
static void tick_pickups(Game *g) {
    ProgFlow *f = &g->pf;
    Actor *p = player(g);
    char s[24];
    for (int k = 0; k < PF_PICKUP_MAX; k++) {
        Pickup *q = &f->pk[k];
        if (!q->alive) continue;
        if (q->life > 0 && --q->life == 0) { q->alive = 0; continue; }
        int wanted = q->kind == PK_ITEM || (q->kind == PK_HP ? p->hp < p->hp_max : p->ram < p->ram_max);
        if (!p->alive || !wanted) continue;
        float dx = p->x - q->x, dy = p->y - q->y, d = sqrtf(dx * dx + dy * dy);
        if (d > PF_PICKUP_TAKE && d <= PF_PICKUP_MAGNET) {
            float step = PF_PICKUP_SPEED < d ? PF_PICKUP_SPEED : d;
            q->x += dx / d * step; q->y += dy / d * step;
            d -= step;
        }
        if (d > PF_PICKUP_TAKE) continue;
        q->alive = 0;
        f->pickups_taken++;
        if (q->kind == PK_HP) {
            p->hp += q->amount; if (p->hp > p->hp_max) p->hp = p->hp_max;
            snprintf(s, sizeof(s), "+%d HP", q->amount);
            float_text(g, p->x, p->y, C_GREEN, s);
        } else if (q->kind == PK_RAM) {
            p->ram += q->amount; if (p->ram > p->ram_max) p->ram = p->ram_max;
            snprintf(s, sizeof(s), "+%d RAM", q->amount);
            float_text(g, p->x, p->y, C_CYAN, s);
        } else {
            pf_give_item(g, q->item);
            pf_apply(g);
            float_text(g, p->x, p->y, C_WHITE, item_name(q->item));
        }
        sfx(g, SFX_RELOAD);
    }
}

/* R46: leaving a room takes its items along; RAM and HP stay behind (gone) */
void pf_enter_room(Game *g, int from, int to) {
    ProgFlow *f = &g->pf;
    (void)from;
    for (int k = 0; k < PF_PICKUP_MAX; k++) {
        if (f->pk[k].alive && f->pk[k].kind == PK_ITEM) pf_give_item(g, f->pk[k].item);
        f->pk[k].alive = 0;
    }
    pf_apply(g);
    memset(f->ft, 0, sizeof(f->ft));
    f->quiet = 0;
    if (f->shop_room >= 0 && f->shop_room != to) { progress_shop_close(&f->p); f->shop_room = -1; }
    if (g->run.map.room[to].type == ROOM_SHOP && f->shop_room != to) {   /* R49: one area per run in Phase 2 */
        progress_shop_open(&f->p, 0);
        f->shop_room = to;
    }
    if (runmap_is_vendor(g->run.map.room[to].type)) vendor_visit(&f->p);   /* B21: the box is back */
    f->last_room = to;
}

/* ------------------------------------------------------------------ screens */

int pf_near_merchant(const Game *g) {
    if (g->mode != GAME_MODE_RUN || !runmap_peaceful(room_of(g)->type) || g->run.phase != RP_OPEN) return 0;
    const Actor *p = &g->cb.a[g->player];
    float dx = p->x - PF_MERCHANT_X, dy = p->y - PF_MERCHANT_Y;
    return p->alive && dx * dx + dy * dy <= PF_SHOP_REACH * PF_SHOP_REACH;
}

static int wrap(int v, int n) { return n > 0 ? (v % n + n) % n : 0; }

static void offer_input(Game *g, unsigned pressed) {
    ProgFlow *f = &g->pf;
    if (pressed & PAD_LEFT) f->sel = wrap(f->sel - 1, f->p.offer_n);
    if (pressed & PAD_RIGHT) f->sel = wrap(f->sel + 1, f->p.offer_n);
    if (pressed & (PAD_LEFT | PAD_RIGHT)) sfx(g, SFX_MENU_MOVE);
    if (!(pressed & PAD_CROSS) || !progress_pick(&f->p, f->sel)) return;
    f->offers_taken++;
    pf_apply(g);
    sfx(g, SFX_MENU_OK);
    f->sel = 0;
    f->screen = PF_NONE;                                 /* more level-ups: the room is still quiet, next frame */
}

static void shop_input(Game *g, unsigned pressed) {
    ProgFlow *f = &g->pf;
    Progress *pr = &f->p;
    if (pressed & PAD_CIRCLE) { f->screen = PF_NONE; f->sel = 0; f->tab = PF_TAB_SHOP; return; }
    if (pressed & (PAD_L | PAD_R)) {
        f->tab = wrap(f->tab + ((pressed & PAD_R) ? 1 : -1), PF_TAB_COUNT);
        f->sel = 0;
        sfx(g, SFX_MENU_MOVE);
        return;
    }
    int rows = f->tab == PF_TAB_SHOP ? SHOP_SLOTS : IMP_COUNT;
    if (pressed & PAD_UP) f->sel = wrap(f->sel - 1, rows);
    if (pressed & PAD_DOWN) f->sel = wrap(f->sel + 1, rows);
    if (pressed & (PAD_UP | PAD_DOWN)) sfx(g, SFX_MENU_MOVE);
    if (f->tab == PF_TAB_SHOP) {
        if (pressed & PAD_SQUARE) {
            if (progress_shop_reroll(pr)) { message(g, "REROLLED"); sfx(g, SFX_BUY); }
            else { message(g, "NOT ENOUGH CREDITS"); sfx(g, SFX_HACK_ABORT); }
        }
        if (pressed & PAD_CROSS) {
            ItemRef got;
            BuyResult r = progress_shop_buy(pr, f->sel, &got);
            if (r == BUY_OK) {
                pf_give_item(g, got);
                pf_apply(g);
                f->bought++;
                message(g, got.type == ITEM_UPCHIP ? "UPGRADE AFTER THE SHOP" : "BOUGHT");
                sfx(g, SFX_BUY);
            } else {
                message(g, r == BUY_NO_CREDITS ? "NOT ENOUGH CREDITS" : r == BUY_SOLD ? "SOLD OUT" : "NOTHING HERE");
                sfx(g, SFX_HACK_ABORT);
            }
        }
        return;
    }
    if (!(pressed & PAD_CROSS)) return;                  /* CYBERWARE: X installs or removes (R51) */
    ImplantId id = (ImplantId)f->sel;
    CyberSlot slot = g_implants[id].slot;
    CwResult r;
    if (pr->installed[slot] == (int8_t)id) r = progress_remove(pr, slot);
    else r = progress_install(pr, id);
    if (r == CW_OK) { pf_apply(g); message(g, pr->installed[slot] == (int8_t)id ? "INSTALLED" : "REMOVED"); sfx(g, SFX_MENU_OK); }
    else sfx(g, SFX_HACK_ABORT), message(g, r == CW_NOT_OWNED ? "NOT OWNED" : r == CW_SLOT_TAKEN ? "SLOT TAKEN: REMOVE FIRST" :
                    r == CW_NO_CAPACITY ? "NOT ENOUGH CAPACITY" : "-");
}

/* ------------------------------------------------------------------ B21 vendors (R93-R95) */

/* R87: the combat core reloads at its own pace; the Schnelllader takes the rest off the timer
 * (pct = share of the reload saved: 40 % shorter = 1/0.6 the speed). The last fixed unit stays
 * for combat.c, so the magazine is refilled where it always is. */
static void speedloader(Game *g) {
    Actor *p = player(g);
    int pct = g->pf.mods.reload_pct;
    if (pct <= 0 || pct >= 100 || p->reload <= FX_ONE || !p->alive) return;
    p->reload -= p->time * pct / (100 - pct);
    if (p->reload < 1) p->reload = 1;
}

const char *pf_vendor_npc(int t) {
    return t == ROOM_CLINIC ? "CYBERDOC" : t == ROOM_WEAPONS ? "DEALER" : t == ROOM_BLACKMARKET ? "FIXER" : "MERCHANT";
}
const char *pf_vendor_title(int t) {
    return t == ROOM_CLINIC ? "CLINIC" : t == ROOM_WEAPONS ? "WEAPONS" : t == ROOM_BLACKMARKET ? "BLACK MARKET" : "SHOP";
}
const char *pf_vendor_tab_name(int v, int tab) {
    static const char *const k[3][PF_VENDOR_TABS] = { { "IMPLANTS", "CARE" }, { "WEAPONS", "MODS" }, { "DEALS", "SELL" } };
    if (!runmap_is_vendor(v) || tab < 0 || tab >= PF_VENDOR_TABS) return "-";
    return k[v - ROOM_CLINIC][tab];
}

int pf_vendor_rows(const Game *g, int v, int tab, VendorRow *out, int max) {
    VendorRow r[UP_COUNT + IMP_COUNT];
    int n = 0;
    switch (v * 2 + tab) {
    case ROOM_CLINIC * 2:          for (int i = 0; i < IMP_COUNT; i++) r[n++] = (VendorRow){ VR_IMPLANT, (int8_t)i }; break;
    case ROOM_CLINIC * 2 + 1:      r[n++] = (VendorRow){ VR_HEAL, 0 }; r[n++] = (VendorRow){ VR_CAPACITY, 0 }; break;
    case ROOM_WEAPONS * 2:         for (int i = 0; i < PW_COUNT; i++) r[n++] = (VendorRow){ VR_WEAPON, (int8_t)i }; break;
    case ROOM_WEAPONS * 2 + 1:     for (int i = 0; i < WM_COUNT; i++) r[n++] = (VendorRow){ VR_MOD, (int8_t)i }; break;
    case ROOM_BLACKMARKET * 2:
        for (int i = 0; i < CU_COUNT; i++) r[n++] = (VendorRow){ VR_CURSE, (int8_t)i };
        r[n++] = (VendorRow){ VR_BOX, 0 };
        break;
    case ROOM_BLACKMARKET * 2 + 1: /* R92: one row per upgrade the player has */
        for (int i = 0; i < UP_COUNT; i++) if (g->pf.p.stacks[i]) r[n++] = (VendorRow){ VR_SELL, (int8_t)i };
        break;
    default: break;
    }
    if (n > max) n = max;
    for (int k = 0; k < n; k++) out[k] = r[k];
    return n;
}

const char *pf_vendor_row_name(VendorRow r) {
    int i = r.id;
    switch (r.kind) {
    case VR_IMPLANT:  return i >= 0 && i < IMP_COUNT ? g_implants[i].name : "?";
    case VR_HEAL:     return "Notfall-Patch";
    case VR_CAPACITY: return "Kapazitaets-Ausbau";
    case VR_WEAPON:   return item_name((ItemRef){ ITEM_WEAPON, (int8_t)i });
    case VR_MOD:      return i >= 0 && i < WM_COUNT ? g_wmods[i].name : "?";
    case VR_CURSE:    return i >= 0 && i < CU_COUNT ? g_curses[i].name : "?";
    case VR_BOX:      return "Blackbox";
    case VR_SELL:     return i >= 0 && i < UP_COUNT ? g_upgrades[i].name : "?";
    default:          return "-";
    }
}

const char *pf_vendor_row_desc(VendorRow r) {
    int i = r.id;
    switch (r.kind) {
    case VR_IMPLANT:  return i >= 0 && i < IMP_COUNT ? g_implants[i].desc : "";
    case VR_HEAL:     return "Volle HP. 1 CR je fehlendem HP (mindestens 10 CR).";
    case VR_CAPACITY: return "+4 Kapazitaet fuer Cyberware. Einmal pro Run.";
    case VR_WEAPON:
        return i == PW_KATANA ? "Schnelle Klinge. Slot 1." : i == PW_PISTOL ? "Die Pistole. Ersetzt die Waffe in der Hand." :
               i == PW_MELEE2 ? "Langsam, Superpanzer, Ladestufen. Slot 2 (unten wechselt)." :
               "6 Schrot auf kurze Distanz. Ersetzt die Waffe in der Hand.";
    case VR_MOD:      return i >= 0 && i < WM_COUNT ? g_wmods[i].desc : "";
    case VR_CURSE:    return i >= 0 && i < CU_COUNT ? g_curses[i].desc : "";
    case VR_BOX:      return "Zufall: Implantat, Upgrade-Chip, Waffe, Credits oder nichts. Einmal pro Besuch.";
    case VR_SELL:     return i >= 0 && i < UP_COUNT ? g_upgrades[i].desc : "";
    default:          return "";
    }
}

int pf_vendor_row_price(const Game *g, VendorRow r) {
    const Progress *p = &g->pf.p;
    const Actor *a = &g->cb.a[g->player];
    switch (r.kind) {
    case VR_IMPLANT:  return vendor_tier_price(p, r.id);           /* the price of the next tier ([]) */
    case VR_HEAL:     return vendor_heal_price(a->hp, a->hp_max);
    case VR_CAPACITY: return p->cap_bonus ? 0 : PRICE_CAPACITY;
    case VR_WEAPON:   return vendor_weapon_price(p, r.id);
    case VR_MOD:      return r.id >= 0 && r.id < WM_COUNT && !((p->wmods >> r.id) & 1) ? g_wmods[r.id].price : 0;
    case VR_CURSE:    return r.id >= 0 && r.id < CU_COUNT && !((p->curses >> r.id) & 1) ? g_curses[r.id].price : 0;
    case VR_BOX:      return p->box_used ? 0 : PRICE_BOX;
    case VR_SELL:     return vendor_sell_price(r.id);              /* what the fixer pays */
    default:          return 0;
    }
}

static int weapon_in_hand(const Actor *a, int w) {
    int slot;
    const WeaponDef *d = weapon_get((WeaponId)pf_weapon_of(w, &slot));
    if (!d) return 0;
    return d->kind == WK_GUN ? a->gun == d->gun : a->moves == d->melee;
}

/* owned / in hand / bought / installed: the row's thing is done */
int pf_vendor_row_done(const Game *g, VendorRow r) {
    const Progress *p = &g->pf.p;
    switch (r.kind) {
    case VR_IMPLANT:  return r.id >= 0 && r.id < IMP_COUNT && progress_has_implant(p, (ImplantId)r.id);
    case VR_HEAL:     return pf_vendor_row_price(g, r) == 0;
    case VR_CAPACITY: return p->cap_bonus != 0;
    case VR_WEAPON:   return weapon_in_hand(&g->cb.a[g->player], r.id);
    case VR_MOD:      return (p->wmods >> r.id) & 1;
    case VR_CURSE:    return (p->curses >> r.id) & 1;
    case VR_BOX:      return p->box_used;
    default:          return 0;
    }
}

static const char *vend_msg(VendResult r) {
    switch (r) {
    case VEND_NO_CREDITS: return "NOT ENOUGH CREDITS";
    case VEND_OWNED:      return "ALREADY OWNED";
    case VEND_MAXED:      return "MK III: MAXED";
    case VEND_NOT_OWNED:  return "NOT OWNED";
    case VEND_FULL_HP:    return "HP FULL";
    case VEND_USED:       return "ONE BOX PER VISIT";
    default:              return "-";
    }
}

static void bought(Game *g, const char *text) {
    g->pf.bought++;
    pf_apply(g);
    message(g, text);
    sfx(g, SFX_BUY);
}

/* puts an owned weapon in hand: melee into its slot and active, guns replace the gun (R86) */
static void equip(Game *g, int w) {
    Actor *p = player(g);
    int slot;
    WeaponId id = (WeaponId)pf_weapon_of(w, &slot);
    const WeaponDef *d = weapon_get(id);
    if (!d) return;
    if (d->kind == WK_MELEE && p->melee[slot] != d->melee) weapon_equip(p, id, slot);
    if (d->kind == WK_MELEE) {
        p->melee_slot = slot;
        p->moves = p->melee[slot];
    } else if (p->gun != d->gun) {
        weapon_equip(p, id, slot);
    }
}

static void vendor_box(Game *g) {
    ProgFlow *f = &g->pf;
    ItemRef got; int cr; BoxOutcome o;
    VendResult r = vendor_open_box(&f->p, &got, &cr, &o);
    if (r != VEND_OK) { message(g, vend_msg(r)); return; }
    f->credits_earned += cr;
    if (got.type == ITEM_WEAPON) {                     /* R90: into its slot; a melee one is not taken in hand */
        int slot;
        WeaponId id = (WeaponId)pf_weapon_of(got.id, &slot);
        weapon_equip(player(g), id, slot);
    }
    if (o == BOX_NOTHING) snprintf(f->msg_buf, sizeof(f->msg_buf), "BOX: EMPTY");
    else if (got.type != ITEM_NONE) snprintf(f->msg_buf, sizeof(f->msg_buf), "BOX: %s", item_name(got));
    else snprintf(f->msg_buf, sizeof(f->msg_buf), "BOX: +%d CR", cr);
    bought(g, f->msg_buf);
}

/* X on a row (and [] on an implant row at the clinic) */
static void vendor_act(Game *g, VendorRow row, int square) {
    ProgFlow *f = &g->pf;
    Progress *pr = &f->p;
    Actor *p = player(g);
    VendResult r = VEND_BAD;
    if (row.kind == VR_IMPLANT && square) {            /* R82: [] upgrades the implant's tier */
        r = vendor_upgrade_tier(pr, row.id);
        if (r == VEND_OK) bought(g, pr->imp_tier[row.id] == IMP_TIER_MAX ? "UPGRADED: MK III" : "UPGRADED: MK II");
        else message(g, vend_msg(r));
        return;
    }
    if (square) return;
    switch (row.kind) {
    case VR_IMPLANT: {                                  /* R81: install, swap or remove in one press */
        ImplantId id = (ImplantId)row.id;
        CyberSlot slot = g_implants[id].slot;
        CwResult c = pr->installed[slot] == (int8_t)id ? progress_remove(pr, slot) : progress_swap(pr, id);
        if (c == CW_OK) {
            pf_apply(g);
            message(g, pr->installed[slot] == (int8_t)id ? "INSTALLED" : "REMOVED");
            sfx(g, SFX_MENU_OK);
        } else {
            message(g, c == CW_NOT_OWNED ? "NOT OWNED" : c == CW_NO_CAPACITY ? "NOT ENOUGH CAPACITY" : "-");
        }
        return;
    }
    case VR_HEAL:
        r = vendor_heal(pr, &p->hp, p->hp_max);
        if (r == VEND_OK) { bought(g, "PATCHED UP"); return; }
        break;
    case VR_CAPACITY:
        r = vendor_buy_capacity(pr);
        if (r == VEND_OK) { bought(g, "CAPACITY +4"); return; }
        break;
    case VR_WEAPON:
        if (vendor_weapon_price(pr, row.id) == 0) {     /* owned: in hand for free */
            if ((pr->weapons_owned >> row.id) & 1) { equip(g, row.id); message(g, "EQUIPPED"); sfx(g, SFX_MENU_OK); }
            return;
        }
        r = vendor_buy_weapon(pr, row.id);
        if (r == VEND_OK) { equip(g, row.id); bought(g, "BOUGHT"); return; }
        break;
    case VR_MOD:
        r = vendor_buy_mod(pr, row.id);
        if (r == VEND_OK) { bought(g, "MOD FITTED"); return; }
        break;
    case VR_CURSE:
        r = vendor_buy_curse(pr, row.id);
        if (r == VEND_OK) { bought(g, "DEAL"); return; }
        break;
    case VR_BOX:
        vendor_box(g);
        return;
    case VR_SELL: {
        int cr = vendor_sell_price(row.id);
        r = vendor_sell_upgrade(pr, row.id);
        if (r == VEND_OK) {
            f->credits_earned += cr;
            pf_apply(g);
            snprintf(f->msg_buf, sizeof(f->msg_buf), "SOLD: +%d CR", cr);
            message(g, f->msg_buf);
            sfx(g, SFX_BUY);
            return;
        }
        break;
    }
    default: return;
    }
    message(g, vend_msg(r));
}

static void vendor_input(Game *g, unsigned pressed) {
    ProgFlow *f = &g->pf;
    if (pressed & PAD_CIRCLE) { f->screen = PF_NONE; f->sel = f->top = 0; f->tab = 0; return; }
    if (pressed & (PAD_L | PAD_R)) {
        f->tab = wrap(f->tab + ((pressed & PAD_R) ? 1 : -1), PF_VENDOR_TABS);
        f->sel = f->top = 0;
        sfx(g, SFX_MENU_MOVE);
        return;
    }
    VendorRow rows[UP_COUNT + IMP_COUNT];
    int n = pf_vendor_rows(g, f->vendor, f->tab, rows, UP_COUNT + IMP_COUNT);
    if (pressed & (PAD_UP | PAD_DOWN)) {
        f->sel = wrap(f->sel + ((pressed & PAD_DOWN) ? 1 : -1), n);
        if (n > 0) sfx(g, SFX_MENU_MOVE);
    }
    if (n > 0 && (pressed & (PAD_CROSS | PAD_SQUARE))) {
        if (f->sel >= n) f->sel = n - 1;
        vendor_act(g, rows[f->sel], !(pressed & PAD_CROSS));
        n = pf_vendor_rows(g, f->vendor, f->tab, rows, UP_COUNT + IMP_COUNT);   /* a sold upgrade leaves the list */
    }
    if (f->sel >= n) f->sel = n > 0 ? n - 1 : 0;
    if (f->sel < f->top) f->top = f->sel;
    if (f->sel >= f->top + PF_VENDOR_VISIBLE) f->top = f->sel - PF_VENDOR_VISIBLE + 1;
}

int pf_update(Game *g, unsigned *pressed) {
    ProgFlow *f = &g->pf;
    if (f->msg_frames > 0 && --f->msg_frames == 0) f->msg = 0;
    if (f->screen == PF_OFFER) { offer_input(g, *pressed); return 1; }   /* the frame of the pick stays frozen too */
    if (f->screen == PF_SHOP) { shop_input(g, *pressed); return 1; }
    if (f->screen == PF_VENDOR) { vendor_input(g, *pressed); return 1; }
    speedloader(g);

    for (int k = 0; k < PF_FLOAT_MAX; k++)
        if (f->ft[k].age > 0 && ++f->ft[k].age > PF_FLOAT_FRAMES) f->ft[k].age = 0;
    tick_pickups(g);

    const Actor *p = player(g);
    /* R42: a quiet moment: the room is cleared, nobody fights, the player lives */
    int quiet = g->run.phase == RP_OPEN && p->alive && game_enemies_alive(g) == 0;
    f->quiet = quiet ? f->quiet + 1 : 0;
    if (quiet && f->quiet >= PF_QUIET_FRAMES && (f->p.pending > 0 || f->p.offer_n > 0)) {
        if (progress_roll_offer(&f->p) > 0) {
            f->screen = PF_OFFER;
            f->sel = 0;
            sfx(g, SFX_WAVE_CLEAR);
            return 1;
        }
        f->credits_earned += PROG_EMPTY_OFFER_CREDITS;   /* R7: the pool is empty */
        message(g, "POOL EMPTY: +50 CR");
    }
    if ((*pressed & PAD_CROSS) && pf_near_merchant(g)) {   /* R49: X at the merchant (the frozen frame: no dash) */
        int t = room_of(g)->type;
        f->screen = t == ROOM_SHOP ? PF_SHOP : PF_VENDOR;   /* B21: the vendors have their own screen */
        f->vendor = t;
        f->tab = PF_TAB_SHOP;
        f->sel = f->top = 0;
        f->shop_opened++;
        sfx(g, SFX_MENU_OK);
        return 1;
    }
    return 0;
}
