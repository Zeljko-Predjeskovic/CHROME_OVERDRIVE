/* Infiltration map: generation and geometry (docs/STEALTH_SPEC.md S3-S7). STUB */
#pragma GCC diagnostic ignored "-Wunused-parameter"
#include <string.h>
#include "stealth/stealth.h"
void st_generate(StMap *m, uint32_t seed, int level) { memset(m, 0, sizeof(*m)); (void)seed; m->level = level; }
void st_tile_center(int tx, int ty, float *x, float *y) { *x = 0; *y = 0; (void)tx; (void)ty; }
int  st_tile_of(float x, float y, int *tx, int *ty) { *tx = 0; *ty = 0; (void)x; (void)y; return 0; }
int  st_blocked(const StMap *m, float x, float y) { return 0; }
void st_move(const StMap *m, float *x, float *y, float dx, float dy, float r) { *x += dx; *y += dy; }
int  st_los(const StMap *m, float x0, float y0, float x1, float y1) { return 1; }
int  st_sees(const StMap *m, float cx, float cy, float face, float half, float range, float x, float y) { return 0; }
int  st_path_dir(const StMap *m, float x, float y, float tx, float ty, float *dx, float *dy) { *dx = *dy = 0; return 0; }
