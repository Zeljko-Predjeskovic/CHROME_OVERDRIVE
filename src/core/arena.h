/* Linear (bump) allocator over a fixed buffer.
 *
 * Game memory is reserved once at boot and handed out from arenas: allocation is a pointer
 * bump, freeing is a reset (per frame, per room) or a rewind to a mark. No heap use in the
 * game loop, no fragmentation, and the high-water mark tells us how much each arena really
 * needs on the device. Pure C, unit-tested on the PC. */
#ifndef CORE_ARENA_H
#define CORE_ARENA_H
#include <stddef.h>
#include <stdint.h>

typedef struct {
    const char *name;
    uint8_t *base;
    size_t cap, used, high;
    unsigned failures;   /* allocations that did not fit */
} Arena;

typedef size_t ArenaMark;

void  arena_init(Arena *a, const char *name, void *buf, size_t cap);
/* align must be a power of two; returns NULL (and counts a failure) when it does not fit */
void *arena_alloc(Arena *a, size_t size, size_t align);
void *arena_alloc_zero(Arena *a, size_t size, size_t align);
void  arena_reset(Arena *a);
ArenaMark arena_mark(const Arena *a);
void  arena_rewind(Arena *a, ArenaMark m);

#define ARENA_NEW(a, T, n) ((T *)arena_alloc_zero((a), sizeof(T) * (size_t)(n), _Alignof(T)))

#endif
