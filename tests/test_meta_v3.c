/* Meta save version 3 (CITY_SPEC C23): the city world joins the save. Round trip, layout, the
 * migration of a real version 2 file (bytes written by build 22's meta.c), version 1 still
 * migrating, every bit flip rejected, bad city values repaired, and a corrupt version 3 meta.sav
 * falling back to meta.bak through meta_store. */
#include <string.h>
#include "test.h"
#include "run/meta.h"
#include "run/meta_store.h"
#include "city/world.h"
#include "gen/jobs_gen.h"

static uint32_t v3_fnv(const uint8_t *p, int n) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; }
    return h;
}
static void v3_put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static void v3_reseal(uint8_t *b) { v3_put32(b + META_BYTES - 4, v3_fnv(b, META_BYTES - 4)); }

static MetaState v3_full(void) {
    MetaState a;
    meta_fresh(&a);
    a.total_kills = 4321; a.runs = 17; a.wins = 5; a.best_depth = 6; a.unlocks = META_UNLOCK_OD_START;
    a.data = 950; a.data_total = 3100; a.infil_runs = 4; a.infil_wins = 2; a.best_infil = 7;
    for (int k = 0; k < META_UPG_SLOTS; k++) a.upg[k] = (uint8_t)(k % 4);
    CityWorld *w = &a.city;
    w->minute = 1234; w->day = 77; w->frac = 17;
    w->rep[FAC_JACKALS] = -100; w->rep[FAC_MACHINE] = 42; w->rep[FAC_FIXERS] = 100; w->rep[FAC_STREET] = -7;
    for (int i = 0; i < WORLD_FLAGS_MAX / 8; i++) w->flags[i] = (uint8_t)(i * 37 + 1);
    for (int i = 0; i < WORLD_JOBS_MAX / 8; i++) w->jobs_done[i] = (uint8_t)(0xA5 ^ i);
    for (int i = 0; i < WORLD_SHARDS_MAX / 8; i++) w->shards[i] = (uint8_t)(0x0F + i);
    for (int i = 0; i < WORLD_DOORS_MAX / 8; i++) w->doors[i] = (uint8_t)(0xF0 - i);
    w->job = JB_HALCYON;
    w->heat = 55;
    w->credits = 1234567;
    w->term_drained = 0x8000000Bu;
    w->term_day = 76;
    w->billboard_rep_given = 1;
    return a;
}

/* a version 2 save as build 22 wrote it (meta.c before B23): the numbers of v3_full */
static const uint8_t k_v2_image[64] = {
    0x43, 0x4F, 0x44, 0x4D, 0x02, 0x00, 0x00, 0x00, 0xE1, 0x10, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00,
    0x05, 0x00, 0x00, 0x00, 0x06, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0xB6, 0x03, 0x00, 0x00,
    0x1C, 0x0C, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0x00,
    0x00, 0x01, 0x02, 0x03, 0x00, 0x01, 0x02, 0x03, 0x00, 0x01, 0x02, 0x03, 0x66, 0x97, 0xA8, 0x89,
};

TEST(meta_v3_roundtrip_keeps_the_city) {
    MetaState a = v3_full(), b;
    uint8_t buf[META_BYTES];
    EXPECT_EQ(META_VERSION, 3);
    EXPECT_EQ(META_BYTES, 144);
    EXPECT_EQ(meta_serialize(&a, buf, sizeof(buf)), META_BYTES);
    memset(&b, 0x55, sizeof(b));
    EXPECT_EQ(meta_deserialize(&b, buf, META_BYTES), META_LOAD_OK);
    EXPECT(memcmp(&a, &b, sizeof(a)) == 0);
    EXPECT_EQ(b.city.credits, 1234567);
    EXPECT_EQ(b.city.job, JB_HALCYON);
    EXPECT_EQ(b.city.term_drained, 0x8000000Bu);
    EXPECT_EQ(b.city.term_day, 76);
    EXPECT_EQ(b.city.billboard_rep_given, 1);
    EXPECT_EQ(meta_serialize(&a, buf, META_BYTES - 1), 0);
}

