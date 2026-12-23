/* Infiltration simulation (docs/STEALTH_SPEC.md S4-S18): guards with vision cones and a detection
 * meter, shouting, noise, bodies, takedowns, cameras, the alarm, objectives, win/lose and rating.
 * Pure C, no PSP calls, no allocations, float only. Numbers are the spec's start values. */
#include <math.h>
#include <stddef.h>
#include <string.h>
#include "stealth/stealth.h"

#define PI            3.14159265f
#define DEG           (PI / 180.0f)
#define VIEW_HALF     (35 * DEG)      /* S7: 70 deg cone */
#define VIEW_RANGE    130.0f
#define ALERT_RANGE   195.0f          /* an ALERT guard keeps track all around, 1.5 x range */
#define CAM_HALF      (25 * DEG)      /* S14: 50 deg cone */
#define CAM_RANGE     150.0f
#define CAM_SWEEP     (40 * DEG)
#define CAM_PERIOD    240
#define METER_RATE    (1.0f / 45)     /* S8 */
#define METER_DECAY   (1.0f / 240)
#define SUSP_AT       0.35f
#define SNEAK_STICK   0.55f
#define LOOK_FRAMES   180             /* S9: 3 s looking around */
#define LOST_FRAMES   300             /* 5 s without sight */
#define SEARCH_FRAMES 480             /* 8 s searching */
#define SEARCH_METER  0.5f
#define SEARCH_RADIUS 48.0f
#define SHOUT_ALERT   110.0f          /* S10 */
#define SHOUT_SUSP    200.0f
#define TAKEDOWN_DIST 28.0f           /* S12 */
#define TAKEDOWN_COS  (-0.34202014f)  /* cos 110 deg */
#define ALARM_FRAMES  1800            /* S16 */
#define REINF_AT      600
#define REINF_MAX     2
#define REACH         24.0f           /* S17 */
#define HOLD_FRAMES   60
#define DATA_FRAMES   300             /* S4: 5 s download */
#define CACHE_CREDITS 40              /* S5 */
#define WALK          0.45f           /* stick of a guard that is not ALERT */
#define TURN          0.12f           /* rad per frame */
#define TURN_STAND    0.6f            /* turns on the spot when the way is further off than this */
#define ARRIVE        8.0f
#define BODY_REACH    24.0f
#define REPATH        20
#define STUCK_FRAMES  90
#define HOSTAGE_GAP   20.0f           /* S4 */
#define HOSTAGE_SPEED 1.7f
#define HOSTAGE_WITH  48.0f
#define EXIT_REACH    16.0f
#define DOOR_REACH    32.0f

static float dist(float ax, float ay, float bx, float by) {
    return sqrtf((ax - bx) * (ax - bx) + (ay - by) * (ay - by));
}

static float wrap(float a) {
    while (a > PI) a -= 2 * PI;
    while (a < -PI) a += 2 * PI;
    return a;
}

static uint32_t rnd(Stealth *s) {
    uint32_t x = s->rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return s->rng = x;
}

static float rndf(Stealth *s) { return (float)(rnd(s) >> 8) / 16777216.0f; }

/* events raised outside st_step wait in ev_pending for the next step */
static void emit(Stealth *s, StEvents *ev, unsigned f) {
    if (ev) ev->flags |= f;
    else s->ev_pending |= f;
}

static int active(const StGuard *g) { return g->actor >= 0 && g->st != GS_DOWN; }

/* ------------------------------------------------------------------ set-up */

