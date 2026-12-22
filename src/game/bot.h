/* Autopilot for tests: plays the arena through the pad like a person would (it sees enemy
 * signals at once, so it is a strong player, not a fair one). Used by the PPSSPP autotest
 * and as a native balance check: a strong player must be able to clear waves. */
#ifndef BOT_H
#define BOT_H
#include "game/game.h"

typedef struct {
    unsigned tick; int target;
    /* run mode (B15): screens, pickups, the merchant and the way to the next door */
    uint32_t shop_key;             /* run seed and room of the shop already visited, 0 = none */
    int shop_bought;               /* shop tab done in this visit: on to the CYBERWARE tab */
    int room_key, room_t;          /* frames since this room went quiet */
} Bot;

/* returns the buttons to hold this frame and sets the stick (0..255) */
unsigned bot_play(Bot *b, const Game *g, int *lx, int *ly);
/* index of a living enemy within dist of the player (staggered ones only if need_stagger), or -1 */
int bot_enemy_near(const Game *g, float dist, int need_stagger);
/* run mode: the door of the current room the bot heads for (towards an unseen shop, else deeper), or -1 */
int bot_next_door(const Game *g);

#endif
