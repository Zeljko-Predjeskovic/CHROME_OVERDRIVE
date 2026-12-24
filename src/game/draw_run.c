/* Run mode drawing. Only reads the Game state. */
#include <pspkernel.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "gfx.h"
#include "game/draw_run.h"
#include "game/draw_sprites.h"
#include "game/decor.h"
#include "game/hud_art.h"

#define C_WALL      RGBA(58, 60, 92, 255)
#define C_OUTSIDE   RGBA(10, 11, 22, 255)
#define C_PILLAR    RGBA(70, 72, 108, 255)
#define C_LOCKED    RGBA(255, 50, 60, 255)
#define C_OPEN      RGBA(40, 230, 255, 255)
#define C_PINK      RGBA(255, 60, 200, 255)
#define C_WHITE     RGBA(255, 255, 255, 255)
#define C_YELLOW    RGBA(255, 220, 60, 255)
#define C_DIM       RGBA(150, 150, 180, 255)
#define WALL_T      8.0f
#define WALL_FAR    16.0f    /* walls the camera looks at (-x, -y) */
#define WALL_NEAR   5.0f     /* walls between camera and player stay low */
#define OUT         340.0f   /* the darkened floor outside the room reaches this far */

static const Room *cur_room(const Game *g) { return &g->run.map.room[g->run.room]; }

/* a wall along x at y, with door gaps */
static void wall_x(const Room *r, int wall, float y, float tall) {
    float gaps[RUN_DOORS_MAX];
    int n = 0;
    for (int d = 0; d < r->ndoors; d++) if (r->door[d].wall == wall) gaps[n++] = r->door[d].pos;
    for (int i = 1; i < n; i++) if (gaps[i] < gaps[i - 1]) { float t = gaps[i]; gaps[i] = gaps[i - 1]; gaps[i - 1] = t; }
    float x = -(float)r->hw - WALL_T;
    for (int i = 0; i <= n; i++) {
        float end = i < n ? gaps[i] - RUN_DOOR_HALF : (float)r->hw + WALL_T;
        if (end > x) gfx3d_box((x + end) / 2, y, 0, end - x, WALL_T, tall, C_WALL);
        if (i < n) x = gaps[i] + RUN_DOOR_HALF;
    }
}

/* ------------------------------------------------------------------ B20: wall textures (A34) */

/* The gfx page of a texture sprite of chrome.pak and its size in texels, or -1. It belongs to
 * draw_sprites.c (the pak lives there); declared weak so this file builds and keeps the flat
 * walls until that accessor exists (docs/ASSETS.md A34 has the six lines to add there). */
extern int draw_sprites_tex_page(const char *name, int *w, int *h) __attribute__((weak));

#define WALL_LIFT 0.35f              /* the textured face sits this far in front of the box face */
static TVtx3 __attribute__((aligned(16))) s_wallv[DRAW_RUN_STRIPS_MAX * 6];
static int s_wallN, s_wallPage = -1;
static const Room *s_wallRoom;
static uint32_t s_wallSeed;

/* one textured quad per strip, built when the room changes; one texture bind per frame */
static void build_walls(const Game *g, const Room *r) {
    s_wallRoom = r; s_wallSeed = g->run.map.seed; s_wallN = 0; s_wallPage = -1;
    int tw = 0, th = 0;
    int page = draw_sprites_tex_page ? draw_sprites_tex_page(draw_run_wall_texture(r, g->run.room), &tw, &th) : -1;
    if (page < 0 || th <= 0) return;
    WallStrip st[DRAW_RUN_STRIPS_MAX];
    int n = draw_run_wall_strips(r, st, DRAW_RUN_STRIPS_MAX);
    /* the bottom WALL_FAR E of the texture, 1 texel per E like the floor (A10: 64 texels = 44 E) */
    float rows = WALL_FAR * 64.0f / DRAW_RUN_WALL_TILE;
    uint16_t v0 = (uint16_t)(32768.0f * (1.0f - rows / (float)th)), v1 = 32767;
    for (int k = 0; k < n; k++) {
        const WallStrip *w = &st[k];
        uint32_t c = w->face == 0 ? RGBA(205, 205, 215, 255) : RGBA(150, 150, 165, 255);   /* lit / shaded side */
        float ox = w->face == 1 ? WALL_LIFT : 0, oy = w->face == 0 ? WALL_LIFT : 0;
        uint16_t u0 = (uint16_t)(w->u0 * 32767.0f), u1 = (uint16_t)(w->u1 * 32767.0f);
        TVtx3 *t = &s_wallv[s_wallN];
        gfx_tvtx(&t[0], w->x0 + ox, w->y0 + oy, 0, u0, v1, c);
        gfx_tvtx(&t[1], w->x1 + ox, w->y1 + oy, 0, u1, v1, c);
        gfx_tvtx(&t[2], w->x1 + ox, w->y1 + oy, WALL_FAR, u1, v0, c);
        gfx_tvtx(&t[3], w->x0 + ox, w->y0 + oy, 0, u0, v1, c);
        gfx_tvtx(&t[4], w->x1 + ox, w->y1 + oy, WALL_FAR, u1, v0, c);
        gfx_tvtx(&t[5], w->x0 + ox, w->y0 + oy, WALL_FAR, u0, v0, c);
        s_wallN += 6;
    }
    s_wallPage = page;
    sceKernelDcacheWritebackRange(s_wallv, sizeof(s_wallv));
}

