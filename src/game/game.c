#include <math.h>
#include <string.h>
#include "game/game.h"

#define PLAYER_HP      100
#define PLAYER_POISE   60
#define PLAYER_STAGGER 30          /* COMBAT_SPEC 5.2 */
#define PUNK_HP        40          /* COMBAT_SPEC 11 */
#define PUNK_POISE     30
#define CAM_FOLLOW     0.12f
#define BANNER_FRAMES  45

static void shake(Game *g, float px, int frames) {
    if (g->shake_frames > 0 && px < g->shake_px) return;   /* a stronger shake keeps running */
    g->shake_px = px;
    g->shake_frames = frames;
}

static void banner(Game *g, const char *text) {
    g->banner = text;
    g->banner_frames = BANNER_FRAMES;
}

/* puts a punk into a dead slot, or a new one; the pool never grows past the largest wave */
static int spawn_punk(Game *g, float x, float y, uint32_t seed) {
    Combat *c = &g->cb;
    int slot = -1;
    for (int i = 0; i < c->n; i++)
        if (i != g->player && !c->a[i].alive) { slot = i; break; }
    int keep = c->n;
    if (slot >= 0) c->n = slot;                    /* combat_add writes at index n */
    int id = combat_add(c, &g_punk_knife, 1, PUNK_HP, PUNK_POISE, x, y);
    if (slot >= 0) c->n = keep;
    if (id < 0) return -1;
    float dx = c->a[g->player].x - x, dy = c->a[g->player].y - y, l = sqrtf(dx * dx + dy * dy);
    if (l > 0.001f) { c->a[id].face_x = dx / l; c->a[id].face_y = dy / l; }
    ai_add(&g->ai, id, AI_STREET_PUNK, seed);
    memset(g->trail[id], 0, sizeof(g->trail[id]));
    g->flash[id] = 0;
    return id;
}

static float clampf(float v, float lim) { return v < -lim ? -lim : v > lim ? lim : v; }

static void start_wave(Game *g, int wave) {
    g->wave = wave;
    g->state = GS_FIGHT;
    int n = WAVE_FIRST + wave - 1;
    if (n > WAVE_MAX) n = WAVE_MAX;
    const Actor *p = &g->cb.a[g->player];
    for (int k = 0; k < n; k++) {
        float a = 6.2831853f * (float)k / (float)n + 0.4f * (float)wave;
        float x = clampf(p->x + SPAWN_RING * cosf(a), ARENA_HALF - 10);
        float y = clampf(p->y + SPAWN_RING * sinf(a), ARENA_HALF - 10);
        spawn_punk(g, x, y, (uint32_t)wave * 31u + (uint32_t)k);
    }
}

static void new_run(Game *g) {
    combat_init(&g->cb);
    g->player = combat_add(&g->cb, &g_katana, 0, PLAYER_HP, PLAYER_POISE, 0, 0);
    Actor *p = &g->cb.a[g->player];
    p->is_player = 1;
    p->stagger_frames = PLAYER_STAGGER;
    ai_init(&g->ai, g->player);
    g->kills = 0;
    memset(g->trail, 0, sizeof(g->trail));
    memset(g->flash, 0, sizeof(g->flash));
    start_wave(g, 1);
}

void game_init(Game *g) {
    memset(g, 0, sizeof(*g));
    input_init(&g->in);
    new_run(g);
}

int game_enemies_alive(const Game *g) {
    int n = 0;
    for (int i = 0; i < g->cb.n; i++) n += i != g->player && g->cb.a[i].alive;
    return n;
}

void game_feedback(Game *g, const CombatEvent *e) {
    switch (e->type) {
    case EV_HIT:
        if (e->dst >= 0 && e->dst < CB_MAX_ACTORS) g->flash[e->dst] = e->amount >= 20 ? 3 : 2;
        if (e->dst == g->player) { g->red_edge = 30; shake(g, 3, 8); }
        else if (e->amount >= 20) shake(g, 3, 8);
        break;
    case EV_PARRY:          shake(g, 2, 6);   banner(g, "PARRY"); break;
    case EV_PERFECT_PARRY:  shake(g, 4, 10);  banner(g, "PERFECT PARRY"); break;
    case EV_PERFECT_DODGE:  banner(g, "PERFECT DODGE"); break;
    case EV_FINISHER:       shake(g, 5, 15);  banner(g, "FINISHER"); break;
    case EV_GUARD_BREAK:    banner(g, e->dst == g->player ? "GUARD BROKEN" : "GUARD BREAK"); break;
    case EV_OVERDRIVE_ON:   banner(g, e->src == g->player ? "OVERDRIVE" : "ENEMY OVERDRIVE"); break;
    case EV_DEATH:          if (e->dst != g->player) g->kills++; break;
    default: break;
    }
}

static void tick_feedback(Game *g) {
    if (g->shake_frames > 0 && --g->shake_frames == 0) g->shake_px = 0;
    if (g->red_edge > 0) g->red_edge--;
    if (g->banner_frames > 0) g->banner_frames--;
    for (int i = 0; i < CB_MAX_ACTORS; i++) if (g->flash[i] > 0) g->flash[i]--;

    /* afterimages while dashing or in Overdrive, one every 2 frames */
    for (int i = 0; i < g->cb.n; i++) {
        Ghost *t = g->trail[i];
        for (int k = 0; k < TRAIL_LEN; k++) if (t[k].age > 0) t[k].age++;
        const Actor *a = &g->cb.a[i];
        if (!a->alive || (g->frame & 1)) continue;
        if (a->act == ACT_DASH || a->od_active) {
            memmove(&t[1], &t[0], sizeof(Ghost) * (TRAIL_LEN - 1));
            t[0] = (Ghost){ a->x, a->y, 1 };
        }
    }
}

void game_update(Game *g, unsigned held, unsigned pressed, int lx, int ly) {
    if (pressed & PAD_START) {
        g->paused = !g->paused;
        if (g->paused) return;
    }
    if (g->paused) return;
    g->frame++;

    Intent in[CB_MAX_ACTORS];
    memset(in, 0, sizeof(in));
    PadOut pad = input_map(&g->in, held, pressed, lx, ly, CAM_YAW_DEG);
    Actor *p = &g->cb.a[g->player];
    if (p->alive) {
        in[g->player] = pad.intent;
        if (pad.lock) combat_lock(&g->cb, g->player);
    }
    ai_step(&g->ai, &g->cb, in);
    combat_step(&g->cb, in);
    for (int k = 0; k < g->cb.nev; k++) game_feedback(g, &g->cb.ev[k]);

    for (int i = 0; i < g->cb.n; i++) {
        Actor *a = &g->cb.a[i];
        a->x = clampf(a->x, ARENA_HALF);
        a->y = clampf(a->y, ARENA_HALF);
    }
    tick_feedback(g);
    g->cam_x += (p->x - g->cam_x) * CAM_FOLLOW;
    g->cam_y += (p->y - g->cam_y) * CAM_FOLLOW;

    switch (g->state) {
    case GS_FIGHT:
        if (!p->alive) { g->state = GS_DEAD; g->timer = RESTART_FRAMES; }
        else if (game_enemies_alive(g) == 0) { g->state = GS_WAVE_CLEAR; g->timer = WAVE_PAUSE; banner(g, "WAVE CLEAR"); }
        break;
    case GS_WAVE_CLEAR:
        if (!p->alive) { g->state = GS_DEAD; g->timer = RESTART_FRAMES; }
        else if (--g->timer <= 0) start_wave(g, g->wave + 1);
        break;
    case GS_DEAD:
        if (--g->timer <= 0) new_run(g);
        break;
    }
}
