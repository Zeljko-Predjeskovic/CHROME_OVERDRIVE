/* Native unit tests: `make test` builds and runs them on the PC (no PSP or emulator needed). */
#include "test.h"

int g_test_fail, g_test_checks;

#define T(name) void test_##name(void);
#include "test_list.h"
#undef T

int main(void) {
#define T(name) RUN(name);
#include "test_list.h"
#undef T
    printf("\n%d checks, %d failed\n", g_test_checks, g_test_fail);
    return g_test_fail ? 1 : 0;
}
