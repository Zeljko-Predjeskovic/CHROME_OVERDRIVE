/* TIME_SPEC Z1 (T36): the determinism self-test that runs on the PSP (debug menu, TIME SELFTEST).
 * One minute of a run with the melee bot, played twice from the same seed: every second's hash must
 * match - the console repeats itself, which inversion needs. The final hash is also compared with
 * TIME_GOLDEN, the hash the Mac computes (tests/test_selftest.c): a different value there means the
 * PSP computes differently from the Mac (compiler, FPU, libm), which matters only for tests made on
 * the Mac, not for the game. Keeps g_tune as it was.
 * The Mac value holds for the unit tests' build: -ffp-contract=off (no fused multiply-add, which the
 * PSP FPU does not have) and Apple's libm; glibc (CI) and newlib (PSP) round sinf/atan2f differently
 * in the last bit, so a different value there is expected until the game has its own math (T37). */
#ifndef TIME_SELFTEST_H
#define TIME_SELFTEST_H
#include <stdint.h>

#define TIME_SELFTEST_SEED 2026u
#define TIME_SELFTEST_FRAMES 3600
#define TIME_GOLDEN 0x4bc72564u   /* the Mac's final digest, kept by test_selftest.c */

typedef struct {
    int ok;                        /* 1: both passes alike at every checkpoint */
    int bad_frame;                 /* -1, or the first checkpoint that differed */
    const char *bad_field;
    uint32_t hash;                 /* det_digest of the final state (pointer-free: comparable with the Mac) */
    int same_as_mac;               /* hash == TIME_GOLDEN */
    /* T31: the player of a third pass recorded (recorder.h), then 3 figures read backwards */
    int rec_frames;
    uint32_t rec_bytes;
    unsigned back3_ns;             /* per frame, for all 3 figures together; 0 without a clock */
} TimeSelftest;

/* now_us: a microsecond clock for the T31 timing (NULL: not timed) */
void time_selftest(TimeSelftest *out, unsigned (*now_us)(void));
#endif
