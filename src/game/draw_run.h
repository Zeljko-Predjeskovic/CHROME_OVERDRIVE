/* Run mode graybox (B14): room walls with doors (red locked, cyan open), pillars, the merchant
 * marker, the minimap of the run graph, the room label, the fade and the death / results screens. */
#ifndef DRAW_RUN_H
#define DRAW_RUN_H
#include "game/game.h"
void draw_run_world(const Game *g);   /* in the 3D pass, after the static arena */
void draw_run_hud(const Game *g);     /* in the 2D pass, after the HUD */
#endif
