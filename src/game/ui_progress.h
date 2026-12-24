/* B15 graybox UI of the run progression (progress_flow.h): pickups on the floor, floating
 * "+12 CR" texts, the merchant prompt, the level / XP / credits strip, the level-up cards and the
 * shop screen with its CYBERWARE tab. Only reads the Game state. */
#ifndef UI_PROGRESS_H
#define UI_PROGRESS_H
#include "game/game.h"
void ui_progress_world(const Game *g);   /* in the 3D pass, after draw_run_world */
void ui_progress_hud(const Game *g);     /* in the 2D pass, after draw_run_hud */
void ui_progress_screens(const Game *g); /* only the open shop / vendor screen (the city's vendors, C67) */
#endif
