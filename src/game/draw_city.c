/* The open city's picture (CITY_SPEC C33-C37, B23 RENDER). Only reads the Game.
 *
 * Order: ground (visible tile window, one draw per texture), then buildings and sprites back to
 * front in one list (city_view.c cv_order: footprints, screen overlap, the bound page first), with
 * the depth test off, then the 2D HUD and draw_talk. Everything is tinted by vertex colour from the
 * clock (cv_tint): no extra passes. Without a texture or sprite in chrome.pak the same thing is
 * drawn as graybox; without a district (g->city.map NULL) only the player and the HUD.
 * Textured geometry is written into display-list memory (sceGuGetMemory), so the GE reads vertices
 * that are never touched again by the CPU, and every block is written back from the cache. */
#include <pspkernel.h>
#include <pspgu.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "gfx.h"
#include "version.h"
#include "core/log.h"
#include "core/pak.h"
#include "game/anim.h"
#include "game/city_view.h"
#include "game/draw_city.h"
#include "game/draw_sprites.h"
#include "game/draw_talk.h"
#include "game/ui_progress.h"

int draw_sprites_tex_page(const char *name, int *w, int *h);   /* draw_sprites.c (B20) */

#define LIST_CAP     (384 * 1024)    /* gfx.c LIST_BYTES */
#define LIST_KEEP    (48 * 1024)     /* left for the HUD and draw_talk */
#define TILES_MAX    1200            /* the window is at most ~34 x 34 tiles, ~600 of them visible */
#define BLOCKS_MAX   64
#define LIFE_MAX     (LIFE_PEDS_MAX + LIFE_CARS_MAX)
#define REP2         65535           /* two texture repeats in a u16 UV (32768 = one) */
#define MM_TEX       256             /* minimap page: one texel per tile */
#define MM_VIEW      64              /* minimap: 64 x 64 tiles around the player, 1 pixel each */

#define C_BG        RGBA(8, 9, 20, 255)
#define C_WHITE     RGBA(255, 255, 255, 255)
#define C_PINK      RGBA(255, 60, 200, 255)
#define C_CYAN      RGBA(40, 230, 255, 255)
#define C_YELLOW    RGBA(255, 220, 60, 255)
#define C_DIM       RGBA(150, 150, 180, 255)
#define C_RED       RGBA(255, 70, 80, 255)
#define C_RAM       RGBA(80, 140, 255, 255)
#define C_PANEL     RGBA(8, 9, 26, 200)

enum { IT_BLOCK, IT_SPR, IT_BOX, IT_GLOW };

typedef struct {
    int16_t page;
    uint8_t mode;
    float x, y, h, px, py, w, hh;
    int u0, v0, u1, v1;
    uint32_t c;
} Spr;

typedef struct {
    uint8_t kind, see;
    int16_t block;
    Spr s;                          /* IT_SPR */
    float bx, by, bh, bw, bd, bt;   /* IT_BOX: centre, base height, size; IT_GLOW: centre, radius in bw */
    uint32_t bc;
} DrawItem;

static DrawItem s_it[CV_ITEMS_MAX];
static CvItem s_cv[CV_ITEMS_MAX];
static int s_order[CV_ITEMS_MAX];
static int s_n;

typedef struct { int16_t tx, ty; int8_t tex, rot, len; } GTile;
static GTile s_gt[TILES_MAX];

static DrawCityStats s_stats;
static int s_resolved;
static int s_texGround[CV_TEX_COUNT], s_texFacade[8][2], s_texRoof[4], s_glowSpr;
static const CityMap *s_mmMap;
static int s_mmPage = -1;
static uint8_t __attribute__((aligned(16))) s_mmPix[MM_TEX * MM_TEX];
static uint32_t __attribute__((aligned(16))) s_mmClut[256];
static int8_t s_doorIdx[CITY_ENTS_MAX];
static const CityMap *s_doorMap;
#ifdef SHOTS
static LifeSprite s_testLife[LIFE_MAX];
static int s_testLifeN;
void draw_city_test_life(const LifeSprite *s, int n) {
    s_testLifeN = n < LIFE_MAX ? n : LIFE_MAX;
    memcpy(s_testLife, s, sizeof(LifeSprite) * (size_t)s_testLifeN);
}
#endif

void draw_city_stats(DrawCityStats *s) { *s = s_stats; }

/* ------------------------------------------------------------------ colours */

static uint32_t mulc(uint32_t a, uint32_t b) {   /* channel-wise a * b / 255, alpha of a times b */
    uint32_t r = 0;
    for (int s = 0; s < 32; s += 8) r |= ((((a >> s) & 255) * ((b >> s) & 255) + 127) / 255) << s;
    return r;
}
static uint32_t shade(uint32_t c, float k) { return col_scale(c, k); }

static const uint32_t k_groundCol[CV_TEX_COUNT] = {
    RGBA(48, 50, 64, 255), RGBA(48, 50, 64, 255), RGBA(92, 94, 112, 255), RGBA(150, 150, 160, 255),
    RGBA(104, 72, 120, 255), RGBA(62, 46, 64, 255), RGBA(42, 92, 56, 255), RGBA(28, 52, 110, 255),
};
static const uint32_t k_styleCol[8] = {
    RGBA(70, 72, 108, 255), RGBA(96, 60, 74, 255), RGBA(60, 86, 96, 255), RGBA(88, 84, 70, 255),
    RGBA(54, 58, 80, 255), RGBA(110, 96, 120, 255), RGBA(70, 90, 70, 255), RGBA(120, 70, 50, 255),
};
static const uint32_t k_roofCol[4] = {
    RGBA(40, 42, 58, 255), RGBA(66, 44, 44, 255), RGBA(46, 60, 58, 255), RGBA(84, 84, 90, 255),
};

/* ------------------------------------------------------------------ pak lookups */

static void resolve(void) {
    char n[40];
    int w, h;
    for (int t = 0; t < CV_TEX_COUNT; t++) s_texGround[t] = draw_sprites_tex_page(cv_ground_tex_name(t), &w, &h);
    if (s_texGround[CV_TEX_ROAD_LINE] < 0) s_texGround[CV_TEX_ROAD_LINE] = s_texGround[CV_TEX_ROAD];
    for (int s = 0; s < 8; s++) {
        snprintf(n, sizeof(n), "tex_facade_%d_day", s);
        s_texFacade[s][0] = draw_sprites_tex_page(n, &w, &h);
        snprintf(n, sizeof(n), "tex_facade_%d_night", s);
        s_texFacade[s][1] = draw_sprites_tex_page(n, &w, &h);
        if (s_texFacade[s][1] < 0) s_texFacade[s][1] = s_texFacade[s][0];
    }
    for (int r = 0; r < 4; r++) {
        snprintf(n, sizeof(n), "tex_roof_%d", r);
        s_texRoof[r] = draw_sprites_tex_page(n, &w, &h);
    }
    const Pak *p = draw_sprites_pak();
    s_glowSpr = p && pak_find(p, "prop_lamp_glow", PAK_DIR_NONE) != 0;
    int ng = 0, nf = 0;
    for (int t = 0; t < CV_TEX_COUNT; t++) ng += s_texGround[t] >= 0;
    for (int s = 0; s < 8; s++) nf += s_texFacade[s][0] >= 0;
    LOG_I("city: %d of %d ground textures, %d of 8 facade sets in the pak%s", ng, CV_TEX_COUNT, nf, p ? "" : " (no pak: graybox)");
    s_resolved = 1;
}