TEST(meta_v3_layout_is_the_documented_one) {
    MetaState a = v3_full();
    uint8_t buf[META_BYTES];
    meta_serialize(&a, buf, sizeof(buf));
    EXPECT(memcmp(buf, "CODM", 4) == 0);
    EXPECT_EQ(buf[4], 3);
    EXPECT(memcmp(buf + 8, k_v2_image + 8, 52) == 0);            /* bytes 8..59 as in version 2 */
    EXPECT_EQ(buf[60] | buf[61] << 8, 1234);                      /* minute */
    EXPECT_EQ(buf[62] | buf[63] << 8, 77);                        /* day */
    EXPECT_EQ(buf[64] | buf[65] << 8, 17);                        /* frac */
    EXPECT_EQ((int8_t)buf[66], -100);                             /* rep jackals .. street */
    EXPECT_EQ((int8_t)buf[69], -7);
    EXPECT_EQ(buf[70], a.city.flags[0]);                          /* 32 flag bytes */
    EXPECT_EQ(buf[101], a.city.flags[31]);
    EXPECT_EQ(buf[102], a.city.jobs_done[0]);                     /* 8 done bytes */
    EXPECT_EQ(buf[110], a.city.shards[0]);                        /* 4 shard bytes */
    EXPECT_EQ(buf[114], a.city.doors[0]);                         /* 4 door bytes */
    EXPECT_EQ((int16_t)(buf[118] | buf[119] << 8), JB_HALCYON);   /* active job */
    EXPECT_EQ((uint32_t)(buf[120] | buf[121] << 8 | buf[122] << 16 | (uint32_t)buf[123] << 24), 1234567);   /* credits */
    EXPECT_EQ(buf[124], 55);                                      /* heat */
    EXPECT_EQ(buf[125], 0x0B);                                    /* terminals drained */
    EXPECT_EQ(buf[128], 0x80);
    EXPECT_EQ(buf[129] | buf[130] << 8, 76);                      /* their day */
    EXPECT_EQ(buf[131], 1);                                       /* billboard */
    for (int i = 132; i < 140; i++) EXPECT_EQ(buf[i], 0);         /* reserved */
    uint32_t h = v3_fnv(buf, 140);
    EXPECT(buf[140] == (uint8_t)h && buf[143] == (uint8_t)(h >> 24));
}

TEST(meta_v2_save_loads_with_a_fresh_city) {
    MetaState m, want = v3_full();
    memset(&m, 0x55, sizeof(m));
    EXPECT_EQ(meta_deserialize(&m, k_v2_image, sizeof(k_v2_image)), META_LOAD_MIGRATED);
    EXPECT_EQ(m.total_kills, 4321); EXPECT_EQ(m.runs, 17); EXPECT_EQ(m.wins, 5); EXPECT_EQ(m.best_depth, 6);
    EXPECT_EQ(m.unlocks, META_UNLOCK_OD_START);
    EXPECT_EQ(m.data, 950); EXPECT_EQ(m.data_total, 3100); EXPECT_EQ(m.infil_runs, 4); EXPECT_EQ(m.infil_wins, 2);
    EXPECT_EQ(m.best_infil, 7);
    EXPECT(memcmp(m.upg, want.upg, META_UPG_SLOTS) == 0);
    CityWorld fresh;
    world_fresh(&fresh);
    EXPECT(memcmp(&m.city, &fresh, sizeof(fresh)) == 0);
    EXPECT_EQ(m.city.job, -1);
    EXPECT_EQ(m.city.minute, 8 * 60);
    uint8_t v3[META_BYTES];                                       /* the next save is version 3 */
    EXPECT_EQ(meta_serialize(&m, v3, sizeof(v3)), META_BYTES);
    MetaState n;
    EXPECT_EQ(meta_deserialize(&n, v3, META_BYTES), META_LOAD_OK);
    EXPECT(memcmp(&m, &n, sizeof(m)) == 0);
    uint8_t bad[64];                                              /* a v2 image with a flipped bit: fresh */
    memcpy(bad, k_v2_image, 64);
    bad[30] ^= 4;
    EXPECT_EQ(meta_deserialize(&m, bad, 64), META_LOAD_FRESH);
}

