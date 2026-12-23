/* LIFE internals shared by life.c (movers, music, RAM) and cityhack.c (hacks, heat, shards).
 * Not a contract: only these two files include it. */
#ifndef CITY_LIFE_INT_H
#define CITY_LIFE_INT_H
#include "game/game.h"

void life_sfx(Game *g, int id);
void life_msg(Game *g, const char *text);
void cityhack_update(Game *g);              /* uploads, cameras, heat, patrol: once per life_update */
void cityhack_init(Game *g);                /* after life_init's reset */

#endif
