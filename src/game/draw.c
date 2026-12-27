/* Draws the graybox arena. Rules never live here: everything comes from the Game state.
 * Order: static arena, shadows, bodies (opaque, depth tested), then translucent effects,
 * then the 2D HUD. Enemy signals (COMBAT_SPEC 9) are drawn after other effects so nothing
 * covers them. */
#include <pspkernel.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "gfx.h"
#include "game/draw_sprites.h"
#include "game/hud_art.h"
#include "version.h"
#include "game/draw.h"
#include "combat/weapons.h"
#include "game/draw_run.h"
#include "game/ui_progress.h"
#include "game/draw_rules.h"
#include "game/draw_stealth.h"
#include "game/draw_city.h"
#include "time/room.h"

#define ZOOM       1.45f
#define PITCH_DEG  30.0f
#define BODY_W     12.0f
#define BODY_TALL  28.0f
#define HEAD       8.0f

#define C_BG        RGBA(8, 9, 20, 255)
#define C_FLOOR_A   RGBA(30, 32, 48, 255)
#define C_FLOOR_B   RGBA(36, 38, 58, 255)
#define C_GRID      RGBA(52, 44, 96, 255)
#define C_WALL      RGBA(48, 50, 78, 255)
#define C_NEON_PINK RGBA(255, 60, 200, 255)
#define C_NEON_CYAN RGBA(40, 230, 255, 255)
#define C_TOWER     RGBA(26, 28, 46, 255)
#define C_PLAYER    RGBA(70, 210, 255, 255)
#define C_PUNK      RGBA(255, 128, 48, 255)
#define C_GUNSLINGER RGBA(215, 70, 70, 255)   /* same gang, redder; long coat and hat */
#define C_DRONE     RGBA(150, 165, 190, 255)  /* Machine Division: steel */
#define C_RAZOR     RGBA(70, 70, 100, 255)    /* the elite: black chrome */
#define C_BOSS      RGBA(40, 36, 44, 255)     /* B21 gang leader: black coat (phase 1) */
#define C_BOSS_P2   RGBA(170, 175, 195, 255)  /* ... chrome chest (phase 2) */
#define C_ENFORCER  RGBA(92, 74, 60, 255)     /* B24 Enforcer: a brown leather vest over a heavy body */
#define DRONE_HIGH  (g_enemy[AI_DRONE].drone.hover_height)   /* hover height out of blade reach, E: 20 (data/enemies.json) */
#define DRONE_LOWH  5.0f
#define C_WHITE     RGBA(255, 255, 255, 255)
#define C_RED       RGBA(255, 50, 60, 255)
#define C_YELLOW    RGBA(255, 220, 60, 255)
#define C_HP        RGBA(255, 70, 110, 255)
#define C_RAM       RGBA(80, 140, 255, 255)
#define C_OD        RGBA(40, 230, 255, 255)
#define C_VIOLET    RGBA(190, 80, 255, 255)   /* enemy hack on the player (spec 7, 9) */

/* upload ring (spec 6): dim full circle, bright arc clockwise from the top for the progress */
static void progress_ring(float x, float y, float r, int pct, uint32_t c) {
    gfx_ring2(x, y, r, 2, col_a(c, 60));
    const int seg = 24;
    int n = pct * seg / 100;
    for (int k = 0; k < n; k++) {
        float a0 = -1.5708f + 6.2832f * (float)k / (float)seg, a1 = -1.5708f + 6.2832f * (float)(k + 1) / (float)seg;
        gfx_line(x + cosf(a0) * r, y + sinf(a0) * r, x + cosf(a1) * r, y + sinf(a1) * r, 2.5f, c);
    }
}

/* ------------------------------------------------------------------ static arena */

#define ST_MAX 4096
static Vtx3 __attribute__((aligned(16))) s_arena[ST_MAX];
static int s_nArena;
static int s_nGround;   /* B18: the first s_nGround vertices are the graybox floor */

static void st_quad(const float a[3], const float b[3], const float c[3], const float d[3], uint32_t col) {
    if (s_nArena + 6 > ST_MAX) return;
    const float *p[6] = { a, b, c, a, c, d };
    for (int i = 0; i < 6; i++) s_arena[s_nArena++] = (Vtx3){ col, p[i][0], p[i][2], p[i][1] };
}
static void st_flat(float x0, float y0, float x1, float y1, float h, uint32_t c) {
    float A[3] = { x0, y0, h }, B[3] = { x1, y0, h }, C[3] = { x1, y1, h }, D[3] = { x0, y1, h };
    st_quad(A, B, C, D, c);
}
static void st_box(float x0, float y0, float x1, float y1, float h0, float h1, uint32_t c) {
    float p[8][3] = {
        { x0, y0, h0 }, { x1, y0, h0 }, { x1, y1, h0 }, { x0, y1, h0 },
        { x0, y0, h1 }, { x1, y0, h1 }, { x1, y1, h1 }, { x0, y1, h1 },
    };
    uint32_t lit = col_scale(c, 0.78f), dark = col_scale(c, 0.56f);
    st_quad(p[4], p[5], p[6], p[7], c);
    st_quad(p[0], p[1], p[5], p[4], lit);
    st_quad(p[3], p[2], p[6], p[7], lit);
    st_quad(p[0], p[3], p[7], p[4], dark);
    st_quad(p[1], p[2], p[6], p[5], dark);
}

void draw_init(void) {
    const float H = ARENA_HALF + 10, T = 40;
    /* floor: checker tiles, then grid lines slightly above */
    for (float y = -H - 2 * T; y < H + 2 * T; y += T)
        for (float x = -H - 2 * T; x < H + 2 * T; x += T) {
            int ix = (int)floorf(x / T), iy = (int)floorf(y / T);
            int inside = x >= -H && x + T <= H + 1 && y >= -H && y + T <= H + 1;
            uint32_t c = ((ix + iy) & 1) ? C_FLOOR_A : C_FLOOR_B;
            st_flat(x, y, x + T, y + T, 0, inside ? c : col_scale(c, 0.6f));
        }
    for (float v = -H; v <= H + 0.5f; v += T) {
        st_flat(v - 0.6f, -H, v + 0.6f, H, 0.2f, C_GRID);
        st_flat(-H, v - 0.6f, H, v + 0.6f, 0.2f, C_GRID);
    }
    s_nGround = s_nArena;
    /* low walls with a neon strip on top */
    const float W = 8, WH = 16;
    st_box(-H - W, -H - W, H + W, -H, 0, WH, C_WALL);
    st_box(-H - W, H, H + W, H + W, 0, WH, C_WALL);
    st_box(-H - W, -H, -H, H, 0, WH, C_WALL);
    st_box(H, -H, H + W, H, 0, WH, C_WALL);
    st_flat(-H - W, -H - W, H + W, -H - W + 2, WH + 0.3f, C_NEON_PINK);
    st_flat(-H - W, H + W - 2, H + W, H + W, WH + 0.3f, C_NEON_PINK);
    st_flat(-H - W, -H - W, -H - W + 2, H + W, WH + 0.3f, C_NEON_CYAN);
    st_flat(H + W - 2, -H - W, H + W, H + W, WH + 0.3f, C_NEON_CYAN);
    /* city blocks behind the far walls (the camera looks toward -x/-y) */
    static const float k_towers[][5] = {
        { -330, -330, -270, -270, 170 }, { -260, -340, -170, -275, 120 }, { -150, -330, -70, -272, 150 },
        { -50, -335, 40, -275, 105 }, { 60, -330, 150, -272, 140 }, { 170, -335, 260, -276, 95 },
        { -340, -250, -275, -160, 130 }, { -335, -140, -276, -40, 160 }, { -340, -20, -274, 80, 110 },
        { -335, 100, -276, 200, 145 }, { -340, 215, -275, 300, 100 },
    };
    for (unsigned i = 0; i < sizeof(k_towers) / sizeof(k_towers[0]); i++) {
        const float *t = k_towers[i];
        st_box(t[0], t[1], t[2], t[3], 0, t[4], C_TOWER);
        uint32_t neon = (i & 1) ? C_NEON_PINK : C_NEON_CYAN;
        for (float h = 30; h < t[4] - 10; h += 28) {         /* lit window bands on the arena side */
            float A[3] = { t[0] + 4, t[3] + 0.4f, h }, B[3] = { t[2] - 4, t[3] + 0.4f, h };
            float C[3] = { t[2] - 4, t[3] + 0.4f, h + 3 }, D[3] = { t[0] + 4, t[3] + 0.4f, h + 3 };
            st_quad(A, B, C, D, col_scale(neon, 0.7f));
            float E[3] = { t[2] + 0.4f, t[1] + 4, h }, F[3] = { t[2] + 0.4f, t[3] - 4, h };
            float G[3] = { t[2] + 0.4f, t[3] - 4, h + 3 }, I[3] = { t[2] + 0.4f, t[1] + 4, h + 3 };
            st_quad(E, F, G, I, col_scale(neon, 0.5f));
        }
    }
    sceKernelDcacheWritebackRange(s_arena, sizeof(Vtx3) * (unsigned)s_nArena);
}

