/* B15: code-drawn graybox UI of the run progression. Only reads the Game state.
 * B20: the level-up cards, the shop and the level strip use the ui art of chrome.pak (card_frame,
 * shop_frame, hud_frame_bottom_right, the upgrade / implant / item icons); the graybox stays the
 * fallback when a picture is missing.
 * B21: the vendor screen (Chromeklinik, Waffenhaendler, Black Market) in the same frame. */
#include <stdio.h>
#include <string.h>
#include "gfx.h"
#include "game/draw_sprites.h"
#include "game/hud_art.h"
#include "game/ui_progress.h"

#define C_WHITE   RGBA(255, 255, 255, 255)
#define C_DIM     RGBA(150, 150, 180, 255)
#define C_DARK    RGBA(90, 90, 120, 255)
#define C_PINK    RGBA(255, 60, 200, 255)
#define C_CYAN    RGBA(40, 230, 255, 255)
#define C_YELLOW  RGBA(255, 220, 60, 255)
#define C_GREEN   RGBA(80, 255, 120, 255)
#define C_RED     RGBA(255, 50, 60, 255)
#define C_RAM     RGBA(80, 140, 255, 255)
#define C_PANEL   RGBA(10, 12, 30, 230)

static const uint32_t k_rarity_col[3] = { RGBA(170, 170, 190, 255), RGBA(80, 140, 255, 255), RGBA(255, 60, 200, 255) };
static const char *const k_rarity_name[3] = { "COMMON", "RARE", "EPIC" };
static const char *const k_slot_name[SLOT_COUNT] = { "OPTIK", "KOERPER", "NERVEN" };

/* ------------------------------------------------------------------ world */

void ui_progress_world(const Game *g) {
    for (int k = 0; k < PF_PICKUP_MAX; k++) {
        const Pickup *q = &g->pf.pk[k];
        if (!q->alive) continue;
        if (q->life > 0 && q->life < PF_PICKUP_BLINK && (q->life / 6) % 2) continue;   /* about to vanish */
        float bob = 1.5f + (float)((g->frame + (uint32_t)k * 9u) % 40u < 20u);
        if (q->kind == PK_ITEM) {
            gfx3d_disc(q->x, q->y, 0.5f, 9, col_a(C_PINK, 90));
            gfx3d_box(q->x, q->y, bob, 7, 7, 7, q->item.type == ITEM_WEAPON ? C_YELLOW : C_PINK);
        } else {
            uint32_t c = q->kind == PK_HP ? C_GREEN : C_RAM;
            gfx3d_disc(q->x, q->y, 0.5f, 6, col_a(c, 90));
            gfx3d_box(q->x, q->y, bob, 4, 4, 4, c);
        }
    }
}

/* ------------------------------------------------------------------ HUD strip and floats */

static void strip(const Game *g) {
    if (hud_art_level_panel(g)) return;   /* B20: the art frame */
    const Progress *p = &g->pf.p;
    char s[48];
    const float w = 168, h = 26, x = SCR_W - w - 4, y = SCR_H - h - 4;
    gfx_grad(x, y, w, h, RGBA(10, 12, 30, 120), RGBA(10, 12, 30, 200));
    gfx_rect(x + w - 2, y, 2, h, C_CYAN);
    snprintf(s, sizeof(s), "LV %d", p->level);
    gfx_text(x + 6, y + 4, s, C_WHITE, 1);
    int need = progress_xp_to_next(p->level);
    float frac = need > 0 ? (float)(p->xp - progress_level_threshold(p->level)) / (float)need : 1.0f;
    gfx_rect(x + 42, y + 5, 70, 5, RGBA(255, 255, 255, 40));
    gfx_rect(x + 42, y + 5, 70 * (frac > 1 ? 1 : frac), 5, C_CYAN);
    if (p->pending > 0 && (g->frame / 15) % 2) gfx_text(x + 118, y + 4, "LV UP", C_YELLOW, 1);
    snprintf(s, sizeof(s), "%d CR", p->credits);
    gfx_text(x + 6, y + 15, s, C_YELLOW, 1);
    int owned = 0, inst = 0;
    for (int i = 0; i < IMP_COUNT; i++) owned += (p->implants_owned >> i) & 1;
    for (int k = 0; k < SLOT_COUNT; k++) inst += p->installed[k] != IMP_NONE;
    snprintf(s, sizeof(s), "CW %d/%d", inst, owned);
    gfx_text(x + 80, y + 15, s, owned > inst ? C_PINK : C_DIM, 1);
}

