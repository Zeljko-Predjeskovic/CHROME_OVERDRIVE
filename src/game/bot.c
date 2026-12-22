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

/* ------------------------------------------------------------------ run mode (B15) */

static int reaches_forward(const RunMap *m, int from, int target) {
    if (from == target) return 1;
    const Room *r = &m->room[from];
    for (int d = 0; d < r->ndoors; d++) {
        int t = r->door[d].to;
        if (m->room[t].depth > r->depth && reaches_forward(m, t, target)) return 1;
    }
    return 0;
}

int bot_next_door(const Game *g) {
    const RunMap *m = &g->run.map;
    const Room *r = &m->room[g->run.room];
    int shop = -1, first = -1;
    for (int i = 0; i < m->nrooms; i++) if (m->room[i].type == ROOM_SHOP) shop = i;
    for (int d = 0; d < r->ndoors; d++) {
        int t = r->door[d].to;
        if (m->room[t].depth <= r->depth) continue;
        if (first < 0) first = d;
        if (shop >= 0 && !g->run.visited[shop] && reaches_forward(m, t, shop)) return d;
    }
    return first;
}

/* buys what it can afford from the top (medkit / RAM chip only when needed), then installs what
 * fits on the CYBERWARE tab, then leaves */
static unsigned shop_play(Bot *b, const Game *g) {
    const ProgFlow *f = &g->pf;
    const Progress *pr = &f->p;
    const Actor *p = &g->cb.a[g->player];
    if (b->tick & 1) return 0;                    /* a press needs a frame without it */
    int s = f->sel;
    if (f->tab == PF_TAB_SHOP) {
        if (b->shop_bought) return PAD_R;
        const ItemRef *it = &pr->shop.item[s];
        int want = it->type != ITEM_NONE && !pr->shop.sold[s] && pr->credits >= pr->shop.price[s] &&
                   !(it->type == ITEM_MEDKIT && p->hp > p->hp_max - MEDKIT_HEAL / 2) &&
                   !(it->type == ITEM_RAMCHIP && p->ram >= p->ram_max);
        if (want) return PAD_CROSS;
        if (s == SHOP_SLOTS - 1) { b->shop_bought = 1; return PAD_R; }
        return PAD_DOWN;
    }
    const ImplantDef *d = &g_implants[s];
    if ((pr->implants_owned & (1u << s)) && pr->installed[d->slot] == IMP_NONE &&
        progress_capacity_used(pr) + d->cost <= PROG_CAPACITY)
        return PAD_CROSS;
    if (s == IMP_COUNT - 1) return PAD_CIRCLE;
    return PAD_DOWN;
}

/* walks to (tx, ty); goes around a pillar on a straight line first */
static void walk_to(const Game *g, float tx, float ty, int *lx, int *ly) {
    const Actor *p = &g->cb.a[g->player];
    const Room *r = &g->run.map.room[g->run.room];
    float lim = RUN_PILLAR_HALF + 8 + 6;
    for (int k = 0; k < r->npillars; k++) {
        float cx = r->pillar[k].x, cy = r->pillar[k].y;
        /* the pillar box (grown by the body) cuts the line player -> target: aim past its nearer corner */
        float dx = tx - p->x, dy = ty - p->y;
        float t0 = 0, t1 = 1;
        float lo[2] = { cx - lim - p->x, cy - lim - p->y }, hi[2] = { cx + lim - p->x, cy + lim - p->y }, dd[2] = { dx, dy };
        int hit = 1;
        for (int a = 0; a < 2 && hit; a++) {
            if (fabsf(dd[a]) < 0.001f) { if (lo[a] > 0 || hi[a] < 0) hit = 0; continue; }
            float u0 = lo[a] / dd[a], u1 = hi[a] / dd[a];
            if (u0 > u1) { float t = u0; u0 = u1; u1 = t; }
            if (u0 > t0) t0 = u0;
            if (u1 < t1) t1 = u1;
            if (t0 > t1) hit = 0;
        }
        if (!hit) continue;
        float best = 1e9f, bx = tx, by = ty;
        for (int c = 0; c < 4; c++) {                /* the corner with the shortest way round */
            float qx = cx + (c & 1 ? lim + 2 : -lim - 2), qy = cy + (c & 2 ? lim + 2 : -lim - 2);
            float l = sqrtf((qx - p->x) * (qx - p->x) + (qy - p->y) * (qy - p->y)) + sqrtf((tx - qx) * (tx - qx) + (ty - qy) * (ty - qy));
            if (fabsf(qx) > (float)r->hw - 4 || fabsf(qy) > (float)r->hh - 4) l += 1000;
            if (l < best) { best = l; bx = qx; by = qy; }
        }
        tx = bx; ty = by;
        break;
    }
    stick_toward(tx - p->x, ty - p->y, lx, ly);
}

