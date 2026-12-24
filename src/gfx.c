/* sceGu drawing: 3D world pass with an isometric orthographic camera and a depth buffer,
 * then a 2D HUD pass. Vertices are staged in RAM and copied into the display list per batch,
 * with a data-cache write-back before the draw command is queued (the GE reads by pointer). */
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspge.h>
#include <string.h>
#include <math.h>
#include "gfx.h"
#include "core/arena.h"
#include "core/log.h"

#define BUF_W 512
#define LIST_BYTES (384 * 1024)
#define LIST_MARGIN (16 * 1024)
static uint8_t __attribute__((aligned(64))) g_gfxMem[2 * LIST_BYTES];
static Arena g_gfxArena;
static unsigned int *g_list[2];
static int g_cur, g_havePrev;
static PspGeContext g_geCtx[2];
static int g_listPeak, g_dropped;

/* VRAM: two 5650 colour buffers, one 16-bit depth buffer, then the swizzled 8888 atlas */
#define FB_BYTES (BUF_W * SCR_H * 2)
#define ZB_VRAM (2 * FB_BYTES)
#define ATLAS_VRAM (3 * FB_BYTES)
#define ATLAS_W 128
#define ATLAS_H 128
static uint32_t __attribute__((aligned(16))) g_atlas[ATLAS_W * ATLAS_H];
#define GLOW_X 0
#define GLOW_Y 64   /* 64x64 soft radial under the 128x32 font */

static void swizzle_to(uint8_t *out, const uint8_t *in, int wbytes, int h) {
    int rowblocks = wbytes / 16;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < wbytes; i += 4) {
            int bx = i >> 4, by = j >> 3;
            int dst = (bx + by * rowblocks) * 128 + (i & 15) + (j & 7) * 16;
            *(uint32_t *)(out + dst) = *(const uint32_t *)(in + j * wbytes + i);
        }
}

typedef struct { uint16_t u, v; uint32_t c; float x, y, z; } TV;
#define STAGE_MAX 4095
static TV g_stage[STAGE_MAX] __attribute__((aligned(16)));
static int g_n, g_prim, g_tex, g_add, g_wantAdd, g_3d;
/* B18 batch state: texture function (0 modulate, 1 add = white flash) and depth write off */
static int g_tfx, g_zoff, g_wantTfx, g_wantZoff;

/* B18 texture pages from chrome.pak; tex ids: 0 none, 1 built-in atlas nearest, 2 built-in linear,
 * TEX_PAGE0 + k = page k */
#define TEX_PAGE0 3
#define VRAM_BYTES (2u * 1024 * 1024)
typedef struct { const void *tex; const uint32_t *clut; uint16_t w, h; uint8_t psm, clut_blocks, repeat, vram; uint32_t bytes; } GfxPage;
static GfxPage g_pages[GFX_PAGES_MAX];
static int g_npages;
static uint32_t g_vramNext = ATLAS_VRAM + ATLAS_W * ATLAS_H * 4;
static void *g_vatlas;
static int g_bound = -2, g_binds, g_bindsLast;
static const uint32_t *g_boundClut;