/* ------------------------------------------------------------------ actors */

static int is_attack(ActionId a) { return (a >= ACT_LIGHT1 && a <= ACT_DASH_ATTACK) || a == ACT_ARM_BLADE; }
static const ActionDef *act_def(const Actor *a) { return a->act == ACT_ARM_BLADE ? &g_arm_blade : &a->moves->act[a->act]; }

static void draw_shadow(const Actor *a) { gfx3d_disc(a->x, a->y, 0.5f, 10, RGBA(0, 0, 0, 110)); }

static uint32_t body_color(const Game *g, int i) {
    const Actor *a = &g->cb.a[i];
    uint32_t c = a->is_player ? C_PLAYER : g->ai.b[i].kind == AI_GUNSLINGER ? C_GUNSLINGER :
                 a->hover || g->ai.b[i].kind == AI_SWARM ? C_DRONE : g->ai.b[i].kind == AI_RAZOR ? C_RAZOR :
                 g->ai.b[i].kind == AI_BOSS ? (boss_phase(g) == 0 ? C_BOSS : C_BOSS_P2) :
                 g->ai.b[i].kind == AI_ENFORCER ? C_ENFORCER : C_PUNK;
    if (a->act == ACT_STAGGER) c = col_mix(c, RGBA(120, 120, 130, 255), 0.55f);
    if (g->flash[i] > 0) c = C_WHITE;
    if (a->is_player && g->red_edge > 0 && (g->red_edge / 3) % 2) c = col_mix(c, C_RED, 0.6f);
    return c;
}

static void draw_body(const Game *g, int i) {
    const Actor *a = &g->cb.a[i];
    float wob = a->act == ACT_STAGGER ? sinf((float)g->frame * 0.5f) * 2.0f : 0;
    float bx = a->x + wob, by = a->y;
    uint32_t c = body_color(g, i);
    if (!a->is_player && g->ai.b[i].kind == AI_SWARM) {   /* B20 (V65-V68): drone-size boxes, each weaving */
        int n = combat_swarm_drones(a);
        for (int k = 0; k < n; k++) {
            float dx, dy, dh;
            combat_swarm_offset(k, n, g->frame, (uint32_t)i * 977u + 13u, &dx, &dy, &dh);
            float x = bx + dx, y = by + dy, h = DRONE_LOWH + dh;
            gfx3d_box(x, y, h, 13, 13, 6, c);
            gfx3d_box(x + a->face_x * 6, y + a->face_y * 6, h + 1, 3, 3, 3, RGBA(255, 40, 40, 255));
            gfx3d_disc(x, y, h + 6.5f, 6, col_a(C_NEON_CYAN, 110 + (int)(60 * sinf((float)g->frame * 0.9f + (float)k))));
        }
        return;
    }
    if (a->hover) {   /* spec 11: a hovering disc; high = out of reach, low = open to the blade */
        float h = combat_flies_high(a) ? DRONE_HIGH : DRONE_LOWH;
        h += sinf((float)g->frame * 0.12f + (float)i) * 1.5f;
        gfx3d_box(bx, by, h, 13, 13, 6, c);
        gfx3d_box(bx, by, h + 6, 7, 7, 3, col_mix(c, C_WHITE, 0.3f));
        gfx3d_box(bx + a->face_x * 6.5f, by + a->face_y * 6.5f, h + 1.5f, 3.5f, 3.5f, 3, RGBA(255, 40, 40, 255));
        uint32_t rotor = col_a(C_NEON_CYAN, 110 + (int)(60 * sinf((float)g->frame * 0.9f)));
        gfx3d_disc(bx - 7, by - 7, h + 7, 5, rotor);
        gfx3d_disc(bx + 7, by + 7, h + 7, 5, rotor);
        return;
    }
    if (!a->is_player && g->ai.b[i].kind == AI_BOSS) {   /* B21: a big body, coat / chrome / pink seams by phase */
        int ph = boss_phase(g);
        float w = BODY_W * 1.7f, tall = BODY_TALL * 1.6f;
        gfx3d_box(bx, by, 0, w, w * 0.8f, tall, c);
        gfx3d_box(bx, by, tall, HEAD * 1.3f, HEAD * 1.3f, HEAD * 1.3f, col_mix(c, C_WHITE, 0.25f));
        gfx3d_box(bx, by, tall + HEAD * 1.3f, 3, HEAD * 1.3f, 5, C_NEON_PINK);            /* the mohawk */
        if (ph == 0) gfx3d_box(bx, by, tall - 4, w + 3, w * 0.8f + 3, 3, RGBA(255, 128, 48, 255));   /* coat edge */
        if (ph == 2) {   /* overdrive: glowing seams */
            uint32_t seam = col_a(C_NEON_PINK, 160 + (int)(80 * sinf((float)g->frame * 0.4f)));
            for (int k = 0; k < 3; k++) gfx3d_box(bx, by, 8 + (float)k * 14, w + 1, w * 0.8f + 1, 2, seam);
        }
        float sx = -a->face_y, sy = a->face_x;       /* cannon arm on the left, cleaver on the right */
        gfx3d_box(bx - sx * (w * 0.6f) + a->face_x * 6, by - sy * (w * 0.6f) + a->face_y * 6, tall * 0.55f, 6, 6, 6,
                  RGBA(150, 160, 180, 255));
        for (int k = 0; k < 4; k++)
            gfx3d_box(bx + sx * (w * 0.6f) + a->face_x * (float)(4 + 5 * k), by + sy * (w * 0.6f) + a->face_y * (float)(4 + 5 * k),
                      tall * 0.5f, 3, 3, 3, RGBA(200, 205, 220, 255));
        gfx3d_box(bx + a->face_x * 7, by + a->face_y * 7, tall + 4, 4, 4, 3, ph == 2 ? C_NEON_PINK : RGBA(255, 40, 40, 255));
        return;
    }
    if (!a->is_player && g->ai.b[i].kind == AI_ENFORCER) {   /* B24 (V83): broad, grey flat-top, chrome right arm */
        float w = BODY_W * 1.5f, tall = BODY_TALL * 1.4f, sx = -a->face_y, sy = a->face_x;
        gfx3d_box(bx, by, 0, w, w * 0.8f, tall, c);
        gfx3d_box(bx, by, tall - 6, w + 2, w * 0.8f + 2, 6, RGBA(40, 38, 44, 255));            /* the vest's shoulders */
        gfx3d_box(bx, by, tall, HEAD * 1.2f, HEAD * 1.2f, HEAD * 1.1f, col_mix(c, C_WHITE, 0.3f));
        gfx3d_box(bx, by, tall + HEAD * 1.1f, HEAD * 1.2f, HEAD * 1.2f, 2, RGBA(150, 150, 155, 255));   /* flat-top */
        gfx3d_box(bx + sx * (w * 0.62f), by + sy * (w * 0.62f), tall * 0.35f, 7, 7, tall * 0.55f,
                  RGBA(200, 205, 220, 255));                                                  /* the chrome arm */
        gfx3d_box(bx + a->face_x * 6 + sx * 2, by + a->face_y * 6 + sy * 2, tall + 4, 3, 3, 2.5f, RGBA(255, 40, 40, 255));
        return;
    }
    int gun = !a->is_player && g->ai.b[i].kind == AI_GUNSLINGER;
    int razor = !a->is_player && g->ai.b[i].kind == AI_RAZOR;
    float tall = a->is_player ? BODY_TALL + 2 : gun || razor ? BODY_TALL + 3 : BODY_TALL;
    float w = gun ? BODY_W * 0.8f : BODY_W;   /* a slimmer, taller silhouette: readable at a glance */
    gfx3d_box(bx, by, 0, w, w * 0.8f, tall, c);
    gfx3d_box(bx, by, tall, HEAD, HEAD, HEAD, col_mix(c, C_WHITE, 0.25f));
    if (razor) {   /* shoulder plates and a katana held low to the side */
        gfx3d_box(bx, by, tall - 3, BODY_W + 4, BODY_W * 0.8f, 3, RGBA(200, 30, 60, 255));
        float sx = -a->face_y, sy = a->face_x;
        int reading = ai_razor_reading(&g->ai, i);
        uint32_t blade = reading ? C_WHITE : RGBA(170, 180, 200, 255);
        for (int k = 0; k < 4; k++)
            gfx3d_box(bx + sx * 7 + a->face_x * (float)(3 + 4 * k), by + sy * 7 + a->face_y * (float)(3 + 4 * k),
                      tall * 0.45f, 2, 2, 2, blade);
    }
    if (gun) {
        gfx3d_box(bx, by, tall + HEAD, HEAD + 5, HEAD + 5, 1.5f, RGBA(40, 30, 40, 255));            /* hat brim */
        gfx3d_box(bx + a->face_x * 7, by + a->face_y * 7, tall * 0.6f, 3, 3, 3, RGBA(50, 50, 60, 255)); /* pistol */
    }
    /* visor on the facing side */
    gfx3d_box(bx + a->face_x * 4.5f, by + a->face_y * 4.5f, tall + 3, 3.5f, 3.5f, 2.5f,
              a->is_player ? C_NEON_CYAN : RGBA(255, 40, 40, 255));
}

