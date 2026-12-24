/* The city picture's pure helpers (CITY_SPEC C33-C37, B23 RENDER): the camera maths, culling,
 * ground tile variants, the day/night tint, back-to-front order of buildings and sprites, the
 * see-through decision, the HUD edge arrow and the life sprite names. Pure C, no PSP calls:
 * host-tested in tests/test_draw_city.c. The drawing itself is draw_city.c (PSP only). */
#ifndef GAME_CITY_VIEW_H
#define GAME_CITY_VIEW_H
#include <stdint.h>
#include "city/city.h"
#include "city/life.h"

#define CV_ZOOM        1.45f       /* as the run rooms (draw.c) */
#define CV_PITCH_DEG   30.0f
#define CV_SCR_W       480
#define CV_SCR_H       272
#define CV_FACADE_REP  44.0f       /* E per 64 facade texels, both ways (A10: 1 texel ~ 1 pixel) */
#define CV_ROOF_REP    44.0f
#define CV_ITEMS_MAX   192         /* buildings + sprites sorted per frame */
#define CV_SEE_ALPHA   89          /* C33: 0.35 * 255 */
#define CV_SEE_CX      110.0f      /* see-through only near the screen centre: |dx| / |dy| in pixels */
#define CV_SEE_CY      80.0f

/* ---- camera: the same matrix as gfx_camera, so cv_project gives gfx_project's pixel */
typedef struct { float m[3][4]; float zoom; } CvCam;
void  cv_camera(CvCam *c, float cx, float cy, float zoom, float yaw_deg, float pitch_deg);
void  cv_project(const CvCam *c, float x, float y, float h, float *sx, float *sy);
float cv_depth(const CvCam *c, float x, float y, float h);              /* eye z: larger = nearer the camera */
void  cv_screen_dir(const CvCam *c, float fx, float fy, float *sx, float *sy);   /* a ground direction on screen (y down) */

/* ---- culling: the tile rectangle around the view (clamped to the map, inclusive) and the
 * per-tile test (the tile's centre within the screen plus the tile's own projected half size) */
void cv_tile_window(const CvCam *c, int *tx0, int *ty0, int *tx1, int *ty1);
int  cv_tile_visible(const CvCam *c, int tx, int ty);
/* screen bounding box of an axis-aligned box (E) from the ground up to h; 1 = on screen */
int  cv_box_screen(const CvCam *c, float x0, float y0, float x1, float y1, float h, float out[4]);

/* ---- ground (C6, C33): the texture of a tile and its rotation in quarter turns.
 * Road lane line (tex_city_road_line): its line runs along the texture's top edge (v = 0); a road
 * tile gets it on the side where a sidewalk borders it along the road's length (both neighbours
 * along that edge are road too). rot 0 = line on the -y side, 1 = +x, 2 = +y, 3 = -x.
 * Crosswalk: rot 0 when the road runs along y, 1 when along x. */
enum { CV_TEX_NONE = -1, CV_TEX_ROAD, CV_TEX_ROAD_LINE, CV_TEX_SIDEWALK, CV_TEX_CROSSWALK, CV_TEX_PLAZA,
       CV_TEX_ALLEY, CV_TEX_PARK, CV_TEX_WATER, CV_TEX_COUNT };
const char *cv_ground_tex_name(int t);                     /* "tex_city_road" ... NULL */
int  cv_ground_variant(const CityMap *m, int tx, int ty, int *rot);
/* texture corner (0 or 1 per axis) at tile corner k: 0 = (x0, y0), 1 = (x1, y0), 2 = (x1, y1), 3 = (x0, y1) */
void cv_rot_uv(int rot, int k, int *u, int *v);

/* ---- day and night (C14, C34): a vertex-colour tint, smooth over the day; lights at night */
uint32_t cv_tint(int minute);                              /* 0xAABBGGRR, alpha 255 */
int  cv_lights_on(int minute);                             /* 20:00-06:00: lit windows, neon, lamps */
void cv_clock(int minute, char out[6]);                    /* "HH:MM" */

/* ---- back-to-front order (C33). An item is a footprint on the ground (a point for sprites) and
 * its screen box. Two items are ordered only when their screen boxes overlap: one in front of the
 * other's near faces (+x or +y, the camera's side) comes later; otherwise the nearer key. */
typedef struct { float x0, y0, x1, y1; float sx0, sy0, sx1, sy1; float key; int page; } CvItem;
void cv_item_block(const CvCam *c, float x0, float y0, float x1, float y1, float h, int page, CvItem *it);
/* a billboard at (x, y, h): its rectangle px..px+w, py..py+hh pixels from the point's pixel */
void cv_item_sprite(const CvCam *c, float x, float y, float h, float px, float py, float w, float hh, int page, CvItem *it);
int  cv_in_front(const CvItem *a, const CvItem *b);        /* +1 a over b, -1 b over a, 0 no rule (key) */
/* fills out[] with the drawing order; among items free to go, the bound page goes first.
 * Returns the number of page changes along the order. Cycles are broken, never hang. */
int  cv_order(const CvItem *it, int n, int *out);

/* ---- see-through (C33): the building is in front of the player and its outline covers the
 * player's body near the screen centre */
int  cv_covers(const CvCam *c, const CityBlock *b, float px, float py, float ph);
int  cv_see_through(const CvCam *c, const CityBlock *b, float px, float py);

/* ---- HUD (C18): an off-screen target's arrow, on the screen edge inset by margin, toward it.
 * 0 = the target is on screen (no arrow). */
int  cv_edge_arrow(float sx, float sy, float margin, float *ax, float *ay, float *dx, float *dy);

/* ---- sprite names (C35): pak name without direction, the direction and mirroring as anim.c.
 * pedestrians <prefix>_walk (moving, 5 dirs) or <prefix>_idle (dir s); cars <prefix> (5 dirs) */
typedef struct { char name[32]; int dir, mirror; } CvRef;
int  cv_life_ref(const CvCam *c, const LifeSprite *s, CvRef *out);   /* 0 = no prefix */
/* "npc_fixer_s" -> base "npc_fixer", PAK_DIR_S; without a direction suffix: the name, PAK_DIR_NONE */
int  cv_split_dir(const char *name, char *base, int n);

#endif