static const uint8_t k_font[64][5] = {
{0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},{0x14,0x7F,0x14,0x7F,0x14},
{0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},{0x36,0x49,0x55,0x22,0x50},{0x00,0x05,0x03,0x00,0x00},
{0x00,0x1C,0x22,0x41,0x00},{0x00,0x41,0x22,0x1C,0x00},{0x08,0x2A,0x1C,0x2A,0x08},{0x08,0x08,0x3E,0x08,0x08},
{0x00,0x50,0x30,0x00,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x60,0x60,0x00,0x00},{0x20,0x10,0x08,0x04,0x02},
{0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},
{0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
{0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},{0x00,0x36,0x36,0x00,0x00},{0x00,0x56,0x36,0x00,0x00},
{0x00,0x08,0x14,0x22,0x41},{0x14,0x14,0x14,0x14,0x14},{0x41,0x22,0x14,0x08,0x00},{0x02,0x01,0x51,0x09,0x06},
{0x32,0x49,0x79,0x41,0x3E},{0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
{0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x01,0x01},{0x3E,0x41,0x41,0x51,0x32},
{0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},
{0x7F,0x40,0x40,0x40,0x40},{0x7F,0x02,0x04,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
{0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},
{0x01,0x01,0x7F,0x01,0x01},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x7F,0x20,0x18,0x20,0x7F},
{0x63,0x14,0x08,0x14,0x63},{0x03,0x04,0x78,0x04,0x03},{0x61,0x51,0x49,0x45,0x43},{0x00,0x00,0x7F,0x41,0x41},
{0x02,0x04,0x08,0x10,0x20},{0x41,0x41,0x7F,0x00,0x00},{0x04,0x02,0x01,0x02,0x04},{0x40,0x40,0x40,0x40,0x40},
};

static void apply_blend(int add) {
    if (add) sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0, 0xFFFFFFFF);
    else     sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
}

static void flush(void) {
    if (g_n == 0) return;
    int bytes = g_n * (int)(g_tex ? sizeof(TV) : sizeof(Vtx3));
    if (sceGuCheckList() + bytes + LIST_MARGIN > LIST_BYTES) { g_dropped++; g_n = 0; return; }
    void *mem = sceGuGetMemory(bytes);
    if (g_tex) memcpy(mem, g_stage, bytes);
    else {
        Vtx3 *d = (Vtx3 *)mem;
        for (int i = 0; i < g_n; i++) { d[i].c = g_stage[i].c; d[i].x = g_stage[i].x; d[i].y = g_stage[i].y; d[i].z = g_stage[i].z; }
    }
    sceKernelDcacheWritebackRange(mem, bytes);
    int vt = GU_COLOR_8888 | GU_VERTEX_32BITF | (g_3d ? GU_TRANSFORM_3D : GU_TRANSFORM_2D);
    if (g_tex) vt |= GU_TEXTURE_16BIT;
    sceGuDrawArray(g_prim, vt, g_n, 0, mem);
    g_n = 0;
}

/* bind the built-in atlas or a pak page; skipped when it is already bound (a bind ~6.5 us of GE) */
static void bind(int tex) {
    int page = tex >= TEX_PAGE0 ? tex - TEX_PAGE0 : -1;
    if (page == g_bound) return;
    if (page < 0) {
        sceGuTexMode(GU_PSM_8888, 0, 0, 1);
        sceGuTexImage(0, ATLAS_W, ATLAS_H, ATLAS_W, g_vatlas);
        sceGuTexWrap(GU_CLAMP, GU_CLAMP);
    } else {
        const GfxPage *p = &g_pages[page];
        if (p->clut != g_boundClut) {
            sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0);
            sceGuClutLoad(p->clut_blocks, p->clut);
            g_boundClut = p->clut;
        }
        sceGuTexMode(p->psm, 0, 0, 1);
        sceGuTexImage(0, p->w, p->h, p->w, p->tex);
        sceGuTexWrap(p->repeat ? GU_REPEAT : GU_CLAMP, p->repeat ? GU_REPEAT : GU_CLAMP);
    }
    g_bound = page;
    g_binds++;
}

/* switch batch state (flushes the staged vertices first when anything differs) */
static void state(int prim, int tex, int count) {
    if (prim != g_prim || tex != g_tex || g_add != g_wantAdd || g_tfx != g_wantTfx || g_zoff != g_wantZoff ||
        g_n + count > STAGE_MAX) {
        flush();
        if (tex != g_tex) {
            if (!tex) sceGuDisable(GU_TEXTURE_2D);
            else {
                if (!g_tex) sceGuEnable(GU_TEXTURE_2D);
                sceGuTexFilter(tex == 2 ? GU_LINEAR : GU_NEAREST, tex == 2 ? GU_LINEAR : GU_NEAREST);
            }
            if (tex) bind(tex);
        }
        if (g_add != g_wantAdd) apply_blend(g_wantAdd);
        if (g_tfx != g_wantTfx) sceGuTexFunc(g_wantTfx ? GU_TFX_ADD : GU_TFX_MODULATE, GU_TCC_RGBA);
        if (g_zoff != g_wantZoff) sceGuDepthMask(g_wantZoff || !g_3d ? GU_TRUE : GU_FALSE);
        g_prim = prim; g_tex = tex; g_add = g_wantAdd; g_tfx = g_wantTfx; g_zoff = g_wantZoff;
    }
}

static TV *want(int prim, int tex, int count) {
    state(prim, tex, count);
    TV *v = &g_stage[g_n];
    g_n += count;
    return v;
}

static inline void cv(TV *v, float x, float y, uint32_t c) { v->u = 0; v->v = 0; v->c = c; v->x = x; v->y = y; v->z = 0; }
/* world point: combat x/y on the ground, h up */
static inline void wv(TV *v, float x, float y, float h, uint32_t c) { v->u = 0; v->v = 0; v->c = c; v->x = x; v->y = h; v->z = y; }

/* ------------------------------------------------------------------ camera */