/* a pak frame as a billboard: anchored at the feet (characters, mirror as anim.c) or as a prop
 * (bottom of the cell = the footprint's near corner, lowered by a quarter cell; lift) */
static int spr_make(Spr *d, const PakSprite *s, int k, int mirror, float x, float y, float h, int prop, uint32_t c, int mode) {
    const Pak *p = draw_sprites_pak();
    const PakFrame *f = p && s ? pak_frame(p, s, k) : 0;
    if (!f || f->w == 0) return 0;
    int page = draw_sprites_gu_page(f->page);
    if (page < 0) return 0;
    float lift = prop && h <= 0 ? (float)s->cell_w / 4 : 0;
    float cx = mirror ? -(float)(s->cell_w - s->ax) : -(float)s->ax, cy = -(float)(s->ay + 1) + lift;
    d->page = (int16_t)page; d->mode = (uint8_t)mode;
    d->x = x; d->y = y; d->h = h;
    d->px = cx + (float)(mirror ? s->cell_w - f->ox - f->w : f->ox);
    d->py = cy + (float)f->oy;
    d->w = f->w; d->hh = f->h;
    d->u0 = mirror ? f->u + f->w : f->u; d->u1 = mirror ? f->u : f->u + f->w;
    d->v0 = f->v; d->v1 = f->v + f->h;
    d->c = c;
    return 1;
}

static const PakSprite *find(const char *name, int dir) {
    const Pak *p = draw_sprites_pak();
    return p && name ? pak_find(p, name, dir) : 0;
}

static int frames_cb(void *ctx, const char *name, int dir) {
    (void)ctx;
    const PakSprite *s = find(name, dir);
    return s ? s->n_frames : 0;
}

/* ------------------------------------------------------------------ the item list */

static DrawItem *add_spr(const CvCam *cam, const Spr *s) {
    if (s_n >= CV_ITEMS_MAX) return 0;
    CvItem *v = &s_cv[s_n];
    cv_item_sprite(cam, s->x, s->y, s->h, s->px, s->py, s->w, s->hh, s->page, v);
    if (v->sx1 < 0 || v->sx0 > SCR_W || v->sy1 < 0 || v->sy0 > SCR_H) return 0;
    DrawItem *it = &s_it[s_n++];
    it->kind = IT_SPR;
    it->s = *s;
    return it;
}

static void add_box(const CvCam *cam, float x, float y, float h, float w, float d, float tall, uint32_t c) {
    if (s_n >= CV_ITEMS_MAX) return;
    CvItem *v = &s_cv[s_n];
    cv_item_block(cam, x - w / 2, y - d / 2, x + w / 2, y + d / 2, h + tall, -1, v);
    if (v->sx1 < 0 || v->sx0 > SCR_W || v->sy1 < 0 || v->sy0 > SCR_H) return;
    v->x0 = v->x1 = x; v->y0 = v->y1 = y;   /* sorted like a sprite standing there */
    DrawItem *it = &s_it[s_n++];
    it->kind = IT_BOX;
    it->bx = x; it->by = y; it->bh = h; it->bw = w; it->bd = d; it->bt = tall; it->bc = c;
}

static void add_glow(const CvCam *cam, float x, float y, float r, uint32_t c) {
    if (s_n >= CV_ITEMS_MAX) return;
    CvItem *v = &s_cv[s_n];
    cv_item_sprite(cam, x, y, 0, -r * 1.2f, -r * 0.7f, r * 2.4f, r * 1.4f, -1, v);
    v->key -= 0.01f;   /* on the ground: under whatever stands at the same point */
    DrawItem *it = &s_it[s_n++];
    it->kind = IT_GLOW;
    it->bx = x; it->by = y; it->bw = r; it->bc = c;
}

/* a prop or NPC from the pak, else a graybox */
static void add_prop(const CvCam *cam, const char *name, int dir, int frame_div, float x, float y, float h, uint32_t c, int mode,
                     uint32_t tick, int fixed_frame, float bw, float bt, uint32_t bc) {
    const PakSprite *s = find(name, dir);
    if (s && s->n_frames > 0) {
        int k = fixed_frame >= 0 ? (fixed_frame < s->n_frames ? fixed_frame : s->n_frames - 1)
                                 : frame_div > 0 ? (int)((tick / (uint32_t)frame_div) % (uint32_t)s->n_frames) : 0;
        Spr d;
        if (spr_make(&d, s, k, 0, x, y, h, dir == PAK_DIR_NONE, c, mode)) { add_spr(cam, &d); return; }
    }
    if (bt > 0) add_box(cam, x, y, h, bw, bw, bt, mulc(bc, c | 0xFF000000u));
}

/* ------------------------------------------------------------------ ground */

