/* Meta progression and its save format (R34-R38 in docs/RUN_SPEC.md).
 * Layout, little endian, 32 bytes:
 *   0  "CODM"  magic
 *   4  u32     version (META_VERSION)
 *   8  u32 x5  total_kills, runs, wins, best_depth, unlocks
 *  28  u32     FNV-1a over bytes 0..27 */
#include <string.h>
#include "run/meta.h"

static const uint8_t k_magic[4] = { 'C', 'O', 'D', 'M' };

void meta_fresh(MetaState *m) { memset(m, 0, sizeof(*m)); }

int meta_has(const MetaState *m, uint32_t unlock) { return (m->unlocks & unlock) == unlock; }

uint32_t meta_end_run(MetaState *m, int kills, int won, int depth) {
    uint32_t before = m->unlocks;
    if (kills > 0) m->total_kills += (uint32_t)kills;
    m->runs++;
    if (won) m->wins++;
    if (depth > 0 && (uint32_t)depth > m->best_depth) m->best_depth = (uint32_t)depth;
    if (m->total_kills >= META_UNLOCK_KILLS) m->unlocks |= META_UNLOCK_OD_START;   /* R35 */
    return m->unlocks & ~before;
}

static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static uint32_t get32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t fnv1a(const uint8_t *p, int n) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; }
    return h;
}

int meta_serialize(const MetaState *m, uint8_t *buf, int cap) {
    if (!buf || cap < META_BYTES) return 0;
    memcpy(buf, k_magic, 4);
    put32(buf + 4, META_VERSION);
    put32(buf + 8, m->total_kills);
    put32(buf + 12, m->runs);
    put32(buf + 16, m->wins);
    put32(buf + 20, m->best_depth);
    put32(buf + 24, m->unlocks);
    put32(buf + 28, fnv1a(buf, 28));
    return META_BYTES;
}

int meta_deserialize(MetaState *m, const uint8_t *buf, int len) {
    meta_fresh(m);
    if (!buf || len != META_BYTES) return 0;
    if (memcmp(buf, k_magic, 4) != 0 || get32(buf + 4) != META_VERSION) return 0;
    if (get32(buf + 28) != fnv1a(buf, 28)) return 0;
    m->total_kills = get32(buf + 8);
    m->runs = get32(buf + 12);
    m->wins = get32(buf + 16);
    m->best_depth = get32(buf + 20);
    m->unlocks = get32(buf + 24);
    return 1;
}
