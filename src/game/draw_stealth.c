/* Infiltration drawing (B20). PSP budget: the maze is static geometry built once per floor, in
 * chunks of 8 x 8 tiles; a frame draws only the chunks on screen, grouped by texture (floor A,
 * floor B, walls: three binds at most). Walls inside the rock (no floor next to them) are not
 * drawn at all: the dark clear colour is the rock. Everything else (doors, props, cones, icons) is
 * drawn only near the camera. Without the art the maze is flat colours and the props graybox. */
#include <pspkernel.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "gfx.h"
#include "game/draw_stealth.h"
#include "game/draw_sprites.h"

#define WALL_H      12.0f          /* low: the player stays visible behind a wall (pitch 30) */
#define CH          8              /* tiles per chunk side */
#define CW          ((ST_TW + CH - 1) / CH)
#define CHH         ((ST_TH + CH - 1) / CH)
#define NCH         (CW * CHH)
#define FLOOR_V     (ST_TW * ST_TH * 6)
#define WALL_V      16384
#define CULL_PX     150.0f         /* a chunk centre this far off screen still counts as visible */
#define NEAR_PX     60.0f
#define RAYS        12             /* cone rays */
#define RAY_STEP    8.0f
#define GUARD_HALF  (35.0f * 3.14159265f / 180.0f)   /* S7: 70 degrees */
#define GUARD_RANGE 130.0f
#define CAM_HALF    (25.0f * 3.14159265f / 180.0f)   /* S14: 50 degrees */
#define CAM_RANGE   150.0f
#define CAM_H       13.0f          /* cameras hang this high on the wall */

#define C_FLOOR_A   RGBA(36, 40, 56, 255)
#define C_FLOOR_B   RGBA(42, 46, 64, 255)
#define C_WALL      RGBA(62, 66, 98, 255)
#define C_WALL_TOP  RGBA(86, 90, 128, 255)
#define C_WHITE     RGBA(255, 255, 255, 255)
#define C_RED       RGBA(255, 50, 60, 255)
#define C_CYAN      RGBA(40, 230, 255, 255)
#define C_PINK      RGBA(255, 60, 200, 255)
#define C_YELLOW    RGBA(255, 220, 60, 255)
#define C_DIM       RGBA(150, 150, 180, 255)
#define C_GREY      RGBA(120, 120, 135, 255)
#define C_PANEL     RGBA(10, 12, 30, 200)

/* ------------------------------------------------------------------ static maze */

typedef struct { int start, n; } Run;
static uint8_t __attribute__((aligned(16))) s_buf[(FLOOR_V + WALL_V) * sizeof(TVtx3)];
static Run s_run[3][NCH];          /* floor A, floor B, walls */
static int s_tex[3], s_page[3];    /* 1 = this group is textured, its page */
static uint16_t s_uv[3][4];
static uint32_t s_gen = 0xFFFFFFFFu;
static int s_nv[3];                /* vertices per group's region */

static TVtx3 *tv(int region) { return (TVtx3 *)(void *)(s_buf + (region ? FLOOR_V * sizeof(TVtx3) : 0)); }
static Vtx3 *cv(int region) { return (Vtx3 *)(void *)(s_buf + (region ? FLOOR_V * sizeof(TVtx3) : 0)); }

static int kind_at(const StMap *m, int x, int y) {
    if (x < 0 || y < 0 || x >= ST_TW || y >= ST_TH) return ST_WALL;
    return ST_KIND(m->t[y][x]);
}
static int is_wall(const StMap *m, int x, int y) { return kind_at(m, x, y) == ST_WALL; }
static int variant(int x, int y) {
    uint32_t h = (uint32_t)(x * 73856093) ^ (uint32_t)(y * 19349663);
    h = (h ^ (h >> 13)) * 0x5bd1e995u;
    return ((h >> 24) % 10) < 3;
}

/* quad P0..P3 into a region: (u0,v0) (u1,v0) (u1,v1) (u0,v1) */
static void quad(int region, int textured, int *n, int cap, const float P[4][3], uint32_t c, const uint16_t uv[4]) {
    if (*n + 6 > cap) return;
    static const int k_i[6] = { 0, 1, 2, 0, 2, 3 };
    for (int k = 0; k < 6; k++) {
        const float *p = P[k_i[k]];
        if (textured) {
            int i = k_i[k];
            gfx_tvtx(&tv(region)[*n], p[0], p[1], p[2], (i == 0 || i == 3) ? uv[0] : uv[2], (i < 2) ? uv[1] : uv[3], c);
        } else {
            cv(region)[*n] = (Vtx3){ c, p[0], p[2], p[1] };
        }
        (*n)++;
    }
}