static void floats(const Game *g) {
    for (int k = 0; k < PF_FLOAT_MAX; k++) {
        const FloatText *t = &g->pf.ft[k];
        if (t->age <= 0) continue;
        float sx, sy;
        gfx_project(t->x, t->y, 30 + (float)t->age * 0.5f, &sx, &sy);
        int a = t->age > PF_FLOAT_FRAMES - 10 ? (PF_FLOAT_FRAMES - t->age) * 25 : 255;
        gfx_text_c(sx, sy, t->text, col_a(t->color, a < 0 ? 0 : a), 1);
    }
}

/* ------------------------------------------------------------------ level-up cards */

/* word wrap into lines of at most `cols` characters, at most `max_lines` lines */
static void wrapped_n(float x, float y, const char *s, int cols, uint32_t c, int max_lines) {
    char line[48];
    while (*s && max_lines-- > 0) {
        int n = (int)strlen(s), cut = n;
        if (n > cols) {
            cut = cols;
            while (cut > 0 && s[cut] != ' ') cut--;
            if (cut == 0) cut = cols;
        }
        if (cut > (int)sizeof(line) - 1) cut = (int)sizeof(line) - 1;
        memcpy(line, s, (size_t)cut);
        line[cut] = 0;
        gfx_text(x, y, line, c, 1);
        y += 10;
        s += cut;
        while (*s == ' ') s++;
    }
}

static void wrapped(float x, float y, const char *s, int cols, uint32_t c) { wrapped_n(x, y, s, cols, c, 99); }

/* B20: the cards in card_frame (title, upgrade icon in the well, text area; A32) */
static int offer_cards_art(const Game *g) {
    if (!draw_ui_has("card_frame") || !draw_ui_has("font_main")) return 0;
    const Progress *p = &g->pf.p;
    char s[24];
    for (int k = 0; k < p->offer_n; k++) {
        const UpgradeDef *u = &g_upgrades[p->offer[k]];
        float x = hud_card_x(k, p->offer_n), y = HUD_CARD_Y;
        int sel = k == g->pf.sel;
        uint32_t tint = sel ? C_WHITE : RGBA(150, 150, 175, 255);
        if (sel) gfx_frame(x - 2, y - 2, HUD_CARD_W + 4, HUD_CARD_H + 4, 1, C_PINK);
        draw_ui("card_frame", 0, x, y, tint);
        gfx_rect(x + 4, y + 24, HUD_CARD_W - 8, 1, k_rarity_col[u->rarity]);
        gfx_text(x + HUD_CARD_TITLE_X, y + HUD_CARD_TITLE_Y + 2, u->name, sel ? C_WHITE : C_DIM, 1);
        if (!draw_ui(hud_upgrade_icon(p->offer[k]), 0, x + HUD_CARD_ICON_X, y + HUD_CARD_ICON_Y, tint))
            gfx_text(x + HUD_CARD_ICON_X + 13, y + HUD_CARD_ICON_Y + 12, "?", C_DIM, 1);
        static const char *const k_short[3] = { "COM", "RARE", "EPIC" };
        gfx_text(x + HUD_CARD_TITLE_X, y + HUD_CARD_ICON_Y + 4, k_short[u->rarity], k_rarity_col[u->rarity], 1);
        snprintf(s, sizeof(s), "%d/%d", p->stacks[p->offer[k]] + 1, u->max_stacks);
        gfx_text(x + HUD_CARD_ICON_X + HUD_CARD_ICON_W + 6, y + HUD_CARD_ICON_Y + 4, s, sel ? C_YELLOW : C_DARK, 1);
        wrapped_n(x + HUD_CARD_TEXT_X, y + HUD_CARD_TEXT_Y + 3, u->desc, HUD_CARD_TEXT_W / 6, sel ? C_WHITE : C_DIM,
                  HUD_CARD_TEXT_H / 10);
    }
    return 1;
}

