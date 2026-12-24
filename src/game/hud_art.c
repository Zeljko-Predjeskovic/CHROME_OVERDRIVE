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
    int cost = g_hacks[game_hack_choice(g, g->in.hack_sel)].ram, rmax = p->ram_max > 0 ? p->ram_max : 10;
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
    int h = p->hack != HACK_NONE ? (int)p->hack : game_hack_choice(g, g->in.hack_sel);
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

/* ------------------------------------------------------------------ B20: bottom right and minimap */

/* level, XP and credits in hud_frame_bottom_right (A31); the strip of ui_progress.c stays the
 * fallback when the frame is missing */
int hud_art_level_panel(const Game *g) {
    if (!draw_ui_has("hud_frame_bottom_right") || !draw_ui_has("font_main")) return 0;
    const Progress *p = &g->pf.p;
    const float x = SCR_W - HUD_BR_W - 4, y = SCR_H - HUD_BR_H - 4;
    char s[32];
    draw_ui("hud_frame_bottom_right", 0, x, y, C_WHITE);
    snprintf(s, sizeof(s), "LV %d", p->level);
    gfx_text(x + HUD_BR_LV_TEXT_X, y + HUD_BR_LV_TEXT_Y, s, C_WHITE, 1);
    int need = progress_xp_to_next(p->level);
    float frac = need > 0 ? (float)(p->xp - progress_level_threshold(p->level)) / (float)need : 1.0f;
    frac = frac < 0 ? 0 : frac > 1 ? 1 : frac;
    gfx_rect(x + HUD_BR_XP_BAR_X, y + HUD_BR_XP_BAR_Y, (float)HUD_BR_XP_BAR_W * frac, HUD_BR_XP_BAR_H, C_OD);
    gfx_rect(x + HUD_BR_XP_BAR_X, y + HUD_BR_XP_BAR_Y, (float)HUD_BR_XP_BAR_W * frac, 1, RGBA(170, 245, 255, 255));
    if (p->pending > 0 && (g->frame / 15) % 2) gfx_text(x + HUD_BR_XP_BAR_X + HUD_BR_XP_BAR_W + 6, y + HUD_BR_LV_TEXT_Y, "UP", C_YELLOW, 1);
    snprintf(s, sizeof(s), "%d CR", p->credits);
    gfx_text(x + HUD_BR_CR_TEXT_X, y + HUD_BR_CR_TEXT_Y, s, C_YELLOW, 1);
    int owned = 0, inst = 0;
    for (int i = 0; i < IMP_COUNT; i++) owned += (p->implants_owned >> i) & 1;
    for (int k = 0; k < SLOT_COUNT; k++) inst += p->installed[k] != IMP_NONE;
    snprintf(s, sizeof(s), "CW %d/%d", inst, owned);
    gfx_text(x + HUD_BR_CW_TEXT_X, y + HUD_BR_CW_TEXT_Y, s, owned > inst ? RGBA(255, 60, 200, 255) : C_DIM, 1);
    return 1;
}

/* a panel in the look of the HUD frames: night outline, blue rims, dark fill, cut corners */
static void hud_panel(float x, float y, float w, float h) {
    static const uint32_t k[4] = { RGBA(8, 9, 26, 235), RGBA(60, 140, 240, 255), RGBA(16, 48, 94, 255), RGBA(18, 21, 40, 225) };
    for (int i = 0; i < 4; i++) {
        float f = (float)i, c = 2;
        gfx_rect(x + f + c, y + f, w - 2 * f - 2 * c, h - 2 * f, k[i]);
        gfx_rect(x + f, y + f + c, c, h - 2 * f - 2 * c, k[i]);
        gfx_rect(x + w - f - c, y + f + c, c, h - 2 * f - 2 * c, k[i]);
    }
}

/* the run graph with the minimap_icons art (start, fight, shop, elite, exit; A31) */
int hud_art_minimap(const Game *g) {
    if (!draw_ui_has("minimap_icons")) return 0;
    const RunMap *m = &g->run.map;
    float px, py, pw, ph;
    hud_minimap_panel(m, &px, &py, &pw, &ph);
    hud_panel(px, py, pw, ph);
    for (int i = 0; i < m->nrooms; i++)
        for (int d = 0; d < m->room[i].ndoors; d++) {
            int t = m->room[i].door[d].to;
            if (m->room[t].layer <= m->room[i].layer) continue;
            float ax, ay, bx, by;
            hud_minimap_node(m, i, &ax, &ay);
            hud_minimap_node(m, t, &bx, &by);
            gfx_line(ax, ay, bx, by, 1, g->run.visited[i] && g->run.visited[t] ? C_RIM : RGBA(42, 45, 72, 255));
        }
    for (int i = 0; i < m->nrooms; i++) {
        float x, y;
        hud_minimap_node(m, i, &x, &y);
        int here = i == g->run.room;
        uint32_t c = here ? C_WHITE : g->run.cleared[i] ? RGBA(150, 225, 255, 255)
                   : g->run.visited[i] ? RGBA(205, 205, 220, 255) : RGBA(110, 110, 140, 255);
        int type = m->room[i].type;
        if (here) gfx_frame(x - 6, y - 6, 12, 12, 1, (g->frame / 20) % 2 ? C_WHITE : C_RIM);
        draw_ui("minimap_icons", hud_minimap_icon(type), x - 4, y - 4, c);   /* B21 merge: vendors */
        char vl[2] = { hud_minimap_letter(type), 0 };
        if (vl[0]) gfx_text(x + 3, y - 2, vl, C_WHITE, 1);
        if (here) draw_ui("minimap_icons", 5, x + 3, y - 9, C_WHITE);   /* the player marker */
    }
    return 1;
}

/* B21: the boss bar, top centre, in the look of the HUD frames (hud_panel, troughs, the pak font):
 * name left, phase pips right, HP in a trough with a white tick where each phase ends. While the
 * boss roars the bar blinks white; phase 3 is pink. */
int hud_art_boss_bar(const Game *g) {
    BossHud h;
    if (!boss_hud(g, &h)) return 1;               /* nothing to draw is not missing art */
    if (!draw_ui_has("font_main")) return 0;
    const float w = 196, x = SCR_W / 2 - w / 2 - 6, y = 3, bx = x + 8, by = y + 15, bw = w - 4;
    char s[24];
    hud_panel(x, y, w + 12, 25);
    gfx_text(bx, y + 5, h.name, RGBA(255, 60, 200, 255), 1);
    for (int k = 0; k < h.nphases; k++)            /* phase pips: done, now, to come (B24: the Enforcer has none) */
        gfx_rect(bx + bw - 30 + (float)k * 11, y + 6, 8, 4,
                 k < h.phase ? C_DIM : k == h.phase ? C_WHITE : alpha(C_WHITE, 50));
    if (h.nphases > 1) {
        snprintf(s, sizeof(s), "P%d", h.phase + 1);
        gfx_text(bx + bw - 48, y + 4, s, C_WHITE, 1);
    }
    trough(bx, by, bw, 5);
    uint32_t c = h.roar && (g->frame / 4) % 2 ? C_WHITE : h.phase == 2 ? RGBA(255, 60, 200, 255) : C_HP;
    gfx_rect(bx, by, bw * h.hp, 5, c);
    gfx_rect(bx, by, bw * h.hp, 1, alpha(C_WHITE, 120));
    for (int k = 0; k < h.nticks; k++) gfx_rect(bx + bw * h.tick[k], by - 2, 1, 9, C_WHITE);
    return 1;
}
