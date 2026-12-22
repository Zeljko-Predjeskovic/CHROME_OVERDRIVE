/* Autopilot for tests: plays the arena through the pad like a person would (it sees enemy
 * signals at once, so it is a strong player, not a fair one). Used by the PPSSPP autotest
 * and as a native balance check: a strong player must be able to clear waves. */
#ifndef BOT_H
#define BOT_H
#include "game/game.h"

typedef struct { unsigned tick; int target; } Bot;

/* returns the buttons to hold this frame and sets the stick (0..255) */
unsigned bot_play(Bot *b, const Game *g, int *lx, int *ly);
/* index of a living enemy within dist of the player (staggered ones only if need_stagger), or -1 */
int bot_enemy_near(const Game *g, float dist, int need_stagger);

#endif
