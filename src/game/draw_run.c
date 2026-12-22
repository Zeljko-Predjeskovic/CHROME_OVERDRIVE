/* Run mode drawing. Only reads the Game state. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "gfx.h"
#include "game/draw_run.h"
#include "game/draw_sprites.h"
#include "game/decor.h"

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
    int n = decor_layout(r, d, DECOR_MAX), stand = 0, merchant = 0;
    int dressed[RUN_PILLARS_MAX] = { 0 };
    for (int k = 0; k < n; k++) {
        int ok = draw_sprites_prop(d[k].name, d[k].npc, d[k].anim, d[k].x, d[k].y, d[k].h, g->frame);
        if (k < 4 * r->npillars) dressed[k / 4] += ok;
        if (ok && d[k].npc) merchant = 1;
        if (ok && strcmp(d[k].name, "prop_merchant_stand") == 0) stand = 1;
    }
    for (int k = 0; k < r->npillars; k++)
        if (dressed[k] < 4) gfx3d_box(r->pillar[k].x, r->pillar[k].y, 0, 2 * RUN_PILLAR_HALF, 2 * RUN_PILLAR_HALF, 34, C_PILLAR);
    if (r->type == ROOM_SHOP) {   /* merchant placeholder: a booth and a yellow figure */
        if (!stand) gfx3d_box(0, -30, 0, 50, 14, 10, RGBA(90, 70, 40, 255));
        if (!merchant) gfx3d_box(0, -44, 0, 12, 12, 26, C_YELLOW);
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
    static const char k_letter[ROOM_TYPE_COUNT] = { 'S', 'F', '$', 'E', 'X' };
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
    if (rs->phase == RP_FIGHT && r->nwaves > 1) {
        snprintf(s, sizeof(s), "WAVE %d/%d", rs->wave, r->nwaves);
        gfx_text_c(SCR_W / 2, 8, s, C_WHITE, 1);
    }
    if (rs->phase == RP_OPEN) gfx_text_c(SCR_W / 2, 8, "DOORS OPEN", C_OPEN, 1);
    draw_minimap(g);
    if (r->type == ROOM_SHOP && rs->phase != RP_FADE_OUT) {
        float sx, sy;
        gfx_project(0, -44, 40, &sx, &sy);
        gfx_text_c(sx, sy, "MERCHANT", C_YELLOW, 1);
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