static void draw_ghosts(const Game *g, int i) {
    const Actor *a = &g->cb.a[i];
    uint32_t base = a->is_player ? C_PLAYER : g->ai.b[i].kind == AI_GUNSLINGER ? C_GUNSLINGER :
                    a->hover ? C_DRONE : g->ai.b[i].kind == AI_RAZOR ? C_RAZOR : C_PUNK;
    for (int k = TRAIL_LEN - 1; k >= 0; k--) {
        const Ghost *t = &g->trail[i][k];
        if (t->age <= 0 || t->age > 12) continue;
        int alpha = 110 - t->age * 8;
        gfx3d_box(t->x, t->y, 0, BODY_W, BODY_W * 0.8f, BODY_TALL, col_a(col_mix(base, C_NEON_CYAN, 0.5f), alpha));
    }
}

/* weapon arc while active, signal flash while in startup (9), guard shield */
static void draw_action(const Game *g, int i) {
    const Actor *a = &g->cb.a[i];
    float ang = atan2f(a->face_y, a->face_x);
    if (is_attack(a->act)) {
        const ActionDef *d = act_def(a);
        int ph = combat_phase(a);
        float half = d->arc * 0.5f * 3.14159265f / 180.0f;
        if (ph == 0 && d->arc >= 360.0f && (d->flags & AF_UNPARRYABLE) && !a->is_player) {
            /* spec 9 "red ground": the whole area glows, the rim fills in up to the hit (B21 boss slams) */
            float grow = (float)a->frame / (float)(d->startup > 0 ? d->startup : 1);
            gfx3d_fan(a->x, a->y, 0.6f, 0, d->range, 0, 6.2832f, col_a(C_RED, 40 + (int)(50 * grow)));
            gfx3d_fan(a->x, a->y, 0.7f, d->range - 2.5f, d->range, 0, 6.2832f, col_a(C_RED, 200));
            gfx3d_fan(a->x, a->y, 0.8f, 0, d->range * grow, 0, 6.2832f, col_a(C_RED, 60));
        }
        if (ph == 0) {
            uint32_t sig = (d->flags & AF_UNPARRYABLE) ? C_RED : C_WHITE;
            int pulse = 140 + (int)(100 * sinf((float)a->frame * 0.8f));
            gfx3d_line(a->x, a->y, a->x + a->face_x * 16, a->y + a->face_y * 16, 16, 2.5f, col_a(sig, pulse));
            gfx3d_box(a->x - a->face_x * 2, a->y - a->face_y * 2, 15, 3, 3, 3, col_a(sig, pulse));
        } else if (ph == 1) {
            float t = (float)(a->frame - d->startup) / (float)(d->active > 0 ? d->active : 1);
            float a0 = ang - half, a1 = ang - half + 2 * half * t;
            uint32_t col = a->is_player ? C_NEON_CYAN : RGBA(255, 170, 80, 255);
            gfx3d_fan(a->x, a->y, 1.0f, 8, d->range, a0, a1, col_a(col, 150));
            gfx3d_fan(a->x, a->y, 1.2f, d->range - 3, d->range, a0, a1, col_a(C_WHITE, 220));
        }
    } else if (a->act == ACT_GUARD) {
        int perfect = a->frame <= 4, parry = a->frame <= 10;
        uint32_t col = perfect ? C_WHITE : parry ? C_NEON_CYAN : RGBA(80, 120, 255, 255);
        gfx3d_fan(a->x, a->y, 1.0f, 15, 20, ang - 1.5708f, ang + 1.5708f, col_a(col, perfect ? 230 : 160));
    }
}

/* ------------------------------------------------------------------ debug overlays */

static int invulnerable(const Actor *a) {
    if (a->od_invuln > 0 || a->act == ACT_FINISHER) return 1;
    return a->act == ACT_DASH && a->frame >= g_tune.dash_iframe_first && a->frame <= g_tune.dash_iframe_last;
}

/* bodies (green, yellow while invulnerable), attack reach (outline in startup, filled while
 * active), the lock line */
static void draw_hitboxes(const Game *g) {
    for (int i = 0; i < g->cb.n; i++) {
        const Actor *a = &g->cb.a[i];
        if (!a->alive) continue;
        uint32_t body = invulnerable(a) ? C_YELLOW : RGBA(60, 255, 120, 255);
        gfx3d_fan(a->x, a->y, 1.5f, CB_BODY_RADIUS - 1, CB_BODY_RADIUS, 0, 6.2832f, col_a(body, 220));
        if (a->hurt > 0)   /* B20, V61/V65: the bigger hurtbox of drone and swarm */
            gfx3d_fan(a->x, a->y, 1.5f, CB_BODY_RADIUS + a->hurt - 1, CB_BODY_RADIUS + a->hurt, 0, 6.2832f, col_a(body, 120));
        if (is_attack(a->act)) {
            const ActionDef *d = act_def(a);
            float ang = atan2f(a->face_y, a->face_x), half = d->arc * 0.5f * 3.14159265f / 180.0f;
            int ph = combat_phase(a);
            if (ph == 0) gfx3d_fan(a->x, a->y, 1.6f, d->range - 1.2f, d->range, ang - half, ang + half, RGBA(255, 255, 255, 120));
            else if (ph == 1) gfx3d_fan(a->x, a->y, 1.6f, 0, d->range, ang - half, ang + half, RGBA(255, 40, 40, 110));
        }
    }
    const Actor *p = &g->cb.a[g->player];
    if (p->alive && p->lock >= 0) {
        const Actor *t = &g->cb.a[p->lock];
        gfx3d_line(p->x, p->y, t->x, t->y, 1.7f, 1.2f, RGBA(255, 60, 60, 160));
    }
}

