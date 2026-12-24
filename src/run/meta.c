/* Meta progression and its save format (R34-R38 in docs/RUN_SPEC.md, H14-H17 in docs/HUB_SPEC.md,
 * CITY_SPEC C23). Version 3, little endian, 128 bytes:
 *   0  "CODM"  magic
 *   4  u32     version (3)
 *   8  u32 x5  total_kills, runs, wins, best_depth, unlocks      (as in version 1)
 *  28  u32 x5  data, data_total, infil_runs, infil_wins, best_infil
 *  48  u8 x12  tier of each hub upgrade                          (bytes 0..59 as in version 2)
 *  60  u16     city: minute 0..1439
 *  62  u16     city: day
 *  64  u16     city: frames into the minute
 *  66  i8 x4   city: reputation jackals, machine, fixers, street (-100..100)
 *  70  u8 x32  city: flags (bit = generated flag id, data/flags.json order)
 * 102  u8 x8   city: jobs done (bit = job index in data/jobs.json)
 * 110  u8 x4   city: shards found
 * 114  u8 x4   city: doors opened (by door order in the map)
 * 118  i16     city: active job, -1 = none
 * 120  i32     city: credits (the city purse, 0..9999999)
 * 124  u8      city: heat
 * 125  u32     city: terminals drained today (LIFE)
 * 129  u16     city: the day of that bitset
 * 131  u8      city: billboard reputation given (LIFE)
 * 132  u8 x8   reserved (0)
 * 140  u32     FNV-1a over bytes 0..139
 * Version 2 (builds 21-22), 64 bytes: bytes 0..59 as above with version 2, FNV-1a over 0..59 at 60.
 * It loads with a fresh city (world_fresh). Version 1 (builds 14-20), 32 bytes: magic, version 1,
 * the five first numbers, FNV-1a over 0..27; every field kept, the new ones fresh (H17). The next
 * save writes version 3. */
#include <string.h>
#include "run/meta.h"
#include "city/jobs.h"

#define CITY_AT   60
#define SUM_AT    (META_BYTES - 4)

static const uint8_t k_magic[4] = { 'C', 'O', 'D', 'M' };

void meta_fresh(MetaState *m) {
    memset(m, 0, sizeof(*m));
    world_fresh(&m->city);
}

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
static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static uint16_t get16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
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
    const CityWorld *w = &m->city;
    uint8_t *c = buf + CITY_AT;
    put16(c + 0, w->minute);
    put16(c + 2, w->day);
    put16(c + 4, w->frac);
    for (int f = 0; f < FAC_COUNT; f++) c[6 + f] = (uint8_t)w->rep[f];
    memcpy(c + 10, w->flags, sizeof(w->flags));
    memcpy(c + 42, w->jobs_done, sizeof(w->jobs_done));
    memcpy(c + 50, w->shards, sizeof(w->shards));
    memcpy(c + 54, w->doors, sizeof(w->doors));
    put16(c + 58, (uint16_t)w->job);
    put32(c + 60, (uint32_t)w->credits);
    c[64] = w->heat;
    put32(c + 65, w->term_drained);
    put16(c + 69, w->term_day);
    c[71] = w->billboard_rep_given;
    memset(c + 72, 0, 8);
    put32(buf + SUM_AT, fnv1a(buf, SUM_AT));
    return META_BYTES;
}

static void city_read(CityWorld *w, const uint8_t *c) {
    world_fresh(w);
    w->minute = (uint16_t)(get16(c + 0) % 1440);
    w->day = get16(c + 2);
    w->frac = (uint16_t)(get16(c + 4) % (WORLD_HOUR_FRAMES / 60));
    for (int f = 0; f < FAC_COUNT; f++) {
        int r = (int8_t)c[6 + f];
        w->rep[f] = (int8_t)(r < WORLD_REP_MIN ? WORLD_REP_MIN : r > WORLD_REP_MAX ? WORLD_REP_MAX : r);
    }
    memcpy(w->flags, c + 10, sizeof(w->flags));
    memcpy(w->jobs_done, c + 42, sizeof(w->jobs_done));
    memcpy(w->shards, c + 50, sizeof(w->shards));
    memcpy(w->doors, c + 54, sizeof(w->doors));
    int job = (int16_t)get16(c + 58);
    w->job = (int16_t)(job >= 0 && job < jobs_table()->njobs ? job : -1);   /* a job no longer in the table */
    int32_t cr = (int32_t)get32(c + 60);
    w->credits = cr < 0 ? 0 : cr > WORLD_CREDITS_MAX ? WORLD_CREDITS_MAX : cr;
    w->heat = c[64] > 100 ? 100 : c[64];
    w->term_drained = get32(c + 65);
    w->term_day = get16(c + 69);
    w->billboard_rep_given = c[71] ? 1 : 0;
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
    int v2 = ver == 2 && len == META_V2_BYTES;      /* C23: version 2 keeps everything, fresh city */
    if (v2) {
        if (get32(buf + 60) != fnv1a(buf, 60)) return META_LOAD_FRESH;
    } else if (ver != META_VERSION || len != META_BYTES || get32(buf + SUM_AT) != fnv1a(buf, SUM_AT)) {
        return META_LOAD_FRESH;
    }
    common(m, buf);
    m->data = get32(buf + 28);
    m->data_total = get32(buf + 32);
    m->infil_runs = get32(buf + 36);
    m->infil_wins = get32(buf + 40);
    m->best_infil = get32(buf + 44);
    memcpy(m->upg, buf + 48, META_UPG_SLOTS);
    if (v2) return META_LOAD_MIGRATED;
    city_read(&m->city, buf + CITY_AT);
    return META_LOAD_OK;
}
