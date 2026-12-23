/* Pixel-art sprites (B18): characters as camera-facing billboards anchored at the feet, 1 texel =
 * 1 screen pixel, depth-tested with the world; animation choice in anim.c (pure, tested); the
 * textured floor; Overdrive afterimages and the hit flash as tinted draws of the same sprite.
 * Draws are queued and emitted sorted by page, so each atlas is bound once per frame. */
#include <pspkernel.h>
#include <math.h>
#include <string.h>
#include "gfx.h"
#include "core/log.h"
#include "core/pak.h"
#include "core/pak_file.h"
#include "game/anim.h"
#include "game/draw_sprites.h"

#define Q_MAX         224          /* actors, afterimages, corpses and up to DECOR_MAX room props */
#define CORPSE_FRAMES 120          /* a dead body stays this long (death animation, then held) */
#define FLOOR_TILE    44.0f        /* A10: a 64 x 64 floor texture covers 44 x 44 E */
#define FLOOR_HALF    330.0f       /* the static arena floor reaches this far (draw.c: 240 + 2 * 40) */
#define FLOOR_INSIDE  240.0f
#define FLOOR_N       15           /* 2 * 330 / 44 tiles per side */
#define C_WHITE       RGBA(255, 255, 255, 255)

static Pak s_pak;
static int s_ok;
static int s_page[GFX_PAGES_MAX];

typedef struct {
    int16_t page;
    uint8_t mode, layer;
    float x, y, h, px, py, w, hh;
    int u0, v0, u1, v1;
    uint32_t c;
} QSprite;
static QSprite s_q[Q_MAX];
static int s_nq, s_lastSprites;

/* the last pick per actor, for its afterimages */
static AnimPick s_pick[CB_MAX_ACTORS];
static int s_has[CB_MAX_ACTORS];
/* corpses: game frame of the death per slot, -1 = alive or gone */
static int32_t s_deadAt[CB_MAX_ACTORS];
static int s_wasAlive[CB_MAX_ACTORS];

static TVtx3 __attribute__((aligned(16))) s_floor[FLOOR_N * FLOOR_N * 6];
static int s_floorRunPage[8], s_floorRunStart[8], s_floorRunN[8], s_floorRuns;

/* ------------------------------------------------------------------ pak */

static int frames_in_pak(void *ctx, const char *name, int dir) {
    (void)ctx;
    const PakSprite *s = pak_find(&s_pak, name, dir);
    return s ? s->n_frames : 0;
}

static void build_floor(void) {
    const PakSprite *var[8];
    int nv = 0;
    static const char *const k_floor[] = { "tex_floor_asphalt_a", "tex_floor_asphalt_b", "tex_floor_asphalt_c",
                                           "tex_floor_asphalt_d" };
    for (unsigned k = 0; k < sizeof(k_floor) / sizeof(k_floor[0]); k++) {
        const PakSprite *s = pak_find(&s_pak, k_floor[k], PAK_DIR_NONE);
        const PakFrame *f = pak_frame(&s_pak, s, 0);
        if (f && f->w > 0 && s_page[f->page] >= 0) var[nv++] = s;
    }
    if (nv == 0) return;
    int n = 0;
    for (int v = 0; v < nv; v++) {   /* tiles grouped by variant: one draw per texture */
        int start = n;
        const PakFrame *f = pak_frame(&s_pak, var[v], 0);
        for (int iy = 0; iy < FLOOR_N; iy++)
            for (int ix = 0; ix < FLOOR_N; ix++) {
                uint32_t hsh = (uint32_t)(ix * 73856093) ^ (uint32_t)(iy * 19349663);
                hsh = (hsh ^ (hsh >> 13)) * 0x5bd1e995u;
                /* B19: calm a and cracked b carry the floor; oil (c) and puddle (d) are rare accents,
                 * so their marks do not repeat as a grid */
                uint32_t roll = (hsh >> 24) % 32;
                int pickv = roll < 18 ? 0 : roll < 29 ? 1 : roll < 31 ? 2 : 3;
                if (pickv >= nv) pickv = 0;
                if (pickv != v) continue;
                float x0 = -FLOOR_HALF + (float)ix * FLOOR_TILE, y0 = -FLOOR_HALF + (float)iy * FLOOR_TILE;
                float x1 = x0 + FLOOR_TILE, y1 = y0 + FLOOR_TILE;
                int inside = x0 >= -FLOOR_INSIDE && x1 <= FLOOR_INSIDE && y0 >= -FLOOR_INSIDE && y1 <= FLOOR_INSIDE;
                uint32_t c = inside ? C_WHITE : RGBA(150, 150, 160, 255);
                uint16_t u0 = (uint16_t)(f->u * 32768 / s_pak.pages[f->page].w), u1 = (uint16_t)((f->u + f->w) * 32768 / s_pak.pages[f->page].w);
                uint16_t v0 = (uint16_t)(f->v * 32768 / s_pak.pages[f->page].h), v1 = (uint16_t)((f->v + f->h) * 32768 / s_pak.pages[f->page].h);
                TVtx3 *t = &s_floor[n];
                gfx_tvtx(&t[0], x0, y0, 0, u0, v0, c); gfx_tvtx(&t[1], x1, y0, 0, u1, v0, c); gfx_tvtx(&t[2], x1, y1, 0, u1, v1, c);
                gfx_tvtx(&t[3], x0, y0, 0, u0, v0, c); gfx_tvtx(&t[4], x1, y1, 0, u1, v1, c); gfx_tvtx(&t[5], x0, y1, 0, u0, v1, c);
                n += 6;
            }
        if (n > start) {
            s_floorRunPage[s_floorRuns] = s_page[f->page];
            s_floorRunStart[s_floorRuns] = start;
            s_floorRunN[s_floorRuns] = n - start;
            s_floorRuns++;
        }
    }
    sceKernelDcacheWritebackRange(s_floor, sizeof(s_floor));
}

