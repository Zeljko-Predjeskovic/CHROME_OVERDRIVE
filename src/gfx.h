/* Drawing on sceGu: a 3D pass (isometric orthographic camera, depth buffer) for the world and a
 * 2D pass for the HUD, with a 5x7 bitmap font. Taken over from ECHO and extended with 3D.
 *
 * World units: x/y of the combat core lie on the ground (3D X and Z), h is the height (3D Y).
 * The camera matrix is built here, not with sceGum, so gfx_project() gives the exact pixel
 * the GE draws a world point to (HUD markers over enemies). */
#ifndef GFX_H
#define GFX_H
#include "core/arena.h"
#include <stdint.h>

#define SCR_W 480
#define SCR_H 272

/* GE vertex colour is 0xAABBGGRR */
#define RGBA(r, g, b, a) ((uint32_t)(r) | ((uint32_t)(g) << 8) | ((uint32_t)(b) << 16) | ((uint32_t)(a) << 24))

static inline uint32_t col_a(uint32_t c, int a) {
    if (a < 0) a = 0;
    if (a > 255) a = 255;
    return (c & 0x00FFFFFFu) | ((uint32_t)a << 24);
}
static inline uint32_t col_mix(uint32_t a, uint32_t b, float t) {
    uint32_t r = 0;
    for (int s = 0; s < 32; s += 8) {
        float x = (float)((a >> s) & 255), y = (float)((b >> s) & 255);
        int v = (int)(x + (y - x) * t);
        if (v < 0) v = 0;
        if (v > 255) v = 255;
        r |= (uint32_t)v << s;
    }
    return r;
}
static inline uint32_t col_scale(uint32_t c, float k) { return col_mix(c & 0xFF000000u, c, k) | (c & 0xFF000000u); }

void gfx_init(void);
void gfx_begin(uint32_t clear);
int  gfx_submit(void);           /* returns microseconds the CPU waited for the GE */
const Arena *gfx_arena(void);
int  gfx_list_peak(void);
int  gfx_dropped_batches(void);
void gfx_additive(int on);

/* ---- 3D pass */
void gfx_camera(float cx, float cy, float zoom, float yaw_deg, float pitch_deg);
void gfx_project(float x, float y, float h, float *sx, float *sy);
void gfx_begin3d(void);          /* depth test on, world transform */
void gfx_end3d(void);            /* back to 2D: depth off */
/* static geometry drawn every frame from a fixed vertex array (built once, never changed) */
typedef struct { uint32_t c; float x, y, z; } Vtx3;
void gfx_static(const Vtx3 *v, int n);
void gfx3d_tri(float x0, float y0, float h0, float x1, float y1, float h1, float x2, float y2, float h2, uint32_t c);
void gfx3d_quad_flat(float x, float y, float h, float w, float d, uint32_t c);   /* ground-parallel rect */
void gfx3d_box(float x, float y, float h, float w, float d, float tall, uint32_t c);
void gfx3d_disc(float x, float y, float h, float r, uint32_t c);
void gfx3d_fan(float x, float y, float h, float r0, float r1, float a0, float a1, uint32_t c);
void gfx3d_line(float x0, float y0, float x1, float y1, float h, float w, uint32_t c);

/* ---- textures from chrome.pak (B18): pages are T4/T8 swizzled with a 32-bit CLUT. A page goes
 * to VRAM while it fits (in the order added), else the GE reads it from RAM. Pixels and CLUT must
 * stay alive and unchanged (the pak buffer). Binding is tracked: the same page twice costs nothing. */
#define GFX_PAGES_MAX 160   /* B23 C80: run pages + city pages (129 in Build 23) */
enum { GFX_SPR_OPAQUE, GFX_SPR_BLEND, GFX_SPR_FLASH, GFX_SPR_ADD };
int  gfx_page_add(int fmt, int w, int h, const void *pixels, uint32_t bytes, const uint32_t *clut, int clut_entries, int repeat);
typedef struct { int pages, vram_pages; uint32_t vram_fixed, vram_pages_bytes, vram_free, ram_bytes; } GfxTexStats;
void gfx_tex_stats(GfxTexStats *s);
int  gfx_binds_last(void);        /* texture binds in the last finished frame */
/* a screen-aligned textured rectangle standing at world point (x, y, h), drawn in the 3D pass and
 * depth-tested like the world at that point's depth (a camera-facing billboard). (px, py) is the
 * top-left corner in screen pixels from the point (right, down), w x hh pixels; the point is
 * snapped to whole pixels so 1 texel = 1 pixel. u1 < u0 mirrors. mode: GFX_SPR_*:
 * OPAQUE alpha-tested with depth write, BLEND translucent (tint alpha), FLASH white silhouette,
 * ADD additive (effects). */
void gfx_billboard(int page, float x, float y, float h, float px, float py, float w, float hh,
                   int u0, int v0, int u1, int v1, uint32_t c, int mode);
/* static textured triangles in the 3D pass (built once); UV u16 with 32768 = one texture width */
typedef struct { uint16_t u, v; uint32_t c; float x, h, y; } TVtx3;
static inline void gfx_tvtx(TVtx3 *v, float x, float y, float h, uint16_t u, uint16_t tv, uint32_t c) {
    v->u = u; v->v = tv; v->c = c; v->x = x; v->h = h; v->y = y;
}
void gfx_static_tex(int page, const TVtx3 *v, int n);
/* B23 city: depth test on/off inside the 3D pass (the city draws back to front instead) */
void gfx_depth_test(int on);

/* ---- 2D pass (screen pixels) */
void gfx_rect(float x, float y, float w, float h, uint32_t c);
void gfx_frame(float x, float y, float w, float h, float t, uint32_t c);
void gfx_grad(float x, float y, float w, float h, uint32_t top, uint32_t bot);
void gfx_hgrad(float x, float y, float w, float h, uint32_t left, uint32_t right);
void gfx_tri(float x0, float y0, float x1, float y1, float x2, float y2, uint32_t c);
void gfx_line(float x0, float y0, float x1, float y1, float w, uint32_t c);
void gfx_glow(float x, float y, float r, uint32_t c);
void gfx_ring2(float x, float y, float r, float w, uint32_t c);
void gfx_disc(float x, float y, float r, uint32_t c);

int  gfx_text_w(const char *s, int scale);
/* B19: chrome.pak art in 2D (HUD) and the pak font for gfx_text */
void gfx_sprite2d(int page, float x, float y, float w, float h, int u0, int v0, int u1, int v1, uint32_t c);
void gfx_set_font(int page, int u_origin, int v_origin);
void gfx_text(float x, float y, const char *s, uint32_t c, int scale);
void gfx_text_c(float cx, float y, const char *s, uint32_t c, int scale);

#endif
