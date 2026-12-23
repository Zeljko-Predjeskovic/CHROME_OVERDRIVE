/* Title screen (B19): title_background and logo_title from chrome.pak, PRESS START, version.
 * B20 (STEALTH_SPEC S1): the mode choice RUN / INFILTRATION (sel: TITLE_* of stealth_flow.h). */
#ifndef GAME_TITLE_H
#define GAME_TITLE_H
#include <stdint.h>
void draw_title(uint32_t frame, int sel);
#endif
