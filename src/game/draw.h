#ifndef DRAW_H
#define DRAW_H
#include "game/game.h"

typedef struct { int update_us, draw_us, ge_wait_us, build, fps; } DrawStats;

void draw_init(void);                      /* builds the static arena geometry once */
void draw_frame(const Game *g, const DrawStats *st);

#endif
