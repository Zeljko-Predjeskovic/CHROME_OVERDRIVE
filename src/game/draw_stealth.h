/* Infiltration drawing (B20, docs/STEALTH_SPEC.md S13, S19, S20): the maze, props, vision cones,
 * alert icons and meters, the objective line, the alarm bar, the overview map and the screens.
 * Only reads the Game state. */
#ifndef DRAW_STEALTH_H
#define DRAW_STEALTH_H
#include "game/game.h"
void draw_stealth_world(const Game *g);   /* 3D pass, instead of the arena: maze, props, cones */
void draw_stealth_hud(const Game *g);     /* 2D pass, after the HUD */
#endif