void st_begin(Stealth *s, uint32_t seed) {
    memset((char *)s + offsetof(Stealth, g), 0, sizeof(*s) - offsetof(Stealth, g));
    const StMap *m = &s->map;
    s->rng = seed * 747796405u + 2891336453u;
    if (!s->rng) s->rng = 1;
    for (int i = 0; i < m->ng && i < ST_GUARDS_MAX; i++) {
        StGuard *g = &s->g[i];
        const StGuardSpawn *sp = &m->g[i];
        g->actor = -1; g->st = GS_PATROL; g->body = -1;
        g->x = g->lx = sp->x; g->y = g->ly = sp->y;
        g->wp = sp->nwp > 1 ? 1 : 0;
        g->face = sp->nwp > 1 ? atan2f(sp->wy[1] - sp->y, sp->wx[1] - sp->x) : 0;
    }
    for (int i = 0; i < m->ncam && i < ST_CAMS_MAX; i++) {
        s->cam[i].actor = -1;
        s->cam[i].face = m->cam[i].base;
        s->cam[i].phase = (uint32_t)(i * 97) % CAM_PERIOD;   /* not all in step */
    }
    for (int i = 0; i < m->nobj; i++) {
        if (m->obj[i].kind == OBJ_TERMINAL) s->codes_need++;
        if (m->obj[i].kind == OBJ_HOSTAGE) { s->hx = m->obj[i].x; s->hy = m->obj[i].y; }
    }
    if (m->mission != MIS_CODES) s->codes_need = 0;
    s->hostage_actor = -1;
    s->phase = ST_PLAYING;
}

void st_start(Stealth *s, uint32_t seed, int level) {
    st_generate(&s->map, seed, level);
    st_begin(s, seed);
}

/* ------------------------------------------------------------------ guard states */

static void make_suspicious(Stealth *s, StEvents *ev, int i, float x, float y) {
    StGuard *g = &s->g[i];
    if (!active(g) || g->st == GS_ALERT) return;
    if (g->st != GS_SUSPICIOUS) emit(s, ev, STE_SUSPICIOUS);
    g->st = GS_SUSPICIOUS;
    g->lx = x; g->ly = y;
    g->timer = LOOK_FRAMES;
    g->arrived = 0; g->body = -1; g->stuck = 0; g->nav.repath = 0;
    if (g->meter < SUSP_AT) g->meter = SUSP_AT;
}

/* S9, S10: alert, and shout: guards in 110 E with sight join, the rest in 200 E get suspicious */
static void become_alert(Stealth *s, StEvents *ev, int i, float x, float y) {
    StGuard *g = &s->g[i];
    if (!active(g) || g->st == GS_ALERT) return;
    g->st = GS_ALERT;
    g->meter = 1; g->lost = 0; g->body = -1;
    g->lx = x; g->ly = y;
    g->nav.repath = 0;
    s->seen_ever = 1;
    emit(s, ev, STE_SPOTTED);
    for (int j = 0; j < s->map.ng; j++) {
        StGuard *o = &s->g[j];
        if (j == i || !active(o) || o->st == GS_ALERT) continue;
        float d = dist(g->x, g->y, o->x, o->y);
        if (d <= SHOUT_ALERT && st_los(&s->map, g->x, g->y, o->x, o->y)) become_alert(s, ev, j, x, y);
        else if (d <= SHOUT_SUSP) make_suspicious(s, ev, j, x, y);
    }
}

/* S16 */
static void trigger_alarm(Stealth *s, StEvents *ev, float x, float y) {
    int fresh = s->alarm == 0;
    s->alarm = ALARM_FRAMES;
    s->alarm_ever = 1;
    if (!fresh) return;
    s->alarm_age = -1;                          /* 0 after this frame's count */
    emit(s, ev, STE_ALARM);
    for (int j = 0; j < s->map.ng; j++) make_suspicious(s, ev, j, x, y);
}

static void pick_search_point(Stealth *s, StGuard *g) {
    for (int t = 0; t < 8; t++) {
        float a = rndf(s) * 2 * PI, r = 16 + rndf(s) * (SEARCH_RADIUS - 16);
        float x = g->lx + cosf(a) * r, y = g->ly + sinf(a) * r;
        if (!st_blocked(&s->map, x, y) && st_los(&s->map, g->lx, g->ly, x, y)) {
            g->nav.tx = x; g->nav.ty = y; g->nav.repath = 0; g->stuck = 0;
            return;
        }
    }
    g->nav.tx = g->lx; g->nav.ty = g->ly; g->nav.repath = 0; g->stuck = 0;
}