static ScePspFMatrix4 g_view, g_proj;
static float g_m[3][4];   /* rows of the view transform for gfx_project: eye = M * (x, h, y, 1) */
static float g_zoom = 1;

void gfx_camera(float cx, float cy, float zoom, float yaw_deg, float pitch_deg) {
    float ya = yaw_deg * 3.14159265f / 180.0f, pa = pitch_deg * 3.14159265f / 180.0f;
    float cyw = cosf(ya), syw = sinf(ya), cp = cosf(pa), sp = sinf(pa);
    /* x1 = cos*X - sin*Z (screen right); z1 = sin*X + cos*Z (ground depth, up on screen = -z1)
     * eye x = zoom*x1, eye y = zoom*(Y*cp - z1*sp), eye z = z1*cp + Y*sp (OpenGL: forward is -z) */
    float m[3][3] = {
        { zoom * cyw,       0,         -zoom * syw },
        { -zoom * sp * syw, zoom * cp, -zoom * sp * cyw },
        { cp * syw,         sp,        cp * cyw },
    };
    g_zoom = zoom;
    for (int r = 0; r < 3; r++) {
        g_m[r][0] = m[r][0]; g_m[r][1] = m[r][1]; g_m[r][2] = m[r][2];
        g_m[r][3] = -(m[r][0] * cx + m[r][2] * cy);
    }
    /* column-major: g_view.x is the column multiplying X */
    g_view.x = (ScePspFVector4){ g_m[0][0], g_m[1][0], g_m[2][0], 0 };
    g_view.y = (ScePspFVector4){ g_m[0][1], g_m[1][1], g_m[2][1], 0 };
    g_view.z = (ScePspFVector4){ g_m[0][2], g_m[1][2], g_m[2][2], 0 };
    g_view.w = (ScePspFVector4){ g_m[0][3], g_m[1][3], g_m[2][3], 1 };
    /* orthographic: x/240, y/136, z: eye -1500..1500 -> ndc */
    memset(&g_proj, 0, sizeof(g_proj));
    g_proj.x.x = 1.0f / (SCR_W / 2);
    g_proj.y.y = 1.0f / (SCR_H / 2);
    g_proj.z.z = -1.0f / 1500.0f;
    g_proj.w.w = 1;
}

void gfx_project(float x, float y, float h, float *sx, float *sy) {
    float ex = g_m[0][0] * x + g_m[0][1] * h + g_m[0][2] * y + g_m[0][3];
    float ey = g_m[1][0] * x + g_m[1][1] * h + g_m[1][2] * y + g_m[1][3];
    *sx = SCR_W / 2 + ex;
    *sy = SCR_H / 2 - ey;
}

void gfx_begin3d(void) {
    flush();
    g_3d = 1;
    g_zoff = g_wantZoff = 0;
    sceGuSetMatrix(GU_PROJECTION, &g_proj);
    sceGuSetMatrix(GU_VIEW, &g_view);
    ScePspFMatrix4 id;
    memset(&id, 0, sizeof(id));
    id.x.x = id.y.y = id.z.z = id.w.w = 1;
    sceGuSetMatrix(GU_MODEL, &id);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuDepthMask(GU_FALSE);
}

void gfx_end3d(void) {
    flush();
    g_3d = 0;
    g_zoff = g_wantZoff = 0;
    if (g_tfx) { sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA); g_tfx = g_wantTfx = 0; }
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDepthMask(GU_TRUE);
}

void gfx_static(const Vtx3 *v, int n) {
    state(GU_TRIANGLES, 0, 0);   /* B20: untextured even right after a textured draw */
    flush();
    sceGuDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, n, 0, v);
}

/* ------------------------------------------------------------------ B18 textures */

int gfx_page_add(int fmt, int w, int h, const void *pixels, uint32_t bytes, const uint32_t *clut, int clut_entries, int repeat) {
    if (g_npages >= GFX_PAGES_MAX || (fmt != 4 && fmt != 8) || ((uintptr_t)pixels & 15) || ((uintptr_t)clut & 15)) return -1;
    GfxPage *p = &g_pages[g_npages];
    p->psm = fmt == 4 ? GU_PSM_T4 : GU_PSM_T8;
    p->w = (uint16_t)w; p->h = (uint16_t)h; p->bytes = bytes;
    p->clut = clut; p->clut_blocks = (uint8_t)(clut_entries / 8); p->repeat = (uint8_t)(repeat != 0);
    p->tex = pixels; p->vram = 0;
    if (g_vramNext + bytes <= VRAM_BYTES) {   /* at boot, the GE is idle: copy into VRAM */
        uint8_t *v = (uint8_t *)((uintptr_t)sceGeEdramGetAddr() + g_vramNext);
        memcpy((void *)((uintptr_t)v | 0x40000000u), pixels, bytes);
        p->tex = v; p->vram = 1;
        g_vramNext += (bytes + 15) & ~15u;
    }
    return g_npages++;
}