static void draw_ground(const CityMap *m, const CvCam *cam, uint32_t tint) {
    int x0, y0, x1, y1, n = 0, count[CV_TEX_COUNT] = { 0 };
    cv_tile_window(cam, &x0, &y0, &x1, &y1);
    for (int ty = y0; ty <= y1; ty++) {
        int last = -1;
        for (int tx = x0; tx <= x1 && n < TILES_MAX; tx++) {
            if (!cv_tile_visible(cam, tx, ty)) { last = -1; continue; }
            int rot, t = cv_ground_variant(m, tx, ty, &rot);
            if (t < 0) { last = -1; continue; }
            s_stats.tiles++;
            /* a run along x: two tiles per textured quad (u up to two repeats), any length untextured */
            if (last >= 0 && s_gt[last].tex == t && s_gt[last].rot == rot && s_gt[last].tx + s_gt[last].len == tx &&
                (s_texGround[t] < 0 ? s_gt[last].len < 100 : rot == 0 && s_gt[last].len < 2)) {
                s_gt[last].len++;
                continue;
            }
            s_gt[n].tx = (int16_t)tx; s_gt[n].ty = (int16_t)ty; s_gt[n].tex = (int8_t)t; s_gt[n].rot = (int8_t)rot; s_gt[n].len = 1;
            last = n++;
            count[t]++;
        }
    }
    int textured = 0;
    for (int t = 0; t < CV_TEX_COUNT; t++) if (s_texGround[t] >= 0) textured += count[t];
    TVtx3 *mem = 0;
    int bytes = textured * 6 * (int)sizeof(TVtx3);
    if (textured > 0 && sceGuCheckList() + bytes < LIST_CAP - LIST_KEEP) mem = (TVtx3 *)sceGuGetMemory(bytes);
    int start[CV_TEX_COUNT], fill[CV_TEX_COUNT], at = 0;
    for (int t = 0; t < CV_TEX_COUNT; t++) { start[t] = fill[t] = at; if (s_texGround[t] >= 0) at += count[t] * 6; }
    for (int i = 0; i < n; i++) {
        const GTile *g = &s_gt[i];
        float gx0 = (float)g->tx * CITY_TILE, gy0 = (float)g->ty * CITY_TILE;
        float gx1 = gx0 + (float)g->len * CITY_TILE, gy1 = gy0 + CITY_TILE;
        if (s_texGround[g->tex] < 0 || !mem) {   /* graybox ground: a flat colour */
            gfx3d_quad_flat(gx0, gy0, 0, gx1 - gx0, CITY_TILE, mulc(k_groundCol[g->tex], tint));
            continue;
        }
        float px[4] = { gx0, gx1, gx1, gx0 }, py[4] = { gy0, gy0, gy1, gy1 };
        uint16_t uu[4], vv[4];
        for (int k = 0; k < 4; k++) {
            int u, v;
            cv_rot_uv(g->rot, k, &u, &v);
            int us = u * g->len * 32768;
            uu[k] = (uint16_t)(us > REP2 ? REP2 : us);
            vv[k] = (uint16_t)(v * 32768);
        }
        TVtx3 *v = mem + fill[g->tex];
        static const int8_t tri[6] = { 0, 1, 2, 0, 2, 3 };
        for (int k = 0; k < 6; k++) gfx_tvtx(&v[k], px[tri[k]], py[tri[k]], 0, uu[tri[k]], vv[tri[k]], tint);
        fill[g->tex] += 6;
    }
    if (!mem) return;
    sceKernelDcacheWritebackRange(mem, (unsigned)bytes);
    for (int t = 0; t < CV_TEX_COUNT; t++)
        if (s_texGround[t] >= 0 && fill[t] > start[t]) gfx_static_tex(s_texGround[t], mem + start[t], fill[t] - start[t]);
}

/* ------------------------------------------------------------------ buildings */

/* one quad of the box from (ax, ay) to (bx, by) (left to right on screen), heights h0..h1, as
 * textured triangles; UVs: u from 0 over the length, v from the bottom (texture bottom row at h0) */
static TVtx3 *face_quad(TVtx3 *v, float ax, float ay, float bx, float by, float h0, float h1, float len, uint32_t c) {
    int us = (int)(len / CV_FACADE_REP * 32768.0f), vs = (int)((h1 - h0) / CV_FACADE_REP * 32768.0f);
    uint16_t u1 = (uint16_t)(us > REP2 ? REP2 : us), vt = (uint16_t)(REP2 - (vs > REP2 ? REP2 : vs));
    gfx_tvtx(&v[0], ax, ay, h0, 0, REP2, c); gfx_tvtx(&v[1], bx, by, h0, u1, REP2, c); gfx_tvtx(&v[2], bx, by, h1, u1, vt, c);
    gfx_tvtx(&v[3], ax, ay, h0, 0, REP2, c); gfx_tvtx(&v[4], bx, by, h1, u1, vt, c); gfx_tvtx(&v[5], ax, ay, h1, 0, vt, c);
    return v + 6;
}

static int pieces(float len) { int n = (int)(len / (2 * CV_FACADE_REP) + 0.999f); return n < 1 ? 1 : n; }

/* a facade from (ax, ay) to (bx, by), split into two-repeat pieces both ways */
static TVtx3 *facade(TVtx3 *v, float ax, float ay, float bx, float by, float H, uint32_t c) {
    float len = sqrtf((bx - ax) * (bx - ax) + (by - ay) * (by - ay));
    int nu = pieces(len), nv = pieces(H);
    for (int i = 0; i < nu; i++) {
        float t0 = (float)i * 2 * CV_FACADE_REP, t1 = t0 + 2 * CV_FACADE_REP;
        if (t1 > len) t1 = len;
        float pax = ax + (bx - ax) * t0 / len, pay = ay + (by - ay) * t0 / len, pbx = ax + (bx - ax) * t1 / len, pby = ay + (by - ay) * t1 / len;
        for (int j = 0; j < nv; j++) {
            float h0 = (float)j * 2 * CV_FACADE_REP, h1 = h0 + 2 * CV_FACADE_REP;
            if (h1 > H) h1 = H;
            v = face_quad(v, pax, pay, pbx, pby, h0, h1, t1 - t0, c);
        }
    }
    return v;
}

static void flat_face(float ax, float ay, float bx, float by, float h0, float h1, uint32_t c) {
    gfx3d_tri(ax, ay, h0, bx, by, h0, bx, by, h1, c);
    gfx3d_tri(ax, ay, h0, bx, by, h1, ax, ay, h1, c);
}

/* graybox windows at night: one lit band per floor */
static void night_bands(float ax, float ay, float bx, float by, float H, uint32_t c) {
    float len = sqrtf((bx - ax) * (bx - ax) + (by - ay) * (by - ay));
    if (len < 12) return;
    float ix = (bx - ax) / len * 4, iy = (by - ay) / len * 4;
    for (float f = 6; f + 6 < H; f += 22) flat_face(ax + ix, ay + iy, bx - ix, by - iy, f, f + 4, c);
}