static void draw_walls_textured(const Game *g, const Room *r) {
    if (r != s_wallRoom || g->run.map.seed != s_wallSeed) build_walls(g, r);
    if (s_wallPage >= 0 && s_wallN > 0) gfx_static_tex(s_wallPage, s_wallv, s_wallN);
}

void draw_run_world(const Game *g) {
    const Room *r = cur_room(g);
    float hw = (float)r->hw, hh = (float)r->hh;
    /* the floor outside the room goes dark */
    gfx3d_quad_flat(-OUT, -OUT, 0.4f, 2 * OUT, OUT - hh - WALL_T, C_OUTSIDE);
    gfx3d_quad_flat(-OUT, hh + WALL_T, 0.4f, 2 * OUT, OUT - hh - WALL_T, C_OUTSIDE);
    gfx3d_quad_flat(-OUT, -hh - WALL_T, 0.4f, OUT - hw - WALL_T, 2 * (hh + WALL_T), C_OUTSIDE);
    gfx3d_quad_flat(hw + WALL_T, -hh - WALL_T, 0.4f, OUT - hw - WALL_T, 2 * (hh + WALL_T), C_OUTSIDE);
    wall_x(r, WALL_YNEG, -hh - WALL_T / 2, WALL_FAR);
    wall_x(r, WALL_YPOS, hh + WALL_T / 2, WALL_NEAR);
    gfx3d_box(-hw - WALL_T / 2, 0, 0, WALL_T, 2 * hh, WALL_FAR, C_WALL);
    gfx3d_box(hw + WALL_T / 2, 0, 0, WALL_T, 2 * hh, WALL_NEAR, C_WALL);
    gfx3d_line(-hw - WALL_T, -hh - WALL_T + 1, hw + WALL_T, -hh - WALL_T + 1, WALL_FAR + 0.3f, 2, C_PINK);
    gfx3d_line(-hw - WALL_T + 1, -hh - WALL_T, -hw - WALL_T + 1, hh + WALL_T, WALL_FAR + 0.3f, 2, C_OPEN);
    draw_walls_textured(g, r);   /* B20: brick / concrete on the faces the camera sees */

    int open = run_doors_open(g) || g->run.phase == RP_FADE_OUT;
    float pulse = 0.6f + 0.4f * sinf((float)g->frame * 0.15f);
    for (int d = 0; d < r->ndoors; d++) {
        const RoomDoor *D = &r->door[d];
        float y = D->wall == WALL_YNEG ? -hh - WALL_T / 2 : hh + WALL_T / 2;
        float x = (float)D->pos;
        if (open) {        /* cyan threshold with a glowing strip */
            gfx3d_quad_flat(x - RUN_DOOR_HALF, y - WALL_T / 2, 0.6f, 2 * RUN_DOOR_HALF, WALL_T, col_a(C_OPEN, (int)(200 * pulse)));
            gfx3d_line(x - RUN_DOOR_HALF, y, x + RUN_DOOR_HALF, y, 0.8f, 2, C_WHITE);
        } else {           /* red barrier */
            gfx3d_box(x, y, 0, 2 * RUN_DOOR_HALF, 2, D->wall == WALL_YNEG ? 12 : 4, C_LOCKED);
        }
    }
    /* B19 (A26): room props and the merchant as sprites; the graybox stays where art is missing.
     * decor_layout lists the pillar stacks first (4 per pillar, in pillar order), then the shop. */
    DecorItem d[DECOR_MAX];
    int n = decor_layout(r, d, DECOR_MAX), stand = 0, merchant = 0;   /* stand: the vendor's prop (B21) */
    int dressed[RUN_PILLARS_MAX] = { 0 };
    for (int k = 0; k < n; k++) {
        int ok = draw_sprites_prop(d[k].name, d[k].npc, d[k].anim, d[k].x, d[k].y, d[k].h, g->frame);
        if (k < 4 * r->npillars) dressed[k / 4] += ok;
        if (ok && d[k].npc) merchant = 1;
        if (ok && (strcmp(d[k].name, "prop_merchant_stand") == 0 || strcmp(d[k].name, "prop_cyberdoc_chair") == 0 ||
                   strcmp(d[k].name, "prop_weapon_rack") == 0 || strcmp(d[k].name, "prop_blackmarket_crate") == 0)) stand = 1;
    }
    for (int k = 0; k < r->npillars; k++)
        if (dressed[k] < 4) gfx3d_box(r->pillar[k].x, r->pillar[k].y, 0, 2 * RUN_PILLAR_HALF, 2 * RUN_PILLAR_HALF, 34, C_PILLAR);
    if (runmap_peaceful(r->type)) {   /* merchant placeholder: a booth and a figure (B21: per vendor) */
        static const uint32_t k_booth[3] = { RGBA(60, 90, 140, 255), RGBA(70, 72, 108, 255), RGBA(40, 70, 50, 255) };
        static const uint32_t k_npc[3] = { RGBA(80, 160, 255, 255), RGBA(255, 220, 60, 255), RGBA(190, 80, 255, 255) };
        int v = runmap_is_vendor(r->type) ? r->type - ROOM_CLINIC : -1;
        if (!stand) gfx3d_box(0, -30, 0, 50, 14, v == 1 ? 30 : 10, v >= 0 ? k_booth[v] : RGBA(90, 70, 40, 255));
        if (!merchant) gfx3d_box(32, -30, 0, 12, 12, 26, v >= 0 ? k_npc[v] : C_YELLOW);
    }
}