/* direction to walk toward (tx,ty), around walls; the waypoint is kept for REPATH frames */
static int nav_dir(const StMap *m, StNav *n, float x, float y, float tx, float ty, float *dx, float *dy) {
    if (n->repath <= 0 || fabsf(n->tx - tx) > 4 || fabsf(n->ty - ty) > 4 || dist(x, y, n->sx, n->sy) < 6) {
        n->tx = tx; n->ty = ty; n->repath = REPATH;
        if (!st_path_point(m, x, y, tx, ty, &n->sx, &n->sy)) { n->sx = x; n->sy = y; return 0; }
    } else n->repath--;
    float ux = n->sx - x, uy = n->sy - y, l = sqrtf(ux * ux + uy * uy);
    if (l < 0.5f) return 0;
    *dx = ux / l; *dy = uy / l;
    return 1;
}

static void turn_to(StGuard *g, float want) {
    float d = wrap(want - g->face);
    if (d > TURN) d = TURN;
    if (d < -TURN) d = -TURN;
    g->face = wrap(g->face + d);
}

/* a guard that is not ALERT walks (slowly) to its target; returns 1 when it got there */
static int walk_to(Stealth *s, StGuard *g, Intent *in, float tx, float ty, float arrive, float moved) {
    if (dist(g->x, g->y, tx, ty) <= arrive || g->stuck >= STUCK_FRAMES) { g->stuck = 0; return 1; }
    float dx, dy;
    if (!nav_dir(&s->map, &g->nav, g->x, g->y, tx, ty, &dx, &dy)) { g->stuck = STUCK_FRAMES; return 0; }
    float want = atan2f(dy, dx), off = fabsf(wrap(want - g->face));
    turn_to(g, want);
    if (off > TURN_STAND) return 0;             /* turn on the spot first */
    in->mx = dx * WALK; in->my = dy * WALK;
    g->stuck = moved < 0.05f ? g->stuck + 1 : 0;
    return 0;
}

static void guard_move(Stealth *s, StEvents *ev, int i, const Combat *c, float px, float py, Intent *out, float moved) {
    StGuard *g = &s->g[i];
    const StGuardSpawn *sp = &s->map.g[i];
    Intent *in = &out[g->actor];
    if (g->st == GS_DOWN) { memset(in, 0, sizeof(*in)); return; }
    if (g->st == GS_ALERT) {
        /* the combat AI drives it; it follows the actor's facing. Without sight it would walk into
         * the wall and shoot it: walk the way to the last known spot instead, hold the gun */
        const Actor *a = &c->a[g->actor];
        if (a->face_x != 0 || a->face_y != 0) g->face = atan2f(a->face_y, a->face_x);
        if (!st_los(&s->map, g->x, g->y, px, py)) {
            in->pressed &= (uint16_t)~(IN_SHOOT | IN_HACK);
            in->held &= (uint16_t)~(IN_SHOOT | IN_HACK);
            float dx, dy;
            if (dist(g->x, g->y, g->lx, g->ly) > ARRIVE && nav_dir(&s->map, &g->nav, g->x, g->y, g->lx, g->ly, &dx, &dy)) {
                in->mx = dx; in->my = dy;
            } else { in->mx = in->my = 0; }
        }
        return;
    }
    memset(in, 0, sizeof(*in));
    switch (g->st) {
    case GS_PATROL:
        if (sp->nwp <= 0) break;
        if (walk_to(s, g, in, sp->wx[g->wp], sp->wy[g->wp], ARRIVE, moved) && sp->nwp > 1) {
            g->wp = (g->wp + 1) % sp->nwp;
            g->nav.repath = 0;
        }
        break;
    case GS_SUSPICIOUS:
        if (g->arrived) {                       /* looks around */
            g->face = wrap(g->look + 0.9f * sinf(2 * PI * (float)g->timer / 120.0f));
            break;
        }
        if (g->body >= 0) {
            const StGuard *b = &s->g[g->body];
            if (walk_to(s, g, in, b->x, b->y, BODY_REACH, moved)) {
                s->g[g->body].found = 1;
                g->body = -1;
                g->arrived = 1; g->look = g->face;
                trigger_alarm(s, ev, b->x, b->y);    /* S13 */
            }
        } else if (walk_to(s, g, in, g->lx, g->ly, ARRIVE, moved)) {
            g->arrived = 1; g->look = g->face;
        }
        break;
    case GS_SEARCH:
        if (walk_to(s, g, in, g->nav.tx, g->nav.ty, ARRIVE, moved)) pick_search_point(s, g);
        break;
    default: break;
    }
}