static void draw_block(const CityMap *m, int bi, int see, uint32_t tint, int lights, uint32_t tick) {
    const CityBlock *b = &m->block[bi];
    float x0 = (float)b->x * CITY_TILE, y0 = (float)b->y * CITY_TILE;
    float x1 = x0 + (float)b->w * CITY_TILE, y1 = y0 + (float)b->h * CITY_TILE, H = (float)b->height;
    int style = b->style & 7, roof = b->roof & 3;
    int a = see ? CV_SEE_ALPHA : 255;
    int page = s_texFacade[style][lights ? 1 : 0];
    /* lit night facades keep their windows bright: half way to white */
    uint32_t lit = lights && page >= 0 ? col_mix(tint, C_WHITE, 0.5f) : tint;
    uint32_t cy = col_a(shade(lit, 0.95f), a), cx = col_a(shade(lit, 0.74f), a);
    if (page >= 0) {
        int quads = pieces(x1 - x0) * pieces(H) + pieces(y1 - y0) * pieces(H);
        int bytes = quads * 6 * (int)sizeof(TVtx3);
        if (sceGuCheckList() + bytes < LIST_CAP - LIST_KEEP) {
            TVtx3 *v = (TVtx3 *)sceGuGetMemory(bytes), *e = v;
            e = facade(e, x0, y1, x1, y1, H, cy);   /* +y face, left to right on screen */
            e = facade(e, x1, y1, x1, y0, H, cx);   /* +x face */
            sceKernelDcacheWritebackRange(v, (unsigned)bytes);
            gfx_static_tex(page, v, (int)(e - v));
        }
    } else {
        uint32_t base = k_styleCol[style];
        flat_face(x0, y1, x1, y1, 0, H, col_a(mulc(shade(base, 0.95f), tint), a));
        flat_face(x1, y1, x1, y0, 0, H, col_a(mulc(shade(base, 0.74f), tint), a));
        if (lights) {
            uint32_t win = col_a(RGBA(255, 214, 120, 255), a * 3 / 4);
            night_bands(x0, y1 + 0.2f, x1, y1 + 0.2f, H, win);
            night_bands(x1 + 0.2f, y1, x1 + 0.2f, y0, H, col_scale(win, 0.85f));
        }
    }
    int rp = s_texRoof[roof];
    uint32_t rc = col_a(tint, a);
    if (rp >= 0 && sceGuCheckList() + 4096 < LIST_CAP - LIST_KEEP) {
        /* Build 23: roof 3 is a helipad mark, drawn once over the whole roof instead of repeated */
        int one = roof == 3, nx = one ? 1 : pieces(x1 - x0), ny = one ? 1 : pieces(y1 - y0);
        int bytes = nx * ny * 6 * (int)sizeof(TVtx3);
        TVtx3 *v = (TVtx3 *)sceGuGetMemory(bytes), *e = v;
        for (int i = 0; i < nx; i++)
            for (int j = 0; j < ny; j++) {
                float ax = x0 + (float)i * 2 * CV_ROOF_REP, bx = ax + 2 * CV_ROOF_REP, ay = y0 + (float)j * 2 * CV_ROOF_REP, by = ay + 2 * CV_ROOF_REP;
                if (bx > x1 || one) bx = x1;
                if (by > y1 || one) by = y1;
                uint16_t u = one ? 32767 : (uint16_t)((bx - ax) / CV_ROOF_REP * 32767.0f), w = one ? 32767 : (uint16_t)((by - ay) / CV_ROOF_REP * 32767.0f);
                gfx_tvtx(&e[0], ax, ay, H, 0, 0, rc); gfx_tvtx(&e[1], bx, ay, H, u, 0, rc); gfx_tvtx(&e[2], bx, by, H, u, w, rc);
                gfx_tvtx(&e[3], ax, ay, H, 0, 0, rc); gfx_tvtx(&e[4], bx, by, H, u, w, rc); gfx_tvtx(&e[5], ax, by, H, 0, w, rc);
                e += 6;
            }
        sceKernelDcacheWritebackRange(v, (unsigned)bytes);
        gfx_static_tex(rp, v, (int)(e - v));
    } else {
        gfx3d_quad_flat(x0, y0, H, x1 - x0, y1 - y0, col_a(mulc(k_roofCol[roof], tint), a));
        gfx3d_line(x0, y1 - 0.6f, x1, y1 - 0.6f, H + 0.1f, 1.2f, col_a(mulc(shade(k_roofCol[roof], 1.6f), tint), a));
    }
    if (b->sign) {   /* C34: the neon sign on the camera-facing facade, its _off picture by day */
        char off[40];
        const PakSprite *s = 0;
        if (!lights) { snprintf(off, sizeof(off), "%s_off", b->sign); s = find(off, PAK_DIR_NONE); }
        if (!s) s = find(b->sign, PAK_DIR_NONE);
        float hs = H * 0.5f;
        if (hs > 60) hs = 60;
        if (hs < 10) hs = 10;
        float sx = b->w >= b->h ? (x0 + x1) / 2 : x1 + 0.5f, sy = b->w >= b->h ? y1 + 0.5f : (y0 + y1) / 2;
        Spr d;
        uint32_t c = lights ? C_WHITE : tint;
        int k = s && s->n_frames > 1 && lights ? (int)((tick / 12u) % (uint32_t)s->n_frames) : 0;
        if (s && spr_make(&d, s, k, 0, sx, sy, hs, 1, col_a(c, a), see ? GFX_SPR_BLEND : GFX_SPR_OPAQUE))
            gfx_billboard(d.page, d.x, d.y, d.h, d.px, d.py, d.w, d.hh, d.u0, d.v0, d.u1, d.v1, d.c, d.mode);
        else if (lights) {   /* graybox neon: a bright bar along the facade */
            uint32_t nc = col_a(style & 1 ? C_PINK : C_CYAN, a);
            if (b->w >= b->h) flat_face(sx - 14, y1 + 0.4f, sx + 14, y1 + 0.4f, hs, hs + 5, nc);
            else flat_face(x1 + 0.4f, sy + 14, x1 + 0.4f, sy - 14, hs, hs + 5, nc);
        }
    }
}

/* graybox box: the three faces the camera sees */
static void draw_box(const DrawItem *it) {
    float x0 = it->bx - it->bw / 2, x1 = it->bx + it->bw / 2, y0 = it->by - it->bd / 2, y1 = it->by + it->bd / 2;
    float h0 = it->bh, h1 = it->bh + it->bt;
    flat_face(x0, y1, x1, y1, h0, h1, shade(it->bc, 0.8f));
    flat_face(x1, y1, x1, y0, h0, h1, shade(it->bc, 0.6f));
    gfx3d_quad_flat(x0, y0, h1, it->bw, it->bd, it->bc);
}

/* ------------------------------------------------------------------ entities, life, player */

static int flag_cb(void *ctx, const char *name) { return world_flag((const CityWorld *)ctx, name); }

static void door_order(const CityMap *m) {
    if (s_doorMap == m) return;
    int k = 0;
    for (int i = 0; i < m->nents && i < CITY_ENTS_MAX; i++) s_doorIdx[i] = (int8_t)(m->ent[i].kind == CE_DOOR && k < WORLD_DOORS_MAX ? k++ : -1);
    s_doorMap = m;
}

static int bit(const uint8_t *bits, int i, int max) { return i >= 0 && i < max && (bits[i >> 3] >> (i & 7)) & 1; }