/* a quiet room: screens, pickups, the merchant, then the next door */
static unsigned run_explore(Bot *b, const Game *g, int *lx, int *ly) {
    const Actor *p = &g->cb.a[g->player];
    const Room *r = &g->run.map.room[g->run.room];
    int key = (int)(g->run.seed & 0xffff) * 8 + g->run.room + 1;
    if (b->room_key != key) { b->room_key = key; b->room_t = 0; }
    b->room_t++;
    if (b->room_t < 600) {                        /* pickups first, for at most 10 s */
        int best = -1;
        float bd = 1e9f;
        for (int k = 0; k < PF_PICKUP_MAX; k++) {
            const Pickup *q = &g->pf.pk[k];
            if (!q->alive) continue;
            if (q->kind == PK_HP && p->hp >= p->hp_max) continue;
            if (q->kind == PK_RAM && p->ram >= p->ram_max) continue;
            float d = (q->x - p->x) * (q->x - p->x) + (q->y - p->y) * (q->y - p->y);
            if (d < bd) { bd = d; best = k; }
        }
        if (best >= 0) { walk_to(g, g->pf.pk[best].x, g->pf.pk[best].y, lx, ly); return 0; }
    }
    uint32_t shop_key = g->run.seed ^ ((uint32_t)g->run.room << 24) ^ 1u;
    if (r->type == ROOM_SHOP && b->shop_key != shop_key) {
        if (pf_near_merchant(g)) {
            if (b->tick & 1) return 0;
            b->shop_key = shop_key;
            b->shop_bought = 0;
            return PAD_CROSS;
        }
        walk_to(g, PF_MERCHANT_X, PF_MERCHANT_Y + 16, lx, ly);
        return 0;
    }
    int d = bot_next_door(g);
    if (d < 0) return 0;
    const RoomDoor *D = &r->door[d];
    float wall = D->wall == WALL_YNEG ? (float)-r->hh : (float)r->hh;
    if (fabsf(p->x - (float)D->pos) > RUN_DOOR_HALF - 10) walk_to(g, (float)D->pos, p->y, lx, ly);
    else walk_to(g, (float)D->pos, wall + (D->wall == WALL_YNEG ? -30.0f : 30.0f), lx, ly);
    return 0;
}

unsigned bot_play(Bot *b, const Game *g, int *lx, int *ly) {
    const Actor *p = &g->cb.a[g->player];
    *lx = *ly = 128;
    b->tick++;
    if (g->mode == GAME_MODE_RUN) {               /* B15: take the first card, shop, then move on */
        if (g->pf.screen == PF_OFFER) return (b->tick & 1) ? 0 : PAD_CROSS;
        if (g->pf.screen == PF_SHOP) return shop_play(b, g);
        if (run_frozen(g)) return 0;
        if (p->alive && g->run.phase == RP_OPEN && game_enemies_alive(g) == 0) return run_explore(b, g, lx, ly);
    }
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
    if (combat_flies_high(e)) {                   /* B15: the blade passes under a drone: shoot it */
        float range = p->gun ? (float)p->gun->range * 0.9f : 0;
        stick_toward(dx, dy, lx, ly);
        if (p->gun && p->ammo > 0 && p->reload <= 0 && d < range) {
            if (d < range * 0.5f) *lx = *ly = 128;    /* close enough: stand and aim */
            return (b->tick % 6) < 2 ? PAD_CIRCLE : 0;
        }
        if (d < 30) *lx = *ly = 128;              /* reloading: wait under it for its low flight */
        return 0;
    }
    if (d > 26) { stick_toward(dx, dy, lx, ly); return 0; }
    stick_toward(dx, dy, lx, ly);                 /* aim */
    return (b->tick % 4) < 2 ? PAD_SQUARE : 0;    /* tap light */
}