void draw_sprites_init(void) {
    for (int i = 0; i < CB_MAX_ACTORS; i++) { s_deadAt[i] = -1; s_wasAlive[i] = 0; }
    uint32_t bytes = 0;
    int r = pak_file_load(&s_pak, &bytes);
    if (r != PAK_OK) {
        LOG_I("chrome.pak: %s (%d, %u bytes): graybox only", pak_error(r), r, (unsigned)bytes);
        return;
    }
    int added = 0;
    for (int i = 0; i < s_pak.npages && i < GFX_PAGES_MAX; i++) {
        const PakPage *p = &s_pak.pages[i];
        s_page[i] = gfx_page_add(p->fmt, p->w, p->h, pak_pixels(&s_pak, i), p->pixel_bytes, pak_clut(&s_pak, i),
                                 p->clut_entries, p->kind == PAK_PAGE_TEXTURE);
        added += s_page[i] >= 0;
    }
    for (int i = s_pak.npages; i < GFX_PAGES_MAX; i++) s_page[i] = -1;
    s_ok = 1;
    build_floor();
    {   /* B19: the pak font for every gfx_text; the glyph grid's origin is the frame minus its trim */
        const PakSprite *fs = pak_find(&s_pak, "font_main", PAK_DIR_NONE);
        const PakFrame *ff = pak_frame(&s_pak, fs, 0);
        if (ff && ff->w > 0 && s_page[ff->page] >= 0) gfx_set_font(s_page[ff->page], (int)ff->u - ff->ox, (int)ff->v - ff->oy);
    }
    GfxTexStats ts;
    gfx_tex_stats(&ts);
    LOG_I("chrome.pak: %u KB, %d sprites, %d frames, %d pages (%d used)", (unsigned)(bytes / 1024), s_pak.nsprites,
          (int)s_pak.nframes, s_pak.npages, added);
    LOG_I("  VRAM: %u KB framebuffers+depth+font, %d pages %u KB in VRAM, %u KB free; %u KB of pages read from RAM",
          (unsigned)(ts.vram_fixed / 1024), ts.vram_pages, (unsigned)(ts.vram_pages_bytes / 1024),
          (unsigned)(ts.vram_free / 1024), (unsigned)(ts.ram_bytes / 1024));
}

int draw_sprites_floor(void) {
    if (!s_ok || s_floorRuns == 0) return 0;
    for (int k = 0; k < s_floorRuns; k++) gfx_static_tex(s_floorRunPage[k], s_floor + s_floorRunStart[k], s_floorRunN[k]);
    return 1;
}

/* ------------------------------------------------------------------ queue */