static void add_entities(const Game *g, const CityMap *m, const CvCam *cam, uint32_t tint, int lights) {
    const CityWorld *w = &g->run.meta.city;
    int hour = world_hour(w), target = jobs_active_target(g);
    uint32_t t = g->frame;
    door_order(m);
    for (int i = 0; i < m->nents; i++) {
        const CityEnt *e = &m->ent[i];
        float x = e->x, y = e->y;
        if (fabsf(x - g->cam_x) + fabsf(y - g->cam_y) > 640) continue;   /* far off screen: skip early */
        if (e->kind == CE_SPAWN || !city_ent_present(e, hour, flag_cb, (void *)w)) continue;
        switch (e->kind) {
        case CE_NPC: case CE_VENDOR: {
            char base[32];
            int d = cv_split_dir(e->sprite, base, sizeof(base));
            const char *nm = d != PAK_DIR_NONE ? base : e->sprite;
            const PakSprite *s = find(nm, d != PAK_DIR_NONE ? d : PAK_DIR_S);
            if (!s) s = find(e->sprite, PAK_DIR_NONE);
            Spr sp;
            if (s && spr_make(&sp, s, (int)((t / 10u + (uint32_t)i * 7u) % (uint32_t)s->n_frames), 0, x, y, 0, 0, tint, GFX_SPR_OPAQUE))
                add_spr(cam, &sp);
            else add_box(cam, x, y, 0, 10, 10, 26, mulc(e->kind == CE_NPC ? C_YELLOW : RGBA(255, 150, 60, 255), tint));
            break;
        }
        case CE_ENTRANCE: {
            uint32_t c = i == target ? C_YELLOW : e->target == CT_HIDEOUT ? C_PINK : C_CYAN;
            if (!find("prop_entrance_marker", PAK_DIR_NONE)) { add_glow(cam, x, y, i == target ? 14 : 10, col_a(c, 150)); break; }
            add_prop(cam, "prop_entrance_marker", PAK_DIR_NONE, 8, x, y, 0, c, GFX_SPR_ADD, t, -1, 0, 0, 0);
            break;
        }
        case CE_TERMINAL:
            add_prop(cam, e->sprite ? e->sprite : "prop_terminal", PAK_DIR_NONE, 16, x, y, 0, tint, GFX_SPR_OPAQUE, t, -1, 10, 24, RGBA(70, 90, 140, 255));
            break;
        case CE_JOBBOARD:
            add_prop(cam, e->sprite ? e->sprite : "prop_jobboard", PAK_DIR_NONE, 16, x, y, 0, tint, GFX_SPR_OPAQUE, t, -1, 20, 30, RGBA(40, 150, 140, 255));
            break;
        case CE_CAMERA:
            add_prop(cam, e->sprite ? e->sprite : "prop_camera", PAK_DIR_NONE, 0, x, y, 34, tint, GFX_SPR_OPAQUE, t, 0, 0, 0, 0);
            if (!find(e->sprite ? e->sprite : "prop_camera", PAK_DIR_NONE)) add_box(cam, x, y, 30, 5, 5, 5, mulc(RGBA(150, 160, 190, 255), tint));
            break;
        case CE_DOOR: {
            int open = s_doorIdx[i] >= 0 && bit(w->doors, s_doorIdx[i], WORLD_DOORS_MAX);
            add_prop(cam, e->sprite ? e->sprite : "prop_door_locked", PAK_DIR_NONE, 0, x, y, 0, tint, GFX_SPR_OPAQUE, t, open, 14, 28,
                     open ? RGBA(60, 200, 120, 255) : RGBA(200, 50, 60, 255));
            break;
        }
        case CE_SHARD: {
            if (bit(w->shards, e->a, WORLD_SHARDS_MAX)) break;
            float bob = 5 + 2 * sinf((float)t * 0.08f + (float)i);
            if (find("prop_shard", PAK_DIR_NONE)) add_prop(cam, "prop_shard", PAK_DIR_NONE, 8, x, y, bob, C_WHITE, GFX_SPR_OPAQUE, t, -1, 0, 0, 0);
            else { add_glow(cam, x, y, 6, col_a(C_CYAN, 140)); add_box(cam, x, y, bob, 4, 4, 5, C_CYAN); }
            break;
        }
        case CE_PROP: {
            const char *nm = e->sprite ? e->sprite : "prop_crate_a";
            add_prop(cam, nm, PAK_DIR_NONE, 16, x, y, 0, tint, GFX_SPR_OPAQUE, t, -1, 8, 18, RGBA(90, 92, 110, 255));
            if (lights && strstr(nm, "lamp") && !strstr(nm, "glow")) {   /* C34: street lamps glow at night */
                if (s_glowSpr) add_prop(cam, "prop_lamp_glow", PAK_DIR_NONE, 0, x, y, 0, RGBA(255, 220, 160, 200), GFX_SPR_ADD, t, -1, 0, 0, 0);
                else add_glow(cam, x, y, 22, RGBA(255, 200, 110, 70));
            }
            break;
        }
        default: break;
        }
    }
}

static void add_life(const Game *g, const CvCam *cam, uint32_t tint) {
    LifeSprite buf[LIFE_MAX];
    int n = life_drawables(g, buf, LIFE_MAX);
#ifdef SHOTS
    if (n == 0 && s_testLifeN > 0) { memcpy(buf, s_testLife, sizeof(LifeSprite) * (size_t)s_testLifeN); n = s_testLifeN; }
#endif
    for (int i = 0; i < n; i++) {
        const LifeSprite *l = &buf[i];
        CvRef r;
        if (!cv_life_ref(cam, l, &r)) continue;
        const PakSprite *s = 0;
        int dir = r.dir, mirror = r.mirror;
        for (int k = 0; k < 5 && !s; k++) {   /* a direction that is drawn (anim.c's fallback order) */
            int d = anim_dir_fallback(r.dir, k);
            if (d && (s = find(r.name, d)) != 0) { dir = d; mirror = r.mirror && d != PAK_DIR_S && d != PAK_DIR_N; }
        }
        if (!s && !l->car && !l->moving) {   /* no idle strip: the walk's first frame */
            char wn[40];
            snprintf(wn, sizeof(wn), "%s_walk", l->sprite);
            s = find(wn, PAK_DIR_S);
            dir = PAK_DIR_S; mirror = 0;
        }
        (void)dir;
        Spr sp;
        int k = 0;
        if (s && s->n_frames > 1) k = (int)((g->frame / (l->car ? 6u : l->moving ? 8u : 14u) + (uint32_t)i * 3u) % (uint32_t)s->n_frames);
        if (s && l->car && !l->moving) k = 0;
        if (s && spr_make(&sp, s, k, mirror, l->x, l->y, l->h, 0, tint, GFX_SPR_OPAQUE)) { add_spr(cam, &sp); continue; }
        if (l->car) {
            int along_x = fabsf(cosf(l->face)) >= fabsf(sinf(l->face));
            uint32_t h = (uint32_t)l->sprite[strlen(l->sprite) - 1] * 2654435761u;
            add_box(cam, l->x, l->y, l->h, along_x ? 30 : 16, 10, 12, mulc(RGBA(80 + (h >> 25), 60 + ((h >> 18) & 63), 120, 255), tint));
            /* 16 x 30 when along y: add_box is square in w; keep it compact */
        } else {
            uint32_t h = (uint32_t)l->sprite[strlen(l->sprite) - 1] * 40503u;
            add_box(cam, l->x, l->y, l->h, 7, 7, 22, mulc(RGBA(110 + (h & 63), 100 + ((h >> 6) & 63), 120 + ((h >> 3) & 63), 255), tint));
        }
    }
}

