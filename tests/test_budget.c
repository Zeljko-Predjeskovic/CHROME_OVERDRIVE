#include <string.h>
#include "test.h"
#include "core/budget.h"

static Budget s_b;
static char s_out[512];

TEST(budget_enough_memory_is_ok) {
    budget_init(&s_b);
    budget_need(&s_b, "free heap", 512 * 1024, 2048 * 1024);
    budget_need(&s_b, "exact fit", 1024, 1024);
    EXPECT(budget_ok(&s_b));
    EXPECT_EQ(s_b.n, 2);
}

TEST(budget_short_entry_fails_the_budget) {
    budget_init(&s_b);
    budget_need(&s_b, "free heap", 512 * 1024, 2048 * 1024);
    budget_need(&s_b, "free heap after init", 512 * 1024, 100 * 1024);
    EXPECT(!budget_ok(&s_b));
    EXPECT(s_b.line[0].ok);
    EXPECT(!s_b.line[1].ok);
}

TEST(budget_arena_with_a_failed_allocation_is_short) {
    static uint8_t mem[64];
    Arena a;
    arena_init(&a, "small", mem, sizeof(mem));
    budget_init(&s_b);
    budget_arena(&s_b, &a);
    EXPECT(budget_ok(&s_b));
    EXPECT(arena_alloc(&a, 128, 4) == NULL);
    budget_init(&s_b);
    budget_arena(&s_b, &a);
    EXPECT(!budget_ok(&s_b));
}

TEST(budget_format_marks_short_lines) {
    budget_init(&s_b);
    budget_need(&s_b, "gfx lists", 1024 * 1024, 1024 * 1024);
    budget_need(&s_b, "free heap", 512 * 1024, 100 * 1024);
    size_t n = budget_format(&s_b, s_out, sizeof(s_out));
    EXPECT_EQ(n, strlen(s_out));
    EXPECT(strstr(s_out, "OK    gfx lists") != NULL);
    EXPECT(strstr(s_out, "SHORT free heap") != NULL);
    EXPECT(strstr(s_out, "512 /    100 KB") != NULL);
}

TEST(budget_format_never_overflows) {
    budget_init(&s_b);
    for (int i = 0; i < 5; i++) budget_need(&s_b, "some reservation", 1, 1);
    memset(s_out, 'x', sizeof(s_out));
    size_t n = budget_format(&s_b, s_out, 20);
    EXPECT(n < 20);
    EXPECT_EQ(s_out[n], 0);
    EXPECT_EQ(s_out[20], 'x');
}

TEST(budget_too_many_lines_fails_instead_of_dropping) {
    budget_init(&s_b);
    for (int i = 0; i < BUDGET_MAX_LINES + 1; i++) budget_need(&s_b, "line", 1, 1);
    EXPECT_EQ(s_b.n, BUDGET_MAX_LINES);
    EXPECT(!budget_ok(&s_b));
}
