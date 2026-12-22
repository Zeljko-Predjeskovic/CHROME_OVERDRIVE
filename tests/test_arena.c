#include <stdint.h>
#include <string.h>
#include "test.h"
#include "core/arena.h"

static uint8_t s_buf[1024] __attribute__((aligned(64)));

TEST(arena_allocations_are_aligned_and_disjoint) {
    Arena a; arena_init(&a, "t", s_buf, sizeof(s_buf));
    uint8_t *p = arena_alloc(&a, 3, 1);
    uint8_t *q = arena_alloc(&a, 16, 16);
    uint8_t *r = arena_alloc(&a, 64, 64);
    EXPECT(p && q && r);
    EXPECT_EQ(((uintptr_t)q) % 16, 0);
    EXPECT_EQ(((uintptr_t)r) % 64, 0);
    EXPECT(q >= p + 3);
    EXPECT(r >= q + 16);
}

TEST(arena_returns_null_and_counts_when_full) {
    Arena a; arena_init(&a, "t", s_buf, sizeof(s_buf));
    EXPECT(arena_alloc(&a, 1000, 4) != 0);
    EXPECT(arena_alloc(&a, 100, 4) == 0);
    EXPECT_EQ(a.failures, 1);
    EXPECT(a.used <= a.cap);
}

TEST(arena_reset_reuses_memory_and_keeps_high_water) {
    Arena a; arena_init(&a, "t", s_buf, sizeof(s_buf));
    void *p = arena_alloc(&a, 600, 4);
    arena_reset(&a);
    EXPECT_EQ(a.used, 0);
    EXPECT_EQ(a.high, 600);
    EXPECT(arena_alloc(&a, 600, 4) == p);
}

TEST(arena_rewind_to_mark_frees_only_later_allocations) {
    Arena a; arena_init(&a, "t", s_buf, sizeof(s_buf));
    void *keep = arena_alloc(&a, 100, 4);
    ArenaMark m = arena_mark(&a);
    arena_alloc(&a, 200, 4);
    arena_rewind(&a, m);
    EXPECT_EQ(a.used, 100);
    EXPECT(keep != 0);
    EXPECT((uint8_t *)arena_alloc(&a, 4, 4) == (uint8_t *)keep + 100);
}

TEST(arena_new_zeroes_typed_arrays) {
    Arena a; arena_init(&a, "t", s_buf, sizeof(s_buf));
    memset(s_buf, 0xAB, sizeof(s_buf));
    int *v = ARENA_NEW(&a, int, 8);
    EXPECT(v != 0);
    int zero = 1;
    for (int i = 0; v && i < 8; i++) if (v[i] != 0) zero = 0;
    EXPECT(zero);
}

TEST(arena_rejects_size_overflow) {
    Arena a; arena_init(&a, "t", s_buf, sizeof(s_buf));
    arena_alloc(&a, 10, 1);
    EXPECT(arena_alloc(&a, (size_t)-8, 16) == 0);   /* must not wrap around */
    EXPECT_EQ(a.used, 10);
}
