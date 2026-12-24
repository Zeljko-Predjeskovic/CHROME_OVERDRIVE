/* TIME_SPEC Z0 (T28): see determinism.h */
#include <string.h>
#include "time/determinism.h"
#include "combat/combat.h"
#include "combat/weapons.h"

#define F(m) { #m, offsetof(Game, m) }
static const struct { const char *name; size_t off; } k_fields[] = {
    F(cb), F(ai), F(in), F(player), F(state), F(wave), F(kills), F(timer), F(paused), F(frame),
    F(cam_x), F(cam_y), F(shake_frames), F(shake_px), F(flash), F(parry_t), F(red_edge), F(banner),
    F(banner_frames), F(trail), F(dbg), F(sfx), F(nsfx), F(sfx_pitch), F(music), F(last_act),
    F(stats), F(stats_prev), F(tester_done), F(mode), F(run), F(pf), F(sf), F(boss), F(to_title),
    F(hub), F(city), F(tr),
};
#undef F

const char *det_field_at(size_t off) {
    const char *best = "?";
    size_t at = 0;
    for (size_t i = 0; i < sizeof(k_fields) / sizeof(k_fields[0]); i++)
        if (k_fields[i].off <= off && k_fields[i].off >= at) { at = k_fields[i].off; best = k_fields[i].name; }
    return off < sizeof(Game) ? best : "?";
}

uint32_t det_hash(const Game *g) {
    const uint8_t *p = (const uint8_t *)g;
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < sizeof(*g); i++) h = (h ^ p[i]) * 16777619u;
    return h;
}

static uint32_t mix(uint32_t h, uint32_t v) {
    for (int i = 0; i < 4; i++) { h = (h ^ (v & 255u)) * 16777619u; v >>= 8; }
    return h;
}
static uint32_t fbits(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }

uint32_t det_digest(const Game *g) {
    uint32_t h = 2166136261u;
    h = mix(h, g->frame); h = mix(h, (uint32_t)g->mode); h = mix(h, (uint32_t)g->kills); h = mix(h, (uint32_t)g->wave);
    h = mix(h, (uint32_t)g->run.room); h = mix(h, g->run.seed); h = mix(h, g->run.frames);
    h = mix(h, (uint32_t)g->cb.n); h = mix(h, g->cb.frame); h = mix(h, (uint32_t)g->cb.world_time); h = mix(h, g->cb.rng);
    for (int i = 0; i < g->cb.n && i < CB_MAX_ACTORS; i++) {
        const Actor *a = &g->cb.a[i];
        h = mix(h, (uint32_t)a->alive); h = mix(h, (uint32_t)a->team);
        h = mix(h, fbits(a->x)); h = mix(h, fbits(a->y)); h = mix(h, fbits(a->face_x)); h = mix(h, fbits(a->face_y));
        h = mix(h, (uint32_t)a->hp); h = mix(h, (uint32_t)a->poise); h = mix(h, (uint32_t)a->od);
        h = mix(h, (uint32_t)a->act); h = mix(h, (uint32_t)a->t); h = mix(h, (uint32_t)a->frame);
        h = mix(h, (uint32_t)a->ammo); h = mix(h, (uint32_t)a->lock);
        h = mix(h, (uint32_t)weapon_of_melee(a->moves)); h = mix(h, (uint32_t)weapon_of_gun(a->gun));
    }
    return h;
}

int det_snap_count(int frames, int every) { return frames / every + 1; }

/* the same fresh start for both passes: everything a section reads besides its seed is reset */
static void fresh(Game *g, DetStartFn start, uint32_t seed) {
    combat_tuning_reset();
    game_init(g);
    start(g, seed);
}

/* pass 1: plays with `in`; keeps a copy (snaps) or a hash (hashes) per checkpoint, either may be NULL */
static uint32_t record(Game *g, DetStartFn start, uint32_t seed, DetInputFn in, void *st, int frames,
                       int every, DetInput *inputs, Game *snaps, uint32_t *hashes) {
    fresh(g, start, seed);
    int k = 0;
    if (snaps) snaps[k] = *g;
    if (hashes) hashes[k] = det_hash(g);
    k++;
    unsigned prev = 0;
    for (int f = 0; f < frames; f++) {
        int lx = 128, ly = 128;
        unsigned h = in(st, g, &lx, &ly);
        inputs[f] = (DetInput){ (uint16_t)h, (uint8_t)lx, (uint8_t)ly };
        game_update(g, h, h & ~prev, lx, ly);
        prev = h;
        if ((f + 1) % every == 0) {
            if (snaps) snaps[k] = *g;
            if (hashes) hashes[k] = det_hash(g);
            k++;
        }
    }
    return det_hash(g);
}

static int compare(const Game *a, const Game *b, DetResult *r, int frame) {
    r->checkpoints++;
    if (!memcmp(a, b, sizeof(*a))) return 1;
    const uint8_t *pa = (const uint8_t *)a, *pb = (const uint8_t *)b;
    size_t i = 0;
    while (pa[i] == pb[i]) i++;
    r->first_bad_frame = frame;
    r->first_bad_offset = i;
    r->first_bad_field = det_field_at(i);
    return 0;
}
static int compare_hash(const Game *a, uint32_t h, DetResult *r, int frame) {
    r->checkpoints++;
    if (det_hash(a) == h) return 1;
    r->first_bad_frame = frame;
    r->first_bad_field = "(hash)";
    return 0;
}

/* pass 2: the recorded input again, checked against snaps or hashes */
static DetResult replay(Game *g, DetStartFn start, uint32_t seed, const DetInput *inputs, int frames,
                        int every, const Game *snaps, const uint32_t *hashes) {
    DetResult r = { 0, 0, -1, 0, "", 0 };
    fresh(g, start, seed);
    int k = 0;
#define CHECK(fr) (snaps ? compare(g, &snaps[k], &r, (fr)) : compare_hash(g, hashes[k], &r, (fr)))
    if (!CHECK(0)) return r;
    k++;
    unsigned prev = 0;
    for (int f = 0; f < frames; f++) {
        unsigned h = inputs[f].held;
        game_update(g, h, h & ~prev, inputs[f].lx, inputs[f].ly);
        prev = h;
        r.frames = f + 1;
        if ((f + 1) % every == 0) {
            if (!CHECK(f + 1)) return r;
            k++;
        }
    }
#undef CHECK
    r.hash = det_hash(g);
    return r;
}

uint32_t det_record(Game *g, DetStartFn start, uint32_t seed, DetInputFn in, void *st,
                    int frames, int every, DetInput *inputs, Game *snaps) {
    return record(g, start, seed, in, st, frames, every, inputs, snaps, 0);
}
DetResult det_replay(Game *g, DetStartFn start, uint32_t seed, const DetInput *inputs, int frames,
                     int every, const Game *snaps) {
    return replay(g, start, seed, inputs, frames, every, snaps, 0);
}
uint32_t det_record_hashes(Game *g, DetStartFn start, uint32_t seed, DetInputFn in, void *st,
                           int frames, int every, DetInput *inputs, uint32_t *hashes) {
    return record(g, start, seed, in, st, frames, every, inputs, 0, hashes);
}
DetResult det_replay_hashes(Game *g, DetStartFn start, uint32_t seed, const DetInput *inputs, int frames,
                            int every, const uint32_t *hashes) {
    return replay(g, start, seed, inputs, frames, every, 0, hashes);
}
