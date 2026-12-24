/* The hideout (B21): one room in the iso style of the run rooms, props from chrome.pak with a
 * graybox fallback, the stations, the DATA counter and the hub screens. Only reads the Game. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "gfx.h"
#include "version.h"
#include "game/draw_hub.h"
#include "game/draw_sprites.h"

#define ZOOM        1.45f      /* as draw.c */
#define PITCH_DEG   30.0f
#define WALL_T      8.0f
#define WALL_FAR    16.0f
#define WALL_NEAR   5.0f
#define OUT         340.0f
#define C_BG        RGBA(8, 9, 20, 255)
#define C_FLOOR     RGBA(30, 26, 44, 255)
#define C_RUG       RGBA(70, 24, 66, 255)
#define C_WALL      RGBA(58, 60, 92, 255)
#define C_OUTSIDE   RGBA(10, 11, 22, 255)
#define C_PINK      RGBA(255, 60, 200, 255)
#define C_CYAN      RGBA(40, 230, 255, 255)
#define C_WHITE     RGBA(255, 255, 255, 255)
#define C_YELLOW    RGBA(255, 220, 60, 255)
#define C_DIM       RGBA(150, 150, 180, 255)
#define C_RED       RGBA(255, 70, 80, 255)
#define C_PANEL     RGBA(8, 9, 26, 225)

/* ------------------------------------------------------------------ the room */

static void prop_or_box(const char *name, int npc, int anim, float x, float y, float w, float d, float tall, uint32_t c, uint32_t tick) {
    if (!draw_sprites_prop(name, npc, anim, x, y, 0, tick)) gfx3d_box(x, y, 0, w, d, tall, c);
}

static void draw_room(const Game *g) {
    const float hw = (float)HUB_HW, hh = (float)HUB_HH;
    uint32_t t = g->frame;
    if (!draw_sprites_floor()) gfx3d_quad_flat(-hw, -hh, 0, 2 * hw, 2 * hh, C_FLOOR);
    gfx3d_quad_flat(-OUT, -OUT, 0.4f, 2 * OUT, OUT - hh - WALL_T, C_OUTSIDE);
    gfx3d_quad_flat(-OUT, hh + WALL_T, 0.4f, 2 * OUT, OUT - hh - WALL_T, C_OUTSIDE);
    gfx3d_quad_flat(-OUT, -hh - WALL_T, 0.4f, OUT - hw - WALL_T, 2 * (hh + WALL_T), C_OUTSIDE);
    gfx3d_quad_flat(hw + WALL_T, -hh - WALL_T, 0.4f, OUT - hw - WALL_T, 2 * (hh + WALL_T), C_OUTSIDE);
    gfx3d_quad_flat(-40, 10, 0.5f, 80, 50, C_RUG);                       /* a rug in the middle */
    gfx3d_line(-40, 10, 40, 10, 0.6f, 1, C_PINK);
    gfx3d_line(-40, 60, 40, 60, 0.6f, 1, C_PINK);
    /* walls: high at the back (-x, -y), low at the front */
    gfx3d_box(0, -hh - WALL_T / 2, 0, 2 * hw + 2 * WALL_T, WALL_T, WALL_FAR, C_WALL);
    gfx3d_box(0, hh + WALL_T / 2, 0, 2 * hw + 2 * WALL_T, WALL_T, WALL_NEAR, C_WALL);
    gfx3d_box(-hw - WALL_T / 2, 0, 0, WALL_T, 2 * hh, WALL_FAR, C_WALL);
    gfx3d_box(hw + WALL_T / 2, 0, 0, WALL_T, 2 * hh, WALL_NEAR, C_WALL);
    gfx3d_line(-hw - WALL_T, -hh - WALL_T + 1, hw + WALL_T, -hh - WALL_T + 1, WALL_FAR + 0.3f, 2, C_PINK);
    gfx3d_line(-hw - WALL_T + 1, -hh - WALL_T, -hw - WALL_T + 1, hh + WALL_T, WALL_FAR + 0.3f, 2, C_CYAN);
    /* signs and lanterns on top of the far wall */
    draw_sprites_prop("neon_sign_c", 0, 0, -20, -hh - WALL_T - 1, WALL_FAR, t);
    draw_sprites_prop("neon_sign_e", 0, 0, 80, -hh - WALL_T - 1, WALL_FAR, t);
    draw_sprites_prop("prop_lantern", 0, 1, -100, -hh - WALL_T - 1, WALL_FAR + 6, t);
    draw_sprites_prop("prop_lantern", 0, 1, -82, -hh - WALL_T - 1, WALL_FAR + 6, t);

    /* the stations (blocks of g_hub_stations) */
    const HubStation *ms = &g_hub_stations[HUB_ST_MISSION], *fx = &g_hub_stations[HUB_ST_FIXER], *rc = &g_hub_stations[HUB_ST_RECORDS];
    prop_or_box("prop_terminal", 0, 1, ms->x - 6, ms->y, 12, 10, 30, RGBA(70, 90, 140, 255), t);
    prop_or_box("prop_terminal", 0, 1, ms->x + 7, ms->y, 12, 10, 30, RGBA(70, 90, 140, 255), t + 24);
    prop_or_box("prop_desk", 0, 0, fx->x, fx->y + 2, fx->bw, fx->bd - 4, 10, RGBA(90, 70, 40, 255), t);
    prop_or_box("npc_fixer", 1, 0, fx->x + 6, fx->y - 10, 12, 12, 26, C_YELLOW, t);
    prop_or_box("prop_hub_records", 0, 1, rc->x, rc->y, rc->bw, rc->bd, 34, RGBA(40, 60, 90, 255), t);
    /* furniture: no stations, walked around freely (low, behind the play area) */
    prop_or_box("prop_hub_couch", 0, 0, -88, 58, 40, 14, 8, RGBA(120, 40, 90, 255), t);
    prop_or_box("prop_locker", 0, 0, -108, -60, 12, 10, 30, RGBA(70, 72, 108, 255), t);
    prop_or_box("prop_server_rack", 0, 1, 104, -66, 12, 10, 34, RGBA(40, 44, 70, 255), t);
    prop_or_box("prop_vending", 0, 0, 86, -68, 12, 10, 30, RGBA(60, 120, 140, 255), t);
    prop_or_box("prop_crate_a", 0, 0, 104, 60, 14, 14, 12, RGBA(90, 80, 60, 255), t);
    {   /* B23 (H25): the door out to the street, on the front wall */
        const HubStation *sd = &g_hub_stations[HUB_ST_STREET];
        prop_or_box("prop_door_city", 0, 0, sd->x, sd->y + 4, sd->bw, sd->bd, 4, RGBA(255, 60, 170, 255), t);
    }
}