/* frame k of sprite s with the cell's top-left at (cx, cy) pixels from the world point */
static int queue_cell(const PakSprite *s, int k, int mirror, float x, float y, float h, float cx, float cy,
                      uint32_t c, int mode, int layer) {
    const PakFrame *f = pak_frame(&s_pak, s, k);
    if (!f || f->w == 0 || s_nq >= Q_MAX) return 0;
    int page = s_page[f->page];
    if (page < 0) return 0;
    QSprite *q = &s_q[s_nq++];
    q->page = (int16_t)page; q->mode = (uint8_t)mode; q->layer = (uint8_t)layer;
    q->x = x; q->y = y; q->h = h;
    q->px = cx + (float)(mirror ? s->cell_w - f->ox - f->w : f->ox);
    q->py = cy + (float)f->oy;
    q->w = f->w; q->hh = f->h;
    q->u0 = mirror ? f->u + f->w : f->u; q->u1 = mirror ? f->u : f->u + f->w;
    q->v0 = f->v; q->v1 = f->v + f->h;
    q->c = c;
    return 1;
}

/* the cell placed by its anchor (feet) on the world point */
static int queue_anchored(const PakSprite *s, int k, int mirror, float x, float y, float h, uint32_t c, int mode, int layer) {
    float cx = mirror ? -(float)(s->cell_w - s->ax) : -(float)s->ax;
    return queue_cell(s, k, mirror, x, y, h, cx, -(float)(s->ay + 1), c, mode, layer);
}

/* a room prop or NPC (B19, A26). Props are drawn from above-SE like the camera sees them: the
 * bottom of the cell is the footprint's near corner, so the cell is lowered by a quarter of its
 * width to put the footprint's centre on the world point. Wall signs (h > 0) hang at their point. */
int draw_sprites_prop(const char *name, int npc, int anim, float x, float y, float h, uint32_t tick) {
    if (!s_ok) return 0;
    const PakSprite *s = pak_find(&s_pak, name, npc ? PAK_DIR_S : PAK_DIR_NONE);
    if (!s || s->n_frames == 0) return 0;
    int k = npc ? (int)((tick / 10u) % (uint32_t)s->n_frames) : anim ? (int)((tick / 16u) % (uint32_t)s->n_frames) : 0;
    float lift = npc || h > 0 ? 0 : (float)s->cell_w / 4;
    return queue_cell(s, k, 0, x, y, h, -(float)s->ax, -(float)(s->ay + 1) + lift, C_WHITE, GFX_SPR_OPAQUE, 1);
}

static int queue_pick(const AnimPick *p, float x, float y, float h, uint32_t c, int mode) {
    const PakSprite *s = pak_find(&s_pak, p->name, p->dir);
    return s && queue_anchored(s, p->frame, p->mirror, x, y, h, c, mode, 1);
}

static AnimSet set_of(const Game *g, int i) {
    const Actor *a = &g->cb.a[i];
    if (a->is_player) return ANIM_SET_PLAYER;
    switch (g->ai.b[i].kind) {
    case AI_GUNSLINGER: return ANIM_SET_GUNSLINGER;
    case AI_DRONE: return ANIM_SET_DRONE;
    case AI_RAZOR: return ANIM_SET_RAZOR;
    case AI_SWARM: return ANIM_SET_DRONE;   /* B20: the drone's animation, drawn small (draw_swarm) */
    default: return a->hover ? ANIM_SET_DRONE : ANIM_SET_PUNK;
    }
}

static void screen_facing(const Actor *a, float *sx, float *sy) {
    float x0, y0, x1, y1;
    gfx_project(a->x, a->y, 0, &x0, &y0);
    gfx_project(a->x + a->face_x * 10, a->y + a->face_y * 10, 0, &x1, &y1);
    *sx = x1 - x0; *sy = y1 - y0;
}

static int pick_for(const Game *g, int i, int dead_t, AnimPick *out) {
    const Actor *a = &g->cb.a[i];
    AnimCtx c;
    c.set = set_of(g, i);
    c.moving = a->mx * a->mx + a->my * a->my > 0.04f;
    c.parry_t = g->parry_t[i];
    c.dead_t = dead_t;
    c.od_warn = !a->is_player && ai_od_warning(&g->ai, i);
    c.tick = g->frame;
    float sx, sy;
    screen_facing(a, &sx, &sy);
    return anim_pick(a, &c, sx, sy, frames_in_pak, 0, out);
}

