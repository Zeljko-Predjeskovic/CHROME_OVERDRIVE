/* TIME_SPEC Z2: see room.h */
#include <stdio.h>
#include <string.h>
#include "time/room.h"
#include "game/anim.h"
#include "audio/synth.h"
#include "game/bot.h"

#define REC_BYTES (TR_FRAMES * 8)          /* per figure; ~2.5 bytes a frame are used */
#define KEYS (TR_FRAMES / TIME_KEY_EVERY + 1)
#define EVENTS_MAX 4096
#define BULLETS_MAX 16384
#define CORPSE 60                           /* a recorded body is drawn this long after its death */
#define BANNER 90

typedef struct { uint16_t t; uint8_t type, src, dst, pad; int16_t amount; } TrEvent;

static TimeRec s_rec[CB_MAX_ACTORS];
static uint8_t s_buf[CB_MAX_ACTORS][REC_BYTES];
static uint32_t s_key[CB_MAX_ACTORS][KEYS];
static TrEvent s_ev[EVENTS_MAX];
static int s_nev;
static int16_t s_bul[BULLETS_MAX][2];      /* quarter E */
static int s_bstart[TR_FRAMES + 1];         /* bullets of t: s_bstart[t] .. s_bstart[t + 1] */
static int s_nbul;

/* K1 future room: the room at t = 0, the future self's pad, the player's own inverted preview */
static Game s_start, s_sim;
static struct { uint16_t held; uint8_t lx, ly; } s_fin[TR_FRAMES];
static TimeRec s_live;
static uint8_t s_live_buf[REC_BYTES];
static uint32_t s_live_key[KEYS];

static int first_event(int t) {   /* first index with s_ev[i].t >= t */
    int lo = 0, hi = s_nev;
    while (lo < hi) {
        int m = (lo + hi) / 2;
        if (s_ev[m].t < t) lo = m + 1; else hi = m;
    }
    return lo;
}

static void say(Game *g, const char *text, int sound) {
    g->banner = text;
    g->banner_frames = BANNER;
    if (sound && g->nsfx < GAME_SFX_MAX) g->sfx[g->nsfx++] = sound;
}


/* events that change HP: hits, chip damage through a block, DoT, finishers, heals */
static int damaging(int type) {
    return type == EV_HIT || type == EV_BLOCK || type == EV_STATUS_DMG || type == EV_FINISHER || type == EV_HEAL;
}

/* one frame of the fight into the recording; 0 = a buffer is full */
static int record(Game *g, int t) {
    for (int i = 0; i < CB_MAX_ACTORS; i++) {
        TimeFrame f;
        memset(&f, 0, sizeof(f));
        if (i < g->cb.n) {
            const Actor *a = &g->cb.a[i];
            time_frame_of(a, a->mx * a->mx + a->my * a->my > 0.04f, g->parry_t[i], &f);
            f.set = (uint8_t)anim_set_of(g, i);
        }
        if (!time_rec_push(&s_rec[i], &f)) return 0;
    }
    for (int k = 0; k < g->cb.nev && s_nev < EVENTS_MAX; k++) {
        const CombatEvent *e = &g->cb.ev[k];
        s_ev[s_nev++] = (TrEvent){ (uint16_t)t, (uint8_t)e->type, (uint8_t)e->src, (uint8_t)e->dst, 0, (int16_t)e->amount };
    }
    for (int i = 0; i < CB_MAX_PROJ; i++) {
        const Projectile *p = &g->cb.p[i];
        if (!p->alive || s_nbul >= BULLETS_MAX) continue;
        s_bul[s_nbul][0] = (int16_t)(p->x * TIME_POS_SCALE + (p->x < 0 ? -0.5f : 0.5f));
        s_bul[s_nbul][1] = (int16_t)(p->y * TIME_POS_SCALE + (p->y < 0 ? -0.5f : 0.5f));
        s_nbul++;
    }
    s_bstart[t + 1] = s_nbul;
    return 1;
}

/* the clock turns: the fight is only the recording now, the player plays on from where they stand */
static void clear_fight(Game *g) {   /* only the player is left; the rest is the recording */
    for (int i = 0; i < g->cb.n; i++) if (i != g->player) g->cb.a[i].alive = 0;
    if (g->player == 0) g->cb.n = 1;
    for (int i = 0; i < CB_MAX_PROJ; i++) g->cb.p[i].alive = 0;
    g->cb.a[g->player].lock = -1;
}