TEST(meta_v1_save_still_migrates_into_v3) {
    uint8_t v1[META_V1_BYTES];
    memcpy(v1, "CODM", 4);
    v3_put32(v1 + 4, 1); v3_put32(v1 + 8, 99); v3_put32(v1 + 12, 4); v3_put32(v1 + 16, 1); v3_put32(v1 + 20, 3); v3_put32(v1 + 24, 0);
    v3_put32(v1 + 28, v3_fnv(v1, 28));
    MetaState m;
    EXPECT_EQ(meta_deserialize(&m, v1, META_V1_BYTES), META_LOAD_MIGRATED);
    EXPECT_EQ(m.total_kills, 99);
    EXPECT_EQ(m.runs, 4);
    EXPECT_EQ(m.city.job, -1);
    EXPECT_EQ(m.city.minute, 8 * 60);
}

TEST(meta_v3_every_bit_flip_gives_a_fresh_state) {
    MetaState a = v3_full(), b, fresh;
    meta_fresh(&fresh);
    uint8_t buf[META_BYTES], bad[META_BYTES];
    meta_serialize(&a, buf, sizeof(buf));
    int accepted = 0;
    for (int i = 0; i < META_BYTES * 8; i++) {
        memcpy(bad, buf, sizeof(buf));
        bad[i / 8] ^= (uint8_t)(1u << (i % 8));
        accepted += meta_deserialize(&b, bad, META_BYTES) != META_LOAD_FRESH || memcmp(&b, &fresh, sizeof(b)) != 0;
    }
    EXPECT_EQ(accepted, 0);
    EXPECT_EQ(meta_deserialize(&b, buf, META_BYTES - 1), META_LOAD_FRESH);
    EXPECT_EQ(meta_deserialize(&b, buf, 64), META_LOAD_FRESH);    /* v3 bytes cut to v2 size */
    buf[4] = 4;                                                   /* a newer version with a good checksum */
    v3_reseal(buf);
    EXPECT_EQ(meta_deserialize(&b, buf, META_BYTES), META_LOAD_FRESH);
    EXPECT(memcmp(&b, &fresh, sizeof(b)) == 0);
}

TEST(meta_v3_out_of_range_city_values_are_repaired) {
    MetaState a = v3_full(), b;
    uint8_t buf[META_BYTES];
    meta_serialize(&a, buf, sizeof(buf));
    buf[60] = 0xFF; buf[61] = 0xFF;                               /* minute 65535 */
    buf[66] = (uint8_t)(int8_t)-128;                              /* rep below -100 */
    buf[118] = 99; buf[119] = 0;                                  /* job index past the table */
    buf[123] = 0x80;                                              /* negative credits */
    v3_reseal(buf);
    EXPECT_EQ(meta_deserialize(&b, buf, META_BYTES), META_LOAD_OK);
    EXPECT(b.city.minute < 1440);
    EXPECT_EQ(b.city.rep[FAC_JACKALS], -100);
    EXPECT_EQ(b.city.job, -1);
    EXPECT_EQ(b.city.credits, 0);
}

/* ------------------------------------------------------------------ a small fake Memory Stick */

