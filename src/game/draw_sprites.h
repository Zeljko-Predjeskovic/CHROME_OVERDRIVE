/* Pixel-art sprites from chrome.pak (B18). Everything here is optional: without the pak, or for
 * any sprite that is missing, draw.c keeps drawing its graybox shapes. Only reads the Game state. */
#ifndef GAME_DRAW_SPRITES_H
#define GAME_DRAW_SPRITES_H
#include "game/game.h"
#include "game/anim.h"
#include "core/pak.h"

void draw_sprites_init(void);                    /* after gfx_init: load the pak, pages, floor */
int  draw_sprites_floor(void);                   /* textured floor; 1 = drawn (skip the graybox floor) */
int  draw_sprites_actor(const Game *g, int i);   /* queue actor i; 1 = drawn as a sprite */
int  draw_sprites_ghosts(const Game *g, int i);  /* Overdrive afterimages; 1 = handled */
/* Z2: a recorded figure (time/room.h troom_ghost): tinted, a `glow` coloured silhouette over it
 * (alpha 0 = none), flash > 0 adds the white hit flash */
int  draw_sprites_figure(const Actor *a, const AnimCtx *c, uint32_t tint, uint32_t glow, int flash);
/* B19: queue a room prop (PAK_DIR_NONE) or an NPC (npc_<..>, direction s, idle loop); 1 = queued */
int  draw_sprites_prop(const char *name, int npc, int anim, float x, float y, float h, uint32_t tick);
void draw_sprites_flush(const Game *g);
/* B19, 2D HUD art (PAK_DIR_NONE sprites); 1 = drawn, 0 = missing (draw the old HUD) */
int  draw_ui_has(const char *name);
int  draw_ui(const char *name, int frame, float x, float y, uint32_t c);
int  draw_ui_crop(const char *name, int frame, int cx, int cy, int cw, int ch, float x, float y, uint32_t c);          /* corpses, slash effects, then the queue by page */
void draw_sprites_stats(int *sprites, int *pages_bound);
/* B20: the cell size of a ui sprite; 0 = missing */
int  draw_ui_size(const char *name, int *w, int *h);
/* B20: a world texture (tex_*) for static geometry: its page and u0 v0 u1 v1 (32768 = page width); 0 = missing */
int  draw_sprites_tex(const char *name, int *page, uint16_t uv[4]);
/* B23 city (draw_city.c draws its sprites itself, back to front): the loaded pak (NULL without one)
 * and the gfx page of a pak page (-1) */
const Pak *draw_sprites_pak(void);
int  draw_sprites_gu_page(int pak_page);
#endif