static const char *k_act[ACT_COUNT] = { "IDLE", "L1", "L2", "L3", "HEAVY", "HVY+", "DASH-ATK", "DASH", "GUARD",
                                        "WHIFF", "STAGGER", "RECOIL", "FINISH", "SHOOT", "SWITCH", "ARMBLADE" };

static int action_frames(const Actor *a) {
    if (a->act == ACT_STAGGER || a->act == ACT_RECOIL || a->act == ACT_GUARD_WHIFF) return a->act_len / FX_ONE;
    if (a->act == ACT_IDLE || a->act == ACT_GUARD) return 0;
    const ActionDef *d = act_def(a);
    return d->startup + d->active + d->recovery;
}

/* action, frame / length, phase (S startup, A active, R recovery), and the numbers that matter */
static void draw_info(const Game *g) {
    char s[48];
    float placed_x[CB_MAX_ACTORS], placed_y[CB_MAX_ACTORS];
    int np = 0;
    for (int i = 0; i < g->cb.n; i++) {
        const Actor *a = &g->cb.a[i];
        if (!a->alive) continue;
        float sx, sy;
        gfx_project(a->x, a->y, BODY_TALL + HEAD + 8, &sx, &sy);
        for (int k = 0; k < np; k++)   /* labels of fighters close together are stacked, not drawn over each other */
            if (fabsf(placed_x[k] - sx) < 90 && fabsf(placed_y[k] - sy) < 20) { sy = placed_y[k] - 20; k = -1; }
        placed_x[np] = sx; placed_y[np] = sy; np++;
        int len = action_frames(a), ph = combat_phase(a);
        const char *phs = ph == 0 ? " S" : ph == 1 ? " A" : ph == 2 ? " R" : "";
        if (len) snprintf(s, sizeof(s), "%s %d/%d%s", k_act[a->act], a->frame, len, phs);
        else if (a->act == ACT_GUARD) snprintf(s, sizeof(s), "GUARD %d%s", a->frame,
                                               a->frame <= g_tune.perfect_parry_end ? " PP" : a->frame <= g_tune.parry_end ? " P" : " B");
        else snprintf(s, sizeof(s), "%s", k_act[a->act]);
        gfx_rect(sx - (float)gfx_text_w(s, 1) / 2 - 2, sy - 27, (float)gfx_text_w(s, 1) + 4, 19, RGBA(0, 0, 0, 160));
        gfx_text_c(sx, sy - 26, s, invulnerable(a) ? C_YELLOW : C_WHITE, 1);
        snprintf(s, sizeof(s), "HP%d P%d T%d", a->hp, (int)(a->poise / FX_ONE), (int)(a->time * 100 / FX_ONE));
        gfx_text_c(sx, sy - 17, s, RGBA(180, 200, 255, 255), 1);
    }
}

static void draw_menu(const Game *g) {
    const float x = SCR_W - 186, y = 4, w = 182, h = 24 + DBG_COUNT * 10;   /* K1: 24 lines fit 272 px */
    char s[48];
    gfx_rect(x, y, w, h, RGBA(6, 8, 20, 220));
    gfx_frame(x, y, w, h, 1, C_NEON_PINK);
    gfx_text(x + 6, y + 5, "DEBUG", C_NEON_PINK, 1);
    gfx_text(x + 44, y + 5, "SELECT CLOSE  R STEP", RGBA(150, 150, 180, 255), 1);
    for (int i = 0; i < DBG_COUNT; i++) {
        float ly = y + 19 + (float)i * 10;
        if (i == g->dbg.sel) gfx_rect(x + 2, ly - 2, w - 4, 10, RGBA(255, 60, 200, 70));
        game_menu_line(i, g, s, sizeof(s));
        gfx_text(x + 6, ly, s, i == g->dbg.sel ? C_WHITE : RGBA(190, 190, 210, 255), 1);
    }
}

/* ------------------------------------------------------------------ HUD */

static void bar(float x, float y, float w, float h, float frac, uint32_t c) {
    if (frac < 0) frac = 0;
    if (frac > 1) frac = 1;
    gfx_rect(x - 1, y - 1, w + 2, h + 2, RGBA(0, 0, 0, 170));
    gfx_rect(x, y, w, h, col_a(c, 50));
    gfx_hgrad(x, y, w * frac, h, col_scale(c, 0.7f), c);
}

static void draw_world_hud(const Game *g) {
    const Actor *p = &g->cb.a[g->player];
    for (int i = 0; i < g->cb.n; i++) {
        const Actor *a = &g->cb.a[i];
        if (!a->alive || i == g->player || a->camera) continue;   /* B20: cameras show their state in draw_stealth.c */
        float sx, sy;
        gfx_project(a->x, a->y, BODY_TALL + HEAD + 8, &sx, &sy);
        bar(sx - 12, sy - 4, 24, 2, (float)a->hp / (float)a->hp_max, C_HP);
        if (a->poise_max > 0) bar(sx - 12, sy, 24, 1, (float)a->poise / (float)a->poise_max, C_YELLOW);
        else if (a->parry_stagger > 0)   /* drone: one pip per parried bullet, full = stagger (V18) */
            for (int k = 0; k < a->parry_stagger; k++)
                gfx_rect(sx - 12 + (float)k * 6, sy, 4, 2, k < a->parry_count ? C_YELLOW : col_a(C_YELLOW, 60));
        if (a->act == ACT_STAGGER) {
            for (int k = 0; k < 3; k++) {
                float t = (float)g->frame * 0.15f + (float)k * 2.094f;
                gfx_glow(sx + cosf(t) * 9, sy - 8 + sinf(t) * 3, 3, col_a(C_YELLOW, 220));
            }
            float dx = a->x - p->x, dy = a->y - p->y;
            if (p->alive && dx * dx + dy * dy < 40 * 40) gfx_text_c(sx, sy - 22, "[] FINISH", C_WHITE, 1);
        }
        if (a->od_active) gfx_glow(sx, sy + 20, 26, col_a(C_NEON_CYAN, 90));
        float ix = sx - 12;
        if (combat_status_left(a, ST_WEAPON_BLOCKED) > 0) {   /* hack: weapon blocked - a small gun, crossed out */
            gfx_rect(ix, sy - 11, 8, 3, C_YELLOW); gfx_rect(ix, sy - 9, 3, 4, C_YELLOW);
            gfx_line(ix - 1, sy - 12, ix + 9, sy - 4, 1.5f, C_RED);
            ix += 12;
        }
        if (combat_status_left(a, ST_OD_BLOCKED) > 0) {    /* hack: no Overdrive - a crossed cyan bolt */
            gfx_line(ix + 4, sy - 12, ix + 1, sy - 8, 1.5f, C_OD); gfx_line(ix + 1, sy - 8, ix + 6, sy - 8, 1.5f, C_OD);
            gfx_line(ix + 6, sy - 8, ix + 3, sy - 4, 1.5f, C_OD);
            gfx_line(ix - 1, sy - 12, ix + 8, sy - 4, 1.5f, C_RED);
        }
        for (int k = 0; k < CB_MAX_STATUS; k++) {   /* B12: first running status over the bars */
            const StatusDef *d = status_def((StatusId)a->st[k].id);
            if (d) { gfx_text_c(sx, sy - 12, d->name, C_RED, 1); break; }
        }
    }
    /* the player's upload: a blue ring over the target (spec 6) */
    if (p->alive && p->hack != HACK_NONE) {
        const Actor *t = &g->cb.a[p->hack_target];
        float sx, sy;
        gfx_project(t->x, t->y, BODY_TALL + HEAD + 22, &sx, &sy);
        progress_ring(sx, sy, 7, hack_progress_pct(p), C_RAM);
    }
    if (p->alive && p->act == ACT_HEAVY && combat_charge_level(p) > 0 && p->moves->charge_levels > 0) {
        char lv[8];   /* B12: hammer charge level over the player */
        float sx, sy;
        gfx_project(p->x, p->y, BODY_TALL + HEAD + 8, &sx, &sy);
        snprintf(lv, sizeof(lv), "LV %d", combat_charge_level(p));
        gfx_text_c(sx, sy - 10, lv, C_YELLOW, 1);
    }
    if (p->lock >= 0 && p->alive) {
        const Actor *t = &g->cb.a[p->lock];
        float sx, sy;
        gfx_project(t->x, t->y, BODY_TALL / 2, &sx, &sy);
        float r = 16 + sinf((float)g->frame * 0.2f) * 1.5f;
        uint32_t c = col_a(C_RED, 230);
        gfx_line(sx - r, sy - r, sx - r + 6, sy - r, 2, c); gfx_line(sx - r, sy - r, sx - r, sy - r + 6, 2, c);
        gfx_line(sx + r, sy - r, sx + r - 6, sy - r, 2, c); gfx_line(sx + r, sy - r, sx + r, sy - r + 6, 2, c);
        gfx_line(sx - r, sy + r, sx - r + 6, sy + r, 2, c); gfx_line(sx - r, sy + r, sx - r, sy + r - 6, 2, c);
        gfx_line(sx + r, sy + r, sx + r - 6, sy + r, 2, c); gfx_line(sx + r, sy + r, sx + r, sy + r - 6, 2, c);
    }
}

