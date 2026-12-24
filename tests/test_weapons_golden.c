#include <stdio.h>
/* Neutral data must change nothing (B12): these fights were recorded before weapons, status
 * effects and stat modifiers existed. With katana + pistol, no status and neutral modifiers the
 * hash after 3600 frames must stay exactly the recorded value. */
#include <string.h>
#include "test.h"
#include "combat/combat.h"
#include "game/game.h"

static uint32_t bench_fight(int guns) {
    static Combat c;
    static Intent in[CB_MAX_ACTORS];
    combat_tuning_reset();
    combat_init(&c);
    memset(in, 0, sizeof(in));
    combat_add(&c, &g_katana, 0, 100, 60, 0, 0);
    c.a[0].is_player = 1;
    c.a[0].stagger_frames = 30;
    combat_add(&c, &g_punk_knife, 1, 40, 30, 20, 0);
    combat_add(&c, &g_punk_knife, 1, 40, 30, -30, 10);
    if (guns) {
        combat_give_gun(&c, 0, &g_pistol);
        combat_add(&c, &g_punk_knife, 1, 35, 25, 60, -40);
        combat_give_gun(&c, 3, &g_jackal_pistol);
    }
    uint32_t r = 12345;
    uint16_t mask = guns ? 0x3F : 0x2F;
    for (int f = 0; f < 3600; f++) {
        for (int i = 0; i < c.n; i++) {
            r = r * 1103515245u + 12345u;
            uint16_t b = (uint16_t)((r >> 16) & mask);
            in[i].pressed = (uint16_t)(b & ~in[i].held);
            in[i].held = b;
            in[i].mx = (float)((int)((r >> 8) & 7) - 3) / 3.0f;
            in[i].my = (float)((int)((r >> 11) & 7) - 3) / 3.0f;
        }
        if (f % 97 == 0) combat_lock(&c, 0);
        combat_step(&c, in);
    }
    return combat_hash(&c);
}

static uint32_t bench_game(void) {
    static Game g;
    combat_tuning_reset();
    game_init(&g);
    uint32_t r = 777;
    unsigned held = 0;
    static const unsigned pads[] = { PAD_SQUARE, PAD_TRIANGLE, PAD_CROSS, PAD_CIRCLE, PAD_L, PAD_R, PAD_DOWN };
    for (int f = 0; f < 3600; f++) {
        r = r * 1103515245u + 12345u;
        unsigned now = 0;
        for (int k = 0; k < 7; k++) if ((r >> (k + 9)) % 5 == 0) now |= pads[k];
        unsigned pressed = now & ~held;
        held = now;
        game_update(&g, held, pressed, (int)((r >> 3) & 255), (int)((r >> 20) & 255));
    }
    return combat_hash(&g.cb) ^ (uint32_t)g.wave * 2654435761u ^ (uint32_t)g.kills;
}

TEST(neutral_melee_hit_rolls_no_random_number) {
    static Combat c;
    static Intent in[CB_MAX_ACTORS];
    combat_init(&c);
    memset(in, 0, sizeof(in));
    combat_add(&c, &g_katana, 0, 100, 60, 0, 0);
    combat_add(&c, &g_punk_knife, 1, 40, 30, 20, 0);
    uint32_t r0 = c.rng;
    in[0].pressed = in[0].held = IN_LIGHT;
    combat_step(&c, in);
    in[0].pressed = in[0].held = 0;
    for (int k = 0; k < 10; k++) combat_step(&c, in);
    EXPECT_EQ(c.a[1].hp, 30);
    EXPECT(c.rng == r0);                       /* bullets crit as before: the sequence is untouched */
}

TEST(neutral_data_keeps_the_recorded_bench_hashes) {
    uint32_t a = bench_fight(0), b = bench_fight(1), gm = bench_game();
    /* every platform: the same run twice gives the same hash (determinism) */
    EXPECT_EQ(a, bench_fight(0));
    EXPECT_EQ(b, bench_fight(1));
    EXPECT_EQ(gm, bench_game());
#ifdef __APPLE__
    /* the recorded values come from the Mac's libm: Linux glibc rounds sinf/cosf/atan2f differently in
     * the last bit and a long fight drifts (CI, B21) - so the exact hashes are a Mac-only regression check.
     * Recorded again for Z1: the tests build with -ffp-contract=off now (no fused multiply-add, like the PSP) */
    EXPECT_EQ(a, 0x98c7976eu);   /* katana vs two punks, random pads incl. overdrive */
    EXPECT_EQ(b, 0x7c019defu);   /* + pistol, lock-on and a Gunslinger */
    EXPECT_EQ(gm, 0xcd8380c8u);  /* the whole game with random buttons, incl. the switch button */
#else
    printf("  bench hashes on this platform: %08x %08x %08x (Mac golden: 98c7976e 7c019def cd8380c8)\n", a, b, gm);
#endif
}