static void offer_screen(const Game *g) {
    const Progress *p = &g->pf.p;
    char s[64];
    gfx_rect(0, 0, SCR_W, SCR_H, RGBA(0, 0, 10, 170));
    snprintf(s, sizeof(s), "LEVEL %d", p->level - p->pending);
    gfx_text_c(SCR_W / 2, 34, s, C_CYAN, 2);
    gfx_text_c(SCR_W / 2, 56, "CHOOSE AN UPGRADE", C_WHITE, 1);
    const float cw = 140, ch = 120, gap = 10, y = 76;
    float x0 = SCR_W / 2 - (cw * (float)p->offer_n + gap * (float)(p->offer_n - 1)) / 2;
    int art = offer_cards_art(g);   /* B20; the graybox cards below are the fallback */
    for (int k = 0; !art && k < p->offer_n; k++) {
        const UpgradeDef *u = &g_upgrades[p->offer[k]];
        float x = x0 + (float)k * (cw + gap);
        int sel = k == g->pf.sel;
        gfx_rect(x, y, cw, ch, C_PANEL);
        gfx_rect(x, y, cw, 4, k_rarity_col[u->rarity]);
        gfx_frame(x, y, cw, ch, sel ? 2 : 1, sel ? C_PINK : C_DARK);
        gfx_text(x + 6, y + 10, k_rarity_name[u->rarity], k_rarity_col[u->rarity], 1);
        wrapped(x + 6, y + 24, u->name, 21, C_WHITE);
        wrapped(x + 6, y + 50, u->desc, 21, C_DIM);
        snprintf(s, sizeof(s), "STACK %d/%d", p->stacks[p->offer[k]] + 1, u->max_stacks);
        gfx_text(x + 6, y + ch - 14, s, sel ? C_YELLOW : C_DARK, 1);
    }
    gfx_text_c(SCR_W / 2, 212, "<- ->  CHOOSE      X  TAKE", C_PINK, 1);
    if (p->pending > 0) {
        snprintf(s, sizeof(s), "%d MORE TO COME", p->pending);
        gfx_text_c(SCR_W / 2, 226, s, C_DIM, 1);
    }
}

/* ------------------------------------------------------------------ shop */

/* B20: the shop in shop_frame (A32): tabs and credits in the title bar, rows of two lines in the
 * list, the chosen item's icon in the detail well with its text below, hints in the footer */
static const char *item_desc(ItemRef it) {
    return it.type == ITEM_MEDKIT ? "+40 HP" : it.type == ITEM_RAMCHIP ? "+5 RAM" :
           it.type == ITEM_UPCHIP ? "ONE MORE UPGRADE OFFER" :
           it.type == ITEM_IMPLANT && it.id >= 0 && it.id < IMP_COUNT ? g_implants[it.id].desc :
           it.type == ITEM_WEAPON ? (it.id == PW_MELEE2 ? "2ND MELEE SLOT (DOWN SWITCHES)" : "REPLACES THE PISTOL") : "";
}

static void detail_icon(const char *name, float x, float y) {
    float o = name && strncmp(name, "icon_pickup_", 12) == 0 ? 24 : 16;   /* 16 or 32 px, centred in the well */
    draw_ui(name, 0, x + HUD_SHOP_ICON_X + o, y + HUD_SHOP_ICON_Y + o, C_WHITE);
}

