#include <string.h>
#include "core/arena.h"

void arena_init(Arena *a, const char *name, void *buf, size_t cap) {
    a->name = name;
    a->base = (uint8_t *)buf;
    a->cap = cap;
    a->used = a->high = 0;
    a->failures = 0;
}

void *arena_alloc(Arena *a, size_t size, size_t align) {
    uintptr_t at = (uintptr_t)a->base + a->used;
    size_t pad = (size_t)((align - (at & (align - 1))) & (align - 1));
    size_t room = a->cap - a->used;
    if (pad > room || size > room - pad) { a->failures++; return 0; }   /* overflow-safe */
    a->used += pad + size;
    if (a->used > a->high) a->high = a->used;
    return a->base + (a->used - size);
}

void *arena_alloc_zero(Arena *a, size_t size, size_t align) {
    void *p = arena_alloc(a, size, align);
    if (p) memset(p, 0, size);
    return p;
}

void arena_reset(Arena *a) { a->used = 0; }
ArenaMark arena_mark(const Arena *a) { return a->used; }
void arena_rewind(Arena *a, ArenaMark m) { if (m <= a->used) a->used = m; }