static void draw_player(const Game *g) {
    const Actor *p = &g->cb.a[g->player];
    if (!draw_sprites_actor(g, g->player)) {
        gfx3d_disc(p->x, p->y, 0.7f, 8, RGBA(0, 0, 0, 120));
        gfx3d_box(p->x, p->y, 0, 10, 10, 26, C_CYAN);
    }
}

/* ------------------------------------------------------------------ HUD and screens */

static void shadow_text_c(float y, const char *s, uint32_t c, int scale) {
    gfx_text_c(SCR_W / 2 + 1, y + 1, s, RGBA(8, 9, 26, 255), scale);
    gfx_text_c(SCR_W / 2, y, s, c, scale);
}

static void panel(float x, float y, float w, float h, const char *title) {
    gfx_rect(x, y, w, h, C_PANEL);
    gfx_frame(x, y, w, h, 1, C_PINK);
    gfx_rect(x, y, w, 2, C_CYAN);
    gfx_text_c(x + w / 2, y + 8, title, C_CYAN, 2);
}

static void hud(const Game *g) {
    const MetaState *m = &g->run.meta;
    char s[64];
    gfx_text(8, 8, "THE HIDEOUT", C_PINK, 1);
    snprintf(s, sizeof(s), "DATA %u", (unsigned)m->data);
    gfx_rect(SCR_W - 16 - (float)gfx_text_w(s, 2), 4, (float)gfx_text_w(s, 2) + 12, 20, RGBA(8, 9, 26, 170));
    gfx_text(SCR_W - 10 - (float)gfx_text_w(s, 2), 7, s, C_YELLOW, 2);
    const HubState *h = &g->hub;
    if (h->screen == HUB_SCR_NONE) {
        for (int k = 0; k < HUB_STATIONS; k++) {   /* station names over the props */
            const HubStation *st = &g_hub_stations[k];
            float sx, sy;
            gfx_project(st->x, st->y, 44, &sx, &sy);
            gfx_text_c(sx, sy, st->name, k == h->near ? C_WHITE : C_DIM, 1);
        }
        if (h->near >= 0) {
            snprintf(s, sizeof(s), "UP: %s", g_hub_stations[h->near].name);
            gfx_rect(SCR_W / 2 - (float)gfx_text_w(s, 1) / 2 - 8, SCR_H - 30, (float)gfx_text_w(s, 1) + 16, 14, RGBA(8, 9, 26, 200));
            gfx_text_c(SCR_W / 2, SCR_H - 27, s, C_CYAN, 1);
        } else {
            gfx_text_c(SCR_W / 2, SCR_H - 27, "WALK TO A STATION, UP TO USE IT", C_DIM, 1);
        }
    }
}

