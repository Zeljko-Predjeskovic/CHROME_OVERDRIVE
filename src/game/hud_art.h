/* HUD from the ui art of chrome.pak (B19, B20). The layout numbers below are the art's
 * (tools/art/ui.py SHOP_LAYOUT, CARD_LAYOUT, HUD_BR_LAYOUT; tools/art/ui_stealth.py HUD_OBJ_LAYOUT),
 * checked against the Python tables by tools/art/test_ui_stealth.py. The inline helpers are pure
 * (host-tested in tests/test_art_layout.c). */
#ifndef GAME_HUD_ART_H
#define GAME_HUD_ART_H
#include "game/game.h"
int draw_hud_art(const Game *g);   /* 1 = drawn; 0 = art missing, draw the old HUD */
/* B20: bottom-right level / XP / credits frame and the run minimap; 0 = art missing (old look) */
int hud_art_level_panel(const Game *g);
int hud_art_minimap(const Game *g);
/* B21: the boss bar (name, HP, phase ticks) top centre in the HUD look; 0 = art or font missing */
int hud_art_boss_bar(const Game *g);

/* shop_frame 256 x 256 (A32): the list is one panel, the code draws rows of HUD_SHOP_ROW_H */
#define HUD_SHOP_SIZE 256
#define HUD_SHOP_Y 8
#define HUD_SHOP_TITLE_X 12
#define HUD_SHOP_TITLE_Y 7
#define HUD_SHOP_TITLE_W 170
#define HUD_SHOP_TITLE_H 14
#define HUD_SHOP_LIST_X 10
#define HUD_SHOP_LIST_Y 30
#define HUD_SHOP_LIST_W 150
#define HUD_SHOP_LIST_H 190
#define HUD_SHOP_ROW_H 20
#define HUD_SHOP_DETAIL_X 168
#define HUD_SHOP_DETAIL_Y 30
#define HUD_SHOP_DETAIL_W 78
#define HUD_SHOP_DETAIL_H 190
#define HUD_SHOP_ICON_X 175
#define HUD_SHOP_ICON_Y 38
#define HUD_SHOP_ICON_W 64
#define HUD_SHOP_ICON_H 64
#define HUD_SHOP_FOOTER_X 10
#define HUD_SHOP_FOOTER_Y 228
#define HUD_SHOP_FOOTER_W 236
#define HUD_SHOP_FOOTER_H 18
/* card_frame 128 x 128: one level-up card */
#define HUD_CARD_W 128
#define HUD_CARD_H 128
#define HUD_CARD_Y 72
#define HUD_CARD_GAP 10
#define HUD_CARD_TITLE_X 10
#define HUD_CARD_TITLE_Y 8
#define HUD_CARD_TITLE_W 108
#define HUD_CARD_TITLE_H 12
#define HUD_CARD_ICON_X 48
#define HUD_CARD_ICON_Y 28
#define HUD_CARD_ICON_W 32
#define HUD_CARD_ICON_H 32
#define HUD_CARD_TEXT_X 10
#define HUD_CARD_TEXT_Y 68
#define HUD_CARD_TEXT_W 108
#define HUD_CARD_TEXT_H 50
/* hud_frame_bottom_right 160 x 32 (A31) */
#define HUD_BR_W 160
#define HUD_BR_H 32
#define HUD_BR_XP_BAR_X 44
#define HUD_BR_XP_BAR_Y 7
#define HUD_BR_XP_BAR_W 72
#define HUD_BR_XP_BAR_H 4
#define HUD_BR_LV_TEXT_X 14
#define HUD_BR_LV_TEXT_Y 4
#define HUD_BR_LV_TEXT_W 28
#define HUD_BR_LV_TEXT_H 8
#define HUD_BR_CR_TEXT_X 14
#define HUD_BR_CR_TEXT_Y 18
#define HUD_BR_CR_TEXT_W 70
#define HUD_BR_CR_TEXT_H 8
#define HUD_BR_CW_TEXT_X 96
#define HUD_BR_CW_TEXT_Y 18
#define HUD_BR_CW_TEXT_W 52
#define HUD_BR_CW_TEXT_H 8
/* hud_obj_panel 128 x 40 (stealth objective line, top right; drawn by the stealth mode) */
#define HUD_OBJ_W 128
#define HUD_OBJ_H 40
#define HUD_OBJ_ICON_X 4
#define HUD_OBJ_ICON_Y 4
#define HUD_OBJ_ICON_W 32
#define HUD_OBJ_ICON_H 32
#define HUD_OBJ_TEXT_X 42
#define HUD_OBJ_TEXT_Y 8
#define HUD_OBJ_TEXT_W 76
#define HUD_OBJ_TEXT_H 9
#define HUD_OBJ_BAR_X 42
#define HUD_OBJ_BAR_Y 26
#define HUD_OBJ_BAR_W 76
#define HUD_OBJ_BAR_H 4