static void build(const StMap *m) {
    s_tex[0] = draw_sprites_tex("tex_floor_facility_a", &s_page[0], s_uv[0]);
    s_tex[1] = s_tex[0] && draw_sprites_tex("tex_floor_facility_b", &s_page[1], s_uv[1]);
    s_tex[2] = draw_sprites_tex("tex_wall_facility_a", &s_page[2], s_uv[2]);
    if (s_tex[0] && !s_tex[1]) { s_page[1] = s_page[0]; memcpy(s_uv[1], s_uv[0], sizeof(s_uv[1])); s_tex[1] = 1; }
    int nf = 0, nw = 0;
    memset(s_run, 0, sizeof(s_run));
    for (int grp = 0; grp < 2; grp++)          /* floor: variant A, then B (untextured: one run, two colours) */
        for (int ch = 0; ch < NCH; ch++) {
            if (!s_tex[0] && grp == 1) break;
            int cx = ch % CW, cy = ch / CW, start = nf;
            for (int y = cy * CH; y < cy * CH + CH && y < ST_TH; y++)
                for (int x = cx * CH; x < cx * CH + CH && x < ST_TW; x++) {
                    if (is_wall(m, x, y)) continue;
                    int v = variant(x, y);
                    if (s_tex[0] && v != grp) continue;
                    float tx, ty;
                    st_tile_center(x, y, &tx, &ty);       /* the simulation's grid, whatever its origin */
                    float x0 = tx - ST_TILE / 2, y0 = ty - ST_TILE / 2;
                    float x1 = x0 + ST_TILE, y1 = y0 + ST_TILE;
                    int dark = (m->t[y][x] & ST_DARK) != 0;
                    uint32_t c = s_tex[0] ? (dark ? RGBA(120, 120, 150, 255) : C_WHITE)
                                          : col_scale(v ? C_FLOOR_B : C_FLOOR_A, dark ? 0.6f : 1.0f);
                    float P[4][3] = { { x0, y0, 0 }, { x1, y0, 0 }, { x1, y1, 0 }, { x0, y1, 0 } };
                    quad(0, s_tex[0], &nf, FLOOR_V, P, c, s_uv[grp]);
                }
            s_run[grp][ch] = (Run){ start, nf - start };
        }
    for (int ch = 0; ch < NCH; ch++) {         /* walls next to the floor: top and the faces the camera sees */
        int cx = ch % CW, cy = ch / CW, start = nw;
        for (int y = cy * CH; y < cy * CH + CH && y < ST_TH; y++)
            for (int x = cx * CH; x < cx * CH + CH && x < ST_TW; x++) {
                if (!is_wall(m, x, y)) continue;
                int open = 0;
                for (int dy = -1; dy <= 1; dy++)
                    for (int dx = -1; dx <= 1; dx++) open |= !is_wall(m, x + dx, y + dy);
                if (!open) continue;
                float tx, ty;
                st_tile_center(x, y, &tx, &ty);
                float x0 = tx - ST_TILE / 2, y0 = ty - ST_TILE / 2, x1 = x0 + ST_TILE, y1 = y0 + ST_TILE, H = WALL_H;
                uint32_t top = s_tex[2] ? RGBA(150, 150, 175, 255) : C_WALL_TOP;
                uint32_t base = s_tex[2] ? C_WHITE : C_WALL;
                float T[4][3] = { { x0, y0, H }, { x1, y0, H }, { x1, y1, H }, { x0, y1, H } };
                quad(1, s_tex[2], &nw, WALL_V, T, top, s_uv[2]);
                if (!is_wall(m, x, y + 1)) {
                    float F[4][3] = { { x0, y1, H }, { x1, y1, H }, { x1, y1, 0 }, { x0, y1, 0 } };
                    quad(1, s_tex[2], &nw, WALL_V, F, col_scale(base, 0.78f), s_uv[2]);
                }
                if (!is_wall(m, x + 1, y)) {
                    float F[4][3] = { { x1, y0, H }, { x1, y1, H }, { x1, y1, 0 }, { x1, y0, 0 } };
                    quad(1, s_tex[2], &nw, WALL_V, F, col_scale(base, 0.56f), s_uv[2]);
                }
            }
        s_run[2][ch] = (Run){ start, nw - start };
    }
    s_nv[0] = nf; s_nv[1] = nw;
    sceKernelDcacheWritebackRange(s_buf, sizeof(s_buf));
}

static uint8_t s_vis[NCH];

