/* B15: code-drawn graybox UI of the run progression. Only reads the Game state. */
#include <stdio.h>
#include <string.h>
#include "gfx.h"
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

/* word wrap into lines of at most `cols` characters */
static void wrapped(float x, float y, const char *s, int cols, uint32_t c) {
    char line[48];
    while (*s) {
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

static void offer_screen(const Game *g) {
    const Progress *p = &g->pf.p;
    char s[64];
    gfx_rect(0, 0, SCR_W, SCR_H, RGBA(0, 0, 10, 170));
    snprintf(s, sizeof(s), "LEVEL %d", p->level - p->pending);
    gfx_text_c(SCR_W / 2, 34, s, C_CYAN, 2);
    gfx_text_c(SCR_W / 2, 56, "CHOOSE AN UPGRADE", C_WHITE, 1);
    const float cw = 140, ch = 120, gap = 10, y = 76;
    float x0 = SCR_W / 2 - (cw * (float)p->offer_n + gap * (float)(p->offer_n - 1)) / 2;
    for (int k = 0; k < p->offer_n; k++) {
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

static void shop_screen(const Game *g) {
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

void ui_progress_hud(const Game *g) {
    if (g->mode != GAME_MODE_RUN) return;
    floats(g);
    if (pf_near_merchant(g) && g->pf.screen == PF_NONE) {
        float sx, sy;
        gfx_project(PF_MERCHANT_X, PF_MERCHANT_Y, 40, &sx, &sy);
        gfx_text_c(sx, sy + 10, "X: SHOP", C_WHITE, 1);
    }
    strip(g);
    if (g->pf.screen == PF_NONE && g->pf.msg) gfx_text_c(SCR_W / 2, SCR_H - 46, g->pf.msg, C_YELLOW, 1);
    if (g->pf.screen == PF_OFFER) offer_screen(g);
    if (g->pf.screen == PF_SHOP) shop_screen(g);
}