static int shop_screen_art(const Game *g) {
    if (!draw_ui_has("shop_frame") || !draw_ui_has("font_main")) return 0;
    const ProgFlow *f = &g->pf;
    const Progress *p = &f->p;
    char s[96];
    const float x = hud_shop_x(), y = HUD_SHOP_Y;
    const float lx = x + HUD_SHOP_LIST_X, ly = y + HUD_SHOP_LIST_Y, lw = HUD_SHOP_LIST_W;
    const float dx = x + HUD_SHOP_DETAIL_X + 4, dy = y + HUD_SHOP_ICON_Y + HUD_SHOP_ICON_H + 8;
    gfx_rect(0, 0, SCR_W, SCR_H, RGBA(0, 0, 10, 140));
    draw_ui("shop_frame", 0, x, y, C_WHITE);
    static const char *const k_tab[PF_TAB_COUNT] = { "SHOP", "CYBERWARE" };
    float tx = x + HUD_SHOP_TITLE_X;
    for (int t = 0; t < PF_TAB_COUNT; t++) {
        float tw = (float)gfx_text_w(k_tab[t], 1) + 8;
        if (t == f->tab) gfx_rect(tx, y + HUD_SHOP_TITLE_Y, tw, HUD_SHOP_TITLE_H, col_a(C_YELLOW, 60));
        gfx_text(tx + 4, y + HUD_SHOP_TITLE_Y + 4, k_tab[t], t == f->tab ? C_WHITE : C_DIM, 1);
        tx += tw + 4;
    }
    snprintf(s, sizeof(s), "%d CR", p->credits);
    gfx_text(x + 190 - (float)gfx_text_w(s, 1), y + HUD_SHOP_TITLE_Y + 4, s, C_YELLOW, 1);

    if (f->tab == PF_TAB_SHOP) {
        for (int i = 0; i < SHOP_SLOTS; i++) {
            const ItemRef it = p->shop.item[i];
            float ry = ly + 2 + (float)(i * HUD_SHOP_ROW_H);
            int sel = i == f->sel, sold = p->shop.sold[i], none = it.type == ITEM_NONE;
            if (sel) gfx_rect(lx + 3, ry - 1, lw - 6, HUD_SHOP_ROW_H - 1, col_a(C_PINK, 60));
            uint32_t c = none || sold ? C_DARK : p->credits >= p->shop.price[i] ? C_WHITE : C_DIM;
            gfx_text(lx + 6, ry + 1, none ? "-" : pf_item_name(it), c, 1);
            const char *kind = it.type == ITEM_IMPLANT ? "IMPLANT" : it.type == ITEM_WEAPON ? "WEAPON" : "";
            gfx_text(lx + 6, ry + 10, kind, C_DARK, 1);
            if (sold) snprintf(s, sizeof(s), "SOLD");
            else if (none) s[0] = 0;
            else snprintf(s, sizeof(s), "%d CR", p->shop.price[i]);
            gfx_text(lx + lw - 6 - (float)gfx_text_w(s, 1), ry + 10, s, sold ? C_DARK : C_YELLOW, 1);
        }
        const ItemRef it = p->shop.item[f->sel];
        if (it.type != ITEM_NONE) detail_icon(hud_item_icon(it), x, y);
        wrapped_n(dx, dy, item_desc(it), (HUD_SHOP_DETAIL_W - 8) / 6, C_DIM, 9);
        snprintf(s, sizeof(s), "X BUY  [] REROLL %d CR  O LEAVE", progress_shop_reroll_cost(p));
    } else {
        for (int i = 0; i < IMP_COUNT; i++) {
            const ImplantDef *d = &g_implants[i];
            float ry = ly + 2 + (float)(i * HUD_SHOP_ROW_H);
            int owned = (p->implants_owned >> i) & 1, inst = p->installed[d->slot] == i;
            if (i == f->sel) gfx_rect(lx + 3, ry - 1, lw - 6, HUD_SHOP_ROW_H - 1, col_a(C_PINK, 60));
            gfx_text(lx + 6, ry + 1, d->name, inst ? C_CYAN : owned ? C_WHITE : C_DARK, 1);
            gfx_text(lx + 6, ry + 10, k_slot_name[d->slot], C_DARK, 1);
            const char *st = inst ? "INSTALLED" : owned ? "OWNED" : "-";
            gfx_text(lx + lw - 6 - (float)gfx_text_w(st, 1), ry + 10, st, inst ? C_CYAN : owned ? C_WHITE : C_DARK, 1);
        }
        int used = progress_capacity_used(p);
        float cy = ly + 2 + (float)(IMP_COUNT * HUD_SHOP_ROW_H) + 6;
        snprintf(s, sizeof(s), "CAPACITY %d/%d", used, PROG_CAPACITY);
        gfx_text(lx + 6, cy, s, used > PROG_CAPACITY - 3 ? C_YELLOW : C_WHITE, 1);
        gfx_rect(lx + 6, cy + 11, lw - 12, 4, RGBA(255, 255, 255, 40));
        gfx_rect(lx + 6, cy + 11, (lw - 12) * (float)used / (float)PROG_CAPACITY, 4, C_CYAN);
        detail_icon(hud_implant_icon(f->sel), x, y);
        snprintf(s, sizeof(s), "COST %d", g_implants[f->sel].cost);
        gfx_text(dx, dy, s, C_DIM, 1);
        wrapped_n(dx, dy + 12, g_implants[f->sel].desc, (HUD_SHOP_DETAIL_W - 8) / 6, C_DIM, 8);
        snprintf(s, sizeof(s), "X INSTALL / REMOVE   O LEAVE");
    }
    gfx_text_c(x + HUD_SHOP_FOOTER_X + HUD_SHOP_FOOTER_W / 2, y + HUD_SHOP_FOOTER_Y + 5, s, C_PINK, 1);
    if (f->msg) gfx_text_c(lx + lw / 2, ly + HUD_SHOP_LIST_H - 12, f->msg, C_YELLOW, 1);
    return 1;
}

