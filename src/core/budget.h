/* Boot-time memory budget: every reservation the game depends on is checked once at boot,
 * written to the log, and shown on an error screen if anything is short, instead of the
 * game failing later in some unrelated place. Pure C, unit-tested on the PC. */
#ifndef CORE_BUDGET_H
#define CORE_BUDGET_H
#include <stddef.h>
#include "core/arena.h"

#define BUDGET_MAX_LINES 12

typedef struct { const char *what; size_t need, have; int ok; } BudgetLine;
typedef struct { BudgetLine line[BUDGET_MAX_LINES]; int n, failed; } Budget;

void budget_init(Budget *b);
/* "what" needs at least `need` bytes and has `have` */
void budget_need(Budget *b, const char *what, size_t need, size_t have);
/* an arena is short if any allocation from it failed */
void budget_arena(Budget *b, const Arena *a);
int  budget_ok(const Budget *b);
/* one line per entry ("OK   gfx lists  1024 / 1024 KB"), short entries marked SHORT;
 * always NUL-terminated, returns the length written */
size_t budget_format(const Budget *b, char *out, size_t cap);

#endif