static void add_player(const Game *g, const CvCam *cam, uint32_t tint) {
    const Actor *a = &g->cb.a[g->player];
    AnimCtx c;
    memset(&c, 0, sizeof(c));
    c.set = ANIM_SET_PLAYER;
    c.moving = a->mx * a->mx + a->my * a->my > 0.04f;
    c.dead_t = -1;
    c.tick = g->frame;
    float sx, sy;
    cv_screen_dir(cam, a->face_x, a->face_y, &sx, &sy);
    AnimPick p;
    Spr sp;
    const PakSprite *s;
    if (draw_sprites_pak() && anim_pick(a, &c, sx, sy, frames_cb, 0, &p) && (s = find(p.name, p.dir)) != 0 &&
        spr_make(&sp, s, p.frame, p.mirror, a->x, a->y, 0, 0, col_mix(tint, C_WHITE, 0.35f), GFX_SPR_OPAQUE)) {
        add_spr(cam, &sp);
        return;
    }
    add_box(cam, a->x, a->y, 0, 10, 10, 26, C_CYAN);
}

/* ------------------------------------------------------------------ minimap (cached at city entry) */

static void minimap_build(const CityMap *m) {
    static const uint32_t pal[16] = {
        RGBA(8, 9, 20, 200), RGBA(56, 58, 76, 255), RGBA(110, 112, 132, 255), RGBA(170, 170, 180, 255),
        RGBA(120, 80, 140, 255), RGBA(70, 50, 72, 255), RGBA(40, 110, 60, 255), RGBA(30, 60, 140, 255),
        RGBA(200, 60, 170, 255), RGBA(170, 70, 160, 255), RGBA(150, 80, 190, 255), RGBA(190, 90, 140, 255),
        RGBA(130, 70, 170, 255), RGBA(210, 100, 190, 255), RGBA(160, 60, 120, 255), RGBA(190, 80, 200, 255),
    };
    memset(s_mmPix, 0, sizeof(s_mmPix));
    memset(s_mmClut, 0, sizeof(s_mmClut));
    for (int k = 0; k < 16; k++) s_mmClut[k] = pal[k];
    for (int y = 0; y < CITY_TH; y++)
        for (int x = 0; x < CITY_TW; x++) {
            int g = m->g[y][x];
            int v = g >= 0 && g < CG_COUNT ? g : 0;   /* CityGround order = palette order */
            s_mmPix[((x >> 4) + (y >> 3) * (MM_TEX / 16)) * 128 + (x & 15) + (y & 7) * 16] = (uint8_t)v;
        }
    for (int i = 0; i < m->nblocks; i++) {
        const CityBlock *b = &m->block[i];
        for (int y = b->y; y < b->y + b->h && y < CITY_TH; y++)
            for (int x = b->x; x < b->x + b->w && x < CITY_TW; x++)
                if (x >= 0 && y >= 0) s_mmPix[((x >> 4) + (y >> 3) * (MM_TEX / 16)) * 128 + (x & 15) + (y & 7) * 16] = (uint8_t)(8 + (b->style & 7));
    }
    sceKernelDcacheWritebackRange(s_mmPix, sizeof(s_mmPix));
    sceKernelDcacheWritebackRange(s_mmClut, sizeof(s_mmClut));
    if (s_mmPage < 0) s_mmPage = gfx_page_add(8, MM_TEX, MM_TEX, s_mmPix, sizeof(s_mmPix), s_mmClut, 256, 0);
    s_mmMap = m;
    LOG_I("city: minimap of %s built (page %d)", m->name ? m->name : "?", s_mmPage);
}

static void minimap(const Game *g, const CityMap *m) {
    if (s_mmMap == 0) minimap_build(m);   /* once: a page added to VRAM is never rewritten */
    const float X = SCR_W - MM_VIEW - 6, Y = 6;
    const Actor *p = &g->cb.a[g->player];
    int ptx = (int)(p->x / CITY_TILE), pty = (int)(p->y / CITY_TILE);
    int u0 = ptx - MM_VIEW / 2, v0 = pty - MM_VIEW / 2;
    if (u0 < 0) u0 = 0;
    if (v0 < 0) v0 = 0;
    if (u0 > CITY_TW - MM_VIEW) u0 = CITY_TW - MM_VIEW;
    if (v0 > CITY_TH - MM_VIEW) v0 = CITY_TH - MM_VIEW;
    gfx_rect(X - 2, Y - 2, MM_VIEW + 4, MM_VIEW + 4, C_PANEL);
    if (s_mmPage >= 0 && s_mmMap == m) gfx_sprite2d(s_mmPage, X, Y, MM_VIEW, MM_VIEW, u0, v0, u0 + MM_VIEW, v0 + MM_VIEW, C_WHITE);
    gfx_frame(X - 2, Y - 2, MM_VIEW + 4, MM_VIEW + 4, 1, C_PINK);
    int tg = jobs_active_target(g);
    if (tg >= 0 && tg < m->nents) {
        float tx = (float)m->ent[tg].x / CITY_TILE - (float)u0, ty = (float)m->ent[tg].y / CITY_TILE - (float)v0;
        if (tx < 0) tx = 0;
        if (ty < 0) ty = 0;
        if (tx > MM_VIEW - 1) tx = MM_VIEW - 1;
        if (ty > MM_VIEW - 1) ty = MM_VIEW - 1;
        if ((g->frame / 15) % 2) gfx_rect(X + tx - 1, Y + ty - 1, 3, 3, C_YELLOW);
    }
    gfx_rect(X + (float)(ptx - u0) - 1, Y + (float)(pty - v0) - 1, 3, 3, C_CYAN);
}

/* ------------------------------------------------------------------ HUD */