#define V3FS_FILES 6
typedef struct { char name[V3FS_FILES][16]; uint8_t data[V3FS_FILES][256]; int len[V3FS_FILES]; } V3Fs;
static V3Fs s_v3;
static int v3_find(const char *n) {
    for (int i = 0; i < V3FS_FILES; i++) if (s_v3.len[i] >= 0 && strcmp(s_v3.name[i], n) == 0) return i;
    return -1;
}
static int v3_read(void *c, const char *n, uint8_t *b, int cap) {
    (void)c;
    int i = v3_find(n);
    if (i < 0) return -1;
    int k = s_v3.len[i] < cap ? s_v3.len[i] : cap;
    memcpy(b, s_v3.data[i], (size_t)k);
    return k;
}
static int v3_write(void *c, const char *n, const uint8_t *b, int len) {
    (void)c;
    int i = v3_find(n);
    for (int k = 0; i < 0 && k < V3FS_FILES; k++) if (s_v3.len[k] < 0) i = k;
    if (i < 0 || len > 256) return -1;
    snprintf(s_v3.name[i], sizeof(s_v3.name[i]), "%s", n);
    memcpy(s_v3.data[i], b, (size_t)len);
    s_v3.len[i] = len;
    return len;
}
static int v3_remove(void *c, const char *n) { (void)c; int i = v3_find(n); if (i < 0) return -1; s_v3.len[i] = -1; return 0; }
static int v3_rename(void *c, const char *a, const char *b) {
    (void)c;
    if (v3_find(b) >= 0) return -1;
    int i = v3_find(a);
    if (i < 0) return -1;
    snprintf(s_v3.name[i], sizeof(s_v3.name[i]), "%s", b);
    return 0;
}
static MetaIo v3_io(void) {
    memset(&s_v3, 0, sizeof(s_v3));
    for (int i = 0; i < V3FS_FILES; i++) s_v3.len[i] = -1;
    MetaIo io = { &s_v3, v3_read, v3_write, v3_remove, v3_rename };
    return io;
}

TEST(meta_v3_corrupt_save_falls_back_to_the_backup) {
    MetaIo io = v3_io();
    MetaState a = v3_full(), b = v3_full(), c;
    b.city.day = 78;                                              /* the newer save */
    b.city.credits = 5;
    EXPECT_EQ(meta_store_save(&io, &a), META_BYTES);
    EXPECT_EQ(meta_store_save(&io, &b), META_BYTES);              /* a is now meta.bak */
    int i = v3_find(META_SAV);
    EXPECT(i >= 0);
    s_v3.data[i][100] ^= 0x10;                                    /* a flag byte of meta.sav breaks */
    int mig = 7;
    EXPECT_EQ(meta_store_load(&io, &c, &mig), META_FROM_BAK);
    EXPECT_EQ(mig, 0);
    EXPECT(memcmp(&c, &a, sizeof(c)) == 0);
    EXPECT(v3_find(META_BAD) >= 0);                               /* the broken file is kept */
    EXPECT_EQ(meta_store_save(&io, &c), META_BYTES);              /* the next save repairs it */
    MetaState d;
    EXPECT_EQ(meta_store_load(&io, &d, &mig), META_FROM_SAV);
    EXPECT(memcmp(&d, &a, sizeof(d)) == 0);
}

TEST(meta_v2_file_on_the_card_loads_and_is_rewritten_as_v3) {
    MetaIo io = v3_io();
    v3_write(&s_v3, META_SAV, k_v2_image, 64);
    MetaState m;
    int mig = 0;
    EXPECT_EQ(meta_store_load(&io, &m, &mig), META_FROM_SAV);
    EXPECT_EQ(mig, 1);
    EXPECT_EQ(m.data, 950);
    m.city.credits = 12;
    EXPECT_EQ(meta_store_save(&io, &m), META_BYTES);
    EXPECT_EQ(s_v3.len[v3_find(META_SAV)], META_BYTES);
    EXPECT_EQ(s_v3.len[v3_find(META_BAK)], 64);                   /* the old v2 file is the backup */
    MetaState n;
    EXPECT_EQ(meta_store_load(&io, &n, &mig), META_FROM_SAV);
    EXPECT_EQ(mig, 0);
    EXPECT_EQ(n.city.credits, 12);
}