static void shop_screen(const Game *g) {
    if (shop_screen_art(g)) return;
    const ProgFlow *f = &g->pf;
    const Progress *p = &f->p;
    char s[96];
    const float x = 30, y = 26, w = SCR_W - 60, h = SCR_H - 52;
    gfx_rect(0, 0, SCR_W, SCR_H, RGBA(0, 0, 10, 140));
    gfx_rect(x, y, w, h, C_PANEL);
    gfx_frame(x, y, w, h, 1, C_YELLOW);
    static const char *const k_tab[PF_TAB_COUNT] = { "SHOP", "CYBERWARE" };
    float tx = x + 8;
    for (int t = 0; t < PF_TAB_COUNT; t++) {
        float tw = (float)gfx_text_w(k_tab[t], 1) + 12;
        if (t == f->tab) gfx_rect(tx, y + 6, tw, 13, col_a(C_YELLOW, 70));
        gfx_frame(tx, y + 6, tw, 13, 1, t == f->tab ? C_YELLOW : C_DARK);
        gfx_text(tx + 6, y + 9, k_tab[t], t == f->tab ? C_WHITE : C_DIM, 1);
        tx += tw + 4;
    }
    gfx_text(tx + 4, y + 9, "L/R", C_DARK, 1);
    snprintf(s, sizeof(s), "%d CR", p->credits);
    gfx_text(x + w - 8 - (float)gfx_text_w(s, 1), y + 9, s, C_YELLOW, 1);

    float ry = y + 30;
    if (f->tab == PF_TAB_SHOP) {
        for (int i = 0; i < SHOP_SLOTS; i++, ry += 22) {
            const ItemRef it = p->shop.item[i];
            int sel = i == f->sel, sold = p->shop.sold[i], none = it.type == ITEM_NONE;
            if (sel) gfx_rect(x + 4, ry - 4, w - 8, 18, col_a(C_PINK, 60));
            uint32_t c = none || sold ? C_DARK : p->credits >= p->shop.price[i] ? C_WHITE : C_DIM;
            gfx_text(x + 10, ry, none ? "-" : pf_item_name(it), c, 1);
            const char *kind = it.type == ITEM_IMPLANT ? "IMPLANT" : it.type == ITEM_WEAPON ? "WEAPON" : "";
            gfx_text(x + 190, ry, kind, C_DARK, 1);
            if (sold) snprintf(s, sizeof(s), "SOLD");
            else if (none) s[0] = 0;
            else snprintf(s, sizeof(s), "%d CR", p->shop.price[i]);
            gfx_text(x + w - 12 - (float)gfx_text_w(s, 1), ry, s, sold ? C_DARK : C_YELLOW, 1);
        }
        const ItemRef it = p->shop.item[f->sel];
        const char *d = it.type == ITEM_MEDKIT ? "+40 HP" : it.type == ITEM_RAMCHIP ? "+5 RAM" :
                        it.type == ITEM_UPCHIP ? "ONE MORE UPGRADE OFFER" :
                        it.type == ITEM_IMPLANT && it.id >= 0 && it.id < IMP_COUNT ? g_implants[it.id].desc :
                        it.type == ITEM_WEAPON ? (it.id == PW_MELEE2 ? "2ND MELEE SLOT (DOWN SWITCHES)" : "REPLACES THE PISTOL") : "";
        wrapped(x + 10, ry + 6, d, 64, C_DIM);
        snprintf(s, sizeof(s), "X BUY   [] REROLL %d CR   O LEAVE", progress_shop_reroll_cost(p));
        gfx_text_c(SCR_W / 2, y + h - 14, s, C_PINK, 1);
    } else {
        for (int i = 0; i < IMP_COUNT; i++, ry += 16) {
            const ImplantDef *d = &g_implants[i];
            int owned = (p->implants_owned >> i) & 1, inst = p->installed[d->slot] == i;
            if (i == f->sel) gfx_rect(x + 4, ry - 3, w - 8, 14, col_a(C_PINK, 60));
            gfx_text(x + 10, ry, d->name, inst ? C_CYAN : owned ? C_WHITE : C_DARK, 1);
            gfx_text(x + 170, ry, k_slot_name[d->slot], C_DIM, 1);
            snprintf(s, sizeof(s), "%d", d->cost);
            gfx_text(x + 240, ry, s, C_DIM, 1);
            gfx_text(x + w - 12 - (float)gfx_text_w(inst ? "INSTALLED" : owned ? "OWNED" : "-", 1), ry,
                     inst ? "INSTALLED" : owned ? "OWNED" : "-", inst ? C_CYAN : owned ? C_WHITE : C_DARK, 1);
        }
        int used = progress_capacity_used(p);
        snprintf(s, sizeof(s), "CAPACITY %d/%d", used, PROG_CAPACITY);
        gfx_text(x + 10, ry + 2, s, used > PROG_CAPACITY - 3 ? C_YELLOW : C_WHITE, 1);
        gfx_rect(x + 110, ry + 3, 120, 5, RGBA(255, 255, 255, 40));
        gfx_rect(x + 110, ry + 3, 120.0f * (float)used / (float)PROG_CAPACITY, 5, C_CYAN);
        wrapped(x + 10, ry + 16, g_implants[f->sel].desc, 64, C_DIM);
        gfx_text_c(SCR_W / 2, y + h - 14, "X INSTALL / REMOVE   O LEAVE", C_PINK, 1);
    }
    if (f->msg) gfx_text_c(SCR_W / 2, y + h - 28, f->msg, C_YELLOW, 1);
}