void gfx_tex_stats(GfxTexStats *s) {
    memset(s, 0, sizeof(*s));
    s->pages = g_npages;
    s->vram_fixed = ATLAS_VRAM + ATLAS_W * ATLAS_H * 4;
    for (int i = 0; i < g_npages; i++) {
        if (g_pages[i].vram) { s->vram_pages++; s->vram_pages_bytes += g_pages[i].bytes; }
        else s->ram_bytes += g_pages[i].bytes;
    }
    s->vram_free = VRAM_BYTES - g_vramNext;
}

int gfx_binds_last(void) { return g_bindsLast; }

void gfx_billboard(int page, float x, float y, float h, float px, float py, float w, float hh,
                   int u0, int v0, int u1, int v1, uint32_t c, int mode) {
    if (page < 0 || page >= g_npages || w <= 0 || hh <= 0 || !g_3d) return;
    const GfxPage *pg = &g_pages[page];
    /* eye position of the point, snapped to a whole pixel; eye offsets go back to world through the
     * camera's right/up rows (orthonormal after dividing by the zoom), so the corners keep the
     * point's eye depth: the rectangle faces the camera and is depth-tested at the point. */
    float ex = g_m[0][0] * x + g_m[0][1] * h + g_m[0][2] * y + g_m[0][3];
    float ey = g_m[1][0] * x + g_m[1][1] * h + g_m[1][2] * y + g_m[1][3];
    float dx0 = floorf(ex + 0.5f) - ex + px, dy0 = floorf(ey + 0.5f) - ey - py;   /* eye y is up */
    float k = 1.0f / (g_zoom * g_zoom);
    const float bias = 3.0f;   /* E toward the camera: the feet win against the floor and their shadow */
    float wx[2], wh[2], wy[2];
    for (int i = 0; i < 2; i++) {
        float ox = dx0 + (i ? w : 0), oy = dy0 - (i ? hh : 0);
        wx[i] = x + (g_m[0][0] * ox + g_m[1][0] * oy) * k + g_m[2][0] * bias;
        wh[i] = h + (g_m[0][1] * ox + g_m[1][1] * oy) * k + g_m[2][1] * bias;
        wy[i] = y + (g_m[0][2] * ox + g_m[1][2] * oy) * k + g_m[2][2] * bias;
    }
    g_wantTfx = mode == GFX_SPR_FLASH;
    g_wantZoff = mode != GFX_SPR_OPAQUE;
    int add = g_wantAdd;
    if (mode == GFX_SPR_ADD) g_wantAdd = 1;
    TV *v = want(GU_SPRITES, TEX_PAGE0 + page, 2);
    /* 3D transform mode: u16 UVs are normalised, 32768 = the page width */
    v[0].u = (uint16_t)(u0 * 32768 / pg->w); v[0].v = (uint16_t)(v0 * 32768 / pg->h); v[0].c = c;
    v[0].x = wx[0]; v[0].y = wh[0]; v[0].z = wy[0];
    v[1].u = (uint16_t)(u1 * 32768 / pg->w); v[1].v = (uint16_t)(v1 * 32768 / pg->h); v[1].c = c;
    v[1].x = wx[1]; v[1].y = wh[1]; v[1].z = wy[1];
    g_wantTfx = 0; g_wantZoff = 0; g_wantAdd = add;
}

/* B19: a pak page rectangle on the 2D screen (HUD): texel u0..u1 x v0..v1 onto x, y, w, h */
void gfx_sprite2d(int page, float x, float y, float w, float h, int u0, int v0, int u1, int v1, uint32_t c) {
    if (page < 0 || page >= g_npages || w <= 0 || h <= 0 || g_3d) return;
    TV *v = want(GU_SPRITES, TEX_PAGE0 + page, 2);
    v[0].u = (uint16_t)u0; v[0].v = (uint16_t)v0; v[0].c = c; v[0].x = x;     v[0].y = y;     v[0].z = 0;
    v[1].u = (uint16_t)u1; v[1].v = (uint16_t)v1; v[1].c = c; v[1].x = x + w; v[1].y = y + h; v[1].z = 0;
}