static void invert(Game *g) {
    TimeRoom *tr = &g->tr;
    tr->len = tr->t;
    tr->t = tr->len - 1;
    tr->phase = TR_INV;
    clear_fight(g);
    say(g, "INVERTED", SFX_OD_ON);
}

static void push_live(const Game *g) {
    const Actor *a = &g->cb.a[g->player];
    TimeFrame f;
    time_frame_of(a, a->mx * a->mx + a->my * a->my > 0.04f, g->parry_t[g->player], &f);
    f.set = ANIM_SET_PLAYER;
    time_rec_push(&s_live, &f);
}

static void reset_recording(void) {
    for (int i = 0; i < CB_MAX_ACTORS; i++) time_rec_init(&s_rec[i], s_buf[i], REC_BYTES, s_key[i], KEYS);
    s_nev = s_nbul = 0;
    s_bstart[0] = 0;
}

void troom_start(Game *g) {
    g->mode = GAME_MODE_WAVES;
    game_new_run(g);
    memset(&g->tr, 0, sizeof(g->tr));
    g->tr.phase = TR_REC;
    reset_recording();
    say(g, "RECORDING", SFX_MENU_OK);
}

void troom_start_future(Game *g) {
    g->mode = GAME_MODE_WAVES;
    game_new_run(g);
    memset(&g->tr, 0, sizeof(g->tr));
    s_start = *g;
    reset_recording();
    /* the future: the bot plays the room once, unseen, from the same start */
    int initial[CB_MAX_ACTORS];
    for (int i = 0; i < CB_MAX_ACTORS; i++) initial[i] = i < s_start.cb.n && i != s_start.player && s_start.cb.a[i].alive;
    TimeRoom tr;
    memset(&tr, 0, sizeof(tr));
    s_sim = s_start;
    Bot b;
    memset(&b, 0, sizeof(b));
    b.target = -1;
    b.policy = BOT_MELEE;
    unsigned prev = 0;
    for (int t = 0; t < TR_FRAMES; t++) {
        int lx = 128, ly = 128;
        unsigned h = bot_play(&b, &s_sim, &lx, &ly);
        s_fin[t].held = (uint16_t)h;
        s_fin[t].lx = (uint8_t)lx;
        s_fin[t].ly = (uint8_t)ly;
        game_update(&s_sim, h, h & ~prev, lx, ly);
        prev = h;
        if (!record(&s_sim, t)) break;
        tr.len = t + 1;
        for (int k = 0; k < s_sim.cb.nev; k++) {
            const CombatEvent *e = &s_sim.cb.ev[k];
            if (e->type != EV_DEATH || e->dst < 0 || e->dst >= CB_MAX_ACTORS || !initial[e->dst] || tr.nfix >= TR_FIX_MAX) continue;
            initial[e->dst] = 0;
            tr.fix_t[tr.nfix] = (int16_t)t;
            tr.fix_slot[tr.nfix] = (int8_t)e->dst;
            tr.fix_done[tr.nfix] = -1;
            tr.nfix++;
        }
        if (!s_sim.cb.a[s_sim.player].alive) break;
    }
    /* part 1: the player inverted where the future self ends, the future running backwards */
    tr.kind = TR_KIND_FUTURE;
    tr.phase = TR_INV;
    tr.t = tr.len - 1;
    g->tr = tr;
    clear_fight(g);
    g->cb.a[g->player].x = s_sim.cb.a[s_sim.player].x;
    g->cb.a[g->player].y = s_sim.cb.a[s_sim.player].y;
    g->cam_x = g->cb.a[g->player].x;
    g->cam_y = g->cb.a[g->player].y;
    time_rec_init(&s_live, s_live_buf, REC_BYTES, s_live_key, KEYS);
    push_live(g);                    /* the preview self at the clock's first t */
    say(g, "YOUR FUTURE", SFX_OD_ON);
}

int troom_future_input(int t, unsigned *held, int *lx, int *ly) {
    if (t < 0 || t >= TR_FRAMES) return 0;
    *held = s_fin[t].held;
    *lx = s_fin[t].lx;
    *ly = s_fin[t].ly;
    return 1;
}

/* the room from its start again, the time room's state kept */
static void restart_room(Game *g) {
    TimeRoom keep = g->tr;
    *g = s_start;
    g->tr = keep;
    g->tr.phase = TR_FWD;
    g->tr.t = 0;
    g->tr.fix_done_n = 0;
    for (int k = 0; k < TR_FIX_MAX; k++) g->tr.fix_done[k] = -1;
    for (int s = 0; s < CB_MAX_ACTORS; s++) g->tr.flash[s] = 0;
}

