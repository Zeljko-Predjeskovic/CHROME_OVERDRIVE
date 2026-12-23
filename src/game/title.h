/* Title screen (B19): title_background and logo_title from chrome.pak, PRESS START, version.
 * B21 (HUB_SPEC H1): no mode choice any more - Start or X goes to the hideout, whose mission
 * terminal picks RUN or INFILTRATION. */
#ifndef GAME_TITLE_H
#define GAME_TITLE_H
#include <stdint.h>
void draw_title(uint32_t frame);
/* 1 when this frame's presses leave the title (Start or X) */
int  title_go(unsigned pressed);
#endif