/* ------------------------------------------------------------------ B21 vendors (R93-R95) */

/* the icon of a vendor row: the cards' and the shop's own icons, reused */
static const char *vendor_icon(VendorRow r) {
    static const int k_mod[WM_COUNT] = { UP_SHARP_EDGE, UP_POISE_BREAKER, UP_EXT_MAG, UP_FINISHER_RAM, -1 };
    static const int k_curse[CU_COUNT] = { UP_KILL_EXTEND, UP_EXTRA_DASH, UP_PARRY_HEAL };
    switch (r.kind) {
    case VR_IMPLANT:  return hud_implant_icon(r.id);
    case VR_HEAL:     return "icon_pickup_hp";
    case VR_CAPACITY: return "icon_pickup_item";
    case VR_WEAPON:   return hud_item_icon((ItemRef){ ITEM_WEAPON, r.id });
    case VR_MOD:      return r.id == WM_HOLLOW ? hud_implant_icon(IMP_WEAKSPOT_OPTIK) :
                             r.id >= 0 && r.id < WM_COUNT ? hud_upgrade_icon(k_mod[r.id]) : 0;
    case VR_CURSE:    return r.id >= 0 && r.id < CU_COUNT ? hud_upgrade_icon(k_curse[r.id]) : 0;
    case VR_BOX:      return "icon_pickup_item";
    case VR_SELL:     return hud_upgrade_icon(r.id);
    default:          return 0;
    }
}

static const char *const k_tier_name[IMP_TIER_MAX + 1] = { "MK I", "MK II", "MK III" };