void gfx_static_tex(int page, const TVtx3 *v, int n) {
    if (page < 0 || page >= g_npages || n <= 0) return;
    state(GU_TRIANGLES, TEX_PAGE0 + page, 0);
    flush();
    sceGuDrawArray(GU_TRIANGLES, GU_TEXTURE_16BIT | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, n, 0, v);
}

void gfx3d_tri(float x0, float y0, float h0, float x1, float y1, float h1, float x2, float y2, float h2, uint32_t c) {
    TV *v = want(GU_TRIANGLES, 0, 3);
    wv(&v[0], x0, y0, h0, c); wv(&v[1], x1, y1, h1, c); wv(&v[2], x2, y2, h2, c);
}

void gfx3d_quad_flat(float x, float y, float h, float w, float d, uint32_t c) {
    TV *v = want(GU_TRIANGLES, 0, 6);
    wv(&v[0], x, y, h, c); wv(&v[1], x + w, y, h, c); wv(&v[2], x + w, y + d, h, c);
    wv(&v[3], x, y, h, c); wv(&v[4], x + w, y + d, h, c); wv(&v[5], x, y + d, h, c);
}

static void quad3(TV *v, const float *a, const float *b, const float *c, const float *d, uint32_t col) {
    wv(&v[0], a[0], a[1], a[2], col); wv(&v[1], b[0], b[1], b[2], col); wv(&v[2], c[0], c[1], c[2], col);
    wv(&v[3], a[0], a[1], a[2], col); wv(&v[4], c[0], c[1], c[2], col); wv(&v[5], d[0], d[1], d[2], col);
}

/* box with its base centred at (x, y), from height h up by tall; flat shading baked into the
 * face colours: top full, the faces lit from the upper left a bit darker */
void gfx3d_box(float x, float y, float h, float w, float d, float tall, uint32_t c) {
    float x0 = x - w / 2, x1 = x + w / 2, y0 = y - d / 2, y1 = y + d / 2, h0 = h, h1 = h + tall;
    float p[8][3] = {
        { x0, y0, h0 }, { x1, y0, h0 }, { x1, y1, h0 }, { x0, y1, h0 },
        { x0, y0, h1 }, { x1, y0, h1 }, { x1, y1, h1 }, { x0, y1, h1 },
    };
    uint32_t top = c, lit = col_scale(c, 0.78f), dark = col_scale(c, 0.56f);
    TV *v = want(GU_TRIANGLES, 0, 30);
    quad3(v + 0, p[4], p[5], p[6], p[7], top);
    quad3(v + 6, p[0], p[1], p[5], p[4], lit);    /* -y side */
    quad3(v + 12, p[3], p[2], p[6], p[7], lit);   /* +y side */
    quad3(v + 18, p[0], p[3], p[7], p[4], dark);  /* -x side */
    quad3(v + 24, p[1], p[2], p[6], p[5], dark);  /* +x side */
}

#define SEG 16
static float k_cos[SEG + 1], k_sin[SEG + 1];
static int k_trig;
static void trig(void) {
    if (k_trig) return;
    for (int i = 0; i <= SEG; i++) {
        float a = (float)i / SEG * 6.2831853f;
        k_cos[i] = cosf(a); k_sin[i] = sinf(a);
    }
    k_trig = 1;
}

void gfx3d_disc(float x, float y, float h, float r, uint32_t c) {
    trig();
    TV *v = want(GU_TRIANGLES, 0, SEG * 3);
    for (int i = 0; i < SEG; i++) {
        wv(&v[i * 3 + 0], x, y, h, c);
        wv(&v[i * 3 + 1], x + k_cos[i] * r, y + k_sin[i] * r, h, c);
        wv(&v[i * 3 + 2], x + k_cos[i + 1] * r, y + k_sin[i + 1] * r, h, c);
    }
}

/* flat ring sector on the ground between radii r0..r1 and angles a0..a1 (radians) */
void gfx3d_fan(float x, float y, float h, float r0, float r1, float a0, float a1, uint32_t c) {
    int segs = (int)((a1 - a0) / 6.2831853f * 24) + 1;
    if (segs > 24) segs = 24;
    TV *v = want(GU_TRIANGLES, 0, segs * 6);
    for (int i = 0; i < segs; i++) {
        float b0 = a0 + (a1 - a0) * (float)i / (float)segs, b1 = a0 + (a1 - a0) * (float)(i + 1) / (float)segs;
        float c0 = cosf(b0), s0 = sinf(b0), c1 = cosf(b1), s1 = sinf(b1);
        float A[3] = { x + c0 * r0, y + s0 * r0, h }, B[3] = { x + c0 * r1, y + s0 * r1, h };
        float C[3] = { x + c1 * r1, y + s1 * r1, h }, D[3] = { x + c1 * r0, y + s1 * r0, h };
        quad3(v + i * 6, A, B, C, D, c);
    }
}