static void summary(const Game *g) {
    const HubSummary *s = &g->hub.sum;
    char t[64];
    panel(90, 40, 300, 170, s->kind == HUB_SUM_INFIL ? "INFILTRATION" : "RUN");
    shadow_text_c(70, s->won ? (s->kind == HUB_SUM_INFIL ? "MISSION COMPLETE" : "RUN COMPLETE") : "FLATLINED", s->won ? C_CYAN : C_RED, 2);
    if (s->kind == HUB_SUM_RUN) snprintf(t, sizeof(t), "KILLS %d   DEEPEST ROOM %d", s->kills, s->depth);
    else snprintf(t, sizeof(t), "FLOORS %d   SCORE %d/9   KILLS %d", s->floors, s->score, s->kills);
    gfx_text_c(SCR_W / 2, 100, t, C_WHITE, 1);
    snprintf(t, sizeof(t), "+%d DATA", s->data);
    shadow_text_c(120, t, C_YELLOW, 2);
    snprintf(t, sizeof(t), "DATA %u   (KEPT EVEN ON DEATH)", (unsigned)g->run.meta.data);
    gfx_text_c(SCR_W / 2, 146, t, C_DIM, 1);
    if (s->unlocks & META_UNLOCK_OD_START) gfx_text_c(SCR_W / 2, 162, "UNLOCKED: OVERCLOCKED START", C_YELLOW, 1);
    if (g->hub.timer >= HUB_SUMMARY_MIN) gfx_text_c(SCR_W / 2, 190, "X: CONTINUE", C_PINK, 1);
}

static void mission(const Game *g) {
    static const char *const k_item[HUB_MIS_ITEMS] = { "RUN", "INFILTRATION", "BACK" };
    static const char *const k_desc[HUB_MIS_ITEMS] = { "ROOMS, WAVES, MERCHANT, ONE EXIT", "3 FLOORS, STAY UNSEEN, OBJECTIVES", "" };
    panel(120, 50, 240, 150, "MISSIONS");
    for (int k = 0; k < HUB_MIS_ITEMS; k++) {
        float y = 82 + (float)k * 26;
        int on = g->hub.sel == k;
        if (on) gfx_rect(130, y - 3, 220, 22, RGBA(60, 20, 70, 200));
        gfx_text(140, y, on ? ">" : " ", C_CYAN, 2);
        gfx_text(160, y, k_item[k], on ? C_WHITE : C_DIM, 2);
        if (on && k_desc[k][0]) gfx_text_c(SCR_W / 2, 176, k_desc[k], C_DIM, 1);
    }
    gfx_text_c(SCR_W / 2, 188, "X: GO   O: BACK", C_PINK, 1);
}

static void upgrades(const Game *g) {
    const HubState *h = &g->hub;
    const MetaState *m = &g->run.meta;
    char s[64];
    panel(40, 20, 400, 232, "FIXER: UPGRADES");
    for (int r = 0; r < HUB_UPG_ROWS && h->scroll + r < HUB_UPG_COUNT; r++) {
        int k = h->scroll + r;
        const HubUpgradeDef *d = &g_hub_upgrades[k];
        float y = 44 + (float)r * 24;
        int on = k == h->sel;
        if (on) gfx_rect(48, y - 2, 384, 22, RGBA(60, 20, 70, 200));
        gfx_text(54, y, d->name, on ? C_WHITE : C_DIM, 1);
        for (int t = 0; t < d->tiers; t++)   /* tier pips */
            gfx_rect(200 + (float)t * 10, y, 7, 7, t < m->upg[k] ? C_CYAN : RGBA(60, 60, 90, 255));
        int c = hub_upgrade_cost(m, k);
        if (c < 0) snprintf(s, sizeof(s), "MAX");
        else snprintf(s, sizeof(s), "%d DATA", c);
        gfx_text(426 - (float)gfx_text_w(s, 1), y, s, c < 0 ? C_CYAN : (uint32_t)c <= m->data ? C_YELLOW : C_RED, 1);
        gfx_text(54, y + 10, d->desc, RGBA(120, 120, 150, 255), 1);
    }
    if (h->scroll > 0) gfx_text_c(SCR_W / 2, 34, "^", C_DIM, 1);
    if (h->scroll + HUB_UPG_ROWS < HUB_UPG_COUNT) gfx_text_c(SCR_W / 2, 214, "v", C_DIM, 1);
    snprintf(s, sizeof(s), "DATA %u   X: BUY   O: BACK", (unsigned)m->data);
    gfx_text_c(SCR_W / 2, 228, s, C_PINK, 1);
    if (h->msg) gfx_text_c(SCR_W / 2, 240, h->msg, C_YELLOW, 1);
}

