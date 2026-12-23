/* Title screen (B19). Without the art a plain text title; never blocks the game. */
#include "gfx.h"
#include "version.h"
#include "game/draw_sprites.h"
#include "game/title.h"
#include "game/stealth_flow.h"

void draw_title(uint32_t frame, int sel) {
    if (!draw_ui("title_background", 0, 0, 0, RGBA(255, 255, 255, 255)))
        gfx_rect(0, 0, SCR_W, SCR_H, RGBA(8, 9, 26, 255));
    if (!draw_ui("logo_title", 0, (SCR_W - 256) / 2, 26, RGBA(255, 255, 255, 255)))
        gfx_text_c(SCR_W / 2, 50, "CHROME//OVERDRIVE", RGBA(224, 60, 180, 255), 3);
    static const char *const k_mode[TITLE_ITEMS] = { "RUN", "INFILTRATION" };
    for (int k = 0; k < TITLE_ITEMS; k++) {   /* B20, S1: up / down picks the mode */
        float y = 158 + (float)k * 18;
        int on = k == sel;
        if (on) {
            int w = gfx_text_w(k_mode[k], 2);
            gfx_rect(SCR_W / 2 - (float)w / 2 - 14, y - 3, (float)w + 28, 18, RGBA(8, 9, 26, 170));
            gfx_text(SCR_W / 2 - (float)w / 2 - 12, y, ">", RGBA(40, 230, 255, 255), 2);
        }
        gfx_text_c(SCR_W / 2 + 1, y + 1, k_mode[k], RGBA(8, 9, 26, 255), 2);
        gfx_text_c(SCR_W / 2, y, k_mode[k], on ? RGBA(255, 255, 255, 255) : RGBA(126, 132, 166, 255), 2);
    }
    if ((frame / 30) % 2 == 0) {
        gfx_text_c(SCR_W / 2 + 1, 213, "PRESS START", RGBA(8, 9, 26, 255), 2);
        gfx_text_c(SCR_W / 2, 212, "PRESS START", RGBA(255, 122, 216, 255), 2);
    }
    gfx_text(SCR_W - 6 - (float)gfx_text_w(GAME_VERSION, 1), SCR_H - 12, GAME_VERSION, RGBA(163, 169, 196, 255), 1);
    gfx_text(6, SCR_H - 12, "EARLY ALPHA - THINGS WILL BREAK", RGBA(126, 132, 166, 255), 1);
}
