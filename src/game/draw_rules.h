/* Build 16 graybox feedback for the upgrade and cyberware rules (COMBAT_SPEC 22): shock trail,
 * shock wave ring, arm blade lunge, weak-spot markers. Only reads the Game state. */
#ifndef DRAW_RULES_H
#define DRAW_RULES_H
#include "game/game.h"
void draw_rules_world(const Game *g);   /* in the 3D pass, after the bodies */
#endif