/* Z2 (T15): the recorded fight while the clock runs back - cold cyan figures, the old self brightest */
static void draw_time_figures(const Game *g) {
    if (g->tr.phase == TR_FWD) {   /* K1: open fixpoints - a cyan ring that tightens as the deadline nears */
        for (int k = 0; k < g->tr.nfix; k++) {
            int s = g->tr.fix_slot[k];
            if (g->tr.fix_done[k] >= 0 || s < 0 || s >= g->cb.n || !g->cb.a[s].alive) continue;
            int left = g->tr.fix_t[k] + TR_FIX_SLACK - g->tr.t;
            float r = 10.0f + (left > 0 ? (float)(left < 600 ? left : 600) / 40.0f : 0);
            uint32_t c = left < 120 && (g->frame / 6) % 2 ? C_RED : C_NEON_CYAN;
            for (int q = 0; q < 12; q++) {
                float a0 = (float)q * 0.5236f, a1 = a0 + 0.5236f;
                gfx3d_line(g->cb.a[s].x + cosf(a0) * r, g->cb.a[s].y + sinf(a0) * r,
                           g->cb.a[s].x + cosf(a1) * r, g->cb.a[s].y + sinf(a1) * r, 1, 2.0f, col_a(c, 200));
            }
        }
    }
    if (g->tr.phase != TR_INV && g->tr.phase != TR_FWD) return;
    for (int s = 0; s < CB_MAX_ACTORS; s++) {
        Actor a;
        AnimCtx c;
        int fl;
        if (!troom_ghost(g, s, &a, &c, &fl)) continue;
        int self = c.set == ANIM_SET_PLAYER;   /* the old self is the brightest */
        uint32_t tint = self ? RGBA(90, 225, 255, 255) : RGBA(140, 200, 235, 255);
        uint32_t glow = self ? RGBA(60, 220, 255, 150) : RGBA(60, 200, 255, 80);
        if (a.alive) draw_shadow(&a);
        if (!draw_sprites_figure(&a, &c, tint, glow, fl)) {   /* no pak: a cyan marker */
            gfx3d_line(a.x - 6, a.y, a.x + 6, a.y, 1, 2.0f, col_a(C_NEON_CYAN, 200));
            gfx3d_line(a.x, a.y - 6, a.x, a.y + 6, 1, 2.0f, col_a(C_NEON_CYAN, 200));
        }
    }
}

/* T16: recorded bullets, flying from the wound back into the gun */
static void draw_time_bullets_2d(const Game *g) {
    float xy[2 * CB_MAX_PROJ];
    int n = troom_bullets(g, xy, CB_MAX_PROJ);
    for (int k = 0; k < n; k++) {
        float sx, sy;
        gfx_project(xy[2 * k], xy[2 * k + 1], 14, &sx, &sy);
        gfx_glow(sx, sy, 7, col_a(C_NEON_CYAN, 220));
    }
}

/* projectiles: a glowing streak, longer while the world is slowed (8.3) */
static void draw_projectiles(const Game *g) {
    float len = g->cb.world_time < FX_ONE ? 40.0f : 18.0f;
    for (int k = 0; k < CB_MAX_PROJ; k++) {
        const Projectile *p = &g->cb.p[k];
        if (!p->alive) continue;
        uint32_t c = p->reflected ? C_NEON_PINK : p->owner == g->player ? C_YELLOW : C_RED;   /* B16: parried back */
        gfx3d_line(p->x - p->dx * len, p->y - p->dy * len, p->x, p->y, 14, 2.0f, col_a(c, 200));
    }
}

/* heads of the projectiles and the muzzle flash, in the 2D pass */
static void draw_shots_2d(const Game *g) {
    for (int k = 0; k < CB_MAX_PROJ; k++) {
        const Projectile *p = &g->cb.p[k];
        if (!p->alive) continue;
        float sx, sy;
        gfx_project(p->x, p->y, 14, &sx, &sy);
        gfx_glow(sx, sy, p->reflected ? 9 : 6, col_a(p->reflected ? C_NEON_PINK : p->owner == g->player ? C_YELLOW : C_RED, 200));
    }
    for (int i = 0; i < g->cb.n; i++) {
        const Actor *a = &g->cb.a[i];
        if (!a->alive || a->act != ACT_SHOOT || !a->gun) continue;
        int after = a->frame - a->gun->startup;   /* 1 = the frame the shot left */
        if (after < 1 || after > 2) continue;
        float sx, sy;
        gfx_project(a->x + a->face_x * 12, a->y + a->face_y * 12, 14, &sx, &sy);
        gfx_glow(sx, sy, after == 1 ? 12 : 7, col_a(C_WHITE, 230));
    }
}

/* hack row of the top panel: the hack a tap of up uploads and its cost, or the running upload;
 * holding up opens the choice of 3 below the panel (V24) */
static void draw_hack_menu(const Game *g);
static void draw_hack_hud(const Game *g) {
    const Actor *p = &g->cb.a[g->player];
    char s[40];
    gfx_text(10, 54, "^", C_RAM, 1);
    if (p->hack != HACK_NONE) {
        bar(20, 55, 96, 5, (float)hack_progress_pct(p) / 100.0f, C_RAM);
        gfx_text(120, 54, "UPL", C_RAM, 1);
    } else {
        int h = game_hack_choice(g, g->in.hack_sel);   /* B20: camera hacks on a camera */
        snprintf(s, sizeof(s), "%s %d", g_hacks[h].name, g_hacks[h].ram);
        uint32_t c = p->ram >= g_hacks[h].ram ? C_RAM : col_a(C_RAM, 110);
        gfx_text(20, 54, s, p->lock < 0 ? col_a(c, 140) : c, 1);
    }
    draw_hack_menu(g);
}

/* the hack choice while up is held (both HUDs) */
static void draw_hack_menu(const Game *g) {
    const Actor *p = &g->cb.a[g->player];
    char s[40];
    if (!g->in.hack_menu || (g->mode == GAME_MODE_STEALTH && g->sf.up_used)) return;   /* B20: up works an objective */
    gfx_rect(4, 70, 150, 50, RGBA(10, 12, 30, 220));
    gfx_frame(4, 70, 150, 50, 1, C_RAM);
    for (int k = 0; k < INPUT_HACKS; k++) {
        int h = game_hack_choice(g, k);
        float y = 74 + (float)k * 11;
        if (k == g->in.hack_sel) gfx_rect(6, y - 2, 146, 11, col_a(C_RAM, 80));
        if (h == HACK_NONE) snprintf(s, sizeof(s), "%d ---", k + 1);
        else snprintf(s, sizeof(s), "%d %-15s %d", k + 1, g_hacks[h].name, g_hacks[h].ram);
        gfx_text(10, y, s, p->ram >= g_hacks[h].ram ? C_WHITE : RGBA(140, 140, 170, 255), 1);
    }
    gfx_text(10, 108, "<- -> PICK  LET GO: UPLOAD", RGBA(150, 150, 180, 255), 1);
}