static void cull(void) {
    for (int ch = 0; ch < NCH; ch++) {
        float x, y, sx, sy;
        int cx = ch % CW, cy = ch / CW;
        st_tile_center(cx * CH, cy * CH, &x, &y);
        x += (CH / 2 - 0.5f) * ST_TILE; y += (CH / 2 - 0.5f) * ST_TILE;
        gfx_project(x, y, 0, &sx, &sy);
        s_vis[ch] = sx > -CULL_PX && sx < SCR_W + CULL_PX && sy > -CULL_PX && sy < SCR_H + CULL_PX;
    }
}

static void draw_maze(void) {
    for (int grp = 0; grp < 3; grp++)
        for (int ch = 0; ch < NCH; ch++) {
            const Run *r = &s_run[grp][ch];
            if (!s_vis[ch] || r->n == 0) continue;
            int textured = s_tex[grp];
            int region = grp == 2;
            if (textured) gfx_static_tex(s_page[grp], tv(region) + r->start, r->n);
            else gfx_static(cv(region) + r->start, r->n);
        }
}

/* ------------------------------------------------------------------ dynamic world */

static int near_screen(float x, float y, float h) {
    float sx, sy;
    gfx_project(x, y, h, &sx, &sy);
    return sx > -NEAR_PX && sx < SCR_W + NEAR_PX && sy > -NEAR_PX && sy < SCR_H + NEAR_PX;
}

/* locked doors and the exit on the tiles near the camera */
static void draw_doors(const Game *g) {
    const Stealth *s = &g->sf.st;
    const StMap *m = &s->map;
    float pulse = 0.6f + 0.4f * sinf((float)g->frame * 0.15f);
    for (int ch = 0; ch < NCH; ch++) {
        if (!s_vis[ch]) continue;
        int cx = ch % CW, cy = ch / CW;
        for (int y = cy * CH; y < cy * CH + CH && y < ST_TH; y++)
            for (int x = cx * CH; x < cx * CH + CH && x < ST_TW; x++) {
                int k = ST_KIND(m->t[y][x]);
                if (k != ST_DOOR_LOCKED && k != ST_EXIT) continue;
                float tx, ty;
                st_tile_center(x, y, &tx, &ty);
                if (k == ST_DOOR_LOCKED) {
                    gfx3d_box(tx, ty, 0, ST_TILE, ST_TILE, WALL_H, RGBA(150, 30, 50, 255));
                    gfx3d_quad_flat(tx - ST_TILE / 2, ty - 1, WALL_H + 0.3f, ST_TILE, 2, col_a(C_RED, (int)(255 * pulse)));
                } else {
                    uint32_t c = s->exit_open ? C_CYAN : C_RED;
                    gfx3d_quad_flat(tx - ST_TILE / 2 + 1, ty - ST_TILE / 2 + 1, 0.4f, ST_TILE - 2, ST_TILE - 2, col_a(c, (int)(120 * pulse)));
                }
            }
    }
}

static const char *obj_prop(StObjKind k, int *npc, int *anim) {
    *npc = 0; *anim = 0;
    switch (k) {
    case OBJ_TERMINAL: *anim = 1; return "prop_terminal";
    case OBJ_VAULT:    return "prop_vault_door";
    case OBJ_HOSTAGE:  *npc = 1; return "npc_hostage";
    case OBJ_SERVER:   *anim = 1; return "prop_server_rack";
    case OBJ_KEYCARD:  return "prop_keycard";
    default:           return "prop_cache";
    }
}
static uint32_t obj_color(StObjKind k) {
    switch (k) {
    case OBJ_TERMINAL: return RGBA(60, 200, 140, 255);
    case OBJ_VAULT:    return RGBA(150, 150, 170, 255);
    case OBJ_HOSTAGE:  return C_YELLOW;
    case OBJ_SERVER:   return RGBA(80, 140, 255, 255);
    case OBJ_KEYCARD:  return C_PINK;
    default:           return RGBA(230, 170, 40, 255);
    }
}

