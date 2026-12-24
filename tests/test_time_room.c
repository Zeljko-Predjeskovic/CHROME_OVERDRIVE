/* TIME_SPEC Z2 (T15-T17): the time room. Gate: the player sees themselves backwards; hits match in
 * both directions. */
#include <math.h>
#include <string.h>
#include "test.h"
#include "time/room.h"
#include "time/determinism.h"
#include "game/bot.h"

static Game s_g;
static Bot s_b;
static unsigned s_prev;
static float s_px[TR_FRAMES], s_py[TR_FRAMES];     /* the player during REC, per t */
static int s_nbul[TR_FRAMES];                       /* bullets alive during REC, per t */
static float s_bul[TR_FRAMES][4];                   /* the first two of them */

static void step(unsigned held, int lx, int ly) {
    game_update(&s_g, held, held & ~s_prev, lx, ly);
    s_prev = held;
}
static void bot_step(void) {
    int lx, ly;
    unsigned h = bot_play(&s_b, &s_g, &lx, &ly);
    step(h, lx, ly);
}

/* REC with the bot, remembering what the player and the bullets did */
static void record(int policy) {
    combat_tuning_reset();
    game_init(&s_g);
    memset(&s_b, 0, sizeof(s_b));
    s_b.target = -1;
    s_b.policy = policy;
    s_prev = 0;
    troom_start(&s_g);
    while (s_g.tr.phase == TR_REC) {
        int t = s_g.tr.t;
        bot_step();
        if (t >= TR_FRAMES) break;
        const Actor *p = &s_g.cb.a[s_g.player];
        s_px[t] = p->x;
        s_py[t] = p->y;
        int k = 0;
        if (s_g.tr.phase != TR_REC) { s_nbul[t] = -1; continue; }
        for (int i = 0; i < CB_MAX_PROJ; i++) {
            if (!s_g.cb.p[i].alive) continue;
            if (k < 2) { s_bul[t][2 * k] = s_g.cb.p[i].x; s_bul[t][2 * k + 1] = s_g.cb.p[i].y; }
            k++;
        }
        s_nbul[t] = k;
    }
}

static int enemies_alive(void) {
    int n = 0;
    for (int i = 0; i < s_g.cb.n; i++) n += i != s_g.player && s_g.cb.a[i].alive;
    return n;
}

TEST(troom_records_then_turns_the_clock) {
    record(BOT_MELEE);
    EXPECT_EQ(s_g.tr.phase, TR_INV);
    EXPECT_EQ(s_g.tr.len, TR_FRAMES);
    EXPECT_EQ(s_g.tr.t, TR_FRAMES - 1);
    EXPECT(s_g.cb.a[s_g.player].alive);
    EXPECT_EQ(enemies_alive(), 0);                     /* the fight is now only the recording */
    for (int i = 0; i < CB_MAX_PROJ; i++) EXPECT(!s_g.cb.p[i].alive);
    /* the turning point: the live player starts where the recording ends */
    EXPECT(fabsf(s_g.cb.a[s_g.player].x - s_px[TR_FRAMES - 1]) < 0.01f);
    EXPECT(troom_rec_bytes() > 0 && troom_rec_bytes() < 120 * 1024);
    char hud[32];
    troom_hud(&s_g, hud, sizeof(hud));
    EXPECT(strncmp(hud, "INV", 3) == 0);
}

/* gate 1: the player sees themselves backwards */
TEST(troom_the_old_self_walks_the_recording_backwards) {
    record(BOT_MELEE);
    int ok = 1, seen = 0, moved = 0;
    float lastx = 0;
    while (s_g.tr.phase == TR_INV) {
        int t = s_g.tr.t;
        Actor a;
        AnimCtx c;
        int fl;
        if (troom_ghost(&s_g, s_g.player, &a, &c, &fl)) {
            seen++;
            ok &= fabsf(a.x - s_px[t]) <= 0.25f && fabsf(a.y - s_py[t]) <= 0.25f;
            ok &= c.set == ANIM_SET_PLAYER;
            if (seen > 1 && a.x != lastx) moved++;
            lastx = a.x;
        }
        step(0, 128, 128);                             /* the live player stands still */
    }
    EXPECT(ok);
    EXPECT_EQ(seen, TR_FRAMES);
    EXPECT(moved > 100);                               /* it really walks */
    EXPECT_EQ(s_g.tr.phase, TR_DONE);
    EXPECT(s_g.tr.closed);
    char hud[32];
    troom_hud(&s_g, hud, sizeof(hud));
    EXPECT(strcmp(hud, "LOOP CLOSED") == 0);
    for (int k = 0; k < TR_DONE_FRAMES; k++) step(0, 128, 128);
    EXPECT_EQ(s_g.tr.phase, TR_OFF);                    /* back to an ordinary fight */
    EXPECT(enemies_alive() > 0);
}

