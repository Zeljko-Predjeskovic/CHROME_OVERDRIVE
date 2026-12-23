/* B20 art integration layouts (pure parts of hud_art.h and draw_run.h, docs/ASSETS.md A31-A34):
 * icon names for cards and shop items, minimap nodes inside the panel, cards and shop rows inside
 * their frames, textured wall strips along the far walls without the door gaps. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "test.h"
#include "game/hud_art.h"
#include "game/draw_run.h"

static int ui_file(const char *name) {
    char path[96];
    if (!name) return 0;
    snprintf(path, sizeof(path), "assets/fix/ui/%s.png", name);
    FILE *f = fopen(path, "rb");
    if (f) fclose(f);
    return f != NULL;
}

TEST(art_every_upgrade_implant_and_shop_item_has_its_icon) {
    for (int i = 0; i < UP_COUNT; i++) {
        EXPECT(ui_file(hud_upgrade_icon(i)));
        for (int j = 0; j < i; j++) EXPECT(strcmp(hud_upgrade_icon(i), hud_upgrade_icon(j)) != 0);
    }
    for (int i = 0; i < IMP_COUNT; i++) {
        EXPECT(ui_file(hud_implant_icon(i)));
        for (int j = 0; j < i; j++) EXPECT(strcmp(hud_implant_icon(i), hud_implant_icon(j)) != 0);
    }
    EXPECT(hud_upgrade_icon(-1) == NULL && hud_upgrade_icon(UP_COUNT) == NULL);
    EXPECT(hud_implant_icon(IMP_NONE) == NULL && hud_implant_icon(IMP_COUNT) == NULL);
    ItemRef it = { ITEM_MEDKIT, 0 };
    EXPECT(ui_file(hud_item_icon(it)));
    it.type = ITEM_RAMCHIP; EXPECT(ui_file(hud_item_icon(it)));
    it.type = ITEM_UPCHIP;  EXPECT(ui_file(hud_item_icon(it)));
    for (int w = 0; w < PW_COUNT; w++) { it.type = ITEM_WEAPON; it.id = (int8_t)w; EXPECT(ui_file(hud_item_icon(it))); }
    for (int k = 0; k < IMP_COUNT; k++) { it.type = ITEM_IMPLANT; it.id = (int8_t)k; EXPECT(strcmp(hud_item_icon(it), hud_implant_icon(k)) == 0); }
    it.type = ITEM_NONE; EXPECT(hud_item_icon(it) == NULL);
    /* the stealth names of docs/STEALTH_SPEC.md exist as art */
    static const char *const k_stealth[] = { "icon_alert_suspicious", "icon_alert_spotted", "icon_obj_code",
        "icon_obj_hostage", "icon_obj_data", "icon_obj_exit", "icon_keycard", "icon_camera_off", "hud_obj_panel" };
    for (unsigned k = 0; k < sizeof(k_stealth) / sizeof(k_stealth[0]); k++) EXPECT(ui_file(k_stealth[k]));
}

TEST(art_minimap_nodes_sit_inside_the_panel_apart) {
    RunMap m;
    for (uint32_t seed = 1; seed < 300; seed++) {
        runmap_generate(&m, seed);
        float px, py, pw, ph;
        hud_minimap_panel(&m, &px, &py, &pw, &ph);
        EXPECT(px >= 0 && py >= 0 && px + pw <= 480 && py + ph <= 272);
        for (int i = 0; i < m.nrooms; i++) {
            float x, y;
            hud_minimap_node(&m, i, &x, &y);
            EXPECT(x - 6 >= px && x + 6 <= px + pw);      /* an 8 x 8 icon plus its 1-px frame */
            EXPECT(y - 6 >= py && y + 6 <= py + ph);
            EXPECT(x == floorf(x) && y == floorf(y));      /* whole pixels: 1 texel = 1 pixel */
            for (int j = 0; j < i; j++) {
                float a, b;
                hud_minimap_node(&m, j, &a, &b);
                EXPECT(fabsf(a - x) >= 12 || fabsf(b - y) >= 12);
            }
        }
    }
}

