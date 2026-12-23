/* Run mode graybox (B14): room walls with doors (red locked, cyan open), pillars, the merchant
 * marker, the minimap of the run graph, the room label, the fade and the death / results screens.
 * B20: the room-facing faces of the far walls carry a wall texture (pure layout below, tested). */
#ifndef DRAW_RUN_H
#define DRAW_RUN_H
#include "game/game.h"
void draw_run_world(const Game *g);   /* in the 3D pass, after the static arena */
void draw_run_hud(const Game *g);     /* in the 2D pass, after the HUD */

#define DRAW_RUN_WALL_TILE  44.0f     /* A10: 64 texels on 44 E, like the floor */
#define DRAW_RUN_STRIPS_MAX 40
/* one tile of a far wall's room-facing face: face 0 = the -y wall (x0..x1 at y = -hh),
 * face 1 = the -x wall (y0..y1 at x = -hw); u0..u1 = part of the texture width (0..1) */
typedef struct { float x0, y0, x1, y1, u0, u1; int face; } WallStrip;
/* the strips of room r, world-aligned tiles (the pattern runs on across door gaps); returns the count */
static inline int draw_run_wall_strip_line(float a, float b, int face, float at, WallStrip *out, int n, int max) {
    while (a < b - 0.001f && n < max) {
        float t0 = (float)(int)((a + 100000.0f) / DRAW_RUN_WALL_TILE) * DRAW_RUN_WALL_TILE - 100000.0f;
        if (t0 > a) t0 -= DRAW_RUN_WALL_TILE;
        float e = t0 + DRAW_RUN_WALL_TILE < b ? t0 + DRAW_RUN_WALL_TILE : b;
        WallStrip *s = &out[n++];
        s->face = face;
        s->u0 = (a - t0) / DRAW_RUN_WALL_TILE;
        s->u1 = (e - t0) / DRAW_RUN_WALL_TILE;
        if (face == 0) { s->x0 = a; s->x1 = e; s->y0 = s->y1 = at; }
        else { s->y0 = a; s->y1 = e; s->x0 = s->x1 = at; }
        a = e;
    }
    return n;
}
static inline int draw_run_wall_strips(const Room *r, WallStrip *out, int max) {
    float hw = (float)r->hw, hh = (float)r->hh, gaps[RUN_DOORS_MAX];
    int ng = 0, n = 0;
    for (int d = 0; d < r->ndoors; d++) if (r->door[d].wall == WALL_YNEG) gaps[ng++] = (float)r->door[d].pos;
    for (int i = 1; i < ng; i++)
        for (int j = i; j > 0 && gaps[j] < gaps[j - 1]; j--) { float t = gaps[j]; gaps[j] = gaps[j - 1]; gaps[j - 1] = t; }
    float x = -hw;
    for (int i = 0; i <= ng; i++) {   /* the -y wall between its doors */
        float end = i < ng ? gaps[i] - RUN_DOOR_HALF : hw;
        if (end > hw) end = hw;
        if (end > x) n = draw_run_wall_strip_line(x, end, 0, -hh, out, n, max);
        if (i < ng && gaps[i] + RUN_DOOR_HALF > x) x = gaps[i] + RUN_DOOR_HALF;
    }
    return draw_run_wall_strip_line(-hh, hh, 1, -hw, out, n, max);
}
/* the wall texture of a room: brick in the street rooms, concrete in the shop and the elite room */
static inline const char *draw_run_wall_texture(const Room *r, int index) {
    if (r->type == ROOM_SHOP) return "tex_wall_concrete_b";
    if (r->type == ROOM_CLINIC) return "tex_wall_facility_a";   /* B21: the clinic is clean; the other vendors are street */
    if (r->type == ROOM_ELITE || r->type == ROOM_EXIT) return "tex_wall_concrete_a";
    return (index + (int)(r->seed & 1u)) % 2 ? "tex_wall_brick_b" : "tex_wall_brick_a";
}
#endif