/* the small line under a row's name (left) and its state or price (right, s) */
static void vendor_row_text(const Game *g, VendorRow r, char *sub, int nsub, char *s, int ns, uint32_t *sc) {
    const Progress *p = &g->pf.p;
    int price = pf_vendor_row_price(g, r), done = pf_vendor_row_done(g, r);
    sub[0] = 0;
    *sc = C_YELLOW;
    snprintf(s, (size_t)ns, "%d CR", price);
    switch (r.kind) {
    case VR_IMPLANT: {
        int owned = (p->implants_owned >> r.id) & 1;
        snprintf(sub, (size_t)nsub, "%s %s", k_slot_name[g_implants[r.id].slot], owned ? k_tier_name[p->imp_tier[r.id]] : "-");
        if (!owned) { snprintf(s, (size_t)ns, "NOT OWNED"); *sc = C_DARK; }
        else if (!price) { snprintf(s, (size_t)ns, done ? "IN / MAX" : "MAX"); *sc = C_CYAN; }
        else snprintf(s, (size_t)ns, "MK+ %d CR", price);
        break;
    }
    case VR_WEAPON:
        snprintf(sub, (size_t)nsub, "%s", r.id == PW_KATANA || r.id == PW_MELEE2 ? "MELEE" : "GUN");
        if (done) { snprintf(s, (size_t)ns, "IN HAND"); *sc = C_CYAN; }
        else if (!price) { snprintf(s, (size_t)ns, "EQUIP"); *sc = C_WHITE; }
        break;
    case VR_SELL:
        snprintf(sub, (size_t)nsub, "%s  x%d", k_rarity_name[g_upgrades[r.id].rarity], p->stacks[r.id]);
        snprintf(s, (size_t)ns, "+%d CR", price);
        *sc = C_GREEN;
        break;
    case VR_HEAL:
        snprintf(sub, (size_t)nsub, "HP %d/%d", g->cb.a[g->player].hp, g->cb.a[g->player].hp_max);
        if (!price) { snprintf(s, (size_t)ns, "HP FULL"); *sc = C_DARK; }
        break;
    case VR_CAPACITY:
        snprintf(sub, (size_t)nsub, "%d/%d", progress_capacity_used(p), progress_capacity(p));
        if (done) { snprintf(s, (size_t)ns, "DONE"); *sc = C_CYAN; }
        break;
    case VR_MOD: case VR_CURSE: case VR_BOX:
        snprintf(sub, (size_t)nsub, "%s", r.kind == VR_MOD ? "MOD" : r.kind == VR_CURSE ? "RISKY" : "MYSTERY");
        if (done) { snprintf(s, (size_t)ns, r.kind == VR_BOX ? "OPENED" : "OWNED"); *sc = C_CYAN; }
        break;
    default: break;
    }
}

static const char *vendor_footer(int v, int tab) {
    if (v == ROOM_CLINIC) return tab ? "X BUY   O LEAVE" : "X IN/OUT  [] MK UP  O LEAVE";
    if (v == ROOM_WEAPONS) return tab ? "X BUY   O LEAVE" : "X BUY / EQUIP   O LEAVE";
    return tab ? "X SELL   O LEAVE" : "X BUY   O LEAVE";
}