/* icons of the level-up cards and the shop (tools/art/ui_icons.py, same order as the enums) */
static inline const char *hud_upgrade_icon(int id) {
    static const char *const k[UP_COUNT] = {
        "icon_upgrade_blood_mirror", "icon_upgrade_spark_trail", "icon_upgrade_data_harvest", "icon_upgrade_drum_mag",
        "icon_upgrade_coolant_loop", "icon_upgrade_bullet_reflection", "icon_upgrade_blood_rush",
        "icon_upgrade_ground_breaker", "icon_upgrade_mono_edge", "icon_upgrade_breaker", "icon_upgrade_second_pulse",
        "icon_upgrade_chrome_skin" };
    return id >= 0 && id < UP_COUNT ? k[id] : 0;
}
static inline const char *hud_implant_icon(int id) {
    static const char *const k[IMP_COUNT] = {
        "icon_implant_weakpoint_optics", "icon_implant_data_optics", "icon_implant_scythe_arms",
        "icon_implant_subdermal_armor", "icon_implant_phantom_core", "icon_implant_reflex_tuner" };
    return id >= 0 && id < IMP_COUNT ? k[id] : 0;
}
static inline const char *hud_item_icon(ItemRef it) {
    static const char *const k_weapon[PW_COUNT] = { "icon_weapon_katana", "icon_weapon_pistol", "icon_weapon_hammer",
                                                     "icon_weapon_shotgun" };
    switch (it.type) {
    case ITEM_MEDKIT:  return "icon_pickup_hp";
    case ITEM_RAMCHIP: return "icon_pickup_ram";
    case ITEM_UPCHIP:  return "icon_pickup_item";
    case ITEM_IMPLANT: return hud_implant_icon(it.id);
    case ITEM_WEAPON:  return it.id >= 0 && it.id < PW_COUNT ? k_weapon[it.id] : 0;
    default:           return 0;
    }
}

/* card k of n, left edge on screen (480 wide); the shop frame's left edge */
static inline float hud_card_x(int k, int n) {
    int total = n * HUD_CARD_W + (n - 1) * HUD_CARD_GAP;
    return (float)((480 - total) / 2 + k * (HUD_CARD_W + HUD_CARD_GAP));
}
static inline float hud_shop_x(void) { return (float)((480 - HUD_SHOP_SIZE) / 2); }

/* the minimap panel (screen rectangle, top right under the room label) and the centre of room
 * i's 8 x 8 icon: layers bottom (start) to top (exit), whole pixels */
#define HUD_MAP_X 410
#define HUD_MAP_Y 22
#define HUD_MAP_W 66
#define HUD_MAP_ROW 16
#define HUD_MAP_COL 20
static inline void hud_minimap_panel(const RunMap *m, float *x, float *y, float *w, float *h) {
    *x = HUD_MAP_X; *y = HUD_MAP_Y; *w = HUD_MAP_W; *h = (float)(m->nlayers * HUD_MAP_ROW + 6);
}
static inline void hud_minimap_node(const RunMap *m, int i, float *x, float *y) {
    const Room *r = &m->room[i];
    int n = m->layer_size[r->layer];
    *x = (float)(HUD_MAP_X + HUD_MAP_W / 2 + ((2 * r->slot - (n - 1)) * HUD_MAP_COL) / 2);
    *y = (float)(HUD_MAP_Y + 3 + HUD_MAP_ROW / 2 + (m->nlayers - 1 - r->layer) * HUD_MAP_ROW);
}
#endif