static void draw_objectives(const Game *g) {
    const Stealth *s = &g->sf.st;
    float pulse = 0.6f + 0.4f * sinf((float)g->frame * 0.12f);
    for (int k = 0; k < s->map.nobj; k++) {
        const StObjSpawn *o = &s->map.obj[k];
        int done = s->obj[k].done;
        float x = o->x, y = o->y;
        if (o->kind == OBJ_HOSTAGE && s->hostage_free) { x = s->hx; y = s->hy; }
        if (done && (o->kind == OBJ_KEYCARD || o->kind == OBJ_CACHE)) continue;   /* picked up */
        if (!near_screen(x, y, 0)) continue;
        if (!done) gfx3d_fan(x, y, 0.5f, 9, 11, 0, 6.2831853f, col_a(obj_color(o->kind), (int)(170 * pulse)));
        int npc, anim;
        const char *name = obj_prop(o->kind, &npc, &anim);
        if (draw_sprites_prop(name, npc, anim && !done, x, y, 0, g->frame)) continue;
        uint32_t c = done ? col_scale(obj_color(o->kind), 0.5f) : obj_color(o->kind);
        switch (o->kind) {   /* graybox */
        case OBJ_TERMINAL: gfx3d_box(x, y, 0, 10, 8, 14, RGBA(70, 74, 100, 255)); gfx3d_box(x + 2, y + 2, 9, 7, 5, 5, c); break;
        case OBJ_VAULT:    gfx3d_box(x, y, 0, 16, 6, 22, c); break;
        case OBJ_HOSTAGE:  gfx3d_box(x, y, 0, 9, 9, 16, c); gfx3d_box(x, y, 16, 7, 7, 7, col_mix(c, C_WHITE, 0.3f)); break;
        case OBJ_SERVER:   gfx3d_box(x, y, 0, 12, 10, 26, RGBA(40, 44, 70, 255)); gfx3d_box(x + 3, y + 3, 4, 7, 5, 18, col_a(c, 220)); break;
        case OBJ_KEYCARD:  gfx3d_box(x, y, 2, 6, 4, 2, c); break;
        default:           gfx3d_box(x, y, 0, 10, 8, 8, c); break;
        }
    }
    /* the exit hatch */
    const StMap *m = &s->map;
    if (near_screen(m->exit_x, m->exit_y, 0) && !draw_sprites_prop("prop_exit_hatch", 0, s->exit_open, m->exit_x, m->exit_y, 0, g->frame))
        gfx3d_box(m->exit_x, m->exit_y, 0, 14, 14, 2, s->exit_open ? C_CYAN : RGBA(120, 40, 50, 255));
}

/* decor (desks, lockers) against the far walls of rooms: picture only, never blocks */
static void draw_decor(const Game *g) {
    const StMap *m = &g->sf.st.map;
    for (int ch = 0; ch < NCH; ch++) {
        if (!s_vis[ch]) continue;
        int cx = ch % CW, cy = ch / CW;
        for (int y = cy * CH; y < cy * CH + CH && y < ST_TH; y++)
            for (int x = cx * CH; x < cx * CH + CH && x < ST_TW; x++) {
                if (kind_at(m, x, y) != ST_FLOOR || !is_wall(m, x, y - 1)) continue;
                /* a room, not a corridor: floor two tiles deep and on both sides */
                if (kind_at(m, x, y + 1) != ST_FLOOR || kind_at(m, x, y + 2) != ST_FLOOR ||
                    kind_at(m, x - 1, y) != ST_FLOOR || kind_at(m, x + 1, y) != ST_FLOOR) continue;
                uint32_t h = (uint32_t)(x * 2654435761u) ^ (uint32_t)(y * 40503u) ^ g->sf.floor_gen * 97u;
                h ^= h >> 15;
                if (h % 7 != 0) continue;
                float tx, ty;
                st_tile_center(x, y, &tx, &ty);
                ty -= 3;
                if (sf_obj_near(&g->sf.st, tx, ty) >= 0) continue;
                int locker = (h >> 8) & 1;
                if (draw_sprites_prop(locker ? "prop_locker" : "prop_desk", 0, 0, tx, ty, 0, g->frame)) continue;
                gfx3d_box(tx, ty, 0, locker ? 8 : 14, 6, locker ? 20 : 9, locker ? RGBA(70, 80, 100, 255) : RGBA(90, 74, 60, 255));
            }
    }
}

/* a fan on the floor clipped by the walls: RAYS rays, each as long as the sight goes */
static void cone(const StMap *m, float x, float y, float face, float half, float range, uint32_t c) {
    float ex[RAYS + 1], ey[RAYS + 1];
    for (int r = 0; r <= RAYS; r++) {
        float a = face - half + 2 * half * (float)r / (float)RAYS, dx = cosf(a), dy = sinf(a), l = RAY_STEP;
        while (l < range && !st_blocked(m, x + dx * l, y + dy * l)) l += RAY_STEP;
        if (l > range) l = range;
        ex[r] = x + dx * l; ey[r] = y + dy * l;
    }
    for (int r = 0; r < RAYS; r++) gfx3d_tri(x, y, 0.3f, ex[r], ey[r], 0.3f, ex[r + 1], ey[r + 1], 0.3f, c);
}