static void hud(const Game *g, const CityMap *m, const CvCam *cam, int lights) {
    const CityWorld *w = &g->run.meta.city;
    const Actor *p = &g->cb.a[g->player];
    char s[64], clk[6];
    /* clock with sun / moon, RAM pips, heat */
    cv_clock(w->minute, clk);
    gfx_grad(4, 4, 136, 44 + (w->heat > 0 ? 12 : 0), RGBA(10, 12, 30, 200), RGBA(10, 12, 30, 120));
    gfx_rect(4, 4, 2, 44 + (w->heat > 0 ? 12 : 0), C_PINK);
    if (lights) { gfx_disc(18, 15, 6, RGBA(220, 225, 255, 255)); gfx_disc(21, 13, 5, RGBA(14, 16, 36, 255)); }
    else { gfx_glow(18, 15, 11, RGBA(255, 200, 60, 120)); gfx_disc(18, 15, 5, C_YELLOW); }
    gfx_text(30, 9, clk, C_WHITE, 2);
    snprintf(s, sizeof(s), "DAY %d", (int)w->day + 1);
    gfx_text(96, 12, s, C_DIM, 1);
    gfx_text(10, 28, "RAM", C_RAM, 1);
    int rmax = p->ram_max > 0 ? p->ram_max : 10;
    if (rmax > 16) rmax = 16;
    float pw = 80.0f / (float)rmax;
    for (int k = 0; k < rmax; k++) gfx_rect(34 + (float)k * pw, 28, pw - 2, 7, k < p->ram ? C_RAM : col_a(C_RAM, 50));
    if (w->heat > 0) {
        gfx_text(10, 42, "HEAT", C_RED, 1);
        gfx_rect(40, 42, 74, 6, RGBA(60, 10, 20, 200));
        gfx_rect(40, 42, 74.0f * (float)w->heat / 100.0f, 6, w->heat >= 100 && (g->frame / 8) % 2 ? C_WHITE : C_RED);
    }
    if (m) minimap(g, m);
    /* C18: the active job and its marker (an edge arrow off screen) */
    const char *title = jobs_active_title(g);
    int tg = jobs_active_target(g);
    if (title) {
        snprintf(s, sizeof(s), "JOB  %s", title);
        float tw = (float)gfx_text_w(s, 1);
        gfx_rect(SCR_W / 2 - tw / 2 - 8, 4, tw + 16, 13, C_PANEL);
        gfx_text_c(SCR_W / 2, 7, s, C_YELLOW, 1);
    }
    if (m && tg >= 0 && tg < m->nents) {
        float sx, sy, ax, ay, dx, dy;
        cv_project(cam, m->ent[tg].x, m->ent[tg].y, 44, &sx, &sy);
        if (cv_edge_arrow(sx, sy, 14, &ax, &ay, &dx, &dy)) {
            float nx = -dy, ny = dx;
            gfx_tri(ax + dx * 9, ay + dy * 9, ax - dx * 5 + nx * 7, ay - dy * 5 + ny * 7, ax - dx * 5 - nx * 7, ay - dy * 5 - ny * 7,
                    (g->frame / 10) % 2 ? C_YELLOW : RGBA(255, 160, 40, 255));
        } else {
            float bob = 3 * sinf((float)g->frame * 0.12f);
            gfx_tri(sx - 6, sy - 10 + bob, sx + 6, sy - 10 + bob, sx, sy + bob, C_YELLOW);
        }
    }
    /* the interact prompt over the thing in reach */
    int near = g->city.near;
    const char *pr = m && near >= 0 && near < m->nents && g->city.screen == CITY_SCR_NONE && !g->city.dlg.active ? city_prompt(g, near) : 0;
    if (pr) {
        float sx, sy;
        cv_project(cam, m->ent[near].x, m->ent[near].y, 46, &sx, &sy);
        snprintf(s, sizeof(s), "X %s", pr);
        float tw = (float)gfx_text_w(s, 1);
        gfx_rect(sx - tw / 2 - 5, sy - 3, tw + 10, 13, C_PANEL);
        gfx_frame(sx - tw / 2 - 5, sy - 3, tw + 10, 13, 1, C_CYAN);
        gfx_text_c(sx, sy, s, C_WHITE, 1);
    }
    if (g->city.msg && g->city.msg_frames > 0) {
        int a = g->city.msg_frames > 15 ? 255 : g->city.msg_frames * 17;
        gfx_text_c(SCR_W / 2 + 1, 101, g->city.msg, col_a(RGBA(0, 0, 0, 255), a), 2);
        gfx_text_c(SCR_W / 2, 100, g->city.msg, col_a(C_YELLOW, a), 2);
    }
}

/* C4 pause, left half (draw_talk draws the journal on the right): tabs, then MAP or CONTROLS */
#define PZ_X 8
#define PZ_W 228
#define PZ_CELL 4                    /* tiles per map cell */
#define PZ_MAP  176.0f               /* the map's size in pixels (y 58..234, the footer is at 242) */
static void pause_panel(const Game *g, const CityMap *m) {
    static const char *const k_tab[CITY_PAUSE_TABS] = { "MAP", "JOURNAL", "CONTROLS" };
    const CityState *c = &g->city;
    gfx_rect(PZ_X, 16, PZ_W, 240, C_PANEL);
    gfx_frame(PZ_X, 16, PZ_W, 240, 1, C_PINK);
    gfx_text(PZ_X + 8, 22, "PAUSED", C_PINK, 2);
    float tx = PZ_X + 8;
    for (int t = 0; t < CITY_PAUSE_TABS; t++) {
        gfx_text(tx, 42, k_tab[t], t == c->pause_tab ? C_WHITE : C_DIM, 1);
        if (t == c->pause_tab) gfx_rect(tx, 51, (float)gfx_text_w(k_tab[t], 1), 1, C_CYAN);
        tx += (float)gfx_text_w(k_tab[t], 1) + 14;
    }
    gfx_text(PZ_X + PZ_W - 8 - gfx_text_w("L/R", 1), 42, "L/R", C_DIM, 1);
    if (c->pause_tab == CITY_PAUSE_MAP && m) {
        /* PZ_MAP px square: ends above the footer line (B23 polish: at 200 px the footer sat on the map) */
        float s = PZ_MAP / (CITY_TW / PZ_CELL), x0 = PZ_X + (PZ_W - PZ_MAP) / 2, y0 = 58;
        for (int cy = 0; cy < CITY_TH / PZ_CELL; cy++)
            for (int cx = 0; cx < CITY_TW / PZ_CELL; cx++) {
                int gr = m->g[cy * PZ_CELL + PZ_CELL / 2][cx * PZ_CELL + PZ_CELL / 2];
                uint32_t col = gr == CG_WATER ? RGBA(20, 50, 110, 255) : gr == CG_PARK ? RGBA(20, 70, 40, 255)
                             : gr == CG_ROAD || gr == CG_CROSSWALK ? RGBA(50, 50, 70, 255)
                             : gr == CG_VOID ? 0 : RGBA(30, 30, 46, 255);
                if (col) gfx_rect(x0 + cx * s, y0 + cy * s, s, s, col);
            }
        for (int i = 0; i < m->nblocks; i++) {
            const CityBlock *b = &m->block[i];
            gfx_rect(x0 + b->x * s / PZ_CELL, y0 + b->y * s / PZ_CELL, b->w * s / PZ_CELL, b->h * s / PZ_CELL, RGBA(90, 70, 130, 255));
        }
        int tg = jobs_active_target(g);
        if (tg >= 0 && tg < m->nents)
            gfx_rect(x0 + m->ent[tg].x / (CITY_TILE * PZ_CELL) * s - 2, y0 + m->ent[tg].y / (CITY_TILE * PZ_CELL) * s - 2, 5, 5, C_YELLOW);
        const Actor *p = &g->cb.a[g->player];
        gfx_rect(x0 + p->x / (CITY_TILE * PZ_CELL) * s - 2, y0 + p->y / (CITY_TILE * PZ_CELL) * s - 2, 5, 5, C_CYAN);
    } else if (c->pause_tab == CITY_PAUSE_CONTROLS) {
        static const char *const k_ctl[] = { "STICK    WALK", "X        USE / TALK / ENTER", "UP TAP   USE", "UP HOLD  HACK",
                                             "START    PAUSE", "L / R    PAUSE TABS", "O        BACK", "TRI TRI  TO THE TITLE" };
        for (int i = 0; i < (int)(sizeof(k_ctl) / sizeof(k_ctl[0])); i++) gfx_text(PZ_X + 12, 62 + i * 14, k_ctl[i], C_WHITE, 1);
    } else if (c->pause_tab == CITY_PAUSE_JOURNAL) {
        gfx_text(PZ_X + 12, 62, "X X  DROP THE ACTIVE JOB", C_DIM, 1);
    }
    gfx_text(PZ_X + 8, 242, c->title_armed ? "TRIANGLE AGAIN: TO THE TITLE" : "START / O  BACK", c->title_armed ? C_PINK : C_DIM, 1);
}