/* weapon panel, bottom left: two melee slots (the second fills in Prototype 2, switched with down)
 * and the pistol on circle with its rounds or the reload (4.4, 4.6) */
static void draw_weapons(const Game *g) {
    const Actor *p = &g->cb.a[g->player];
    const float x = 4, y = SCR_H - 52;
    gfx_grad(x, y, 150, 40, RGBA(10, 12, 30, 120), RGBA(10, 12, 30, 200));
    gfx_rect(x, y, 2, 40, C_NEON_PINK);
    gfx_frame(x + 6, y + 4, 62, 14, 1, C_WHITE);
    gfx_text(x + 10, y + 7, "[] KATANA", C_WHITE, 1);
    gfx_frame(x + 72, y + 4, 40, 14, 1, RGBA(120, 120, 150, 140));
    gfx_text(x + 78, y + 7, "v ---", RGBA(120, 120, 150, 200), 1);
    if (!p->gun) return;
    int blocked = combat_status_left(p, ST_WEAPON_BLOCKED) > 0;
    gfx_text(x + 10, y + 24, "O PISTOL", blocked ? C_RED : C_YELLOW, 1);
    if (blocked) {
        gfx_text(x + 66, y + 24, "BLOCKED", C_RED, 1);
    } else if (p->reload > 0) {
        float done = 1.0f - (float)p->reload / (float)(p->gun->reload * FX_ONE);
        bar(x + 66, y + 26, 54, 5, done, C_YELLOW);
        gfx_text(x + 124, y + 24, "RLD", C_YELLOW, 1);
    } else {
        for (int k = 0; k < combat_mag(p); k++)
            gfx_rect(x + 66 + (float)k * 6.5f, y + 26, 4.5f, 5, k < p->ammo ? C_YELLOW : col_a(C_YELLOW, 45));
    }
}

/* B21: the boss bar; the art version is hud_art_boss_bar, this plain one is its fallback */
static void draw_boss_bar(const Game *g) {
    BossHud h;
    if (!boss_hud(g, &h) || hud_art_boss_bar(g)) return;
    const float w = 200, x = SCR_W / 2 - w / 2, y = 10;
    gfx_text_c(SCR_W / 2, 1, h.name, C_NEON_PINK, 1);
    gfx_rect(x - 1, y - 1, w + 2, 7, RGBA(0, 0, 0, 200));
    gfx_rect(x, y, w * h.hp, 5, h.roar && (g->frame / 4) % 2 ? C_WHITE : h.phase == 2 ? C_NEON_PINK : C_HP);
    for (int k = 0; k < h.nticks; k++) gfx_rect(x + w * h.tick[k], y - 2, 1, 9, C_WHITE);
}

static void draw_hud(const Game *g, const DrawStats *st) {
    const Actor *p = &g->cb.a[g->player];
    char s[96];
    if (draw_hud_art(g)) { draw_hack_menu(g); goto hud_right; }   /* B19: the HUD art of chrome.pak */
    /* top left panel, after the concept art: HP, RAM, OVERDRIVE */
    gfx_grad(4, 4, 160, 84, RGBA(10, 12, 30, 200), RGBA(10, 12, 30, 120));
    gfx_rect(4, 4, 2, 84, C_NEON_PINK);
    gfx_text(10, 8, "HP", C_HP, 1);
    bar(32, 8, 116, 7, (float)p->hp / (float)p->hp_max, C_HP);
    gfx_text(10, 20, "RAM", C_RAM, 1);
    {   /* one pip per RAM; the pips the chosen hack would spend are outlined; the next one fills up */
        int cost = g_hacks[game_hack_choice(g, g->in.hack_sel)].ram, rmax = p->ram_max > 0 ? p->ram_max : 10;
        float pw = 116.0f / (float)rmax;
        for (int k = 0; k < rmax; k++) {
            float x = 32 + (float)k * pw;
            gfx_rect(x, 20, pw - 2.6f, 7, k < p->ram ? C_RAM : col_a(C_RAM, 50));
            if (k >= p->ram - cost && k < p->ram) gfx_frame(x - 1, 19, pw - 0.6f, 9, 1, C_WHITE);
        }
        if (p->ram < rmax)
            gfx_rect(32 + (float)p->ram * pw, 27, (pw - 2.6f) * (float)p->ram_regen / (120.0f * FX_ONE), 1, C_WHITE);
    }
    gfx_text(10, 32, "OD", C_OD, 1);
    float od = (float)p->od / (100.0f * FX_ONE);
    bar(32, 32, 116, 7, od, p->od_active ? C_WHITE : C_OD);
    gfx_rect(32 + 116 * 0.3f, 31, 1, 9, RGBA(255, 255, 255, 160));
    if (od >= 0.3f && !p->od_active && (g->frame / 20) % 2) gfx_text(112, 43, "L+R", C_OD, 1);
    for (int k = 0; k < combat_dash_max(p); k++) gfx_rect(32 + (float)k * 12, 44, 9, 5, k < p->dash_charges ? C_WHITE : RGBA(255, 255, 255, 50));
    draw_hack_hud(g);
    draw_weapons(g);

    /* B12: melee slots (active bright, blinking while switching; down switches) and the gun on circle */
    const char *m0 = weapon_melee_name(p->melee[p->melee_slot]);
    int blink = p->act == ACT_SWITCH && (g->frame / 3) % 2;
    gfx_text(10, 66, m0, blink ? col_a(C_WHITE, 90) : C_WHITE, 1);
    if (p->melee[1 - p->melee_slot]) {
        snprintf(s, sizeof(s), "/ %s", weapon_melee_name(p->melee[1 - p->melee_slot]));
        gfx_text(16 + (float)gfx_text_w(m0, 1), 66, s, RGBA(150, 150, 180, 200), 1);
    }
    if (p->gun) { snprintf(s, sizeof(s), "O %s", weapon_gun_name(p->gun)); gfx_text(10, 77, s, C_YELLOW, 1); }
    /* B12: the player's statuses under the panel */
    float sx0 = 8;
    for (int k = 0; k < CB_MAX_STATUS; k++) {
        const StatusDef *d = status_def((StatusId)p->st[k].id);
        if (!d) continue;
        if (p->st[k].stacks > 1) snprintf(s, sizeof(s), "%s x%d", d->name, p->st[k].stacks);
        else snprintf(s, sizeof(s), "%s %d", d->name, combat_status_left(p, (StatusId)d->id));
        gfx_text(sx0, 92, s, C_RED, 1);
        sx0 += (float)gfx_text_w(s, 1) + 8;
    }

hud_right:
    draw_boss_bar(g);                  /* B21: the boss's HP with phase ticks, top centre */
    if (g->mode == GAME_MODE_WAVES) {   /* run mode: room label and minimap (draw_run.c); stealth: objectives */
        snprintf(s, sizeof(s), "WAVE %d", g->wave);
        gfx_text(SCR_W - 6 - (float)gfx_text_w(s, 1), 8, s, C_NEON_PINK, 1);
    }
    snprintf(s, sizeof(s), "KILLS %d", g->kills);
    gfx_text(SCR_W - 6 - (float)gfx_text_w(s, 1), 20, s, C_WHITE, 1);
    if (g->tr.phase != TR_OFF) {   /* Z2: the time room's clock, top centre */
        troom_hud(g, s, sizeof(s));
        uint32_t c = g->tr.phase == TR_REC ? C_RED : g->tr.phase == TR_FWD ? C_WHITE : C_NEON_CYAN;
        if (g->tr.phase == TR_REC && (g->frame / 20) % 2) gfx_glow(SCR_W / 2 - (float)gfx_text_w(s, 2) / 2 - 10, 16, 4, C_RED);
        gfx_text_c(SCR_W / 2 + 1, 11, s, RGBA(0, 0, 0, 255), 2);
        gfx_text_c(SCR_W / 2, 10, s, c, 2);
    }

    if (g->banner_frames > 0 && g->banner) {
        int a = g->banner_frames > 10 ? 255 : g->banner_frames * 25;
        uint32_t c = strstr(g->banner, "HACK") && strstr(g->banner, "ENEMY") ? C_VIOLET :
                     strstr(g->banner, "ENEMY") || strstr(g->banner, "BROKEN") ? C_RED : C_NEON_CYAN;
        gfx_text_c(SCR_W / 2 + 1, 37, g->banner, col_a(RGBA(0, 0, 0, 255), a), 2);
        gfx_text_c(SCR_W / 2, 36, g->banner, col_a(c, a), 2);
    }
    if (combat_status_left(p, ST_OPTICS_JAMMED) > 0 && p->alive) {   /* spec 7: optics jammed - lock-on and aim help are off */
        float left = (float)combat_status_left(p, ST_OPTICS_JAMMED) / (float)g_status[ST_OPTICS_JAMMED].duration;
        gfx_rect(SCR_W / 2 - 62, 58, 124, 18, RGBA(30, 6, 50, 200));
        gfx_text_c(SCR_W / 2, 61, "OPTICS JAMMED", (g->frame / 8) % 2 ? C_VIOLET : C_WHITE, 1);
        gfx_rect(SCR_W / 2 - 58, 71, 116 * left, 2, C_VIOLET);
    }
    if (g->frame < 360 && g->state == GS_FIGHT)
        gfx_text_c(SCR_W / 2, SCR_H - 16, "[] LIGHT  /\\ HEAVY  X DASH  O SHOOT  L GUARD  R LOCK  L+R OD  ^ HACK", RGBA(200, 200, 220, 200), 1);

    if (g->red_edge > 0) {
        int a = g->red_edge * 6;
        gfx_rect(0, 0, SCR_W, 4, col_a(C_RED, a)); gfx_rect(0, SCR_H - 4, SCR_W, 4, col_a(C_RED, a));
        gfx_rect(0, 0, 4, SCR_H, col_a(C_RED, a)); gfx_rect(SCR_W - 4, 0, 4, SCR_H, col_a(C_RED, a));
    }
    if (g->state == GS_DEAD && g->mode == GAME_MODE_WAVES) {
        gfx_rect(0, 0, SCR_W, SCR_H, RGBA(40, 0, 10, 140));
        gfx_text_c(SCR_W / 2, 110, "FLATLINED", C_RED, 3);
        snprintf(s, sizeof(s), "REBOOT IN %d", (int)(g->timer / 60) + 1);
        gfx_text_c(SCR_W / 2, 146, s, C_WHITE, 1);
    }
    if (g->paused) {
        gfx_rect(0, 0, SCR_W, SCR_H, RGBA(0, 0, 10, 160));
        gfx_text_c(SCR_W / 2, 70, "PAUSE", C_NEON_CYAN, 3);
        gfx_text_c(SCR_W / 2, 110, "[] LIGHT ATTACK   /\\ HEAVY (HOLD TO CHARGE)", C_WHITE, 1);
        gfx_text_c(SCR_W / 2, 124, "X DASH   O SHOOT   L GUARD / PARRY   DOWN SWITCH", C_WHITE, 1);
        gfx_text_c(SCR_W / 2, 138, "R LOCK-ON   L+R OVERDRIVE", C_WHITE, 1);
        gfx_text_c(SCR_W / 2, 166, "UP HACK THE LOCK TARGET (HOLD: CHOOSE)", C_WHITE, 1);
        gfx_text_c(SCR_W / 2, 152, "[] ON A STAGGERED ENEMY: FINISHER", C_WHITE, 1);
        gfx_text_c(SCR_W / 2, 180, "START: CONTINUE", C_NEON_PINK, 1);
#ifdef RELEASE
        gfx_text_c(SCR_W / 2, 200, GAME_VERSION, RGBA(150, 150, 180, 255), 1);
#else
        snprintf(s, sizeof(s), "TESTER %d   SELECT: NEXT TESTER (%d)", g->stats.tester, g->stats.tester + 1);
        gfx_text_c(SCR_W / 2, 200, s, RGBA(150, 150, 180, 255), 1);
#endif
    }
#ifndef RELEASE   /* the Alpha release shows no timing line */
    snprintf(s, sizeof(s), "B%d  %d FPS  UPD %d.%02d  DRAW %d.%02d  GE %d.%02d MS", st->build % 1000, st->fps % 1000,
             (st->update_us / 1000) % 100, (st->update_us / 10) % 100, (st->draw_us / 1000) % 100, (st->draw_us / 10) % 100,
             (st->ge_wait_us / 1000) % 100, (st->ge_wait_us / 10) % 100);
    gfx_text(4, SCR_H - 9, s, RGBA(120, 120, 150, 200), 1);
#else
    (void)st;
#endif
}