void gfx3d_line(float x0, float y0, float x1, float y1, float h, float w, uint32_t c) {
    float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
    if (l < 0.001f) return;
    float nx = -dy / l * w * 0.5f, ny = dx / l * w * 0.5f;
    float A[3] = { x0 + nx, y0 + ny, h }, B[3] = { x1 + nx, y1 + ny, h }, C[3] = { x1 - nx, y1 - ny, h }, D[3] = { x0 - nx, y0 - ny, h };
    quad3(want(GU_TRIANGLES, 0, 6), A, B, C, D, c);
}

/* ------------------------------------------------------------------ frame */

static void build_atlas(void) {
    for (int i = 0; i < 64; i++) {
        int cx = (i & 15) * 8, cy = (i >> 4) * 8;
        for (int c = 0; c < 5; c++)
            for (int r = 0; r < 7; r++)
                if (k_font[i][c] & (1 << r)) g_atlas[(cy + r) * ATLAS_W + cx + c] = 0xFFFFFFFFu;
    }
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) {
            float dx = (x + 0.5f - 32) / 32, dy = (y + 0.5f - 32) / 32, d = sqrtf(dx * dx + dy * dy);
            float a = d >= 1 ? 0 : (1 - d) * (1 - d);
            g_atlas[(GLOW_Y + y) * ATLAS_W + GLOW_X + x] = RGBA(255, 255, 255, (int)(a * 255));
        }
}

void gfx_init(void) {
    build_atlas();
    uint8_t *vatlas = (uint8_t *)((uintptr_t)sceGeEdramGetAddr() + ATLAS_VRAM);
    g_vatlas = vatlas;
    swizzle_to((uint8_t *)((uintptr_t)vatlas | 0x40000000u), (const uint8_t *)g_atlas, ATLAS_W * 4, ATLAS_H);
    sceKernelDcacheWritebackAll();

    arena_init(&g_gfxArena, "gfx lists", g_gfxMem, sizeof(g_gfxMem));
    g_list[0] = arena_alloc(&g_gfxArena, LIST_BYTES, 64);
    g_list[1] = arena_alloc(&g_gfxArena, LIST_BYTES, 64);
    LOG_I("arena %s: %d of %d KB", g_gfxArena.name, (int)(g_gfxArena.used / 1024), (int)(g_gfxArena.cap / 1024));

    sceGuInit();
    sceGuStart(GU_DIRECT, g_list[0]);
    sceGuDrawBuffer(GU_PSM_5650, (void *)0, BUF_W);
    sceGuDispBuffer(SCR_W, SCR_H, (void *)FB_BYTES, BUF_W);
    sceGuDepthBuffer((void *)ZB_VRAM, BUF_W);
    sceGuOffset(2048 - SCR_W / 2, 2048 - SCR_H / 2);
    sceGuViewport(2048, 2048, SCR_W, SCR_H);
    sceGuDepthRange(65535, 0);
    sceGuDepthFunc(GU_GEQUAL);
    sceGuScissor(0, 0, SCR_W, SCR_H);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDisable(GU_CULL_FACE);
    sceGuShadeModel(GU_SMOOTH);
    sceGuEnable(GU_BLEND);
    sceGuEnable(GU_DITHER);
    sceGuEnable(GU_CLIP_PLANES);
    apply_blend(0);
    sceGuTexMode(GU_PSM_8888, 0, 0, 1);
    sceGuTexImage(0, ATLAS_W, ATLAS_H, ATLAS_W, vatlas);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexFilter(GU_NEAREST, GU_NEAREST);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
    sceGuTexScale(1.0f, 1.0f);      /* B18: 3D u16 UVs, 32768 = one texture */
    sceGuTexOffset(0.0f, 0.0f);
    sceGuAlphaFunc(GU_GREATER, 0, 0xFF);   /* B18: transparent texels write neither colour nor depth */
    sceGuEnable(GU_ALPHA_TEST);
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

void gfx_begin(uint32_t clear) {
    sceGuStart(GU_SEND, g_list[g_cur]);
    sceGuDrawBufferList(GU_PSM_5650, (void *)(uintptr_t)(g_cur * FB_BYTES), BUF_W);
    sceGuClearColor(clear);
    sceGuClearDepth(0);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_DEPTH_TEST);
    apply_blend(0);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    g_n = 0; g_prim = GU_SPRITES; g_tex = 0; g_add = 0; g_wantAdd = 0; g_3d = 0;
    g_tfx = g_wantTfx = g_zoff = g_wantZoff = 0;
    g_bindsLast = g_binds; g_binds = 0;
    g_bound = -2; g_boundClut = 0;   /* bind again in every list */
}