static void draw_cones(const Game *g) {
    const Stealth *s = &g->sf.st;
    const Combat *c = &g->cb;
    for (int i = 0; i < s->map.ng; i++) {
        int a = s->g[i].actor;
        if (a < 0 || !c->a[a].alive || s->g[i].st == GS_DOWN || !near_screen(c->a[a].x, c->a[a].y, 0)) continue;
        int alpha = 85 + (int)(80 * s->g[i].meter);   /* B20: 45 was invisible on the dark floor (picture test) */
        uint32_t col = s->g[i].st == GS_ALERT ? col_mix(C_WHITE, C_RED, 0.5f) : s->g[i].st == GS_PATROL ? C_WHITE : col_mix(C_WHITE, C_YELLOW, 0.5f);
        cone(&s->map, c->a[a].x, c->a[a].y, s->g[i].face, GUARD_HALF, GUARD_RANGE, col_a(col, alpha));
    }
    for (int k = 0; k < s->map.ncam; k++) {
        const StCamSpawn *cs = &s->map.cam[k];
        if (!near_screen(cs->x, cs->y, 0)) continue;
        int off = s->cam[k].off != 0;
        if (s->cam[k].off < 0) continue;        /* shut down or destroyed: no cone at all */
        cone(&s->map, cs->x, cs->y, s->cam[k].face, CAM_HALF, CAM_RANGE,
             off ? col_a(C_GREY, 40) : col_a(C_RED, 80 + (int)(80 * s->cam[k].meter)));
    }
}

static void draw_cameras(const Game *g) {
    const Stealth *s = &g->sf.st;
    for (int k = 0; k < s->map.ncam; k++) {
        const StCamSpawn *cs = &s->map.cam[k];
        if (!near_screen(cs->x, cs->y, CAM_H)) continue;
        int dead = s->cam[k].off < 0, blind = s->cam[k].off > 0;
        if (draw_sprites_prop("prop_camera", 0, !dead && !blind, cs->x, cs->y, CAM_H, g->frame)) continue;
        float fx = cosf(s->cam[k].face), fy = sinf(s->cam[k].face);
        gfx3d_box(cs->x, cs->y, CAM_H - 2, 7, 7, 5, dead ? RGBA(50, 50, 60, 255) : RGBA(90, 94, 120, 255));
        gfx3d_box(cs->x + fx * 4, cs->y + fy * 4, CAM_H - 1, 3, 3, 3, dead ? RGBA(40, 40, 40, 255) : blind ? C_GREY : C_RED);
    }
}

/* S13: bodies stay where they fell */
static void draw_bodies(const Game *g) {
    const Stealth *s = &g->sf.st;
    const Combat *c = &g->cb;
    for (int i = 0; i < s->map.ng; i++) {
        int a = s->g[i].actor;
        if (a < 0 || a >= c->n || c->a[a].alive || !near_screen(c->a[a].x, c->a[a].y, 0)) continue;
        gfx3d_disc(c->a[a].x, c->a[a].y, 0.45f, 9, RGBA(60, 10, 20, 150));
        gfx3d_box(c->a[a].x, c->a[a].y, 0, 14, 7, 3, RGBA(70, 60, 70, 255));
    }
}

void draw_stealth_world(const Game *g) {
    const Stealth *s = &g->sf.st;
    if (s_gen != g->sf.floor_gen) { build(&s->map); s_gen = g->sf.floor_gen; }
    cull();
    draw_maze();
    draw_doors(g);
    draw_bodies(g);
    draw_cones(g);
    draw_objectives(g);
    draw_decor(g);
    draw_cameras(g);
}

/* ------------------------------------------------------------------ 2D */

static void bar(float x, float y, float w, float h, float frac, uint32_t c) {
    if (frac < 0) frac = 0;
    if (frac > 1) frac = 1;
    gfx_rect(x - 1, y - 1, w + 2, h + 2, RGBA(0, 0, 0, 170));
    gfx_rect(x, y, w, h, col_a(c, 50));
    gfx_rect(x, y, w * frac, h, c);
}

/* an ui icon centred at x, bottom at y; 0 if the art is missing */
static int icon(const char *name, float x, float y, uint32_t c) {
    int w, h;
    if (!draw_ui_size(name, &w, &h)) return 0;
    return draw_ui(name, 0, x - (float)w / 2, y - (float)h, c);
}

