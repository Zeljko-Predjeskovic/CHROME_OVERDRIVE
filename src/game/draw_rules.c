/* Build 16 graybox feedback (draw_rules.h). Placeholder shapes in code; final art is Phase 3. */
#include <math.h>
#include "gfx.h"
#include "game/draw_rules.h"

#define C_TRAIL  RGBA(120, 200, 255, 255)
#define C_WAVE   RGBA(255, 220, 120, 255)
#define C_BLADE  RGBA(255, 60, 200, 255)
#define C_WEAK   RGBA(255, 230, 40, 255)
#define C_WHITE  RGBA(255, 255, 255, 255)
#define TRAIL_FRAMES 40.0f   /* rules.c, V50 */
#define WAVE_SHOW    20.0f
#define WAVE_RANGE   72.0f

void draw_rules_world(const Game *g) {
    const Combat *c = &g->cb;
    const Actor *p = &c->a[g->player];
    for (int i = 0; i < c->n; i++) {
        const Actor *a = &c->a[i];
        if (a->trail_left > 0) {   /* V50: the burning path, fading out; it flickers */
            float t = (float)a->trail_left / (TRAIL_FRAMES * FX_ONE);
            int al = (int)(200.0f * t) - (int)((g->frame + (unsigned)i) % 3) * 20;
            gfx3d_line(a->trail_x0, a->trail_y0, a->trail_x1, a->trail_y1, 1.0f, 5.0f, col_a(C_TRAIL, al > 0 ? al : 0));
            gfx3d_line(a->trail_x0, a->trail_y0, a->trail_x1, a->trail_y1, 1.2f, 1.5f, col_a(C_WHITE, (int)(220.0f * t)));
        }
        if (a->wave_left > 0) {    /* V52: a ring that grows to the wave's reach */
            float t = 1.0f - (float)a->wave_left / (WAVE_SHOW * FX_ONE);
            float r = 12.0f + (WAVE_RANGE - 12.0f) * t;
            gfx3d_fan(a->wave_x, a->wave_y, 1.0f, r - 4, r, 0, 6.2832f, col_a(C_WAVE, (int)(230.0f * (1 - t))));
        }
        if (!a->alive) continue;
        if (a->act == ACT_ARM_BLADE) {   /* V55: two pink blades out of the forearms */
            float sx = -a->face_y, sy = a->face_x;
            float reach = combat_phase(a) == 1 ? 22.0f : 12.0f;
            for (int k = -1; k <= 1; k += 2)
                gfx3d_line(a->x + sx * 5 * (float)k, a->y + sy * 5 * (float)k,
                           a->x + sx * 3 * (float)k + a->face_x * reach, a->y + sy * 3 * (float)k + a->face_y * reach,
                           12, 2.0f, col_a(C_BLADE, 230));
        }
        /* V53: weak spots for whoever carries the optics (the player): the back, big during a startup */
        if (p->alive && (p->mods.flags & AMF_WEAKSPOTS) && a->team != p->team) {
            int open = combat_phase(a) == 0;
            float pulse = 2.5f + 1.0f * sinf((float)g->frame * 0.3f) + (open ? 2.5f : 0.0f);
            gfx3d_disc(a->x - a->face_x * 7, a->y - a->face_y * 7, 16, pulse, col_a(C_WEAK, open ? 240 : 170));
        }
    }
}
