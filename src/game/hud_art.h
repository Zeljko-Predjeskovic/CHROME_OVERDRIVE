/* HUD from the ui art of chrome.pak (B19). */
#ifndef GAME_HUD_ART_H
#define GAME_HUD_ART_H
#include "game/game.h"
int draw_hud_art(const Game *g);   /* 1 = drawn; 0 = art missing, draw the old HUD */
#endif