static void draw_guard_marks(const Game *g) {
    const Stealth *s = &g->sf.st;
    const Combat *c = &g->cb;
    for (int i = 0; i < s->map.ng; i++) {
        int a = s->g[i].actor;
        if (a < 0 || !c->a[a].alive) continue;
        const StGuard *gd = &s->g[i];
        float sx, sy;
        gfx_project(c->a[a].x, c->a[a].y, 50, &sx, &sy);
        if (sx < -20 || sx > SCR_W + 20 || sy < -20 || sy > SCR_H + 20) continue;
        if (gd->st == GS_ALERT) {
            if (!icon("icon_alert_spotted", sx, sy - 4, C_WHITE)) gfx_text_c(sx, sy - 14, "!", C_RED, 2);
        } else if (gd->st == GS_SUSPICIOUS || gd->st == GS_SEARCH) {
            if (!icon("icon_alert_suspicious", sx, sy - 4, C_WHITE)) gfx_text_c(sx, sy - 14, "?", C_YELLOW, 2);
        }
        if (gd->st != GS_ALERT && gd->meter > 0.01f)
            bar(sx - 10, sy - 2, 20, 2, gd->meter, gd->meter >= 0.35f ? C_YELLOW : C_WHITE);
    }
    for (int k = 0; k < s->map.ncam; k++) {
        const StCamSpawn *cs = &s->map.cam[k];
        float sx, sy;
        gfx_project(cs->x, cs->y, CAM_H + 10, &sx, &sy);
        if (sx < -20 || sx > SCR_W + 20 || sy < -20 || sy > SCR_H + 20) continue;
        if (s->cam[k].off > 0) {
            char t[16];
            snprintf(t, sizeof(t), "LOOP %d", (int)(s->cam[k].off / 60) + 1);
            gfx_text_c(sx, sy - 8, t, C_DIM, 1);
        } else if (s->cam[k].off < 0) {
            if (!icon("icon_camera_off", sx, sy, C_WHITE)) gfx_text_c(sx, sy - 8, "OFF", C_GREY, 1);
        } else if (s->cam[k].meter > 0.01f) {
            bar(sx - 10, sy - 2, 20, 2, s->cam[k].meter, C_RED);
        }
    }
}

static int obj_need(StObjKind k) { return k == OBJ_SERVER ? 300 : k == OBJ_TERMINAL || k == OBJ_HOSTAGE ? 60 : 1; }
static const char *obj_name(StObjKind k) {
    static const char *const n[] = { "TERMINAL", "VAULT", "HOSTAGE", "SERVER", "KEYCARD", "CACHE" };
    return (int)k >= 0 && (int)k <= OBJ_CACHE ? n[k] : "OBJECTIVE";
}

/* prompts: up at an objective, square behind a guard, the camera hack on the lock */
static void draw_prompts(const Game *g) {
    const Stealth *s = &g->sf.st;
    const Actor *p = &g->cb.a[g->player];
    if (!p->alive) return;
    char t[40];
    float sx, sy;
    int k = sf_obj_near(s, p->x, p->y);
    if (k >= 0) {
        const StObjSpawn *o = &s->map.obj[k];
        gfx_project(o->x, o->y, 34, &sx, &sy);
        int need = obj_need(o->kind);
        snprintf(t, sizeof(t), need > 1 ? "^ HOLD: %s" : "^ %s", obj_name(o->kind));
        gfx_text_c(sx, sy - 10, t, C_YELLOW, 1);
        if (s->obj[k].progress > 0) bar(sx - 18, sy, 36, 3, (float)s->obj[k].progress / (float)need, C_YELLOW);
    }
    int t_actor = sf_takedown_target(s, &g->cb, g->player);
    if (t_actor >= 0) {
        gfx_project(g->cb.a[t_actor].x, g->cb.a[t_actor].y, 44, &sx, &sy);
        gfx_text_c(sx, sy - 22, "[] TAKEDOWN", C_WHITE, 1);
    }
    if (p->lock >= 0 && sf_is_camera(g, p->lock) && p->hack == HACK_NONE) {
        const Actor *c = &g->cb.a[p->lock];
        int h = game_hack_choice(g, g->in.hack_sel);
        gfx_project(c->x, c->y, CAM_H + 18, &sx, &sy);
        if (h != HACK_NONE) snprintf(t, sizeof(t), "^ %s %d", g_hacks[h].name, g_hacks[h].ram);
        else snprintf(t, sizeof(t), "^ ---");
        gfx_text_c(sx, sy - 10, t, p->ram >= g_hacks[h].ram ? RGBA(80, 140, 255, 255) : C_GREY, 1);
    }
}

