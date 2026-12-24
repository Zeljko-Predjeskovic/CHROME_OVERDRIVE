/* TIME_SPEC Z0 (T28): see determinism.h */
#include <string.h>
#include "time/determinism.h"
#include "combat/combat.h"

#define F(m) { #m, offsetof(Game, m) }
static const struct { const char *name; size_t off; } k_fields[] = {
    F(cb), F(ai), F(in), F(player), F(state), F(wave), F(kills), F(timer), F(paused), F(frame),
    F(cam_x), F(cam_y), F(shake_frames), F(shake_px), F(flash), F(parry_t), F(red_edge), F(banner),
    F(banner_frames), F(trail), F(dbg), F(sfx), F(nsfx), F(sfx_pitch), F(music), F(last_act),
    F(stats), F(stats_prev), F(tester_done), F(mode), F(run), F(pf), F(sf), F(boss), F(to_title),
    F(hub), F(city),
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

int det_snap_count(int frames, int every) { return frames / every + 1; }

/* the same fresh start for both passes: everything a section reads besides its seed is reset */
static void fresh(Game *g, DetStartFn start, uint32_t seed) {
    combat_tuning_reset();
    game_init(g);
    start(g, seed);
}

uint32_t det_record(Game *g, DetStartFn start, uint32_t seed, DetInputFn in, void *st,
                    int frames, int every, DetInput *inputs, Game *snaps) {
    fresh(g, start, seed);
    int k = 0;
    snaps[k++] = *g;
    unsigned prev = 0;
    for (int f = 0; f < frames; f++) {
        int lx = 128, ly = 128;
        unsigned h = in(st, g, &lx, &ly);
        inputs[f] = (DetInput){ (uint16_t)h, (uint8_t)lx, (uint8_t)ly };
        game_update(g, h, h & ~prev, lx, ly);
        prev = h;
        if ((f + 1) % every == 0) snaps[k++] = *g;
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

DetResult det_replay(Game *g, DetStartFn start, uint32_t seed, const DetInput *inputs, int frames,
                     int every, const Game *snaps) {
    DetResult r = { 0, 0, -1, 0, "", 0 };
    fresh(g, start, seed);
    int k = 0;
    if (!compare(g, &snaps[k++], &r, 0)) return r;
    unsigned prev = 0;
    for (int f = 0; f < frames; f++) {
        unsigned h = inputs[f].held;
        game_update(g, h, h & ~prev, inputs[f].lx, inputs[f].ly);
        prev = h;
        r.frames = f + 1;
        if ((f + 1) % every == 0 && !compare(g, &snaps[k++], &r, f + 1)) return r;
    }
    r.hash = det_hash(g);
    return r;
}