/* the gun in the hand while shooting (A8): weapon_<gun>_<dir>, its grip on the frame's hand point */
static void queue_gun(const Game *g, int i, const AnimPick *p) {
    const Actor *a = &g->cb.a[i];
    if (a->act != ACT_SHOOT || !a->gun || p->key != AK_SHOOT) return;
    const PakSprite *body = pak_find(&s_pak, p->name, p->dir);
    const PakFrame *bf = pak_frame(&s_pak, body, p->frame);
    if (!bf || bf->hand == PAK_NO_HAND) return;
    const PakSprite *w = pak_find(&s_pak, a->gun == &g_shotgun ? "weapon_shotgun" : "weapon_pistol", p->dir);
    if (!w) return;
    int hx = bf->hand & 255, hy = bf->hand >> 8;
    float hpx = p->mirror ? (float)(body->ax - 1 - hx) : (float)(hx - body->ax);
    float hpy = (float)(hy - (body->ay + 1));
    float cx = p->mirror ? hpx - (float)(w->cell_w - 1 - w->ax) : hpx - (float)w->ax;
    int after = a->frame - (a->gun->aim + a->gun->startup);   /* 1 = the frame the shot left */
    int k = after >= 1 && after <= 4 && w->n_frames > 1 ? 1 : 0;
    /* facing away the gun is behind the body: drawn first at the same depth, the body wins */
    queue_cell(w, k, p->mirror, a->x, a->y, 0, cx, hpy - (float)w->ay, RGBA(255, 255, 255, 255), GFX_SPR_OPAQUE,
               p->dir == PAK_DIR_N || p->dir == PAK_DIR_NE ? 0 : 2);
}

/* B20 swarm (V65-V67): up to 5 small drones circle the one actor's centre; fewer as its HP falls.
 * The art is "drone_mini_*" (or "enemy_drone_mini_*") with the drone's animation names; without it
 * the drone sprite is drawn at half size. */
#define SWARM_ORBIT  16.0f            /* E from the centre: inside the shared hurtbox (CB_SWARM_HURT) */
#define SWARM_HEIGHT 6.0f
static const PakSprite *swarm_mini(const AnimPick *p) {
    static const char *const k_pre[2] = { "drone_mini_", "enemy_drone_mini_" };
    if (strncmp(p->name, "drone_", 6) != 0) return 0;
    for (int k = 0; k < 2; k++) {
        char name[PAK_NAME_MAX + 1];
        size_t a = strlen(k_pre[k]), b = strlen(p->name + 6);
        if (a + b > PAK_NAME_MAX) continue;
        memcpy(name, k_pre[k], a);
        memcpy(name + a, p->name + 6, b + 1);
        const PakSprite *s = pak_find(&s_pak, name, p->dir);
        if (s && s->n_frames > 0) return s;
    }
    return 0;
}

static int draw_swarm(const Game *g, int i, const AnimPick *p, uint32_t c) {
    const Actor *a = &g->cb.a[i];
    int n = combat_swarm_drones(a);
    const PakSprite *mini = swarm_mini(p);
    const PakSprite *full = pak_find(&s_pak, p->name, p->dir);
    if (!mini && !full) return 0;
    for (int k = 0; k < n; k++) {
        float ang = (float)g->frame * 0.05f + 6.2831853f * (float)k / (float)n + (float)i;
        float x = a->x + cosf(ang) * SWARM_ORBIT, y = a->y + sinf(ang) * SWARM_ORBIT;
        float h = SWARM_HEIGHT + sinf((float)g->frame * 0.15f + (float)k * 1.7f) * 2.0f;
        int first = s_nq;
        const PakSprite *s = mini ? mini : full;
        int frame = (p->frame + k) % s->n_frames;
        if (!queue_anchored(s, frame, p->mirror, x, y, h, c, GFX_SPR_OPAQUE, 1)) continue;
        if (g->flash[i] > 0) queue_anchored(s, frame, p->mirror, x, y, h, C_WHITE, GFX_SPR_FLASH, 1);
        if (!mini)   /* half size about the anchor */
            for (int q = first; q < s_nq; q++) { s_q[q].px *= 0.5f; s_q[q].py *= 0.5f; s_q[q].w *= 0.5f; s_q[q].hh *= 0.5f; }
    }
    return 1;
}

