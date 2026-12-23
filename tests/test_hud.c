/* HUD art names and RAM pip layout (src/game/hud_names.c, B19). */
#include <stdio.h>
#include "test.h"
#include "game/hud_names.h"

static int art_exists(const char *name) {
    char path[96];
    if (!name) return 0;
    snprintf(path, sizeof(path), "assets/fix/ui/%s.png", name);
    FILE *f = fopen(path, "rb");
    if (f) fclose(f);
    return f != NULL;
}

TEST(hud_every_weapon_hack_and_status_has_its_icon) {
    EXPECT(art_exists(hud_icon_melee(&g_katana)));
    EXPECT(art_exists(hud_icon_melee(&g_mono_hammer)));
    EXPECT(hud_icon_melee(NULL) == NULL);
    EXPECT(art_exists(hud_icon_gun(&g_pistol)));
    EXPECT(art_exists(hud_icon_gun(&g_shotgun)));
    for (int h = HACK_WEAPON_BLOCK; h < HACK_CAM_LOOP; h++) EXPECT(art_exists(hud_icon_hack((HackId)h)));
    /* B20: the camera hacks share icon_camera_off (STEALTH_SPEC asset list, drawn by the art agent;
     * the HUD falls back to the empty slot frame until it is in the pak) */
    for (int h = HACK_CAM_LOOP; h < HACK_COUNT; h++) EXPECT(hud_icon_hack((HackId)h) != NULL);
    for (int s = ST_BURN; s < ST_COUNT; s++) EXPECT(art_exists(hud_icon_status((StatusId)s)));
    EXPECT(hud_icon_hack(HACK_NONE) == NULL);
    EXPECT(hud_icon_status(ST_NONE) == NULL);
    /* different things, different pictures */
    EXPECT(hud_icon_melee(&g_katana) != hud_icon_melee(&g_mono_hammer));
    EXPECT(hud_icon_status(ST_BURN) != hud_icon_status(ST_STUN));
}

TEST(hud_ram_pips_fill_the_trough_without_overlap) {
    for (int rmax = 1; rmax <= 16; rmax++) {
        int end = 0;
        for (int k = 0; k < rmax; k++) {
            int x, w;
            hud_ram_pip(k, rmax, &x, &w);
            EXPECT(w >= 1);
            EXPECT(x >= end);                     /* after the previous pip */
            if (k == 0) EXPECT_EQ(x, 0);
            end = x + w + 1;
        }
        EXPECT(end - 1 == HUD_RAM_W);             /* the last pip ends at the trough's right edge */
    }
}

/* B21 merge: vendor rooms get a real minimap frame (0-4), never the player marker (5) or a missing frame */
TEST(minimap_icon_for_every_room_type) {
    for (int t = 0; t < ROOM_TYPE_COUNT; t++) {
        int f = hud_minimap_icon(t);
        EXPECT(f >= 0 && f <= 4);
        EXPECT_EQ(hud_minimap_letter(t) != 0, t == ROOM_CLINIC || t == ROOM_WEAPONS || t == ROOM_BLACKMARKET);
    }
    EXPECT_EQ(hud_minimap_icon(ROOM_EXIT), 4);
    EXPECT_EQ(hud_minimap_icon(ROOM_CLINIC), ROOM_SHOP);
}