/* ------------------------------------------------------------------ helpers of a frame */

static void open_exit(Stealth *s, StEvents *ev) {
    if (s->exit_open) return;
    s->exit_open = 1;
    emit(s, ev, STE_EXIT_OPEN);
}

static void open_door(Stealth *s, float px, float py) {
    if (!s->has_key || s->door_open) return;
    int cx, cy, near = 0;
    if (!st_tile_of(px, py, &cx, &cy)) return;
    for (int ty = cy - 3; ty <= cy + 3; ty++)
        for (int tx = cx - 3; tx <= cx + 3; tx++) {
            if (tx < 0 || ty < 0 || tx >= ST_TW || ty >= ST_TH || ST_KIND(s->map.t[ty][tx]) != ST_DOOR_LOCKED) continue;
            float x, y;
            st_tile_center(tx, ty, &x, &y);
            if (dist(x, y, px, py) <= DOOR_REACH) near = 1;
        }
    if (!near) return;
    for (int ty = 0; ty < ST_TH; ty++)
        for (int tx = 0; tx < ST_TW; tx++)
            if (ST_KIND(s->map.t[ty][tx]) == ST_DOOR_LOCKED)
                s->map.t[ty][tx] = (uint8_t)((s->map.t[ty][tx] & ~15) | ST_FLOOR);
    s->door_open = 1;
}

/* a floor spot 160-360 E from the player, out of its sight, as near 240 E as there is */
static void reinforce_spot(const Stealth *s, float px, float py, float *rx, float *ry) {
    float best = 1e9f;
    *rx = s->map.exit_x; *ry = s->map.exit_y;
    for (int ty = 1; ty < ST_TH; ty += 2)
        for (int tx = 1; tx < ST_TW; tx += 2) {
            int k = ST_KIND(s->map.t[ty][tx]);
            if (k != ST_FLOOR) continue;
            float x, y;
            st_tile_center(tx, ty, &x, &y);
            float d = dist(x, y, px, py), sc = fabsf(d - 240);
            if (d < 160 || d > 360 || sc >= best || st_los(&s->map, x, y, px, py)) continue;
            best = sc; *rx = x; *ry = y;
        }
}

static void hostage_step(Stealth *s, const Combat *c, float px, float py, Intent *out) {
    Intent *in = s->hostage_actor >= 0 ? &out[s->hostage_actor] : 0;
    if (in) {
        memset(in, 0, sizeof(*in));
        s->hx = c->a[s->hostage_actor].x; s->hy = c->a[s->hostage_actor].y;
    }
    if (!s->hostage_free) return;
    float d = dist(s->hx, s->hy, px, py), dx, dy;
    if (d <= HOSTAGE_GAP) return;
    if (!nav_dir(&s->map, &s->hnav, s->hx, s->hy, px, py, &dx, &dy)) return;
    if (in) {
        float k = d > 40 ? 1.0f : 0.6f;
        in->mx = dx * k; in->my = dy * k;
    } else {
        float step = d - HOSTAGE_GAP < HOSTAGE_SPEED ? d - HOSTAGE_GAP : HOSTAGE_SPEED;
        st_move(&s->map, &s->hx, &s->hy, dx * step, dy * step, 5);
    }
}

/* ------------------------------------------------------------------ the frame */