int draw_sprites_actor(const Game *g, int i) {
    s_has[i] = 0;
    const Actor *a = &g->cb.a[i];
    if (!s_ok || !a->alive || a->camera) return 0;   /* B20: a wall camera is a prop (draw_stealth.c) */
    AnimPick p;
    if (!pick_for(g, i, -1, &p)) return 0;
    uint32_t c = C_WHITE;
    if (a->act == ACT_STAGGER) c = RGBA(170, 170, 185, 255);
    if (a->is_player && g->red_edge > 0 && (g->red_edge / 3) % 2) c = RGBA(255, 140, 140, 255);
    float wob = a->act == ACT_STAGGER ? sinf((float)g->frame * 0.5f) * 2.0f : 0;
    if (!a->is_player && g->ai.b[i].kind == AI_SWARM) {
        if (!draw_swarm(g, i, &p, c)) return 0;
        s_pick[i] = p;
        s_has[i] = 1;
        return 1;
    }
    if (!queue_pick(&p, a->x + wob, a->y, 0, c, GFX_SPR_OPAQUE)) return 0;
    if (g->flash[i] > 0) queue_pick(&p, a->x + wob, a->y, 0, C_WHITE, GFX_SPR_FLASH);   /* hit flash (A4) */
    if (a->is_player) queue_gun(g, i, &p);
    s_pick[i] = p;
    s_has[i] = 1;
    return 1;
}

int draw_sprites_ghosts(const Game *g, int i) {
    if (!s_ok || !s_has[i]) return 0;
    for (int k = TRAIL_LEN - 1; k >= 0; k--) {   /* 8.3: the same frame, cyan and fading */
        const Ghost *t = &g->trail[i][k];
        if (t->age <= 0 || t->age > 12) continue;
        queue_pick(&s_pick[i], t->x, t->y, 0, RGBA(40, 230, 255, 110 - t->age * 8), GFX_SPR_BLEND);
    }
    return 1;
}

/* slash arcs (A11): white art tinted by code while the attack is active */
static void queue_slashes(const Game *g) {
    for (int i = 0; i < g->cb.n; i++) {
        const Actor *a = &g->cb.a[i];
        if (!a->alive || !s_has[i]) continue;
        int heavy = a->act == ACT_HEAVY || a->act == ACT_HEAVY_COMBO;
        if (!((a->act >= ACT_LIGHT1 && a->act <= ACT_DASH_ATTACK) || a->act == ACT_ARM_BLADE)) continue;
        const ActionDef *d = a->act == ACT_ARM_BLADE ? &g_arm_blade : &a->moves->act[a->act];
        int t = a->frame - d->startup;
        if (t < 1 || t > d->active) continue;
        const PakSprite *s = pak_find(&s_pak, heavy ? "fx_slash_heavy" : "fx_slash_light", PAK_DIR_NONE);
        if (!s) continue;
        float sx, sy;
        screen_facing(a, &sx, &sy);
        int k = (t - 1) * s->n_frames / (d->active > 0 ? d->active : 1);
        uint32_t c = a->is_player ? RGBA(40, 230, 255, 200) : RGBA(255, 170, 80, 200);
        queue_anchored(s, k, sx < 0, a->x + a->face_x * 12, a->y + a->face_y * 12, 14, c, GFX_SPR_ADD, 1);
    }
}

/* dead actors keep their slot until it is reused: play the death animation there */
static void queue_corpses(const Game *g) {
    for (int i = 0; i < CB_MAX_ACTORS; i++) {
        int alive = i < g->cb.n && g->cb.a[i].alive;
        if (alive) s_deadAt[i] = -1;
        else if (s_wasAlive[i] && i < g->cb.n) s_deadAt[i] = (int32_t)g->frame;
        s_wasAlive[i] = alive;
        if (alive || s_deadAt[i] < 0 || i >= g->cb.n || g->cb.a[i].camera) continue;
        int dt = (int)(g->frame - (uint32_t)s_deadAt[i]);
        if (dt > CORPSE_FRAMES) { s_deadAt[i] = -1; continue; }
        AnimPick p;
        if (pick_for(g, i, dt, &p)) queue_pick(&p, g->cb.a[i].x, g->cb.a[i].y, 0, C_WHITE, GFX_SPR_OPAQUE);
    }
}

