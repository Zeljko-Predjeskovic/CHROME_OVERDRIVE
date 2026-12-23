/* HUD art names (B19): which ui sprite of chrome.pak shows a weapon, a hack or a status, and
 * where the RAM pips sit in the frame's trough. Pure C, host-tested in tests/test_hud.c. */
#ifndef GAME_HUD_NAMES_H
#define GAME_HUD_NAMES_H
#include "run/runmap.h"
#include "combat/combat.h"
#include "combat/status.h"

/* the frame's inner rectangles (tools/art/ui.py HUD_LAYOUT), relative to its top-left */
#define HUD_PORTRAIT_X 6
#define HUD_PORTRAIT_Y 6
#define HUD_PORTRAIT_W 36
#define HUD_PORTRAIT_H 40
#define HUD_HP_X 52
#define HUD_HP_Y 13
#define HUD_HP_W 68
#define HUD_HP_H 7
#define HUD_RAM_X 52
#define HUD_RAM_Y 31
#define HUD_RAM_W 60
#define HUD_RAM_H 4

const char *hud_icon_melee(const Moveset *m);   /* NULL = no art for it */
const char *hud_icon_gun(const GunDef *g);
const char *hud_icon_hack(HackId h);
const char *hud_icon_status(StatusId s);
/* B21 merge: frame of minimap_icons for a room type (0 start .. 4 exit; vendors use the shop icon 2,
 * the art has no frames for them); hud_minimap_letter: a letter drawn on top for a vendor, else 0 */
int  hud_minimap_icon(int room_type);
char hud_minimap_letter(int room_type);
/* pip k of rmax inside the RAM trough: x offset from the trough's left and width, whole pixels,
 * 1 px gaps, together exactly the trough's width */
void hud_ram_pip(int k, int rmax, int *x, int *w);
#endif