void st_step(Stealth *s, const Combat *c, int player, float stick01, const StNoise *noise,
             Intent *out, StEvents *ev) {
    memset(ev, 0, sizeof(*ev));
    ev->obj = -1;
    if (s->phase != ST_PLAYING) return;
    ev->flags |= s->ev_pending;
    s->ev_pending = 0;
    s->frame++;
    const Actor *P = &c->a[player];
    if (!P->alive || (s->hostage_actor >= 0 && !c->a[s->hostage_actor].alive)) {
        s->phase = ST_LOST;
        ev->flags |= STE_LOST;
        return;
    }
    StMap *m = &s->map;
    float px = P->x, py = P->y;
    st_fog(m, px, py);
    open_door(s, px, py);
    int tx, ty, dark = st_tile_of(px, py, &tx, &ty) && (m->t[ty][tx] & ST_DARK);
    float sneak = stick01 < SNEAK_STICK ? 0.5f : 1.0f;
    float range = dark ? VIEW_RANGE * 0.5f : VIEW_RANGE;
    int any_sees = 0;
    float moved[ST_GUARDS_MAX];

    /* positions; a dead actor is a body (a takedown was already counted, S12) */
    for (int i = 0; i < m->ng; i++) {
        StGuard *g = &s->g[i];
        moved[i] = 0;
        if (g->actor < 0) continue;
        const Actor *a = &c->a[g->actor];
        moved[i] = dist(a->x, a->y, g->x, g->y);
        g->x = a->x; g->y = a->y;
        if (!a->alive && g->st != GS_DOWN) { g->st = GS_DOWN; g->meter = 0; s->kills++; }
    }

    /* S7-S9: sight, meter, states */
    for (int i = 0; i < m->ng; i++) {
        StGuard *g = &s->g[i];
        if (!active(g)) continue;
        float d = dist(g->x, g->y, px, py);
        int sees = g->st == GS_ALERT ? d <= ALERT_RANGE && st_los(m, g->x, g->y, px, py)
                                     : st_sees(m, g->x, g->y, g->face, VIEW_HALF, range, px, py);
        any_sees |= sees;
        if (g->st == GS_ALERT) {
            if (sees) { g->lost = 0; g->lx = px; g->ly = py; }
            else if (++g->lost >= LOST_FRAMES) {
                g->st = GS_SEARCH; g->timer = SEARCH_FRAMES; g->meter = SEARCH_METER;
                pick_search_point(s, g);
            }
            continue;
        }
        if (sees) g->meter += METER_RATE * (1.5f - d / range) * sneak;
        else g->meter -= METER_DECAY;
        if (g->meter < 0) g->meter = 0;
        if (g->meter > 1) g->meter = 1;
        if (sees) {
            g->lx = px; g->ly = py;
            if (g->st == GS_SUSPICIOUS && g->arrived) { g->arrived = 0; g->timer = LOOK_FRAMES; }
        }
        if (g->meter >= 1) become_alert(s, ev, i, px, py);
        else if (sees && g->st == GS_PATROL && g->meter >= SUSP_AT) make_suspicious(s, ev, i, px, py);
        else if (g->st == GS_SEARCH && --g->timer <= 0) {
            g->st = GS_PATROL;
            if (g->meter > 0.3f) g->meter = 0.3f;
            g->nav.repath = 0;
        } else if (g->st == GS_SUSPICIOUS && g->arrived && --g->timer <= 0) {
            g->st = GS_PATROL;
            g->nav.repath = 0;
        }
    }

    /* S14-S16: cameras */
    float crange = dark ? CAM_RANGE * 0.5f : CAM_RANGE;
    for (int k = 0; k < m->ncam; k++) {
        StCam *cm = &s->cam[k];
        const StCamSpawn *sp = &m->cam[k];
        if (cm->actor >= 0 && !c->a[cm->actor].alive && cm->off != -1) {
            cm->off = -1;                       /* shot (S15) */
            ev->flags |= STE_CAM_OFF;
        }
        if (cm->off != 0) {
            if (cm->off > 0) cm->off--;
            cm->meter = 0;
            continue;
        }
        cm->phase++;
        cm->face = sp->base + CAM_SWEEP * sinf(2 * PI * (float)(cm->phase % CAM_PERIOD) / (float)CAM_PERIOD);
        if (st_sees(m, sp->x, sp->y, cm->face, CAM_HALF, crange, px, py)) {
            float d = dist(sp->x, sp->y, px, py);
            cm->meter += 2 * METER_RATE * (1.5f - d / crange) * sneak;
            if (cm->meter >= 1) {
                cm->meter = 1;
                any_sees = 1;
                s->seen_ever = 1;
                trigger_alarm(s, ev, px, py);
            }
        } else {
            cm->meter -= METER_DECAY;
            if (cm->meter < 0) cm->meter = 0;
        }
    }

    /* S11: noise; without sight half the radius */
    if (noise && noise->radius > 0)
        for (int i = 0; i < m->ng; i++) {
            StGuard *g = &s->g[i];
            if (!active(g) || g->st == GS_ALERT) continue;
            float d = dist(g->x, g->y, noise->x, noise->y);
            if (d <= noise->radius * 0.5f || (d <= noise->radius && st_los(m, g->x, g->y, noise->x, noise->y)))
                make_suspicious(s, ev, i, noise->x, noise->y);
        }

    /* S13: bodies in sight */
    for (int i = 0; i < m->ng; i++) {
        StGuard *g = &s->g[i];
        if (!active(g) || g->st == GS_ALERT || g->body >= 0) continue;
        for (int k = 0; k < m->ng; k++) {
            const StGuard *b = &s->g[k];
            if (k == i || b->actor < 0 || b->st != GS_DOWN || b->found) continue;
            int bx, by;
            float r = st_tile_of(b->x, b->y, &bx, &by) && (m->t[by][bx] & ST_DARK) ? VIEW_RANGE * 0.5f : VIEW_RANGE;
            if (!st_sees(m, g->x, g->y, g->face, VIEW_HALF, r, b->x, b->y)) continue;
            make_suspicious(s, ev, i, b->x, b->y);
            g->body = k;
            break;
        }
    }

    /* movement: patrol, investigate, search; ALERT keeps the AI's intent */
    for (int i = 0; i < m->ng; i++)
        if (s->g[i].actor >= 0) guard_move(s, ev, i, c, px, py, out, moved[i]);

    /* S16: the alarm runs out 30 s after the last sighting; one drone 10 s into each alarm */
    if (s->alarm > 0) {
        s->alarm_age++;
        if (any_sees) s->alarm = ALARM_FRAMES;
        else s->alarm--;
        if (s->alarm_age == REINF_AT && s->reinforcements < REINF_MAX) {
            s->reinforcements++;
            ev->flags |= STE_REINFORCE;
            reinforce_spot(s, px, py, &ev->rx, &ev->ry);
        }
        if (s->alarm == 0) ev->flags |= STE_ALARM_END;
    }

    if (m->mission == MIS_RESCUE) hostage_step(s, c, px, py, out);

    if (s->exit_open && dist(px, py, m->exit_x, m->exit_y) <= EXIT_REACH &&
        (m->mission != MIS_RESCUE || (s->hostage_free && dist(s->hx, s->hy, px, py) <= HOSTAGE_WITH))) {
        static const int bonus[3] = {60, 30, 0};   /* S18 */
        s->rating_bonus = bonus[st_rating(s)];
        s->credits += s->rating_bonus;
        s->phase = ST_WON;
        ev->flags |= STE_WON;
    }
}