static void show_framebuffer(int i) {
    void *top = (void *)((uintptr_t)sceGeEdramGetAddr() + (uintptr_t)(i * FB_BYTES));
    sceDisplaySetFrameBuf(top, BUF_W, PSP_DISPLAY_PIXEL_FORMAT_565, PSP_DISPLAY_SETBUF_NEXTFRAME);
}

/* the GE draws frame N while the CPU builds N+1 (see ECHO gfx.c for the full reasoning) */
int gfx_submit(void) {
    flush();
    int size = sceGuFinish();
    if (size > g_listPeak) g_listPeak = size;
    sceKernelDcacheWritebackRange(g_list[g_cur], (unsigned)size);
    unsigned t0 = sceKernelGetSystemTimeLow();
    sceGeDrawSync(0);
    int waited = (int)(sceKernelGetSystemTimeLow() - t0);
    if (g_havePrev) show_framebuffer(g_cur ^ 1);
    sceDisplayWaitVblankStart();
    sceGuSendList(GU_TAIL, g_list[g_cur], &g_geCtx[g_cur]);
    g_havePrev = 1;
    g_cur ^= 1;
    return waited;
}

const Arena *gfx_arena(void) { return &g_gfxArena; }
int gfx_list_peak(void) { return g_listPeak; }
int gfx_dropped_batches(void) { return g_dropped; }
void gfx_additive(int on) { g_wantAdd = on ? 1 : 0; }

/* ------------------------------------------------------------------ 2D */

void gfx_rect(float x, float y, float w, float h, uint32_t c) {
    if (w <= 0 || h <= 0) return;
    TV *v = want(GU_SPRITES, 0, 2);
    cv(&v[0], x, y, c);
    cv(&v[1], x + w, y + h, c);
}

void gfx_frame(float x, float y, float w, float h, float t, uint32_t c) {
    gfx_rect(x, y, w, t, c);
    gfx_rect(x, y + h - t, w, t, c);
    gfx_rect(x, y + t, t, h - 2 * t, c);
    gfx_rect(x + w - t, y + t, t, h - 2 * t, c);
}

void gfx_grad(float x, float y, float w, float h, uint32_t top, uint32_t bot) {
    TV *v = want(GU_TRIANGLES, 0, 6);
    cv(&v[0], x, y, top); cv(&v[1], x + w, y, top); cv(&v[2], x, y + h, bot);
    cv(&v[3], x + w, y, top); cv(&v[4], x + w, y + h, bot); cv(&v[5], x, y + h, bot);
}

void gfx_hgrad(float x, float y, float w, float h, uint32_t l, uint32_t r) {
    TV *v = want(GU_TRIANGLES, 0, 6);
    cv(&v[0], x, y, l); cv(&v[1], x + w, y, r); cv(&v[2], x, y + h, l);
    cv(&v[3], x + w, y, r); cv(&v[4], x + w, y + h, r); cv(&v[5], x, y + h, l);
}

void gfx_tri(float x0, float y0, float x1, float y1, float x2, float y2, uint32_t c) {
    TV *v = want(GU_TRIANGLES, 0, 3);
    cv(&v[0], x0, y0, c); cv(&v[1], x1, y1, c); cv(&v[2], x2, y2, c);
}

void gfx_line(float x0, float y0, float x1, float y1, float w, uint32_t c) {
    float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
    if (l < 0.001f) return;
    float nx = -dy / l * w * 0.5f, ny = dx / l * w * 0.5f;
    TV *v = want(GU_TRIANGLES, 0, 6);
    cv(&v[0], x0 + nx, y0 + ny, c); cv(&v[1], x1 + nx, y1 + ny, c); cv(&v[2], x0 - nx, y0 - ny, c);
    cv(&v[3], x1 + nx, y1 + ny, c); cv(&v[4], x1 - nx, y1 - ny, c); cv(&v[5], x0 - nx, y0 - ny, c);
}

void gfx_glow(float x, float y, float r, uint32_t c) {
    TV *v = want(GU_SPRITES, 2, 2);
    v[0].u = GLOW_X; v[0].v = GLOW_Y; v[0].c = c; v[0].x = x - r; v[0].y = y - r; v[0].z = 0;
    v[1].u = GLOW_X + 64; v[1].v = GLOW_Y + 64; v[1].c = c; v[1].x = x + r; v[1].y = y + r; v[1].z = 0;
}

