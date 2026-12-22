#include <stdio.h>
#include "core/budget.h"

void budget_init(Budget *b) { b->n = 0; b->failed = 0; }

static void add(Budget *b, const char *what, size_t need, size_t have, int ok) {
    if (!ok) b->failed = 1;
    if (b->n >= BUDGET_MAX_LINES) { b->failed = 1; return; }   /* never drop a line silently */
    b->line[b->n++] = (BudgetLine){ what, need, have, ok };
}

void budget_need(Budget *b, const char *what, size_t need, size_t have) { add(b, what, need, have, have >= need); }

void budget_arena(Budget *b, const Arena *a) {
    /* need = what was asked for (the high-water mark, plus nothing more is known about failures) */
    add(b, a->name, a->high, a->cap, a->failures == 0);
}

int budget_ok(const Budget *b) { return !b->failed; }

size_t budget_format(const Budget *b, char *out, size_t cap) {
    if (!cap) return 0;
    size_t len = 0;
    out[0] = 0;
    for (int i = 0; i < b->n && len + 1 < cap; i++) {
        const BudgetLine *l = &b->line[i];
        int w = snprintf(out + len, cap - len, "%-5s %-18s %6u / %6u KB\n", l->ok ? "OK" : "SHORT", l->what,
                         (unsigned)(l->need / 1024), (unsigned)(l->have / 1024));
        if (w < 0) break;
        len += (size_t)w < cap - len ? (size_t)w : cap - len - 1;
    }
    return len;
}
