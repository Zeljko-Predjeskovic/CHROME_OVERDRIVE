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

/* B17, R67: every fight room (nearest first), then a last shop visit, then the exit */
int bot_next_door(const Bot *b, const Game *g) {
    int done = b->final_shop == g->run.seed + 1u;
    return bot_door_towards(g, bot_route_target_policy(g, done, b->policy));
}

/* B17, R68: a build policy buys what it wants, rerolls the special slots (at most twice, with
 * credits to spare) when nothing there is for it, then installs its cyberware */
static unsigned shop_play_policy(Bot *b, const Game *g) {
    const ProgFlow *f = &g->pf;
    const Progress *pr = &f->p;
    const Actor *p = &g->cb.a[g->player];
    if (b->tick & 1) return 0;
    if (f->tab == PF_TAB_SHOP) {
        if (b->shop_bought) return PAD_R;
        int want = -1;
        for (int k = 0; k < SHOP_SLOTS && want < 0; k++) if (bot_shop_wants(b->policy, pr, p, k)) want = k;
        if (want >= 0) {
            if (f->sel == want) return PAD_CROSS;
            return f->sel < want ? PAD_DOWN : PAD_UP;
        }
        if (pr->shop.rerolls < 2 && pr->credits >= progress_shop_reroll_cost(pr) + 150) return PAD_SQUARE;
        b->shop_bought = 1;
        return PAD_R;
    }
    int row = bot_cyber_row(b->policy, pr);
    if (row < 0) return PAD_CIRCLE;
    if (f->sel == row) return PAD_CROSS;
    return f->sel < row ? PAD_DOWN : PAD_UP;
}

/* buys what it can afford from the top (medkit / RAM chip only when needed), then installs what
 * fits on the CYBERWARE tab, then leaves */
static unsigned shop_play(Bot *b, const Game *g) {
    if (b->policy != BOT_FIRST) return shop_play_policy(b, g);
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
        progress_capacity_used(pr) + d->cost <= progress_capacity(pr))
        return PAD_CROSS;
    if (s == IMP_COUNT - 1) return PAD_CIRCLE;
    return PAD_DOWN;
}

/* B21 (R95): the vendor screen: to the tab and row the build wants, X or [], then O */
#define VEND_PRESSES_MAX 40
static unsigned vendor_play(Bot *b, const Game *g) {
    const ProgFlow *f = &g->pf;
    if (b->tick & 1) return 0;
    int tab, square, row = bot_vendor_pick(b->policy, g, &tab, &square);
    if (row < 0 || ++b->vend_presses > VEND_PRESSES_MAX) return PAD_CIRCLE;
    if (f->tab != tab) return PAD_R;
    if (f->sel != row) return f->sel < row ? PAD_DOWN : PAD_UP;
    return square ? PAD_SQUARE : PAD_CROSS;
}

/* walks to (tx, ty); goes around the first pillar on the straight line. EDITOR_SPEC (templates,
 * up to RUN_PILLARS_MAX pillars): the nearest pillar on the line, not the first in the list, and
 * never a corner that lies inside another pillar */
static int in_pillar(const Room *r, float x, float y, float lim, int skip) {
    for (int k = 0; k < r->npillars; k++)
        if (k != skip && fabsf(x - r->pillar[k].x) < lim && fabsf(y - r->pillar[k].y) < lim) return 1;
    return 0;
}

/* the segment (x0, y0) -> (x1, y1) misses every pillar box grown by lim */
static int line_clear(const Room *r, float x0, float y0, float x1, float y1, float lim) {
    for (int k = 0; k < r->npillars; k++) {
        float lo[2] = { r->pillar[k].x - lim - x0, r->pillar[k].y - lim - y0 }, hi[2] = { r->pillar[k].x + lim - x0, r->pillar[k].y + lim - y0 };
        float dd[2] = { x1 - x0, y1 - y0 }, t0 = 0, t1 = 1;
        int hit = 1;
        for (int a = 0; a < 2 && hit; a++) {
            if (fabsf(dd[a]) < 0.001f) { if (lo[a] > 0 || hi[a] < 0) hit = 0; continue; }
            float u0 = lo[a] / dd[a], u1 = hi[a] / dd[a];
            if (u0 > u1) { float t = u0; u0 = u1; u1 = t; }
            if (u0 > t0) t0 = u0;
            if (u1 < t1) t1 = u1;
            if (t0 > t1) hit = 0;
        }
        if (hit) return 0;
    }
    return 1;
}

