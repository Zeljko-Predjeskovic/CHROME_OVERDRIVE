/* Autopilot for tests: plays the arena through the pad like a person would (it sees enemy
 * signals at once, so it is a strong player, not a fair one). Used by the PPSSPP autotest
 * and as a native balance check: a strong player must be able to clear waves. */
#ifndef BOT_H
#define BOT_H
#include "game/game.h"
#include "game/bot_build.h"

typedef struct {
    unsigned tick; int target;
    /* run mode (B15): screens, pickups, the merchant and the way to the next door */
    uint32_t shop_key;             /* run seed and room of the shop already visited, 0 = none */
    int shop_bought;               /* shop tab done in this visit: on to the CYBERWARE tab */
    int room_key, room_t;          /* frames since this room went quiet */
    /* B17 (R67, R68): build policy (BotPolicy, 0 = BOT_FIRST) and route state */
    int policy;
    uint32_t final_shop;           /* run seed + 1 once the last shop visit before the exit is over */
    int heavy;                     /* holding a heavy to full charge */
    int vend_presses;              /* B21: presses on this vendor screen (a stuck plan leaves) */
} Bot;

/* returns the buttons to hold this frame and sets the stick (0..255) */
unsigned bot_play(Bot *b, const Game *g, int *lx, int *ly);
/* index of a living enemy within dist of the player (staggered ones only if need_stagger), or -1 */
int bot_enemy_near(const Game *g, float dist, int need_stagger);
/* run mode: the door of the current room the bot heads for (R67 route), or -1 */
int bot_next_door(const Bot *b, const Game *g);

#endif