void draw_sprites_flush(const Game *g) {
    if (!s_ok) { s_nq = 0; return; }
    queue_corpses(g);
    queue_slashes(g);
    /* opaque first, then translucent; inside a mode by layer (gun behind/over body), then page */
    for (int i = 1; i < s_nq; i++) {
        QSprite q = s_q[i];
        int j = i - 1;
        while (j >= 0 && (s_q[j].mode > q.mode || (s_q[j].mode == q.mode && (s_q[j].layer > q.layer ||
               (s_q[j].layer == q.layer && s_q[j].page > q.page))))) {
            s_q[j + 1] = s_q[j];
            j--;
        }
        s_q[j + 1] = q;
    }
    for (int i = 0; i < s_nq; i++) {
        const QSprite *q = &s_q[i];
        gfx_billboard(q->page, q->x, q->y, q->h, q->px, q->py, q->w, q->hh, q->u0, q->v0, q->u1, q->v1, q->c, q->mode);
    }
    s_lastSprites = s_nq;
    s_nq = 0;
}

/* ------------------------------------------------------------------ 2D (HUD, B19) */

int draw_ui_has(const char *name) {
    const PakSprite *s = s_ok ? pak_find(&s_pak, name, PAK_DIR_NONE) : 0;
    const PakFrame *f = pak_frame(&s_pak, s, 0);
    return f && f->w > 0 && s_page[f->page] >= 0;
}

/* the part cx, cy, cw, ch of the cell (cell pixels) at screen x, y; the frame's trim is cut away */
int draw_ui_crop(const char *name, int k, int cx, int cy, int cw, int ch, float x, float y, uint32_t c) {
    if (!s_ok || !name) return 0;
    const PakSprite *s = pak_find(&s_pak, name, PAK_DIR_NONE);
    const PakFrame *f = pak_frame(&s_pak, s, k);
    if (!f || f->w == 0 || s_page[f->page] < 0) return 0;
    int x0 = cx > f->ox ? cx : f->ox, y0 = cy > f->oy ? cy : f->oy;
    int x1 = cx + cw < f->ox + f->w ? cx + cw : f->ox + f->w, y1 = cy + ch < f->oy + f->h ? cy + ch : f->oy + f->h;
    if (x1 <= x0 || y1 <= y0) return 1;   /* nothing of the art in that part: drawn, empty */
    gfx_sprite2d(s_page[f->page], x + (float)(x0 - cx), y + (float)(y0 - cy), (float)(x1 - x0), (float)(y1 - y0),
                 f->u + (x0 - f->ox), f->v + (y0 - f->oy), f->u + (x1 - f->ox), f->v + (y1 - f->oy), c);
    return 1;
}

int draw_ui(const char *name, int k, float x, float y, uint32_t c) {
    if (!s_ok || !name) return 0;
    const PakSprite *s = pak_find(&s_pak, name, PAK_DIR_NONE);
    if (!s) return 0;
    return draw_ui_crop(name, k, 0, 0, s->cell_w, s->cell_h, x, y, c);
}

int draw_ui_size(const char *name, int *w, int *h) {
    const PakSprite *s = s_ok && name ? pak_find(&s_pak, name, PAK_DIR_NONE) : 0;
    if (!s || !draw_ui_has(name)) return 0;
    *w = s->cell_w;
    *h = s->cell_h;
    return 1;
}

int draw_sprites_tex(const char *name, int *page, uint16_t uv[4]) {
    const PakSprite *s = s_ok ? pak_find(&s_pak, name, PAK_DIR_NONE) : 0;
    const PakFrame *f = pak_frame(&s_pak, s, 0);
    if (!f || f->w == 0 || s_page[f->page] < 0) return 0;
    const PakPage *pg = &s_pak.pages[f->page];
    *page = s_page[f->page];
    uv[0] = (uint16_t)(f->u * 32768 / pg->w);
    uv[1] = (uint16_t)(f->v * 32768 / pg->h);
    uv[2] = (uint16_t)((f->u + f->w) * 32768 / pg->w);
    uv[3] = (uint16_t)((f->v + f->h) * 32768 / pg->h);
    return 1;
}

void draw_sprites_stats(int *sprites, int *pages_bound) {
    *sprites = s_lastSprites;
    *pages_bound = gfx_binds_last();
}

/* B20: the VRAM/RAM page of a texture sprite (draw_run.c textured walls); -1 if missing */
int draw_sprites_tex_page(const char *name, int *w, int *h) {
    const PakSprite *s = s_ok ? pak_find(&s_pak, name, PAK_DIR_NONE) : 0;
    const PakFrame *f = pak_frame(&s_pak, s, 0);
    if (!f || f->w == 0 || !(s->flags & PAK_SF_TEXTURE) || s_page[f->page] < 0) return -1;
    *w = s_pak.pages[f->page].w; *h = s_pak.pages[f->page].h; return s_page[f->page];
}