/* the run graph: layers bottom (start) to top (exit) */
static void node_pos(const RunMap *m, int i, float x0, float y0, float *x, float *y) {
    const Room *r = &m->room[i];
    int n = m->layer_size[r->layer];
    *x = x0 + 30 + ((float)r->slot - (float)(n - 1) / 2) * 22;
    *y = y0 + (float)(m->nlayers - 1 - r->layer) * 14;
}

static void draw_minimap(const Game *g) {
    if (hud_art_minimap(g)) return;   /* B20: the HUD-style panel with the minimap_icons art */
    const RunMap *m = &g->run.map;
    const float x0 = SCR_W - 66, y0 = 36;
    gfx_rect(x0 - 4, y0 - 6, 68, (float)m->nlayers * 14 + 6, RGBA(10, 12, 30, 170));
    for (int i = 0; i < m->nrooms; i++)
        for (int d = 0; d < m->room[i].ndoors; d++) {
            int t = m->room[i].door[d].to;
            if (m->room[t].layer <= m->room[i].layer) continue;
            float ax, ay, bx, by;
            node_pos(m, i, x0, y0, &ax, &ay);
            node_pos(m, t, x0, y0, &bx, &by);
            gfx_line(ax, ay, bx, by, 1, RGBA(120, 120, 160, 200));
        }
    static const char k_letter[ROOM_TYPE_COUNT] = { 'S', 'F', '$', 'E', 'X', '+', 'W', '?' };   /* B21: vendors */
    for (int i = 0; i < m->nrooms; i++) {
        float x, y;
        node_pos(m, i, x0, y0, &x, &y);
        int here = i == g->run.room;
        uint32_t c = here ? C_WHITE : g->run.cleared[i] ? C_OPEN : g->run.visited[i] ? C_DIM : RGBA(90, 90, 120, 255);
        if (m->room[i].type == ROOM_ELITE && !g->run.cleared[i]) c = here ? C_WHITE : C_LOCKED;
        gfx_rect(x - 5, y - 4, 10, 9, RGBA(0, 0, 0, 220));
        gfx_frame(x - 5, y - 4, 10, 9, 1, c);
        char s[2] = { k_letter[m->room[i].type], 0 };
        gfx_text(x - 2, y - 3, s, c, 1);
    }
}