static void records(const Game *g) {
    char s[64];
    panel(100, 40, 280, 190, "RECORDS");
    for (int k = 0; hub_records_line(&g->run.meta, k, s, sizeof(s)); k++)
        gfx_text(120, 72 + (float)k * 16, s, k == 7 ? C_YELLOW : C_WHITE, 1);
    gfx_text_c(SCR_W / 2, 212, "X: BACK", C_PINK, 1);
}

void draw_hub(const Game *g, const DrawStats *st) {
    gfx_begin(C_BG);
    gfx_camera(g->cam_x, g->cam_y, ZOOM, CAM_YAW_DEG, PITCH_DEG);
    gfx_begin3d();
    draw_room(g);
    draw_player(g);
    draw_sprites_flush(g);
    gfx_end3d();
    hud(g);
    switch (g->hub.screen) {
    case HUB_SCR_SUMMARY:  summary(g); break;
    case HUB_SCR_MISSION:  mission(g); break;
    case HUB_SCR_UPGRADES: upgrades(g); break;
    case HUB_SCR_RECORDS:  records(g); break;
    default: break;
    }
#ifndef RELEASE
    char s[48];
    snprintf(s, sizeof(s), "B%d  %d FPS", st->build % 1000, st->fps % 1000);
    gfx_text(4, SCR_H - 9, s, RGBA(120, 120, 150, 200), 1);
#else
    (void)st;
    gfx_text(SCR_W - 6 - (float)gfx_text_w(GAME_VERSION, 1), SCR_H - 12, GAME_VERSION, RGBA(100, 104, 130, 255), 1);
#endif
}

/* ------------------------------------------------------------------ over the run / infiltration screens */

static void band(float y, uint32_t bg, const char *s, uint32_t c) {
    gfx_rect(0, y - 4, SCR_W, 15, bg);
    gfx_text_c(SCR_W / 2, y, s, c, 1);
}

void draw_hub_overlay(const Game *g) {
    char s[80];
    int data = g->hub.sum.data;
    if (g->mode == GAME_MODE_RUN && g->run.phase == RP_DEAD) {
        snprintf(s, sizeof(s), "+%d DATA   TO THE HIDEOUT IN %d   X: NOW", data, (int)(g->run.timer / 60) + 1);
        band(180, RGBA(44, 6, 16, 255), s, C_PINK);   /* covers the old "NEW RUN IN" line */
    }
    if (g->mode == GAME_MODE_RUN && g->run.phase == RP_WON) {
        if (g->run.timer >= RUN_WON_MIN) snprintf(s, sizeof(s), "+%d DATA   X: TO THE HIDEOUT", data);
        else snprintf(s, sizeof(s), "+%d DATA", data);
        band(180, RGBA(6, 26, 36, 255), s, C_PINK);
    }
    if (g->mode == GAME_MODE_STEALTH && g->sf.phase == SF_REPORT) {
        if (g->sf.timer >= SF_SCREEN_MIN) snprintf(s, sizeof(s), "+%d DATA   X: TO THE HIDEOUT", data);
        else snprintf(s, sizeof(s), "+%d DATA", data);
        band(214, g->sf.won ? RGBA(4, 18, 30, 255) : RGBA(32, 4, 12, 255), s, C_PINK);
    }
    if (g->paused && (g->mode == GAME_MODE_RUN || g->mode == GAME_MODE_STEALTH))
        gfx_text_c(SCR_W / 2, 190, g->hub.abandon_armed ? "/\\ AGAIN: ABANDON - COUNTS AS A LOSS" : "/\\: RETURN TO HUB",
                   g->hub.abandon_armed ? C_RED : C_CYAN, 1);
}