/* ------------------------------------------------------------------ objectives (S4, S17) */

int st_obj_need(StObjKind k) {
    return k == OBJ_SERVER ? DATA_FRAMES : (k == OBJ_TERMINAL || k == OBJ_HOSTAGE) ? HOLD_FRAMES : 0;
}

int st_obj_near(const Stealth *s, float px, float py) {
    int best = -1;
    float bd = REACH;
    for (int i = 0; i < s->map.nobj; i++) {
        if (s->obj[i].done) continue;
        float d = dist(px, py, s->map.obj[i].x, s->map.obj[i].y);
        if (d <= bd) { bd = d; best = i; }
    }
    return best;
}

static void complete(Stealth *s, StEvents *ev, int i) {
    s->obj[i].done = 1;
    ev->flags |= STE_OBJ;
    ev->obj = i;
    switch (s->map.obj[i].kind) {
    case OBJ_TERMINAL: s->codes++; break;
    case OBJ_HOSTAGE:  s->hostage_free = 1; open_exit(s, ev); break;
    case OBJ_VAULT:
    case OBJ_SERVER:   open_exit(s, ev); break;
    case OBJ_KEYCARD:  s->has_key = 1; break;
    case OBJ_CACHE:    s->credits += CACHE_CREDITS; break;
    }
}