static void screen_line(float y, const char *s, uint32_t c) { gfx_text_c(SCR_W / 2, y, s, c, 1); }

void draw_run_hud(const Game *g) {
    const RunState *rs = &g->run;
    const Room *r = cur_room(g);
    char s[96];
    snprintf(s, sizeof(s), "ROOM %d/%d  %s  DEPTH %d", rs->room + 1, rs->map.nrooms, runmap_type_name((RoomType)r->type), r->depth);
    gfx_text(SCR_W - 6 - (float)gfx_text_w(s, 1), 8, s, C_PINK, 1);
    BossHud bh;                                  /* B21: the exit shows the boss bar; B24: so does the Enforcer */
    if (rs->phase == RP_FIGHT && r->nwaves > 1 && r->type != ROOM_EXIT && !boss_hud(g, &bh)) {
        snprintf(s, sizeof(s), "WAVE %d/%d", rs->wave, r->nwaves);
        gfx_text_c(SCR_W / 2, 8, s, C_WHITE, 1);
    }
    if (rs->phase == RP_OPEN) gfx_text_c(SCR_W / 2, 8, "DOORS OPEN", C_OPEN, 1);
    draw_minimap(g);
    if (runmap_peaceful(r->type) && rs->phase != RP_FADE_OUT) {   /* B21: CYBERDOC, DEALER, FIXER */
        float sx, sy;
        gfx_project(0, -44, 40, &sx, &sy);
        gfx_text_c(sx, sy, pf_vendor_npc(r->type), C_YELLOW, 1);
    }

    int fade = 0;
    if (rs->phase == RP_FADE_OUT) fade = 255 * (RUN_FADE - rs->timer) / RUN_FADE;
    if (rs->phase == RP_FADE_IN) fade = 255 * rs->timer / RUN_FADE;
    if (fade > 0) gfx_rect(0, 0, SCR_W, SCR_H, RGBA(0, 0, 0, fade > 255 ? 255 : fade));

    const MetaState *mt = &rs->meta;
    if (rs->phase == RP_DEAD) {
        gfx_rect(0, 0, SCR_W, SCR_H, RGBA(40, 0, 10, 190));
        gfx_text_c(SCR_W / 2, 70, "FLATLINED", C_LOCKED, 3);
        int cleared = 0;
        for (int i = 0; i < rs->map.nrooms; i++) cleared += rs->cleared[i];
        snprintf(s, sizeof(s), "ROOMS CLEARED %d/%d   DEEPEST %d   KILLS %d", cleared, rs->map.nrooms, rs->depth_max, g->kills);
        screen_line(116, s, C_WHITE);
        if (!(mt->unlocks & META_UNLOCK_OD_START)) {
            snprintf(s, sizeof(s), "TOTAL KILLS %u/%d: OVERCLOCKED START", (unsigned)mt->total_kills, META_UNLOCK_KILLS);
            screen_line(132, s, C_DIM);
        }
        snprintf(s, sizeof(s), "NEW RUN IN %d   X: NOW", (int)(rs->timer / 60) + 1);
        screen_line(180, s, C_PINK);
    }
    if (rs->phase == RP_WON) {
        gfx_rect(0, 0, SCR_W, SCR_H, RGBA(0, 20, 30, 190));
        gfx_text_c(SCR_W / 2, 60, "RUN COMPLETE", C_OPEN, 3);
        unsigned sec = rs->frames / 60;
        snprintf(s, sizeof(s), "TIME %u:%02u   KILLS %d   ROOMS %d", sec / 60, sec % 60, g->kills, rs->map.nrooms);
        screen_line(106, s, C_WHITE);
        snprintf(s, sizeof(s), "RUNS WON %u OF %u", (unsigned)mt->wins, (unsigned)mt->runs);
        screen_line(122, s, C_DIM);
        if (rs->timer >= RUN_WON_MIN) screen_line(180, "X: NEW RUN", C_PINK);
    }
    if ((rs->phase == RP_DEAD || rs->phase == RP_WON) && (rs->new_unlocks & META_UNLOCK_OD_START)) {
        screen_line(146, "UNLOCKED: OVERCLOCKED START", C_YELLOW);
        snprintf(s, sizeof(s), "EVERY RUN STARTS WITH %d OVERDRIVE", META_PERK_OD);
        screen_line(158, s, C_YELLOW);
    }
}
