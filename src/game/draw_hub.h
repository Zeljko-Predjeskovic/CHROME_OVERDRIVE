/* Drawing of the hideout (B21, docs/HUB_SPEC.md H2-H5, H21-H23). Only reads the Game state. */
#ifndef GAME_DRAW_HUB_H
#define GAME_DRAW_HUB_H
#include "game/draw.h"

/* the whole frame while g->mode == GAME_MODE_HUB (instead of draw_frame) */
void draw_hub(const Game *g, const DrawStats *st);
/* after draw_frame in a run / infiltration: the "to the hideout" line and DATA on the end
 * screens, the RETURN TO HUB line in the pause screen */
void draw_hub_overlay(const Game *g);

#endif