/* gate 2: hits match in both directions - every HP change of a recorded figure is a recorded hit at
 * the same t, and the inverted playback flashes the figure exactly there (the wound comes first) */
TEST(troom_hits_match_in_both_directions) {
    record(BOT_MELEE);
    int hits = 0, ok_fwd = 1, ok_amount = 1;
    for (int s = 0; s < CB_MAX_ACTORS; s++)
        for (int t = 1; t < TR_FRAMES; t++) {
            TimeFrame a, b;
            if (!troom_rec_frame(s, t - 1, &a) || !troom_rec_frame(s, t, &b)) { ok_fwd = 0; continue; }
            if (!(a.flags & TF_ALIVE) || a.set != b.set) continue;   /* a new figure in a reused slot */
            int drop = (int)a.hp - (int)b.hp, dmg = troom_damage_at(t, s);
            if (dmg > 0) hits++;
            if (((drop != 0) != (dmg != 0) || !(drop == dmg || (drop == a.hp && dmg >= drop))) && hits < 20) printf("  hp mismatch: slot %d t %d hp %d->%d, events %d\n", s, t, a.hp, b.hp, dmg);
            ok_fwd &= (drop != 0) == (dmg != 0);
            ok_amount &= drop == dmg || (drop == a.hp && dmg >= drop);   /* the last blow may be bigger than the rest */
        }
    EXPECT(ok_fwd);
    EXPECT(ok_amount);
    EXPECT(hits > 10);
    int ok_inv = 1, flashes = 0;
    while (s_g.tr.phase == TR_INV) {
        int t = s_g.tr.t;
        step(0, 128, 128);
        for (int s = 0; s < CB_MAX_ACTORS; s++) {
            if (troom_damage_at(t, s) > 0) { ok_inv &= s_g.tr.flash[s] == TR_FLASH; flashes++; }
        }
    }
    EXPECT(ok_inv);
    EXPECT(flashes > 10);
}

TEST(troom_bullets_fly_back_along_their_path) {
    record(BOT_GUN);
    int shots = 0, ok = 1;
    while (s_g.tr.phase == TR_INV) {
        int t = s_g.tr.t;
        float xy[2 * CB_MAX_PROJ];
        int n = troom_bullets(&s_g, xy, CB_MAX_PROJ);
        if (s_nbul[t] >= 0) ok &= n == s_nbul[t];   /* -1: the clock turned in that step (bullets cleared) */
        for (int k = 0; k < n && k < 2 && s_nbul[t] >= 0; k++) ok &= fabsf(xy[2 * k] - s_bul[t][2 * k]) <= 0.25f && fabsf(xy[2 * k + 1] - s_bul[t][2 * k + 1]) <= 0.25f;
        shots += n > 0;
        step(0, 128, 128);
    }
    EXPECT(ok);
    EXPECT(shots > 20);
}

TEST(troom_a_dead_player_ends_the_recording_without_inverting) {
    combat_tuning_reset();
    game_init(&s_g);
    s_prev = 0;
    troom_start(&s_g);
    for (int k = 0; k < 30; k++) step(0, 128, 128);
    s_g.cb.a[s_g.player].hp = 0;
    s_g.cb.a[s_g.player].alive = 0;
    step(0, 128, 128);
    EXPECT_EQ(s_g.tr.phase, TR_DONE);
    EXPECT(!s_g.tr.closed);
    char hud[32];
    troom_hud(&s_g, hud, sizeof(hud));
    EXPECT(strcmp(hud, "LAYER LOST") == 0);
}

static void start_room(Game *g, uint32_t seed) { (void)seed; troom_start(g); }
static unsigned in_bot(void *st, const Game *g, int *lx, int *ly) { return bot_play((Bot *)st, g, lx, ly); }

TEST(troom_is_deterministic) {
    static DetInput in[2 * TR_FRAMES + TR_DONE_FRAMES];
    static Game snaps[(2 * TR_FRAMES + TR_DONE_FRAMES) / 120 + 1];
    Bot b;
    memset(&b, 0, sizeof(b));
    b.target = -1;
    int n = 2 * TR_FRAMES + TR_DONE_FRAMES;
    uint32_t h = det_record(&s_g, start_room, 1, in_bot, &b, n, 120, in, snaps);
    DetResult r = det_replay(&s_g, start_room, 1, in, n, 120, snaps);
    if (r.first_bad_frame >= 0) printf("  troom: first difference at frame %d (%s)\n", r.first_bad_frame, r.first_bad_field);
    EXPECT_EQ(r.first_bad_frame, -1);
    EXPECT_EQ(r.hash, h);
}