/* shop_frame geometry for both looks: the art frame, or panels where the art is missing */
static void vendor_screen(const Game *g) {
    const ProgFlow *f = &g->pf;
    const Progress *p = &f->p;
    int art = draw_ui_has("shop_frame") && draw_ui_has("font_main");
    char s[64], sub[40];
    const float x = hud_shop_x(), y = HUD_SHOP_Y;
    const float lx = x + HUD_SHOP_LIST_X, ly = y + HUD_SHOP_LIST_Y, lw = HUD_SHOP_LIST_W;
    const float dx = x + HUD_SHOP_DETAIL_X + 4, dy = y + HUD_SHOP_ICON_Y + HUD_SHOP_ICON_H + 8;
    gfx_rect(0, 0, SCR_W, SCR_H, RGBA(0, 0, 10, 140));
    if (art) {
        draw_ui("shop_frame", 0, x, y, C_WHITE);
    } else {
        gfx_rect(x, y, HUD_SHOP_SIZE, HUD_SHOP_SIZE - 8, C_PANEL);
        gfx_frame(x, y, HUD_SHOP_SIZE, HUD_SHOP_SIZE - 8, 1, C_YELLOW);
        gfx_frame(lx, ly, lw, HUD_SHOP_LIST_H, 1, C_DARK);
        gfx_frame(x + HUD_SHOP_ICON_X, y + HUD_SHOP_ICON_Y, HUD_SHOP_ICON_W, HUD_SHOP_ICON_H, 1, C_DARK);
    }
    float tx = x + HUD_SHOP_TITLE_X;
    for (int t = 0; t < PF_VENDOR_TABS; t++) {
        const char *name = pf_vendor_tab_name(f->vendor, t);
        float tw = (float)gfx_text_w(name, 1) + 8;
        if (t == f->tab) gfx_rect(tx, y + HUD_SHOP_TITLE_Y, tw, HUD_SHOP_TITLE_H, col_a(C_YELLOW, 60));
        gfx_text(tx + 4, y + HUD_SHOP_TITLE_Y + 4, name, t == f->tab ? C_WHITE : C_DIM, 1);
        tx += tw + 4;
    }
    snprintf(s, sizeof(s), "%d CR", p->credits);
    gfx_text(x + 190 - (float)gfx_text_w(s, 1), y + HUD_SHOP_TITLE_Y + 4, s, C_YELLOW, 1);

    VendorRow rows[UP_COUNT + IMP_COUNT];
    int n = pf_vendor_rows(g, f->vendor, f->tab, rows, UP_COUNT + IMP_COUNT);
    if (n == 0) gfx_text(lx + 6, ly + 4, "NOTHING TO SELL", C_DARK, 1);
    for (int i = f->top; i < n && i < f->top + PF_VENDOR_VISIBLE; i++) {
        float ry = ly + 2 + (float)((i - f->top) * HUD_SHOP_ROW_H);
        int price = pf_vendor_row_price(g, rows[i]), done = pf_vendor_row_done(g, rows[i]);
        uint32_t sc;
        if (i == f->sel) gfx_rect(lx + 3, ry - 1, lw - 6, HUD_SHOP_ROW_H - 1, col_a(C_PINK, 60));
        uint32_t c = done ? C_CYAN : rows[i].kind == VR_SELL || price == 0 || p->credits >= price ? C_WHITE : C_DIM;
        gfx_text(lx + 6, ry + 1, pf_vendor_row_name(rows[i]), c, 1);
        vendor_row_text(g, rows[i], sub, sizeof(sub), s, sizeof(s), &sc);
        gfx_text(lx + 6, ry + 10, sub, C_DARK, 1);
        gfx_text(lx + lw - 6 - (float)gfx_text_w(s, 1), ry + 10, s, sc, 1);
    }
    if (f->top > 0) gfx_text(lx + lw - 10, ly - 8, "^", C_PINK, 1);
    if (f->top + PF_VENDOR_VISIBLE < n) gfx_text(lx + lw - 10, ly + 2 + PF_VENDOR_VISIBLE * HUD_SHOP_ROW_H, "v", C_PINK, 1);
    if (n > 0) {
        VendorRow r = rows[f->sel < n ? f->sel : n - 1];
        const char *icon = vendor_icon(r);
        if (icon) detail_icon(icon, x, y);
        gfx_text(dx, dy, pf_vendor_title(f->vendor), C_PINK, 1);
        wrapped_n(dx, dy + 12, pf_vendor_row_desc(r), (HUD_SHOP_DETAIL_W - 8) / 6, C_DIM, 8);
    }
    const char *foot = vendor_footer(f->vendor, f->tab);
    gfx_text_c(x + HUD_SHOP_FOOTER_X + HUD_SHOP_FOOTER_W / 2, y + HUD_SHOP_FOOTER_Y + 5, foot, C_PINK, 1);
    if (f->msg) gfx_text_c(lx + lw / 2, ly + HUD_SHOP_LIST_H - 12, f->msg, C_YELLOW, 1);
}

void ui_progress_screens(const Game *g) {
    if (g->pf.screen == PF_SHOP) shop_screen(g);
    if (g->pf.screen == PF_VENDOR) vendor_screen(g);
}

void ui_progress_hud(const Game *g) {
    if (g->mode != GAME_MODE_RUN) return;
    floats(g);
    if (pf_near_merchant(g) && g->pf.screen == PF_NONE) {
        float sx, sy;
        gfx_project(PF_MERCHANT_X, PF_MERCHANT_Y, 40, &sx, &sy);
        char s[32];
        snprintf(s, sizeof(s), "X: %s", pf_vendor_title(g->run.map.room[g->run.room].type));   /* B21 */
        gfx_text_c(sx, sy + 10, s, C_WHITE, 1);
    }
    strip(g);
    if (g->pf.screen == PF_NONE && g->pf.msg) gfx_text_c(SCR_W / 2, SCR_H - 46, g->pf.msg, C_YELLOW, 1);
    if (g->pf.screen == PF_OFFER) offer_screen(g);
    if (g->pf.screen == PF_SHOP) shop_screen(g);
    if (g->pf.screen == PF_VENDOR) vendor_screen(g);
}