/* enemy attack signals (COMBAT_SPEC 9): a pulsing flash at the blade during the whole startup,
 * white = parryable, red = unparryable; drawn after everything else */
static void draw_signals(const Game *g) {
    gfx_additive(1);
    for (int i = 0; i < g->cb.n; i++) {
        const Actor *a = &g->cb.a[i];
        if (!a->alive || a->is_player || !is_attack(a->act) || combat_phase(a) != 0) continue;
        const ActionDef *d = &a->moves->act[a->act];
        uint32_t c = (d->flags & AF_UNPARRYABLE) ? C_RED : C_WHITE;
        float sx, sy;
        gfx_project(a->x + a->face_x * 9, a->y + a->face_y * 9, 18, &sx, &sy);
        float grow = (float)a->frame / (float)(d->startup > 0 ? d->startup : 1);   /* builds up to the hit */
        float pulse = 0.75f + 0.25f * sinf((float)a->frame * 0.9f);
        gfx_glow(sx, sy, (8 + 8 * grow) * pulse, col_a(c, 230));
        gfx_glow(sx, sy, 4, c);
    }
    /* Razor (spec 9, 11): a glowing blade while it reads light attacks; a cyan glitch before overdrive */
    for (int i = 0; i < g->cb.n; i++) {
        const Actor *a = &g->cb.a[i];
        if (!a->alive || g->ai.b[i].kind != AI_RAZOR) continue;
        float sx, sy;
        if (ai_razor_reading(&g->ai, i)) {
            gfx_project(a->x - a->face_y * 7 + a->face_x * 9, a->y + a->face_x * 7 + a->face_y * 9, 9, &sx, &sy);
            float pulse = 0.7f + 0.3f * sinf((float)g->frame * 0.4f);
            gfx_glow(sx, sy, 12 * pulse, col_a(C_YELLOW, 200));
            gfx_glow(sx, sy, 5, C_WHITE);
        }
        if (ai_od_warning(&g->ai, i)) {
            gfx_project(a->x, a->y, BODY_TALL * 0.6f, &sx, &sy);
            uint32_t r = (uint32_t)g->frame * 2654435761u + (uint32_t)i * 40503u;
            for (int k = 0; k < 5; k++) {   /* glitch slices jumping around the body */
                r = r * 1664525u + 1013904223u;
                float ox = (float)((r >> 8) % 29) - 14, oy = (float)((r >> 16) % 37) - 18;
                gfx_rect(sx + ox - 6, sy + oy, 12 + (float)((r >> 24) % 10), 2, col_a(C_NEON_CYAN, 220));
            }
            gfx_glow(sx, sy, 22, col_a(C_NEON_CYAN, 90));
        }
    }
    /* B21: the boss's roar between phases - a pink pulse; phase 3 keeps a pink overdrive glow */
    {
        int bi = boss_active(g);
        if (bi >= 0) {
            const Actor *a = &g->cb.a[bi];
            float sx, sy;
            gfx_project(a->x, a->y, BODY_TALL, &sx, &sy);
            int rf = boss_roar_frame(g);
            if (rf > 0) {
                float t = (float)(rf % 20) / 20.0f;
                gfx_glow(sx, sy, 20 + 40 * t, col_a(C_NEON_PINK, (int)(200 * (1 - t))));
            } else if (boss_phase(g) == 2) {
                gfx_glow(sx, sy, 26 + 4 * sinf((float)g->frame * 0.3f), col_a(C_NEON_PINK, 70));
            }
        }
    }
    /* violet ring over the player while an enemy uploads a hack to them (spec 7, 9) */
    for (int i = 0; i < g->cb.n; i++) {
        const Actor *a = &g->cb.a[i];
        if (!a->alive || a->is_player || a->hack == HACK_NONE || a->hack_target != g->player) continue;
        const Actor *p = &g->cb.a[g->player];
        float sx, sy, hx, hy;
        gfx_project(p->x, p->y, BODY_TALL + HEAD + 18, &sx, &sy);
        float pulse = 0.8f + 0.2f * sinf((float)g->frame * 0.5f);
        gfx_glow(sx, sy, 14 * pulse, col_a(C_VIOLET, 120));
        progress_ring(sx, sy, 9, hack_progress_pct(a), C_VIOLET);
        gfx_project(a->x, a->y, BODY_TALL + HEAD + 4, &hx, &hy);   /* and who it is */
        gfx_glow(hx, hy, 6, col_a(C_VIOLET, 200));
    }
    /* laser line of an aiming gun (9): thin while it follows, thick and blinking once frozen (V12) */
    for (int i = 0; i < g->cb.n; i++) {
        const Actor *a = &g->cb.a[i];
        if (!a->alive || a->is_player || !combat_aiming(a)) continue;
        int locked = combat_aim_locked(a);
        float len = a->gun->range;
        float x0, y0, x1, y1;
        gfx_project(a->x + a->face_x * 8, a->y + a->face_y * 8, 12, &x0, &y0);
        gfx_project(a->x + a->face_x * len, a->y + a->face_y * len, 12, &x1, &y1);
        int on = !locked || (a->frame / 2) % 2;
        gfx_line(x0, y0, x1, y1, locked ? 2.0f : 1.0f, col_a(C_RED, on ? 230 : 120));
        gfx_glow(x0, y0, locked ? 7 : 4, col_a(C_RED, 220));
    }
    gfx_additive(0);
}