TEST(art_cards_and_shop_rows_fit_their_frames) {
    for (int n = 1; n <= PROG_OFFER_N; n++) {
        float end = -1;
        for (int k = 0; k < n; k++) {
            float x = hud_card_x(k, n);
            EXPECT(x >= 4 && x + HUD_CARD_W <= 480 - 4);
            EXPECT(x >= end + 6);                          /* a gap between the cards */
            EXPECT(x == floorf(x));
            end = x + HUD_CARD_W;
        }
    }
    EXPECT(HUD_CARD_Y + HUD_CARD_H <= 210);                /* above the button hints */
    EXPECT(HUD_SHOP_Y >= 0 && HUD_SHOP_Y + HUD_SHOP_SIZE <= 272 && hud_shop_x() + HUD_SHOP_SIZE <= 480);
    /* 4 shop items and 6 implants plus the capacity line fit the list */
    EXPECT(SHOP_SLOTS * HUD_SHOP_ROW_H + 4 <= HUD_SHOP_LIST_H);
    EXPECT(IMP_COUNT * HUD_SHOP_ROW_H + 30 <= HUD_SHOP_LIST_H);
    /* a row has two lines: the name, then kind and price; the longest names fit (6 px per character) */
    EXPECT(HUD_SHOP_ROW_H >= 2 * 9);
    for (int i = 0; i < IMP_COUNT; i++) EXPECT((int)strlen(g_implants[i].name) * 6 + 8 <= HUD_SHOP_LIST_W);
    EXPECT((int)strlen("IMPLANT") * 6 + 8 * 6 + 16 <= HUD_SHOP_LIST_W);
    for (int i = 0; i < UP_COUNT; i++) EXPECT((int)strlen(g_upgrades[i].name) * 6 <= HUD_CARD_TITLE_W);
}

static float covered(const WallStrip *s, int n, int face, float a, float b) {
    float len = 0;
    for (int k = 0; k < n; k++) {
        if (s[k].face != face) continue;
        float s0 = face == 0 ? s[k].x0 : s[k].y0, s1 = face == 0 ? s[k].x1 : s[k].y1;
        float lo = s0 > a ? s0 : a, hi = s1 < b ? s1 : b;
        if (hi > lo) len += hi - lo;
    }
    return len;
}

TEST(art_wall_strips_cover_the_far_walls_but_not_the_doors) {
    RunMap m;
    for (uint32_t seed = 1; seed < 120; seed++) {
        runmap_generate(&m, seed);
        for (int i = 0; i < m.nrooms; i++) {
            const Room *r = &m.room[i];
            WallStrip s[DRAW_RUN_STRIPS_MAX];
            int n = draw_run_wall_strips(r, s, DRAW_RUN_STRIPS_MAX);
            EXPECT(n > 0 && n <= DRAW_RUN_STRIPS_MAX);
            float hw = (float)r->hw, hh = (float)r->hh, gaps = 0;
            for (int d = 0; d < r->ndoors; d++) {
                if (r->door[d].wall != WALL_YNEG) continue;
                float g0 = (float)r->door[d].pos - RUN_DOOR_HALF, g1 = (float)r->door[d].pos + RUN_DOOR_HALF;
                EXPECT(covered(s, n, 0, g0 + 0.01f, g1 - 0.01f) < 0.001f);     /* never across a door */
                gaps += (g1 < hw ? g1 : hw) - (g0 > -hw ? g0 : -hw);
            }
            EXPECT(fabsf(covered(s, n, 0, -hw, hw) - (2 * hw - gaps)) < 0.01f);   /* the rest is covered */
            EXPECT(fabsf(covered(s, n, 1, -hh, hh) - 2 * hh) < 0.01f);
            for (int k = 0; k < n; k++) {
                float len = s[k].face == 0 ? s[k].x1 - s[k].x0 : s[k].y1 - s[k].y0;
                EXPECT(len > 0 && len <= DRAW_RUN_WALL_TILE + 0.001f);
                EXPECT(s[k].u0 >= 0 && s[k].u1 <= 1.0001f && s[k].u1 > s[k].u0);
                EXPECT(fabsf((s[k].u1 - s[k].u0) * DRAW_RUN_WALL_TILE - len) < 0.01f);   /* 1 texel per E ratio kept */
                if (s[k].face == 0) EXPECT(s[k].y0 == -hh && s[k].y1 == -hh);
                else EXPECT(s[k].x0 == -hw && s[k].x1 == -hw);
            }
        }
    }
}

TEST(art_wall_texture_is_one_per_room_and_known) {
    RunMap m;
    runmap_generate(&m, 7);
    int seen[8] = { 0 };
    for (uint32_t seed = 1; seed < 40; seed++) {
        runmap_generate(&m, seed);
        for (int i = 0; i < m.nrooms; i++) {
            const char *t = draw_run_wall_texture(&m.room[i], i);
            EXPECT(t && strncmp(t, "tex_wall_", 9) == 0);
            EXPECT(strcmp(t, draw_run_wall_texture(&m.room[i], i)) == 0);   /* the same every frame */
            char path[96];
            snprintf(path, sizeof(path), "assets/fix/world/%s.png", t);
            FILE *f = fopen(path, "rb");
            EXPECT(f != NULL);
            if (f) fclose(f);
            seen[(unsigned char)t[9] % 8] = 1;
        }
    }
    int kinds = 0;
    for (int k = 0; k < 8; k++) kinds += seen[k];
    EXPECT(kinds >= 2);                                    /* rooms do not all look the same */
}