/* S19: objective line top right, floor, keycard; the alarm bar */
static void draw_objective_panel(const Game *g) {
    const Stealth *s = &g->sf.st;
    char line[40], fl[24];
    sf_objective_line(s, line, sizeof(line));
    snprintf(fl, sizeof(fl), "FLOOR %d/%d", g->sf.level + 1, ST_LEVELS);
    float w = (float)gfx_text_w(line, 1) + 26;
    if (w < 110) w = 110;
    float x = SCR_W - 6 - w, y = 32;
    int pw, ph;
    if (draw_ui_size("hud_obj_panel", &pw, &ph)) draw_ui("hud_obj_panel", 0, SCR_W - 4 - (float)pw, y - 4, C_WHITE);
    else { gfx_rect(x - 4, y - 4, w + 8, 30, C_PANEL); gfx_rect(x - 4, y - 4, 2, 30, C_PINK); }
    const char *ic = s->exit_open ? "icon_obj_exit" : s->map.mission == MIS_CODES ? "icon_obj_code" :
                     s->map.mission == MIS_RESCUE ? "icon_obj_hostage" : "icon_obj_data";
    if (!icon(ic, x + 8, y + 10, C_WHITE)) gfx_rect(x + 3, y + 1, 9, 9, s->exit_open ? C_CYAN : C_YELLOW);
    gfx_text(x + 18, y + 2, line, s->exit_open ? C_CYAN : C_WHITE, 1);
    gfx_text(x + 18, y + 13, fl, C_DIM, 1);
    if (s->has_key && !icon("icon_keycard", SCR_W - 16, y + 22, C_WHITE)) gfx_text(SCR_W - 28, y + 13, "KEY", C_PINK, 1);
    if (s->alarm > 0) {
        float frac = (float)s->alarm / (30.0f * 60.0f);
        int on = (g->frame / 10) % 2;
        gfx_rect(SCR_W / 2 - 62, 52, 124, 16, RGBA(50, 0, 10, 200));
        gfx_text_c(SCR_W / 2, 54, "ALARM", on ? C_RED : C_WHITE, 1);
        gfx_rect(SCR_W / 2 - 58, 64, 116 * (frac > 1 ? 1 : frac), 2, C_RED);
    }
}

/* S20: the tiles seen so far, run-length per row; objectives, cameras and the player */
static void draw_map(const Game *g) {
    const Stealth *s = &g->sf.st;
    const StMap *m = &s->map;
    const float T = 4, x0 = (SCR_W - ST_TW * 4) / 2.0f, y0 = (SCR_H - ST_TH * 4) / 2.0f + 6;
    gfx_rect(0, 0, SCR_W, SCR_H, RGBA(0, 0, 10, 200));
    gfx_rect(x0 - 4, y0 - 4, ST_TW * T + 8, ST_TH * T + 8, RGBA(8, 10, 24, 240));
    gfx_frame(x0 - 4, y0 - 4, ST_TW * T + 8, ST_TH * T + 8, 1, C_PINK);
    gfx_text_c(SCR_W / 2, y0 - 16, "FACILITY MAP", C_PINK, 1);
    for (int y = 0; y < ST_TH; y++) {
        int x = 0;
        while (x < ST_TW) {
            uint8_t t = m->t[y][x];
            uint32_t c = 0;
            if (t & ST_SEEN) {
                int k = ST_KIND(t);
                c = k == ST_WALL ? RGBA(90, 96, 140, 255) : k == ST_DOOR_LOCKED ? C_RED :
                    k == ST_EXIT ? (s->exit_open ? C_CYAN : RGBA(150, 40, 60, 255)) :
                    (t & ST_DARK) ? RGBA(26, 28, 40, 255) : RGBA(44, 48, 66, 255);
            }
            int e = x + 1;
            while (e < ST_TW) {
                uint8_t u = m->t[y][e];
                uint32_t d = 0;
                if (u & ST_SEEN) {
                    int k = ST_KIND(u);
                    d = k == ST_WALL ? RGBA(90, 96, 140, 255) : k == ST_DOOR_LOCKED ? C_RED :
                        k == ST_EXIT ? (s->exit_open ? C_CYAN : RGBA(150, 40, 60, 255)) :
                        (u & ST_DARK) ? RGBA(26, 28, 40, 255) : RGBA(44, 48, 66, 255);
                }
                if (d != c) break;
                e++;
            }
            if (c) gfx_rect(x0 + (float)x * T, y0 + (float)y * T, (float)(e - x) * T, T, c);
            x = e;
        }
    }
    for (int k = 0; k < m->nobj; k++) {
        int tx, ty;
        if (!st_tile_of(m->obj[k].x, m->obj[k].y, &tx, &ty) || !(m->t[ty][tx] & ST_SEEN)) continue;
        if (s->obj[k].done && (m->obj[k].kind == OBJ_KEYCARD || m->obj[k].kind == OBJ_CACHE)) continue;
        uint32_t c = s->obj[k].done ? C_GREY : obj_color(m->obj[k].kind);
        gfx_rect(x0 + (float)tx * T - 1, y0 + (float)ty * T - 1, T + 2, T + 2, c);
    }
    for (int k = 0; k < m->ncam; k++) {
        int tx, ty;
        if (!st_tile_of(m->cam[k].x, m->cam[k].y, &tx, &ty) || !(m->t[ty][tx] & ST_SEEN)) continue;
        gfx_rect(x0 + (float)tx * T, y0 + (float)ty * T, T, T, s->cam[k].off ? C_GREY : C_RED);
    }
    const Actor *p = &g->cb.a[g->player];
    int tx, ty;
    if (st_tile_of(p->x, p->y, &tx, &ty) && (g->frame / 15) % 2 == 0)
        gfx_rect(x0 + (float)tx * T - 1, y0 + (float)ty * T - 1, T + 2, T + 2, C_CYAN);
    char line[40];
    sf_objective_line(s, line, sizeof(line));
    gfx_text_c(SCR_W / 2, y0 + ST_TH * T + 8, line, C_WHITE, 1);
    gfx_text_c(SCR_W / 2, y0 + ST_TH * T + 20, "SELECT: BACK", C_DIM, 1);
}

