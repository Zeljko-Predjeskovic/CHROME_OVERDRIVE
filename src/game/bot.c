#include <math.h>
#include "game/bot.h"
#include "input.h"

int bot_enemy_near(const Game *g, float dist, int need_stagger) {
    const Actor *p = &g->cb.a[g->player];
    int best = -1;
    float bd = dist * dist;
    for (int i = 0; i < g->cb.n; i++) {
        const Actor *a = &g->cb.a[i];
        if (i == g->player || !a->alive) continue;
        if (need_stagger && a->act != ACT_STAGGER) continue;
        float dx = a->x - p->x, dy = a->y - p->y, d = dx * dx + dy * dy;
        if (d <= bd) { bd = d; best = i; }
    }
    return best;
}

/* the camera turns the stick (input_map): turn a world direction back into stick values */
static void stick_toward(float dx, float dy, int *lx, int *ly) {
    float l = sqrtf(dx * dx + dy * dy);
    if (l < 0.001f) return;
    float c = cosf(CAM_YAW_DEG * 3.14159265f / 180.0f), s = sinf(CAM_YAW_DEG * 3.14159265f / 180.0f);
    float sx = (dx * c - dy * s) / l, sy = (dx * s + dy * c) / l;
    *lx = 128 + (int)(sx * 127);
    *ly = 128 + (int)(sy * 127);
}

unsigned bot_play(Bot *b, const Game *g, int *lx, int *ly) {
    const Actor *p = &g->cb.a[g->player];
    *lx = *ly = 128;
    b->tick++;
    if (!p->alive || g->state == GS_DEAD) return 0;
    if (p->lock >= 0) return (b->tick & 1) ? PAD_R : 0;   /* a quick R tap drops the lock */

    /* defence first: an enemy attack winding up within reach means no new attack of our own;
     * in its last startup frames, guard toward it (a perfect parry staggers a Street Punk) */
    int threat = 0;
    for (int i = 0; i < g->cb.n; i++) {
        const Actor *a = &g->cb.a[i];
        if (i == g->player || !a->alive || !(a->act >= ACT_LIGHT1 && a->act <= ACT_DASH_ATTACK)) continue;
        const ActionDef *d = &a->moves->act[a->act];
        float ex = a->x - p->x, ey = a->y - p->y;
        if (ex * ex + ey * ey >= (d->range + 10) * (d->range + 10) || combat_phase(a) != 0) continue;
        threat = 1;
        if (a->frame >= d->startup - 2) {
            stick_toward(ex, ey, lx, ly);         /* the guard faces the stick */
            return PAD_L;
        }
    }
    if (p->act == ACT_GUARD) return 0;            /* let go after the parry */
    if (threat) return 0;                         /* wait for the moment to parry */

    int t = bot_enemy_near(g, 40, 1);             /* finish a staggered enemy */
    if (t < 0) t = bot_enemy_near(g, 1000, 0);
    if (t < 0) return 0;
    const Actor *e = &g->cb.a[t];
    float dx = e->x - p->x, dy = e->y - p->y, d = sqrtf(dx * dx + dy * dy);
    if (d > 26) { stick_toward(dx, dy, lx, ly); return 0; }
    stick_toward(dx, dy, lx, ly);                 /* aim */
    return (b->tick % 4) < 2 ? PAD_SQUARE : 0;    /* tap light */
}