/* rooms from a template (up to 8 pillars): a breadth-first path on the RUN_TPL_GRID grid the
 * validator uses (tools/mapgen/rooms.py, D10), then the farthest path point in a straight line */
#define NAV_N 64
static int nav_step(const Room *r, float px, float py, float tx, float ty, float *ox, float *oy) {
    static int16_t dist[NAV_N][NAV_N];
    static int8_t qx[NAV_N * NAV_N], qy[NAV_N * NAV_N];
    const int G = RUN_TPL_GRID, gx = r->hw / G, gy = r->hh / G;
    const float clear = RUN_PILLAR_HALF + 8 + 2;
    if (2 * gx + 1 > NAV_N || 2 * gy + 1 > NAV_N) return 0;
    int sx = (int)lroundf(px / G), sy = (int)lroundf(py / G), ex = (int)lroundf(tx / G), ey = (int)lroundf(ty / G);
    if (sx < -gx) sx = -gx;
    if (sx > gx) sx = gx;
    if (sy < -gy) sy = -gy;
    if (sy > gy) sy = gy;
    ex = ex < -gx ? -gx : ex > gx ? gx : ex;           /* a target in a door gap: its grid edge */
    ey = ey < -gy ? -gy : ey > gy ? gy : ey;
    for (int y = 0; y < 2 * gy + 1; y++) for (int x = 0; x < 2 * gx + 1; x++) dist[y][x] = -1;
    int head = 0, tail = 0;
    dist[ey + gy][ex + gx] = 0; qx[tail] = (int8_t)ex; qy[tail++] = (int8_t)ey;   /* from the target: a distance field */
    while (head < tail) {
        int x = qx[head], y = qy[head++];
        static const int8_t d4[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
        for (int k = 0; k < 4; k++) {
            int nx = x + d4[k][0], ny = y + d4[k][1];
            if (nx < -gx || nx > gx || ny < -gy || ny > gy || dist[ny + gy][nx + gx] >= 0) continue;
            float wx = (float)(nx * G), wy = (float)(ny * G);
            int blocked = fabsf(wx) > (float)r->hw - 8 || fabsf(wy) > (float)r->hh - 8;
            for (int q = 0; q < r->npillars && !blocked; q++)
                blocked = fabsf(wx - r->pillar[q].x) < clear && fabsf(wy - r->pillar[q].y) < clear;
            if (blocked && !(nx == sx && ny == sy)) continue;
            dist[ny + gy][nx + gx] = (int16_t)(dist[y + gy][x + gx] + 1);
            qx[tail] = (int8_t)nx; qy[tail++] = (int8_t)ny;
        }
    }
    if (dist[sy + gy][sx + gx] < 0) return 0;
    int x = sx, y = sy, bx = sx, by = sy, fx = sx, fy = sy;   /* down the field; keep the farthest point in sight */
    for (int steps = 0; steps < 2 * NAV_N && dist[y + gy][x + gx] > 0; steps++) {
        static const int8_t d4[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
        int nx = x, ny = y;
        for (int k = 0; k < 4; k++) {
            int cx = x + d4[k][0], cy = y + d4[k][1];
            if (cx < -gx || cx > gx || cy < -gy || cy > gy) continue;
            int dv = dist[cy + gy][cx + gx];
            if (dv >= 0 && dv < dist[ny + gy][nx + gx]) { nx = cx; ny = cy; }
        }
        if (nx == x && ny == y) break;
        x = nx; y = ny;
        if (fx == sx && fy == sy) { fx = x; fy = y; }
        if (line_clear(r, px, py, (float)(x * G), (float)(y * G), RUN_PILLAR_HALF + 8 - 1)) { bx = x; by = y; }
        else if (bx != sx || by != sy) break;
    }
    if (bx == sx && by == sy) { bx = fx; by = fy; }   /* nothing in sight (pressed to a pillar): the first step */
    *ox = dist[by + gy][bx + gx] == 0 ? tx : (float)(bx * G);
    *oy = dist[by + gy][bx + gx] == 0 ? ty : (float)(by * G);
    return 1;
}

static void walk_to(const Game *g, float tx, float ty, int *lx, int *ly) {
    const Actor *p = &g->cb.a[g->player];
    const Room *r = &g->run.map.room[g->run.room];
    float lim = RUN_PILLAR_HALF + 8 + 6;
    if (r->tpl != RUN_TPL_NONE) {                    /* a free line: straight; else the grid path */
        float wx = tx, wy = ty;
        if (line_clear(r, p->x, p->y, tx, ty, RUN_PILLAR_HALF + 8 - 1) || nav_step(r, p->x, p->y, tx, ty, &wx, &wy)) {
            stick_toward(wx - p->x, wy - p->y, lx, ly);
            return;
        }
    }
    int first = -1;
    float first_t = 2;
    for (int k = 0; k < r->npillars; k++) {
        float cx = r->pillar[k].x, cy = r->pillar[k].y;
        /* the pillar box (grown by the body) cuts the line player -> target */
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
        if (hit && t0 < first_t) { first_t = t0; first = k; }
    }
    if (first >= 0) {                                /* aim past its corner with the shortest way round */
        float cx = r->pillar[first].x, cy = r->pillar[first].y;
        float best = 1e9f, bx = tx, by = ty;
        for (int c = 0; c < 4; c++) {
            float qx = cx + (c & 1 ? lim + 2 : -lim - 2), qy = cy + (c & 2 ? lim + 2 : -lim - 2);
            float l = sqrtf((qx - p->x) * (qx - p->x) + (qy - p->y) * (qy - p->y)) + sqrtf((tx - qx) * (tx - qx) + (ty - qy) * (ty - qy));
            if (fabsf(qx) > (float)r->hw - 4 || fabsf(qy) > (float)r->hh - 4) l += 1000;
            if (fabsf(qx - p->x) < 6 && fabsf(qy - p->y) < 6) l += 2000;   /* B17: standing on it already: the next one */
            if (in_pillar(r, qx, qy, lim, first)) l += 1500;
            if (l < best) { best = l; bx = qx; by = qy; }
        }
        tx = bx; ty = by;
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
    /* B17: once per visit (the stock is new on every visit, R49) */
    uint32_t shop_key = g->run.seed ^ ((uint32_t)g->run.room << 24) ^ ((uint32_t)g->run.shop_visits << 16) ^ 1u;
    if (runmap_peaceful(r->type) && b->shop_key != shop_key) {   /* B21: the vendors the same way */
        if (pf_near_merchant(g)) {
            if (b->tick & 1) return 0;
            b->shop_key = shop_key;
            b->shop_bought = 0;
            b->vend_presses = 0;
            return PAD_CROSS;
        }
        walk_to(g, PF_MERCHANT_X, PF_MERCHANT_Y + 16, lx, ly);
        return 0;
    }
    if (r->type == ROOM_SHOP && bot_route_target_policy(g, 0, b->policy) == g->run.room) b->final_shop = g->run.seed + 1u;   /* R67: the last visit is over */
    int d = bot_next_door(b, g);
    if (d < 0) return 0;
    const RoomDoor *D = &r->door[d];
    float wall = D->wall == WALL_YNEG ? (float)-r->hh : (float)r->hh;
    float front = D->wall == WALL_YNEG ? wall + 30.0f : wall - 30.0f;   /* B17: the free spot before the door */
    /* a template room: the free spot first unless already in the door lane (D24), pillars may stand
     * anywhere else on the straight way in */
    int far_off = r->tpl != RUN_TPL_NONE ? fabsf(p->y - wall) > 30.0f + 12.0f
                                         : fabsf(p->x - (float)D->pos) > RUN_DOOR_HALF - 10 && fabsf(p->y - front) > 12;
    if (far_off) walk_to(g, (float)D->pos, front, lx, ly);
    else if (fabsf(p->x - (float)D->pos) > RUN_DOOR_HALF - 10) walk_to(g, (float)D->pos, p->y, lx, ly);
    else walk_to(g, (float)D->pos, wall + (D->wall == WALL_YNEG ? -30.0f : 30.0f), lx, ly);
    return 0;
}

/* B17 melee build: the hammer in hand, the arm blade to close in, a fully charged heavy (shock
 * wave) into a crowd; NO_STYLE = plain light taps */
#define NO_STYLE 0xffffffffu
static unsigned melee_style(Bot *b, const Game *g, const Actor *e, float dx, float dy, float d, int *lx, int *ly) {
    const Actor *p = &g->cb.a[g->player];
    if (b->heavy > 0) {                           /* holding: until the charge is full */
        b->heavy++;
        stick_toward(dx, dy, lx, ly);
        if (b->heavy < 4 || (p->act == ACT_HEAVY && p->charge < p->moves->charge_max * FX_ONE)) return PAD_TRIANGLE;
        b->heavy = 0;
        return 0;
    }
    if (p->melee[1] && p->melee_slot == 0 && p->act == ACT_IDLE) return (b->tick & 1) ? 0 : PAD_DOWN;
    if ((p->mods.flags & AMF_ARM_BLADE) && p->cyber_cd <= 0 && d > 30 && d < 70) {
        stick_toward(dx, dy, lx, ly);
        return (b->tick & 1) ? 0 : PAD_LEFT;
    }
    if ((p->mods.flags & AMF_HEAVY_WAVE) && d <= 40 && p->act == ACT_IDLE) {
        int near = 0;
        for (int i = 0; i < g->cb.n; i++) {
            const Actor *a = &g->cb.a[i];
            if (i == g->player || !a->alive || combat_flies_high(a)) continue;
            near += (a->x - p->x) * (a->x - p->x) + (a->y - p->y) * (a->y - p->y) < 50.0f * 50.0f;
        }
        if (near >= 2) { b->heavy = 1; stick_toward(dx, dy, lx, ly); return PAD_TRIANGLE; }
    }
    (void)e;
    return NO_STYLE;
}

unsigned bot_play(Bot *b, const Game *g, int *lx, int *ly) {
    const Actor *p = &g->cb.a[g->player];
    *lx = *ly = 128;
    b->tick++;
    if (g->mode == GAME_MODE_RUN) {               /* B15: take the first card, shop, then move on */
        if (g->pf.screen == PF_OFFER) {               /* B17: walk to the card of the build (R68) */
            if (b->tick & 1) return 0;
            int want = bot_offer_choice(b->policy, &g->pf.p);
            return g->pf.sel == want ? PAD_CROSS : PAD_RIGHT;
        }
        if (g->pf.screen == PF_SHOP) return shop_play(b, g);
        if (g->pf.screen == PF_VENDOR) return vendor_play(b, g);
        if (run_frozen(g)) return 0;
        if (p->alive && g->run.phase == RP_OPEN && game_enemies_alive(g) == 0) return run_explore(b, g, lx, ly);
    }
    if (!p->alive || g->state == GS_DEAD) return 0;
    if (p->lock >= 0) return (b->tick & 1) ? PAD_R : 0;   /* a quick R tap drops the lock */

    /* defence first: an enemy attack winding up within reach means no new attack of our own;
     * in its last startup frames, guard toward it (a perfect parry staggers a Street Punk) */
    int threat = 0, incoming = 0;
    if (b->policy != BOT_FIRST) {                 /* B17: bullets: no new attack while one comes, guard just before */
        for (int k = 0; k < CB_MAX_PROJ; k++) {
            const Projectile *q = &g->cb.p[k];
            if (!q->alive || q->owner == g->player || !q->gun) continue;
            float rx = q->x - p->x, ry = q->y - p->y;
            float along = -(rx * q->dx + ry * q->dy), miss = fabsf(rx * q->dy - ry * q->dx);
            if (along <= 0 || miss > q->gun->radius + 10) continue;
            if (along <= q->gun->speed * 3 + 8) {
                b->heavy = 0;
                stick_toward(rx, ry, lx, ly);
                return PAD_L;
            }
            if (along <= q->gun->speed * 15) incoming = 1;   /* keep walking, but start no attack */
        }
    }
    /* B21: a red (unparryable) attack cannot be guarded: dash out of it just before it lands - to the
     * side of a charge (AF_LUNGE), straight away from anything else */
    for (int i = 0; i < g->cb.n; i++) {
        const Actor *a = &g->cb.a[i];
        if (i == g->player || !a->alive || !(a->act >= ACT_LIGHT1 && a->act <= ACT_DASH_ATTACK)) continue;
        const ActionDef *d = &a->moves->act[a->act];
        if (!(d->flags & AF_UNPARRYABLE) || combat_phase(a) != 0) continue;
        float ex = a->x - p->x, ey = a->y - p->y, reach = d->range + 14 + ((d->flags & AF_LUNGE) ? d->step : 0);
        if (ex * ex + ey * ey >= reach * reach) continue;
        threat = 1;
        /* a charge: dash through it on the i-frames; a slam all around: be out before it lands */
        if (a->frame < d->startup - (d->arc >= 360.0f ? 14 : 7) || p->dash_charges <= 0) continue;
        b->heavy = 0;
        if (d->flags & AF_LUNGE) stick_toward(-a->face_y, a->face_x, lx, ly);
        else stick_toward(-ex, -ey, lx, ly);
        return (b->tick & 1) ? PAD_CROSS : 0;
    }
    for (int i = 0; i < g->cb.n; i++) {
        const Actor *a = &g->cb.a[i];
        if (i == g->player || !a->alive || !(a->act >= ACT_LIGHT1 && a->act <= ACT_DASH_ATTACK)) continue;
        const ActionDef *d = &a->moves->act[a->act];
        if (d->flags & AF_UNPARRYABLE) continue;   /* B21: handled above */
        float ex = a->x - p->x, ey = a->y - p->y;
        if (ex * ex + ey * ey >= (d->range + 10) * (d->range + 10) || combat_phase(a) != 0) continue;
        threat = 1;
        if (a->frame >= d->startup - 2) {
            b->heavy = 0;
            stick_toward(ex, ey, lx, ly);         /* the guard faces the stick */
            return PAD_L;
        }
    }
    if (p->act == ACT_GUARD) {                    /* let go after the parry */
        /* B17: build bots hold the guard through the parry window: letting go early is a whiff (4.3) */
        if (b->policy != BOT_FIRST && !p->guard_parry_used && p->frame <= combat_parry_end(p)) return PAD_L;
        return 0;
    }
    if (threat) return 0;                         /* wait for the moment to parry */
    if (g->mode == GAME_MODE_RUN && b->policy != BOT_FIRST && p->hp < p->hp_max * 7 / 10) {
        int best = -1;                            /* B17: hurt: grab a near HP pickup before it runs out */
        float bd = 90.0f * 90.0f;
        for (int k = 0; k < PF_PICKUP_MAX; k++) {
            const Pickup *q = &g->pf.pk[k];
            if (!q->alive || q->kind != PK_HP) continue;
            float d2 = (q->x - p->x) * (q->x - p->x) + (q->y - p->y) * (q->y - p->y);
            if (d2 < bd) { bd = d2; best = k; }
        }
        if (best >= 0) { walk_to(g, g->pf.pk[best].x, g->pf.pk[best].y, lx, ly); return 0; }
    }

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
    if (incoming) {                               /* B17: a bullet is on its way: move, but stay free to guard */
        if (d > 26) walk_to(g, e->x, e->y, lx, ly);
        return 0;
    }
    AiKind tk = g->ai.b[t].kind;                  /* B17: the gun build shoots the shooters and anything far off */
    int ranged = b->policy == BOT_GUN ? d > 40 && (tk == AI_GUNSLINGER || tk == AI_DRONE || d > 90) :
                 b->policy == BOT_MELEE && tk == AI_GUNSLINGER && d > 70;
    if (b->policy == BOT_MELEE && !ranged) {
        unsigned m = melee_style(b, g, e, dx, dy, d, lx, ly);
        if (m != NO_STYLE) return m;
    }
    if (ranged && e->act != ACT_STAGGER && p->gun && p->ammo > 0 && p->reload <= 0 && d < (float)p->gun->range * 0.9f) {
        stick_toward(dx, dy, lx, ly);             /* B17 gun build: stand and shoot what is in range */
        if (d < (float)p->gun->range * 0.6f) *lx = *ly = 128;
        return (b->tick % 6) < 2 ? PAD_CIRCLE : 0;
    }
    if (d > 26) {                                 /* B17: build bots walk round pillars */
        if (b->policy != BOT_FIRST && g->mode == GAME_MODE_RUN) walk_to(g, e->x, e->y, lx, ly);
        else stick_toward(dx, dy, lx, ly);
        return 0;
    }
    stick_toward(dx, dy, lx, ly);                 /* aim */
    return (b->tick % 4) < 2 ? PAD_SQUARE : 0;    /* tap light */
}