static void paradox(Game *g) {
    restart_room(g);
    g->tr.paradoxes++;
    say(g, "PARADOX", SFX_DEATH);
}

static void close_future(Game *g) {
    TimeRoom *tr = &g->tr;
    int sum = 0;
    for (int k = 0; k < tr->nfix; k++) sum += tr->fix_done[k] > tr->fix_t[k] ? tr->fix_done[k] - tr->fix_t[k] : tr->fix_t[k] - tr->fix_done[k];
    int pts = tr->nfix ? (sum + 3 * tr->nfix) / (6 * tr->nfix) : 0;   /* tenths of a second, on average */
    tr->sync = pts >= 100 ? 0 : 100 - pts;
    tr->phase = TR_DONE;
    tr->closed = 1;
    tr->done_left = TR_DONE_FRAMES;
    say(g, "LOOP CLOSED", SFX_WAVE_CLEAR);
}

static int future_step(Game *g) {
    TimeRoom *tr = &g->tr;
    if (tr->phase == TR_INV) {   /* part 1: the preview */
        g->sfx_pitch = 75;
        for (int s = 0; s < CB_MAX_ACTORS; s++) if (tr->flash[s] > 0) tr->flash[s]--;
        for (int k = first_event(tr->t); k < s_nev && s_ev[k].t == tr->t; k++) {
            if (!damaging(s_ev[k].type) || s_ev[k].type == EV_HEAL || s_ev[k].amount <= 0) continue;
            tr->flash[s_ev[k].dst] = TR_FLASH;
            if (g->nsfx < GAME_SFX_MAX) g->sfx[g->nsfx++] = SFX_HIT_LIGHT;
        }
        if (tr->t > 0) push_live(g);   /* what the clock shows at t - 1 */
        if (--tr->t < 0) {
            restart_room(g);
            say(g, "NOW BECOME IT", SFX_OD_OFF);
        }
        return 1;
    }
    /* part 2: the real fight; the waves rules run */
    if (!g->cb.a[g->player].alive) { paradox(g); return 1; }
    for (int k = 0; k < g->cb.nev; k++) {
        const CombatEvent *e = &g->cb.ev[k];
        if (e->type != EV_DEATH) continue;
        for (int f = 0; f < tr->nfix; f++)
            if (tr->fix_slot[f] == e->dst && tr->fix_done[f] < 0) { tr->fix_done[f] = (int16_t)tr->t; tr->fix_done_n++; }
    }
    for (int f = 0; f < tr->nfix; f++)
        if (tr->fix_done[f] < 0 && tr->t >= tr->fix_t[f] + TR_FIX_SLACK) { paradox(g); return 1; }
    tr->t++;
    if (tr->t >= tr->len && tr->fix_done_n == tr->nfix) { close_future(g); return 1; }
    return 0;
}

static void finish(Game *g, int closed) {
    g->tr.phase = TR_DONE;
    g->tr.closed = closed;
    g->tr.done_left = TR_DONE_FRAMES;
    say(g, closed ? "LOOP CLOSED" : "LAYER LOST", closed ? SFX_WAVE_CLEAR : SFX_DEATH);
}

int troom_step(Game *g) {
    TimeRoom *tr = &g->tr;
    if (tr->kind == TR_KIND_FUTURE && (tr->phase == TR_INV || tr->phase == TR_FWD)) return future_step(g);
    switch (tr->phase) {
    case TR_REC:
        if (!g->cb.a[g->player].alive) { finish(g, 0); return 1; }
        if (!record(g, tr->t)) { invert(g); return 1; }
        if (++tr->t >= TR_FRAMES) invert(g);
        return 0;
    case TR_INV:
        g->sfx_pitch = 75;                                 /* the world sounds slowed and wrong */
        if (!g->cb.a[g->player].alive) { finish(g, 0); return 1; }
        for (int s = 0; s < CB_MAX_ACTORS; s++) if (tr->flash[s] > 0) tr->flash[s]--;
        for (int k = first_event(tr->t); k < s_nev && s_ev[k].t == tr->t; k++) {
            if (!damaging(s_ev[k].type) || s_ev[k].type == EV_HEAL || s_ev[k].amount <= 0) continue;
            tr->flash[s_ev[k].dst] = TR_FLASH;             /* T16: the wound comes before the blow */
            if (g->nsfx < GAME_SFX_MAX) g->sfx[g->nsfx++] = SFX_HIT_LIGHT;
        }
        if (--tr->t < 0) finish(g, 1);
        return 1;
    case TR_DONE:
        if (--tr->done_left <= 0) {
            tr->phase = TR_OFF;
            game_new_run(g);
        }
        return 1;
    default:
        return 0;
    }
}