static void draw_screens(const Game *g) {
    const SfState *f = &g->sf;
    char s[64];
    if (f->phase == SF_DEAD) {
        gfx_rect(0, 0, SCR_W, SCR_H, RGBA(40, 0, 10, 150));
        gfx_text_c(SCR_W / 2, 100, "FLATLINED", C_RED, 3);
        return;
    }
    if (f->phase == SF_FLOOR_DONE) {
        int lv = f->level;
        gfx_rect(0, 0, SCR_W, SCR_H, RGBA(0, 16, 28, 200));
        snprintf(s, sizeof(s), "FLOOR %d CLEAR", lv + 1);
        gfx_text_c(SCR_W / 2, 64, s, C_CYAN, 3);
        gfx_text_c(SCR_W / 2, 110, sf_rating_name(f->rating[lv]), f->rating[lv] == RATE_GHOST ? C_CYAN : f->rating[lv] == RATE_SILENT ? C_WHITE : C_RED, 2);
        snprintf(s, sizeof(s), "BONUS +%d CR   CACHE +%d CR", f->bonus[lv], f->cache[lv]);
        gfx_text_c(SCR_W / 2, 140, s, C_WHITE, 1);
        snprintf(s, sizeof(s), "TAKEDOWNS %d   KILLS %d", f->takedowns, g->kills);
        gfx_text_c(SCR_W / 2, 154, s, C_DIM, 1);
        if (f->timer >= SF_SCREEN_MIN) gfx_text_c(SCR_W / 2, 196, "X: NEXT FLOOR", C_PINK, 1);
        return;
    }
    if (f->phase == SF_REPORT) {
        gfx_rect(0, 0, SCR_W, SCR_H, f->won ? RGBA(0, 16, 28, 220) : RGBA(30, 0, 10, 220));
        gfx_text_c(SCR_W / 2, 40, f->won ? "MISSION COMPLETE" : "MISSION FAILED", f->won ? C_CYAN : C_RED, 3);
        gfx_text_c(SCR_W / 2, 74, "INFILTRATION REPORT", C_PINK, 1);
        for (int k = 0; sf_report_line(f, k, s, sizeof(s)); k++)
            gfx_text(SCR_W / 2 - 110, 96 + (float)k * 14, s, k < ST_LEVELS ? C_WHITE : C_YELLOW, 1);
        snprintf(s, sizeof(s), "TAKEDOWNS %d   KILLS %d", f->takedowns, g->kills);
        gfx_text_c(SCR_W / 2, 96 + (ST_LEVELS + 1) * 14 + 8, s, C_DIM, 1);
        if (f->timer >= SF_SCREEN_MIN) gfx_text_c(SCR_W / 2, 214, "X: TITLE", C_PINK, 1);
    }
}

void draw_stealth_hud(const Game *g) {
    if (g->sf.phase == SF_PLAY) {
        draw_guard_marks(g);
        draw_prompts(g);
        draw_objective_panel(g);
        if (g->sf.map_open) draw_map(g);
    }
    draw_screens(g);
}
