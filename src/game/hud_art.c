/* HUD from the ui art of chrome.pak (B19, docs/ASSETS.md 5.7): the top-left frame with portrait,
 * HP, RAM and Overdrive; the hack slot; status icons; the weapon slots bottom left. Bars and
 * numbers are drawn by code into the frame's troughs (HUD_LAYOUT of tools/art/ui.py). Without
 * the art draw_hud_art returns 0 and draw.c keeps the old HUD. */
#include <stdio.h>
#include "gfx.h"
#include "input.h"
#include "combat/weapons.h"
#include "game/draw_sprites.h"
#include "game/hud_art.h"
#include "game/hud_names.h"

#define C_HP     RGBA(255, 70, 110, 255)
#define C_RAM    RGBA(80, 140, 255, 255)
#define C_OD     RGBA(40, 230, 255, 255)
#define C_WHITE  RGBA(255, 255, 255, 255)
#define C_YELLOW RGBA(255, 220, 60, 255)
#define C_RED    RGBA(255, 50, 60, 255)
#define C_DIM    RGBA(120, 124, 150, 255)
#define C_TROUGH RGBA(8, 9, 26, 255)
#define C_RIM    RGBA(98, 103, 138, 255)

#define HX 4.0f                    /* the frame's top-left on screen */
#define FY 4.0f
#define OD_X (HX + 52)             /* the Overdrive trough under the frame (code-drawn, same look) */
#define OD_Y (FY + 46)
#define OD_W 60.0f
#define OD_H 4.0f
#define HACK_Y 62.0f
#define WPN_Y (SCR_H - 46.0f)

static uint32_t alpha(uint32_t c, int a) { return (c & 0x00FFFFFFu) | ((uint32_t)(a < 0 ? 0 : a > 255 ? 255 : a) << 24); }

static void trough(float x, float y, float w, float h) {
    gfx_rect(x - 1, y - 1, w + 2, h + 2, C_RIM);
    gfx_rect(x, y, w, h, C_TROUGH);
}

static void top_left(const Game *g, const Actor *p) {
    char s[32];
    draw_ui("hud_frame_top_left", 0, HX, FY, C_WHITE);
    draw_ui_crop("portrait_player", 0, 13, 17, HUD_PORTRAIT_W, HUD_PORTRAIT_H, HX + HUD_PORTRAIT_X, FY + HUD_PORTRAIT_Y,
                 g->red_edge > 0 && (g->red_edge / 3) % 2 ? RGBA(255, 140, 140, 255) : C_WHITE);

    /* HP: label and number on the line above the trough */
    float hp = p->hp_max > 0 ? (float)p->hp / (float)p->hp_max : 0;
    gfx_text(HX + HUD_HP_X, FY + 4, "HP", C_HP, 1);
    snprintf(s, sizeof(s), "%d", p->hp);
    gfx_text(HX + HUD_HP_X + HUD_HP_W - (float)gfx_text_w(s, 1), FY + 4, s, C_HP, 1);
    gfx_rect(HX + HUD_HP_X, FY + HUD_HP_Y, (float)HUD_HP_W * (hp < 0 ? 0 : hp), HUD_HP_H, C_HP);
    gfx_rect(HX + HUD_HP_X, FY + HUD_HP_Y, (float)HUD_HP_W * (hp < 0 ? 0 : hp), 1, RGBA(255, 160, 190, 255));

    /* RAM: one pip per RAM; the pips the chosen hack would spend are lighter; the next one fills */
    int cost = g_hacks[input_hack(&g->in)].ram, rmax = p->ram_max > 0 ? p->ram_max : 10;
    gfx_text(HX + HUD_RAM_X, FY + 22, "RAM", C_RAM, 1);
    for (int k = 0; k < rmax; k++) {
        int x, w;
        hud_ram_pip(k, rmax, &x, &w);
        uint32_t c = k < p->ram ? (k >= p->ram - cost ? RGBA(170, 205, 255, 255) : C_RAM) : alpha(C_RAM, 45);
        gfx_rect(HX + HUD_RAM_X + (float)x, FY + HUD_RAM_Y, (float)w, HUD_RAM_H, c);
        if (k == p->ram && p->ram < rmax)
            gfx_rect(HX + HUD_RAM_X + (float)x, FY + HUD_RAM_Y, (float)w * (float)p->ram_regen / (120.0f * FX_ONE), HUD_RAM_H,
                     alpha(C_RAM, 150));
    }

    /* Overdrive under the frame, with the 30 % mark; L+R blinks when it can be started */
    float od = (float)p->od / (100.0f * FX_ONE);
    trough(OD_X, OD_Y, OD_W, OD_H);
    gfx_rect(OD_X, OD_Y, OD_W * od, OD_H, p->od_active ? C_WHITE : C_OD);
    gfx_rect(OD_X + OD_W * 0.3f, OD_Y - 1, 1, OD_H + 2, RGBA(255, 255, 255, 170));
    gfx_text(OD_X + OD_W + 4, OD_Y - 2, "OD", C_OD, 1);
    if (od >= 0.3f && !p->od_active && (g->frame / 20) % 2) gfx_text(OD_X + OD_W + 20, OD_Y - 2, "L+R", C_OD, 1);
    for (int k = 0; k < combat_dash_max(p); k++)
        gfx_rect(OD_X + (float)k * 10, OD_Y + 7, 8, 3, k < p->dash_charges ? C_WHITE : RGBA(255, 255, 255, 50));
}