void gfx_disc(float x, float y, float r, uint32_t c) {
    trig();
    TV *v = want(GU_TRIANGLES, 0, SEG * 3);
    for (int i = 0; i < SEG; i++) {
        cv(&v[i * 3 + 0], x, y, c);
        cv(&v[i * 3 + 1], x + k_cos[i] * r, y + k_sin[i] * r, c);
        cv(&v[i * 3 + 2], x + k_cos[i + 1] * r, y + k_sin[i + 1] * r, c);
    }
}

void gfx_ring2(float x, float y, float r, float w, uint32_t c) {
    trig();
    float r0 = r - w * 0.5f, r1 = r + w * 0.5f;
    TV *v = want(GU_TRIANGLES, 0, SEG * 6);
    for (int i = 0; i < SEG; i++) {
        TV *q = &v[i * 6];
        cv(&q[0], x + k_cos[i] * r0, y + k_sin[i] * r0, c); cv(&q[1], x + k_cos[i] * r1, y + k_sin[i] * r1, c);
        cv(&q[2], x + k_cos[i + 1] * r1, y + k_sin[i + 1] * r1, c);
        cv(&q[3], x + k_cos[i] * r0, y + k_sin[i] * r0, c); cv(&q[4], x + k_cos[i + 1] * r1, y + k_sin[i + 1] * r1, c);
        cv(&q[5], x + k_cos[i + 1] * r0, y + k_sin[i + 1] * r0, c);
    }
}

int gfx_text_w(const char *s, int scale) {
    int n = 0, best = 0;
    for (; *s; s++) {
        if (*s == '\n') { if (n > best) best = n; n = 0; continue; }
        n++;
    }
    if (n > best) best = n;
    return best * 6 * scale;
}

/* B19: font_main from chrome.pak (16 x 6 glyphs of 8 x 8, glyph from the cell's column 1, with
 * its shadow 6 px wide); page < 0 = the built-in font */
static int g_fontPage = -1, g_fontU, g_fontV;
void gfx_set_font(int page, int u_origin, int v_origin) { g_fontPage = page; g_fontU = u_origin; g_fontV = v_origin; }

void gfx_text(float x, float y, const char *s, uint32_t c, int scale) {
    float cx = x;
    for (int i = 0; s[i]; i++) {
        int ch = (unsigned char)s[i];
        if (ch == '\n') { cx = x; y += 10 * scale; continue; }
        if (ch >= 'a' && ch <= 'z') ch -= 32;
        if (ch < 32 || ch > 95) ch = '?';
        if (ch != ' ' && g_fontPage >= 0 && g_fontPage < g_npages) {
            int g = ch - 32;
            int u0 = g_fontU + (g & 15) * 8 + 1, v0 = g_fontV + (g >> 4) * 8;
            TV *v = want(GU_SPRITES, TEX_PAGE0 + g_fontPage, 2);
            v[0].u = (uint16_t)u0;       v[0].v = (uint16_t)v0;       v[0].c = c; v[0].x = cx;             v[0].y = y;             v[0].z = 0;
            v[1].u = (uint16_t)(u0 + 6); v[1].v = (uint16_t)(v0 + 8); v[1].c = c; v[1].x = cx + 6 * scale; v[1].y = y + 8 * scale; v[1].z = 0;
        } else if (ch != ' ') {
            int g = ch - 32;
            uint16_t u0 = (uint16_t)((g & 15) * 8), v0 = (uint16_t)((g >> 4) * 8);
            TV *v = want(GU_SPRITES, 1, 2);
            v[0].u = u0;     v[0].v = v0;     v[0].c = c; v[0].x = cx;             v[0].y = y;             v[0].z = 0;
            v[1].u = u0 + 6; v[1].v = v0 + 8; v[1].c = c; v[1].x = cx + 6 * scale; v[1].y = y + 8 * scale; v[1].z = 0;
        }
        cx += 6 * scale;
    }
}

void gfx_text_c(float cx, float y, const char *s, uint32_t c, int scale) {
    gfx_text(cx - (float)gfx_text_w(s, scale) * 0.5f, y, s, c, scale);
}

/* B23 city (draw_city.c): the city is drawn back to front by its own order (painter's algorithm),
 * so its 3D pass switches the depth test off; flushes the staged batch first */
void gfx_depth_test(int on) {
    flush();
    if (on) sceGuEnable(GU_DEPTH_TEST);
    else sceGuDisable(GU_DEPTH_TEST);
}