/* ------------------------------------------------------------------ frame */

void draw_frame(const Game *g, const DrawStats *st) {
    if (g->mode == GAME_MODE_CITY) { draw_city(g, st); return; }   /* B23: the open city (draw_city.c) */
    const Actor *p = &g->cb.a[g->player];
    int any_od = 0;
    for (int i = 0; i < g->cb.n; i++) any_od |= g->cb.a[i].alive && g->cb.a[i].od_active;

    gfx_begin(any_od ? RGBA(4, 14, 24, 255) : C_BG);
    float sx = 0, sy = 0;
    if (g->shake_frames > 0) {
        uint32_t r = g->frame * 2654435761u;
        sx = ((float)((r >> 8) & 255) / 127.5f - 1) * g->shake_px / ZOOM;
        sy = ((float)((r >> 16) & 255) / 127.5f - 1) * g->shake_px / ZOOM;
    }
    gfx_camera(g->cam_x + sx, g->cam_y + sy, ZOOM, CAM_YAW_DEG, PITCH_DEG);
    gfx_begin3d();
    int stealth = g->mode == GAME_MODE_STEALTH;
    if (stealth) draw_stealth_world(g);   /* B20: the maze instead of the arena */
    else {
        int ground = draw_sprites_floor() ? s_nGround : 0;   /* B18: textured floor replaces the checker */
        gfx_static(s_arena + ground, s_nArena - ground);
    }
    if (g->mode == GAME_MODE_RUN) { draw_run_world(g); ui_progress_world(g); }   /* B14 rooms, B15 pickups */
    int spr[CB_MAX_ACTORS];   /* B18: 1 = drawn as a pak sprite (drone strips carry their own shadow) */
    for (int i = 0; i < g->cb.n; i++) spr[i] = draw_sprites_actor(g, i) || g->cb.a[i].camera;   /* B20: cameras are props */
    for (int i = 0; i < g->cb.n; i++) if (g->cb.a[i].alive && !(spr[i] && g->cb.a[i].hover) && !g->cb.a[i].camera) draw_shadow(&g->cb.a[i]);
    for (int i = 0; i < g->cb.n; i++) if (g->cb.a[i].alive && !spr[i]) draw_body(g, i);
    for (int i = 0; i < g->cb.n; i++) if (!draw_sprites_ghosts(g, i)) draw_ghosts(g, i);
    draw_time_figures(g);   /* Z2 */
    draw_sprites_flush(g);
    draw_rules_world(g);   /* B16: trail, wave, arm blade, weak spots */
    for (int i = 0; i < g->cb.n; i++) if (g->cb.a[i].alive && g->cb.a[i].is_player) draw_action(g, i);
    draw_projectiles(g);
    for (int i = 0; i < g->cb.n; i++) if (g->cb.a[i].alive && !g->cb.a[i].is_player) draw_action(g, i);   /* signals last */
    if (g->dbg.hitboxes) draw_hitboxes(g);
    gfx_end3d();

    if (g->tr.phase == TR_INV) {   /* Z2 (T15): the inverted world - cold, with lines running upwards */
        gfx_additive(1);
        gfx_rect(0, 0, SCR_W, SCR_H, RGBA(0, 40, 70, 45));
        for (int k = 0; k < 4; k++) {
            int y = (int)((SCR_H * 4 - (g->frame * 3 + (uint32_t)k * 71u)) % SCR_H);
            gfx_rect(0, (float)y, SCR_W, 1, RGBA(60, 200, 255, 35));
        }
        gfx_additive(0);
    }
    if (any_od) {   /* 8.3 / 12: colour shift and noise while any Overdrive runs */
        gfx_additive(1);
        gfx_rect(0, 0, SCR_W, SCR_H, RGBA(0, 60, 90, 40));
        uint32_t r = g->frame * 747796405u;
        for (int k = 0; k < 6; k++) {
            r = r * 1664525u + 1013904223u;
            gfx_rect(0, (float)((r >> 16) % SCR_H), SCR_W, 1, RGBA(60, 200, 255, 40));
        }
        gfx_additive(0);
    }
    if (p->alive && p->od_active) {
        float px, py;
        gfx_project(p->x, p->y, BODY_TALL / 2, &px, &py);
        gfx_additive(1);
        gfx_glow(px, py, 30, col_a(C_NEON_CYAN, 120));
        if (p->od_invuln > 0) {   /* 8.2: the 6 activation frames are a glitch */
            uint32_t r = g->frame * 2246822519u;
            for (int k = 0; k < 7; k++) {
                r = r * 1664525u + 1013904223u;
                float ox = (float)((r >> 8) % 41) - 20, oy = (float)((r >> 16) % 49) - 24;
                gfx_rect(px + ox - 8, py + oy, 16 + (float)((r >> 24) % 14), 2, col_a(k & 1 ? C_NEON_PINK : C_NEON_CYAN, 230));
            }
        }
        gfx_additive(0);
    }
    draw_shots_2d(g);
    draw_time_bullets_2d(g);   /* Z2 */
    draw_world_hud(g);
    if (g->dbg.info) draw_info(g);
    draw_hud(g, st);
    if (g->mode == GAME_MODE_RUN) { draw_run_hud(g); ui_progress_hud(g); }   /* B14 minimap, B15 level/credits, offer, shop */
    if (stealth) draw_stealth_hud(g);   /* B20: objective, alarm, marks, map, screens */
    if (g->dbg.slow > 0 && !g->dbg.open) {
        char t[16];
        snprintf(t, sizeof(t), "SLOW 1/%d", 1 << g->dbg.slow);
        gfx_text(SCR_W - 6 - (float)gfx_text_w(t, 1), 32, t, C_YELLOW, 1);
    }
    if (g->dbg.open) draw_menu(g);
    draw_signals(g);   /* COMBAT_SPEC 9: signals last, nothing may cover them */
}
