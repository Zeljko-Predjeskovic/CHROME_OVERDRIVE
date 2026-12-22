/* Minimal unit-test harness: TEST(name) { EXPECT...; }  and RUN(name) in tests/main.c. */
#ifndef TEST_H
#define TEST_H
#include <stdio.h>

extern int g_test_fail, g_test_checks;

#define TEST(name) void test_##name(void)
#define RUN(name) do { int f0 = g_test_fail; test_##name(); \
    printf("%s %s\n", g_test_fail == f0 ? "PASS" : "FAIL", #name); } while (0)

#define EXPECT(cond) do { g_test_checks++; if (!(cond)) { g_test_fail++; \
    printf("  %s:%d: expected %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define EXPECT_EQ(a, b) do { long long va_ = (long long)(a), vb_ = (long long)(b); g_test_checks++; \
    if (va_ != vb_) { g_test_fail++; printf("  %s:%d: %s == %lld, expected %lld\n", __FILE__, __LINE__, #a, va_, vb_); } } while (0)
#endif