static void hack_slot(const Game *g, const Actor *p) {
    char s[40];
    int h = p->hack != HACK_NONE ? (int)p->hack : input_hack(&g->in);
    int ready = p->ram >= g_hacks[h].ram && p->lock >= 0;
    if (!draw_ui(hud_icon_hack((HackId)h), 0, HX, HACK_Y, ready || p->hack != HACK_NONE ? C_WHITE : C_DIM))
        draw_ui("hud_frame_slot", 0, HX, HACK_Y, C_WHITE);
    snprintf(s, sizeof(s), "%s", g_hacks[h].name);
    gfx_text(HX + 36, HACK_Y + 4, s, ready ? C_RAM : alpha(C_RAM, 140), 1);
    if (p->hack != HACK_NONE) {
        trough(HX + 36, HACK_Y + 16, 70, 4);
        gfx_rect(HX + 36, HACK_Y + 16, 70.0f * (float)hack_progress_pct(p) / 100.0f, 4, C_RAM);
        gfx_text(HX + 110, HACK_Y + 14, "UPL", C_RAM, 1);
    } else {
        snprintf(s, sizeof(s), "^ %d RAM", g_hacks[h].ram);
        gfx_text(HX + 36, HACK_Y + 15, s, p->ram >= g_hacks[h].ram ? C_DIM : alpha(C_DIM, 120), 1);
    }
}

static void statuses(const Actor *p) {
    char s[16];
    float x = HX + 2, y = HACK_Y + 36;
    for (int k = 0; k < CB_MAX_STATUS; k++) {
        const StatusDef *d = status_def((StatusId)p->st[k].id);
        if (!d) continue;
        if (!draw_ui(hud_icon_status((StatusId)d->id), 0, x, y, C_WHITE)) gfx_text(x, y + 4, d->name, C_RED, 1);
        if (p->st[k].stacks > 1) snprintf(s, sizeof(s), "X%d", p->st[k].stacks);
        else snprintf(s, sizeof(s), "%d", combat_status_left(p, (StatusId)d->id) / 60 + 1);
        gfx_text(x + 17, y + 4, s, C_WHITE, 1);
        x += 17 + (float)gfx_text_w(s, 1) + 6;
    }
}

static void weapons(const Game *g, const Actor *p) {
    char s[24];
    const Moveset *m0 = p->melee[p->melee_slot], *m1 = p->melee[1 - p->melee_slot];
    int blink = p->act == ACT_SWITCH && (g->frame / 3) % 2;
    if (!draw_ui(hud_icon_melee(m0), 0, HX, WPN_Y, blink ? alpha(C_WHITE, 110) : C_WHITE))
        draw_ui("hud_frame_slot", 0, HX, WPN_Y, C_WHITE);
    if (!m1 || !draw_ui(hud_icon_melee(m1), 0, HX + 36, WPN_Y, alpha(C_DIM, 200)))
        draw_ui("hud_frame_slot", 0, HX + 36, WPN_Y, alpha(C_WHITE, 120));
    if (!p->gun) return;
    int blocked = combat_status_left(p, ST_WEAPON_BLOCKED) > 0;
    if (!draw_ui(hud_icon_gun(p->gun), 0, HX + 76, WPN_Y, blocked ? C_RED : C_WHITE))
        draw_ui("hud_frame_slot", 0, HX + 76, WPN_Y, C_WHITE);
    snprintf(s, sizeof(s), "%s", weapon_gun_name(p->gun));
    gfx_text(HX + 112, WPN_Y + 4, s, blocked ? C_RED : C_YELLOW, 1);
    if (blocked) {
        gfx_text(HX + 112, WPN_Y + 16, "BLOCKED", C_RED, 1);
    } else if (p->reload > 0) {
        float done = 1.0f - (float)p->reload / (float)(p->gun->reload * FX_ONE);
        trough(HX + 112, WPN_Y + 18, 50, 4);
        gfx_rect(HX + 112, WPN_Y + 18, 50 * done, 4, C_YELLOW);
        gfx_text(HX + 166, WPN_Y + 16, "RLD", C_YELLOW, 1);
    } else {
        for (int k = 0; k < combat_mag(p); k++)
            gfx_rect(HX + 112 + (float)k * 6, WPN_Y + 18, 4, 6, k < p->ammo ? C_YELLOW : alpha(C_YELLOW, 45));
    }
}

int draw_hud_art(const Game *g) {
    if (!draw_ui_has("hud_frame_top_left") || !draw_ui_has("font_main")) return 0;
    const Actor *p = &g->cb.a[g->player];
    top_left(g, p);
    if (!g->in.hack_menu) hack_slot(g, p);
    statuses(p);
    weapons(g, p);
    return 1;
}
