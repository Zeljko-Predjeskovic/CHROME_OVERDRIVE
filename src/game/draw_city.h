/* The open city's picture (CITY_SPEC C33-C37, B23 RENDER): textured ground, buildings as boxes
 * with facades, signs, entities, life and the player back to front, day/night tint, see-through,
 * the city HUD with the minimap, then the SYSTEMS UI (draw_talk). PSP only; the maths is in
 * city_view.c (host-tested). draw.c calls draw_city for GAME_MODE_CITY. */
#ifndef GAME_DRAW_CITY_H
#define GAME_DRAW_CITY_H
#include "game/draw.h"
#include "city/life.h"

void draw_city(const Game *g, const DrawStats *st);

/* C37 budget of the last city frame: ground tiles, building boxes, sprites, texture binds (the
 * finished frame before), page changes along the back-to-front order */
typedef struct { int tiles, boxes, sprites, binds, page_changes, items; } DrawCityStats;
void draw_city_stats(DrawCityStats *s);

#ifdef SHOTS
/* picture test only: drawn as life when life_drawables has none (LIFE not merged yet) */
void draw_city_test_life(const LifeSprite *s, int n);
#endif
#endif
