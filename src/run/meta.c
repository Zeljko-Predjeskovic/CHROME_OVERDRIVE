/* Meta progression and its save format (R34-R38 in docs/RUN_SPEC.md, H14-H17 in docs/HUB_SPEC.md).
 * Version 2, little endian, 64 bytes:
 *   0  "CODM"  magic
 *   4  u32     version (2)
 *   8  u32 x5  total_kills, runs, wins, best_depth, unlocks      (as in version 1)
 *  28  u32 x5  data, data_total, infil_runs, infil_wins, best_infil
 *  48  u8 x12  tier of each hub upgrade
 *  60  u32     FNV-1a over bytes 0..59
 * Version 1 (builds 14-20), 32 bytes: magic, version 1, the five first numbers, FNV-1a over 0..27.
 * It loads with every field kept and the new ones zero; the next save writes version 2 (H17). */
#include <string.h>
#include "run/meta.h"

static const uint8_t k_magic[4] = { 'C', 'O', 'D', 'M' };

void meta_fresh(MetaState *m) { memset(m, 0, sizeof(*m)); }

int meta_has(const MetaState *m, uint32_t unlock) { return (m->unlocks & unlock) == unlock; }

static uint32_t unlock_check(MetaState *m, uint32_t before) {
    if (m->total_kills >= META_UNLOCK_KILLS) m->unlocks |= META_UNLOCK_OD_START;   /* R35 */
    return m->unlocks & ~before;
}

uint32_t meta_end_run(MetaState *m, int kills, int won, int depth) {
    uint32_t before = m->unlocks;
    if (kills > 0) m->total_kills += (uint32_t)kills;
    m->runs++;
    if (won) m->wins++;
    if (depth > 0 && (uint32_t)depth > m->best_depth) m->best_depth = (uint32_t)depth;
    return unlock_check(m, before);
}

uint32_t meta_end_infil(MetaState *m, int kills, int won, int score) {
    uint32_t before = m->unlocks;
    if (kills > 0) m->total_kills += (uint32_t)kills;
    m->infil_runs++;
    if (won) m->infil_wins++;
    if (score > 0 && (uint32_t)score > m->best_infil) m->best_infil = (uint32_t)score;
    return unlock_check(m, before);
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
    put32(buf + 28, m->data);
    put32(buf + 32, m->data_total);
    put32(buf + 36, m->infil_runs);
    put32(buf + 40, m->infil_wins);
    put32(buf + 44, m->best_infil);
    memcpy(buf + 48, m->upg, META_UPG_SLOTS);
    put32(buf + 60, fnv1a(buf, 60));
    return META_BYTES;
}

/* the five numbers both versions have */
static void common(MetaState *m, const uint8_t *buf) {
    m->total_kills = get32(buf + 8);
    m->runs = get32(buf + 12);
    m->wins = get32(buf + 16);
    m->best_depth = get32(buf + 20);
    m->unlocks = get32(buf + 24);
}

int meta_deserialize(MetaState *m, const uint8_t *buf, int len) {
    meta_fresh(m);
    if (!buf || len < 8 || memcmp(buf, k_magic, 4) != 0) return META_LOAD_FRESH;
    uint32_t ver = get32(buf + 4);
    if (ver == 1 && len == META_V1_BYTES) {          /* H17: migrate */
        if (get32(buf + 28) != fnv1a(buf, 28)) return META_LOAD_FRESH;
        common(m, buf);
        return META_LOAD_MIGRATED;
    }
    if (ver != META_VERSION || len != META_BYTES || get32(buf + 60) != fnv1a(buf, 60)) return META_LOAD_FRESH;
    common(m, buf);
    m->data = get32(buf + 28);
    m->data_total = get32(buf + 32);
    m->infil_runs = get32(buf + 36);
    m->infil_wins = get32(buf + 40);
    m->best_infil = get32(buf + 44);
    memcpy(m->upg, buf + 48, META_UPG_SLOTS);
    return META_LOAD_OK;
}
