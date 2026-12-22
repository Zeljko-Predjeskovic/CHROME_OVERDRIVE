/* Test build only (make AUTOTEST=1): plays the arena by script in PPSSPP, dumps frames to
 * BMP files in shots/ and writes yes/no checks to shots/autotest.log. Emulator runs answer "does it do
 * what is written", never "how fast". */
#ifndef AUTOTEST_H
#define AUTOTEST_H
#include "game/game.h"

void autotest_init(Game *g);
/* fills the pad for this frame; returns 0 when the script has ended */
int  autotest_input(unsigned *held, unsigned *pressed, int *lx, int *ly);
void autotest_after_draw(void);
void autotest_shot(const char *name);   /* dump the frame just shown */

#endif