int st_interact(Stealth *s, float px, float py, int held, StEvents *ev) {
    if (s->phase != ST_PLAYING) return -1;
    int i = st_obj_near(s, px, py);
    if (i < 0) return -1;
    StObj *o = &s->obj[i];
    StObjKind k = s->map.obj[i].kind;
    if (!held) {                                /* a terminal or the hostage needs one unbroken hold */
        if (k == OBJ_TERMINAL || k == OBJ_HOSTAGE) o->progress = 0;
        return -1;
    }
    if (k == OBJ_VAULT && s->codes < s->codes_need) return i;   /* locked: the codes first */
    int need = st_obj_need(k);
    if (need && ++o->progress < need) return i;
    complete(s, ev, i);
    return i;
}

/* ------------------------------------------------------------------ lookups and game hooks */

int st_guard_of(const Stealth *s, int actor) {
    if (actor < 0) return -1;
    for (int i = 0; i < s->map.ng; i++) if (s->g[i].actor == actor) return i;
    return -1;
}

int st_cam_of(const Stealth *s, int actor) {
    if (actor < 0) return -1;
    for (int i = 0; i < s->map.ncam; i++) if (s->cam[i].actor == actor) return i;
    return -1;
}

int st_aggressive(const Stealth *s, int actor) {
    if (actor < 0) return 0;
    int g = st_guard_of(s, actor);
    if (g >= 0) return s->g[g].st == GS_ALERT;
    return st_cam_of(s, actor) < 0;             /* anything else (reinforcement drones): the AI */
}

int st_takedown_ok(const Stealth *s, const Combat *c, int player, int target) {
    int gi = st_guard_of(s, target);
    if (gi < 0) return 0;
    const StGuard *g = &s->g[gi];
    if (g->st == GS_ALERT || g->st == GS_DOWN || !c->a[target].alive || !c->a[player].alive) return 0;
    float vx = c->a[player].x - c->a[target].x, vy = c->a[player].y - c->a[target].y;
    float d = sqrtf(vx * vx + vy * vy);
    if (d > TAKEDOWN_DIST) return 0;
    if (d < 1e-3f) return 1;
    return (vx * cosf(g->face) + vy * sinf(g->face)) / d < TAKEDOWN_COS;
}

void st_on_takedown(Stealth *s, int guard) {
    if (guard < 0 || guard >= s->map.ng || s->g[guard].st == GS_DOWN) return;
    s->g[guard].st = GS_DOWN;
    s->g[guard].meter = 0;
    s->takedowns++;
}

void st_on_hit(Stealth *s, int actor) {
    int g = st_guard_of(s, actor);
    if (g < 0) return;
    become_alert(s, 0, g, s->g[g].x, s->g[g].y);
}

void st_cam_hack(Stealth *s, int cam, int32_t frames) {
    if (cam < 0 || cam >= s->map.ncam || s->cam[cam].off == -1) return;
    s->cam[cam].off = frames < 0 ? -1 : frames;
    s->cam[cam].meter = 0;
    s->ev_pending |= STE_CAM_OFF;
}

StRating st_rating(const Stealth *s) {
    if (s->alarm_ever) return RATE_LOUD;
    if (s->seen_ever || s->kills) return RATE_SILENT;
    return RATE_GHOST;
}