int troom_rec_frame(int slot, int t, TimeFrame *out) {
    if (slot < 0 || slot >= CB_MAX_ACTORS) return 0;
    return time_rec_get(&s_rec[slot], t, out);
}

int troom_damage_at(int t, int slot) {
    int sum = 0;
    for (int k = first_event(t); k < s_nev && s_ev[k].t == t; k++) {
        if (s_ev[k].dst != slot || !damaging(s_ev[k].type)) continue;
        sum += s_ev[k].type == EV_HEAL ? -s_ev[k].amount : s_ev[k].amount;
    }
    return sum;
}

int troom_rec_bytes(void) {
    int n = (int)(s_nev * sizeof(TrEvent) + (size_t)s_nbul * 4);
    for (int i = 0; i < CB_MAX_ACTORS; i++) n += (int)s_rec[i].used;
    return n;
}

int troom_ghost(const Game *g, int slot, Actor *a, AnimCtx *c, int *flash) {
    const TimeRoom *tr = &g->tr;
    TimeFrame f;
    if (tr->phase == TR_FWD) {   /* K1: the player's own preview, walking backwards */
        if (slot != 0 || tr->t < 0 || tr->t >= tr->len || !time_rec_get(&s_live, tr->len - 1 - tr->t, &f)) return 0;
        time_actor_of(&f, a, c);
        c->tick = (uint32_t)tr->t;
        *flash = 0;
        return 1;
    }
    if (tr->phase != TR_INV || tr->t < 0 || tr->t >= tr->len) return 0;
    if (!troom_rec_frame(slot, tr->t, &f)) return 0;
    int dead_t = -1;
    if (!(f.flags & TF_ALIVE)) {   /* a body: how long since it died? */
        TimeFrame b;
        for (int k = 1; k <= CORPSE && tr->t - k >= 0; k++) {
            if (!troom_rec_frame(slot, tr->t - k, &b)) break;
            if (b.flags & TF_ALIVE) { dead_t = k - 1; break; }
        }
        if (dead_t < 0) return 0;
    }
    time_actor_of(&f, a, c);
    c->dead_t = dead_t;
    c->tick = (uint32_t)tr->t;     /* loops run backwards too */
    *flash = tr->flash[slot];
    return 1;
}

int troom_bullets(const Game *g, float *xy, int max) {
    const TimeRoom *tr = &g->tr;
    if (tr->phase != TR_INV || tr->t < 0 || tr->t >= tr->len) return 0;
    int n = 0;
    for (int k = s_bstart[tr->t]; k < s_bstart[tr->t + 1] && n < max; k++, n++) {
        xy[2 * n] = (float)s_bul[k][0] / TIME_POS_SCALE;
        xy[2 * n + 1] = (float)s_bul[k][1] / TIME_POS_SCALE;
    }
    return n;
}

void troom_hud(const Game *g, char *out, int n) {
    const TimeRoom *tr = &g->tr;
    int t = tr->t < 0 ? 0 : tr->t;
    switch (tr->phase) {
    case TR_REC: snprintf(out, (size_t)n, "REC %02d.%d", t / 60, t % 60 / 6); break;
    case TR_INV: snprintf(out, (size_t)n, "%s %02d.%d", tr->kind == TR_KIND_FUTURE ? "FUTURE" : "INV", t / 60, t % 60 / 6); break;
    case TR_FWD: {
        int next = -1;
        for (int k = 0; k < tr->nfix; k++)
            if (tr->fix_done[k] < 0 && (next < 0 || tr->fix_t[k] + TR_FIX_SLACK < next)) next = tr->fix_t[k] + TR_FIX_SLACK;
        int left = next < 0 ? 0 : next - t;
        if (left < 0) left = 0;
        snprintf(out, (size_t)n, "FIX %d/%d  %d.%d", tr->fix_done_n, tr->nfix, left / 60, left % 60 / 6);
        break;
    }
    case TR_DONE:
        if (tr->kind == TR_KIND_FUTURE && tr->closed) snprintf(out, (size_t)n, "LOOP CLOSED SYNC %d%%", tr->sync);
        else snprintf(out, (size_t)n, "%s", tr->closed ? "LOOP CLOSED" : "LAYER LOST");
        break;
    default: if (n > 0) out[0] = 0;
    }
}