static void summary(const Game *g) {
    const HubSummary *s = &g->hub.sum;
    char t[64];
    gfx_rect(90, 40, 300, 170, RGBA(8, 9, 26, 225));
    gfx_frame(90, 40, 300, 170, 1, C_PINK);
    gfx_rect(90, 40, 300, 2, C_CYAN);
    gfx_text_c(SCR_W / 2, 48, s->kind == HUB_SUM_INFIL ? "INFILTRATION" : "RUN", C_CYAN, 2);
    gfx_text_c(SCR_W / 2, 72, s->won ? "MISSION COMPLETE" : "FLATLINED", s->won ? C_CYAN : C_RED, 2);
    if (s->kind == HUB_SUM_RUN) snprintf(t, sizeof(t), "KILLS %d   DEEPEST ROOM %d", s->kills, s->depth);
    else snprintf(t, sizeof(t), "FLOORS %d   SCORE %d/9   KILLS %d", s->floors, s->score, s->kills);
    gfx_text_c(SCR_W / 2, 100, t, C_WHITE, 1);
    snprintf(t, sizeof(t), "+%d DATA", s->data);
    gfx_text_c(SCR_W / 2, 120, t, C_YELLOW, 2);
    snprintf(t, sizeof(t), "DATA %u", (unsigned)g->run.meta.data);
    gfx_text_c(SCR_W / 2, 146, t, C_DIM, 1);
    if (g->city.timer >= 30) gfx_text_c(SCR_W / 2, 190, "X: CONTINUE", C_PINK, 1);
}

/* ------------------------------------------------------------------ frame */

void draw_city(const Game *g, const DrawStats *st) {
    const CityMap *m = g->city.map;
    const CityWorld *w = &g->run.meta.city;
    int lights = cv_lights_on(w->minute);
    uint32_t tint = cv_tint(w->minute);
    if (!s_resolved) resolve();
    memset(&s_stats, 0, sizeof(s_stats));
    s_stats.binds = gfx_binds_last();

    gfx_begin(lights ? RGBA(6, 7, 18, 255) : C_BG);
    CvCam cam;
    cv_camera(&cam, g->cam_x, g->cam_y, CV_ZOOM, CAM_YAW_DEG, CV_PITCH_DEG);
    gfx_camera(g->cam_x, g->cam_y, CV_ZOOM, CAM_YAW_DEG, CV_PITCH_DEG);
    gfx_begin3d();
    gfx_depth_test(0);   /* back to front below */
    s_n = 0;
    if (m) {
        draw_ground(m, &cam, tint);
        const Actor *p = &g->cb.a[g->player];
        for (int i = 0; i < m->nblocks && s_n < CV_ITEMS_MAX && s_stats.boxes < BLOCKS_MAX; i++) {
            const CityBlock *b = &m->block[i];
            float x0 = (float)b->x * CITY_TILE, y0 = (float)b->y * CITY_TILE;
            CvItem *v = &s_cv[s_n];
            int page = s_texFacade[b->style & 7][lights ? 1 : 0];
            cv_item_block(&cam, x0, y0, x0 + (float)b->w * CITY_TILE, y0 + (float)b->h * CITY_TILE, b->height, page, v);
            if (v->sx1 < 0 || v->sx0 > SCR_W || v->sy1 < 0 || v->sy0 > SCR_H) continue;
            DrawItem *it = &s_it[s_n++];
            it->kind = IT_BLOCK;
            it->block = (int16_t)i;
            it->see = (uint8_t)cv_see_through(&cam, b, p->x, p->y);
            s_stats.boxes++;
        }
        add_player(g, &cam, tint);   /* before the props: the player always gets a slot */
        add_life(g, &cam, tint);
        add_entities(g, m, &cam, tint, lights);
    } else {
        gfx3d_quad_flat(g->cam_x - 200, g->cam_y - 200, 0, 400, 400, mulc(RGBA(30, 32, 48, 255), tint));
        add_player(g, &cam, tint);
    }
    s_stats.items = s_n;
    s_stats.page_changes = cv_order(s_cv, s_n, s_order);
    for (int k = 0; k < s_n; k++) {
        const DrawItem *it = &s_it[s_order[k]];
        switch (it->kind) {
        case IT_BLOCK: draw_block(m, it->block, it->see, tint, lights, g->frame); break;
        case IT_SPR:
            gfx_billboard(it->s.page, it->s.x, it->s.y, it->s.h, it->s.px, it->s.py, it->s.w, it->s.hh,
                          it->s.u0, it->s.v0, it->s.u1, it->s.v1, it->s.c, it->s.mode);
            s_stats.sprites++;
            break;
        case IT_BOX: draw_box(it); s_stats.sprites++; break;
        case IT_GLOW:
            gfx_additive(1);
            gfx3d_disc(it->bx, it->by, 0.2f, it->bw, it->bc);
            gfx_additive(0);
            break;
        }
    }
    gfx_depth_test(1);
    gfx_end3d();

    /* full-screen menus (pause, vendor, job board) cover the HUD: it would peek out around their
     * panels (B23 polish, s28-s30); the street behind them is dimmed instead */
    if (g->city.screen == CITY_SCR_PAUSE || g->pf.screen != PF_NONE || g->city.jobboard) gfx_rect(0, 0, SCR_W, SCR_H, RGBA(0, 0, 0, 110));
    else hud(g, m, &cam, lights);
    if (g->city.screen == CITY_SCR_SUMMARY) summary(g);
    if (g->city.screen == CITY_SCR_PAUSE) pause_panel(g, m);
    if (g->pf.screen != PF_NONE) ui_progress_screens(g);   /* the city's vendors (C67) */
    if (!m) gfx_text_c(SCR_W / 2, 120, "NO DISTRICT", C_RED, 2);
#ifndef RELEASE
    char s[80];
    snprintf(s, sizeof(s), "B%d  %d FPS  T%d B%d S%d X%d", st->build % 1000, st->fps % 1000, s_stats.tiles, s_stats.boxes,
             s_stats.sprites, s_stats.binds);
    gfx_text(4, SCR_H - 9, s, RGBA(120, 120, 150, 200), 1);
#else
    (void)st;
#endif
    draw_talk(g);
}
