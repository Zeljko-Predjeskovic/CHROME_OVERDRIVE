/* The hideout, DATA, permanent upgrades and the save (B21, H1-H24 in docs/HUB_SPEC.md):
 * save format version 2 and the migration of version 1, the safe write order on a fake Memory
 * Stick, the earning rules, upgrade costs and their effects at the start of a run, the stations
 * and the flow title -> hub -> run / infiltration -> hub. */
#include <math.h>
#include <string.h>
#include "test.h"
#include "game/game.h"
#include "run/meta_store.h"
#include "combat/weapons.h"
#include "audio/synth.h"

static Game s_g;
static Actor *pl(void) { return &s_g.cb.a[s_g.player]; }
static void idle(int n) { for (int i = 0; i < n; i++) game_update(&s_g, 0, 0, 128, 128); }
static void tap(unsigned b) { game_update(&s_g, b, b, 128, 128); game_update(&s_g, 0, 0, 128, 128); }
static int had_sfx;
static void tap_sfx(unsigned b, int id) {
    game_update(&s_g, b, b, 128, 128);
    had_sfx = 0;
    for (int i = 0; i < s_g.nsfx; i++) had_sfx |= s_g.sfx[i] == id;
    game_update(&s_g, 0, 0, 128, 128);
}
static void kill_all(void) {
    for (int i = 0; i < s_g.cb.n; i++)
        if (i != s_g.player && s_g.cb.a[i].alive) s_g.cb.a[i].hp = 0, s_g.cb.a[i].alive = 0;
}
static void die(void) { pl()->hp = 0; pl()->alive = 0; idle(1); }
static void to_hub(uint32_t seed) { game_init(&s_g); hub_enter(&s_g, seed); }
static void stand_at(int station) {
    const HubStation *st = &g_hub_stations[station];
    pl()->x = st->x; pl()->y = st->y + st->bd / 2 + 12;
    idle(1);
}

static uint32_t fnv(const uint8_t *p, int n) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; }
    return h;
}
static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static void v1_save(uint8_t *b, uint32_t kills, uint32_t runs, uint32_t wins, uint32_t depth, uint32_t unl) {
    memcpy(b, "CODM", 4);
    put32(b + 4, 1); put32(b + 8, kills); put32(b + 12, runs); put32(b + 16, wins); put32(b + 20, depth); put32(b + 24, unl);
    put32(b + 28, fnv(b, 28));
}
static MetaState full_meta(void) {
    MetaState a;
    meta_fresh(&a);
    a.total_kills = 123456; a.runs = 7; a.wins = 2; a.best_depth = 4; a.unlocks = META_UNLOCK_OD_START;
    a.data = 777; a.data_total = 4321; a.infil_runs = 5; a.infil_wins = 3; a.best_infil = 8;
    for (int k = 0; k < META_UPG_SLOTS; k++) a.upg[k] = (uint8_t)(k % 4);
    return a;
}

/* ------------------------------------------------------------------ save format (H14-H17) */

TEST(hub_meta_v3_roundtrip_keeps_every_field) {   /* B23: version 3 (CITY_SPEC C23, tests/test_meta_v3.c) */
    MetaState a = full_meta(), b;
    uint8_t buf[META_BYTES];
    EXPECT_EQ(META_BYTES, 144);
    EXPECT_EQ(meta_serialize(&a, buf, sizeof(buf)), META_BYTES);
    EXPECT(memcmp(buf, "CODM", 4) == 0);
    EXPECT_EQ(buf[4], 3);
    uint32_t h = fnv(buf, META_BYTES - 4);             /* checksum: FNV-1a of every byte before it */
    EXPECT(buf[META_BYTES - 4] == (uint8_t)h && buf[META_BYTES - 1] == (uint8_t)(h >> 24));
    memset(&b, 0x55, sizeof(b));
    EXPECT_EQ(meta_deserialize(&b, buf, META_BYTES), META_LOAD_OK);
    EXPECT(memcmp(&a, &b, sizeof(a)) == 0);
}

TEST(hub_meta_v1_save_migrates_without_losing_anything) {
    uint8_t v1[META_V1_BYTES];
    v1_save(v1, 345, 12, 3, 5, META_UNLOCK_OD_START);
    MetaState m;
    memset(&m, 0x55, sizeof(m));
    EXPECT_EQ(meta_deserialize(&m, v1, META_V1_BYTES), META_LOAD_MIGRATED);
    EXPECT_EQ(m.total_kills, 345); EXPECT_EQ(m.runs, 12); EXPECT_EQ(m.wins, 3);
    EXPECT_EQ(m.best_depth, 5); EXPECT_EQ(m.unlocks, META_UNLOCK_OD_START);
    EXPECT_EQ(m.data + m.data_total + m.infil_runs + m.infil_wins + m.best_infil, 0);
    for (int k = 0; k < META_UPG_SLOTS; k++) EXPECT_EQ(m.upg[k], 0);
    uint8_t v2[META_BYTES];                            /* written again: the current version, same fields */
    EXPECT_EQ(meta_serialize(&m, v2, sizeof(v2)), META_BYTES);
    MetaState n;
    EXPECT_EQ(meta_deserialize(&n, v2, META_BYTES), META_LOAD_OK);
    EXPECT(memcmp(&m, &n, sizeof(m)) == 0);
}

TEST(hub_meta_every_bit_flip_and_wrong_length_gives_a_fresh_state) {
    MetaState a = full_meta(), b, fresh;
    meta_fresh(&fresh);
    uint8_t buf[META_BYTES], bad[META_BYTES], v1[META_V1_BYTES], bad1[META_V1_BYTES];
    meta_serialize(&a, buf, sizeof(buf));
    v1_save(v1, 9, 1, 0, 2, 0);
    int accepted = 0;
    for (int i = 0; i < META_BYTES * 8; i++) {
        memcpy(bad, buf, sizeof(buf));
        bad[i / 8] ^= (uint8_t)(1u << (i % 8));
        accepted += meta_deserialize(&b, bad, META_BYTES) != META_LOAD_FRESH || memcmp(&b, &fresh, sizeof(b)) != 0;
    }
    for (int i = 0; i < META_V1_BYTES * 8; i++) {
        memcpy(bad1, v1, sizeof(v1));
        bad1[i / 8] ^= (uint8_t)(1u << (i % 8));
        accepted += meta_deserialize(&b, bad1, META_V1_BYTES) != META_LOAD_FRESH;
    }
    EXPECT_EQ(accepted, 0);
    EXPECT_EQ(meta_deserialize(&b, buf, META_BYTES - 1), META_LOAD_FRESH);
    EXPECT_EQ(meta_deserialize(&b, buf, META_V1_BYTES), META_LOAD_FRESH);   /* v3 bytes cut to v1 size */
    uint8_t v1as2[META_BYTES];                         /* a v1 buffer padded to the save size is no save */
    memset(v1as2, 0, sizeof(v1as2));
    memcpy(v1as2, v1, sizeof(v1));
    EXPECT_EQ(meta_deserialize(&b, v1as2, META_BYTES), META_LOAD_FRESH);
    buf[4] = 4;                                        /* a newer version with a good checksum */
    put32(buf + META_BYTES - 4, fnv(buf, META_BYTES - 4));
    EXPECT_EQ(meta_deserialize(&b, buf, META_BYTES), META_LOAD_FRESH);
    EXPECT(memcmp(&b, &fresh, sizeof(b)) == 0);
}

TEST(hub_meta_infiltration_counts_and_keeps_the_best_score) {
    MetaState m;
    meta_fresh(&m);
    meta_end_infil(&m, 4, 0, 3);
    meta_end_infil(&m, 6, 1, 7);
    meta_end_infil(&m, 1, 0, 5);
    EXPECT_EQ(m.infil_runs, 3);
    EXPECT_EQ(m.infil_wins, 1);
    EXPECT_EQ(m.best_infil, 7);
    EXPECT_EQ(m.total_kills, 11);
    EXPECT_EQ(m.runs, 0);                              /* runs are the RUN mode's */
    EXPECT_EQ(meta_end_infil(&m, META_UNLOCK_KILLS, 0, 0), META_UNLOCK_OD_START);   /* kills count for R35 */
}

/* ------------------------------------------------------------------ fake Memory Stick (H18-H20) */

#define FS_FILES 6
typedef struct {
    char name[FS_FILES][16];
    uint8_t data[FS_FILES][256];
    int len[FS_FILES];             /* -1 = no file */
    int fail_write_of;             /* index into k_names + 1 of a file whose write fails, 0 = none */
    int no_rename;
    int writes;
} Fs;
static int fs_find(Fs *f, const char *n) {
    for (int i = 0; i < FS_FILES; i++) if (f->len[i] >= 0 && strcmp(f->name[i], n) == 0) return i;
    return -1;
}
static int fs_read(void *c, const char *n, uint8_t *b, int cap) {
    Fs *f = c; int i = fs_find(f, n);
    if (i < 0) return -1;
    int k = f->len[i] < cap ? f->len[i] : cap;
    memcpy(b, f->data[i], (size_t)k);
    return k;
}
static int fs_put(Fs *f, const char *n, const uint8_t *b, int len) {
    int i = fs_find(f, n);
    for (int k = 0; i < 0 && k < FS_FILES; k++) if (f->len[k] < 0) i = k;
    if (i < 0 || len > 256) return -1;
    snprintf(f->name[i], sizeof(f->name[i]), "%s", n);
    memcpy(f->data[i], b, (size_t)len);
    f->len[i] = len;
    return len;
}
static const char *const k_names[] = { META_SAV, META_TMP, META_BAK, META_BAD };
static int fs_write(void *c, const char *n, const uint8_t *b, int len) {
    Fs *f = c;
    f->writes++;
    if (f->fail_write_of && strcmp(k_names[f->fail_write_of - 1], n) == 0) return -1;
    return fs_put(f, n, b, len);
}
static int fs_remove(void *c, const char *n) { Fs *f = c; int i = fs_find(f, n); if (i < 0) return -1; f->len[i] = -1; return 0; }
static int fs_rename(void *c, const char *a, const char *b) {
    Fs *f = c;
    if (f->no_rename || fs_find(f, b) >= 0) return -1;   /* like FAT: the target must not exist */
    int i = fs_find(f, a);
    if (i < 0) return -1;
    snprintf(f->name[i], sizeof(f->name[i]), "%s", b);
    return 0;
}
static Fs s_fs;
static MetaIo fs_io(void) {
    memset(&s_fs, 0, sizeof(s_fs));
    for (int i = 0; i < FS_FILES; i++) s_fs.len[i] = -1;
    MetaIo io = { &s_fs, fs_read, fs_write, fs_remove, fs_rename };
    return io;
}
static int fs_has(const char *n) { return fs_find(&s_fs, n) >= 0; }

TEST(hub_store_save_then_load_and_no_temp_file_left) {
    MetaIo io = fs_io();
    MetaState a = full_meta(), b;
    int mig = 9;
    EXPECT_EQ(meta_store_load(&io, &b, &mig), META_FROM_FRESH);   /* empty card */
    EXPECT_EQ(mig, 0);
    EXPECT(!fs_has(META_BAD));
    EXPECT_EQ(meta_store_save(&io, &a), META_BYTES);
    EXPECT(fs_has(META_SAV));
    EXPECT(!fs_has(META_TMP));
    EXPECT_EQ(meta_store_load(&io, &b, &mig), META_FROM_SAV);
    EXPECT(memcmp(&a, &b, sizeof(a)) == 0);
}

TEST(hub_store_second_save_keeps_the_first_as_backup) {
    MetaIo io = fs_io();
    MetaState a = full_meta(), b = full_meta(), c;
    b.data = 1;
    meta_store_save(&io, &a);
    meta_store_save(&io, &b);
    EXPECT(fs_has(META_BAK));
    uint8_t buf[256];
    int n = fs_read(&s_fs, META_BAK, buf, sizeof(buf));
    EXPECT_EQ(n, META_BYTES);
    EXPECT_EQ(meta_deserialize(&c, buf, n), META_LOAD_OK);
    EXPECT_EQ(c.data, 777);
    EXPECT_EQ(meta_store_load(&io, &c, 0), META_FROM_SAV);
    EXPECT_EQ(c.data, 1);
}

TEST(hub_store_corrupt_save_loads_the_backup_and_keeps_the_broken_file) {
    MetaIo io = fs_io();
    MetaState a = full_meta(), b = full_meta(), c;
    b.data = 1;
    meta_store_save(&io, &a);
    meta_store_save(&io, &b);
    int i = fs_find(&s_fs, META_SAV);
    s_fs.data[i][20] ^= 0x10;                          /* a bad sector */
    uint8_t broken[META_BYTES];
    memcpy(broken, s_fs.data[i], META_BYTES);
    EXPECT_EQ(meta_store_load(&io, &c, 0), META_FROM_BAK);
    EXPECT_EQ(c.data, 777);                            /* one purchase / run older, not empty */
    uint8_t buf[256];
    EXPECT_EQ(fs_read(&s_fs, META_BAD, buf, sizeof(buf)), META_BYTES);
    EXPECT(memcmp(buf, broken, META_BYTES) == 0);
    EXPECT_EQ(meta_store_save(&io, &c), META_BYTES);   /* the next save repairs meta.sav */
    EXPECT_EQ(meta_store_load(&io, &c, 0), META_FROM_SAV);
    EXPECT(fs_has(META_BAD));                          /* the broken copy stays for the player */
}

TEST(hub_store_corrupt_save_without_backup_is_fresh_but_kept) {
    MetaIo io = fs_io();
    uint8_t junk[40];
    memset(junk, 0xAB, sizeof(junk));
    fs_put(&s_fs, META_SAV, junk, sizeof(junk));
    MetaState c, fresh;
    meta_fresh(&fresh);
    EXPECT_EQ(meta_store_load(&io, &c, 0), META_FROM_FRESH);
    EXPECT(memcmp(&c, &fresh, sizeof(c)) == 0);
    uint8_t buf[256];
    EXPECT_EQ(fs_read(&s_fs, META_BAD, buf, sizeof(buf)), 40);
    EXPECT(fs_has(META_SAV));                          /* nothing deleted by a load */
}

TEST(hub_store_power_loss_between_remove_and_rename_loads_the_new_save) {
    MetaIo io = fs_io();
    MetaState a = full_meta(), b = full_meta(), c;
    b.data = 5;
    meta_store_save(&io, &a);
    uint8_t buf[META_BYTES];
    meta_serialize(&b, buf, sizeof(buf));
    fs_put(&s_fs, META_TMP, buf, META_BYTES);          /* the state of the card after the remove */
    uint8_t old[META_BYTES];
    meta_serialize(&a, old, sizeof(old));
    fs_put(&s_fs, META_BAK, old, META_BYTES);
    fs_remove(&s_fs, META_SAV);
    EXPECT_EQ(meta_store_load(&io, &c, 0), META_FROM_TMP);
    EXPECT_EQ(c.data, 5);
    EXPECT(!fs_has(META_BAD));                         /* a missing meta.sav is not corrupt */
}

TEST(hub_store_refused_rename_still_saves) {
    MetaIo io = fs_io();
    MetaState a = full_meta(), b = full_meta(), c;
    b.data = 3;
    meta_store_save(&io, &a);
    s_fs.no_rename = 1;
    EXPECT_EQ(meta_store_save(&io, &b), META_BYTES);
    EXPECT_EQ(meta_store_load(&io, &c, 0), META_FROM_SAV);
    EXPECT_EQ(c.data, 3);
    EXPECT(!fs_has(META_TMP));
}

TEST(hub_store_failed_write_leaves_the_old_save) {
    MetaIo io = fs_io();
    MetaState a = full_meta(), b = full_meta(), c;
    b.data = 3;
    meta_store_save(&io, &a);
    s_fs.fail_write_of = 2;                            /* meta.tmp cannot be written (card full) */
    EXPECT(meta_store_save(&io, &b) < 0);
    EXPECT_EQ(meta_store_load(&io, &c, 0), META_FROM_SAV);
    EXPECT_EQ(c.data, 777);
}

TEST(hub_store_version_1_on_the_card_migrates_and_the_backup_keeps_it) {
    MetaIo io = fs_io();
    uint8_t v1[META_V1_BYTES];
    v1_save(v1, 50, 4, 1, 3, META_UNLOCK_OD_START);
    fs_put(&s_fs, META_SAV, v1, META_V1_BYTES);
    MetaState m;
    int mig = 0;
    EXPECT_EQ(meta_store_load(&io, &m, &mig), META_FROM_SAV);
    EXPECT_EQ(mig, 1);
    EXPECT_EQ(m.total_kills, 50);
    EXPECT(!fs_has(META_BAD));
    m.data = 10;
    EXPECT_EQ(meta_store_save(&io, &m), META_BYTES);
    uint8_t buf[256];
    EXPECT_EQ(fs_read(&s_fs, META_BAK, buf, sizeof(buf)), META_V1_BYTES);   /* the old file, as it was */
    EXPECT(memcmp(buf, v1, META_V1_BYTES) == 0);
    EXPECT_EQ(fs_read(&s_fs, META_SAV, buf, sizeof(buf)), META_BYTES);
}

/* ------------------------------------------------------------------ upgrades (H9-H12) */

TEST(hub_upgrades_have_rising_costs_and_a_modest_total) {
    EXPECT(HUB_UPG_COUNT >= 8 && HUB_UPG_COUNT <= META_UPG_SLOTS);
    int total = 0;
    for (int k = 0; k < HUB_UPG_COUNT; k++) {
        const HubUpgradeDef *d = &g_hub_upgrades[k];
        EXPECT(d->name && d->desc && strlen(d->name) <= 18 && strlen(d->desc) <= 40);
        EXPECT(d->tiers >= 1 && d->tiers <= HUB_TIERS_MAX);
        for (int t = 0; t < d->tiers; t++) {
            EXPECT(d->cost[t] > 0);
            if (t > 0) EXPECT(d->cost[t] > d->cost[t - 1]);
            total += d->cost[t];
        }
    }
    EXPECT_EQ(total, 2065);                            /* H11: about 40 runs for everything */
    EXPECT_EQ(hub_tiers_total(), 23);
}

TEST(hub_buy_pays_raises_the_tier_and_stops_at_the_max) {
    MetaState m;
    meta_fresh(&m);
    EXPECT_EQ(hub_upgrade_cost(&m, HUB_UPG_FRAME), 40);
    EXPECT_EQ(hub_buy(&m, HUB_UPG_FRAME), HUB_BUY_NO_DATA);
    EXPECT_EQ(m.upg[HUB_UPG_FRAME], 0);
    m.data = 1000;
    EXPECT_EQ(hub_buy(&m, HUB_UPG_FRAME), HUB_BUY_OK);
    EXPECT_EQ(m.data, 960);
    EXPECT_EQ(m.upg[HUB_UPG_FRAME], 1);
    EXPECT_EQ(hub_upgrade_cost(&m, HUB_UPG_FRAME), 90);
    EXPECT_EQ(hub_buy(&m, HUB_UPG_FRAME), HUB_BUY_OK);
    EXPECT_EQ(hub_buy(&m, HUB_UPG_FRAME), HUB_BUY_OK);
    EXPECT_EQ(m.data, 1000 - 40 - 90 - 150);
    EXPECT_EQ(hub_upgrade_cost(&m, HUB_UPG_FRAME), -1);
    EXPECT_EQ(hub_buy(&m, HUB_UPG_FRAME), HUB_BUY_MAXED);
    EXPECT_EQ(m.data, 1000 - 40 - 90 - 150);
    EXPECT_EQ(hub_buy(&m, -1), HUB_BUY_BAD);
    EXPECT_EQ(hub_buy(&m, HUB_UPG_COUNT), HUB_BUY_BAD);
    EXPECT_EQ(hub_tiers_owned(&m), 3);
    m.data = 99;                                       /* exactly enough */
    EXPECT_EQ(hub_upgrade_cost(&m, HUB_UPG_HAMMER), 100);
    EXPECT_EQ(hub_buy(&m, HUB_UPG_HAMMER), HUB_BUY_NO_DATA);
    m.data = 100;
    EXPECT_EQ(hub_buy(&m, HUB_UPG_HAMMER), HUB_BUY_OK);
    EXPECT_EQ(m.data, 0);
}

/* ------------------------------------------------------------------ DATA (H6-H8) */

TEST(hub_data_rules_for_runs_and_infiltrations) {
    EXPECT_EQ(hub_data_for_run(0, 0, 0, 0), 0);
    EXPECT_EQ(hub_data_for_run(30, 4, 0, 0), 42);      /* kills + 3 per depth */
    EXPECT_EQ(hub_data_for_run(50, 7, 1, 0), 50 + 21 + 50);
    EXPECT_EQ(hub_data_for_run(30, 4, 0, 2), 50);      /* DATA MINER: +10 % per tier, rounded down */
    EXPECT_EQ(hub_data_for_run(-5, -1, 0, 0), 0);
    int r[3] = { RATE_GHOST, RATE_SILENT, RATE_LOUD };
    EXPECT_EQ(hub_infil_score(r, 3), 6);
    int r2[3] = { RATE_GHOST, -1, -1 };
    EXPECT_EQ(hub_infil_score(r2, 3), 3);
    EXPECT_EQ(hub_data_for_infil(3, 9, 4, 1, 0), 30 + 36 + 4 + 30);
    EXPECT_EQ(hub_data_for_infil(1, 2, 0, 0, 1), (10 + 8) * 110 / 100);
    EXPECT_EQ(hub_data_for_infil(0, 0, 0, 0, 0), 0);
}

TEST(hub_run_death_pays_data_and_saves) {
    game_init(&s_g);
    run_start(&s_g, 37);
    s_g.kills = 20;
    s_g.run.depth_max = 3;
    die();
    EXPECT_EQ(s_g.run.phase, RP_DEAD);
    EXPECT_EQ(s_g.run.meta.data, 29);                  /* kept on death */
    EXPECT_EQ(s_g.run.meta.data_total, 29);
    EXPECT_EQ(s_g.run.meta.runs, 1);
    EXPECT(s_g.run.meta_dirty);
    EXPECT_EQ(s_g.hub.sum.kind, HUB_SUM_RUN);
    EXPECT_EQ(s_g.hub.sum.data, 29);
    EXPECT_EQ(s_g.hub.sum.won, 0);
}

/* ------------------------------------------------------------------ effects at the start (H13) */

TEST(hub_upgrades_apply_at_the_start_of_a_run) {
    game_init(&s_g);
    run_start(&s_g, 77);
    int hp0 = pl()->hp_max, ram0 = pl()->ram_max, cr0 = s_g.pf.p.credits, pend0 = s_g.pf.p.pending;
    EXPECT_EQ(pl()->od, 0);
    EXPECT(pl()->gun == weapon_get(WPN_PISTOL)->gun);
    MetaState *m = &s_g.run.meta;
    m->upg[HUB_UPG_FRAME] = 3; m->upg[HUB_UPG_RAM] = 2; m->upg[HUB_UPG_SEED] = 2; m->upg[HUB_UPG_COLDBOOT] = 1;
    m->upg[HUB_UPG_FIELD] = 2; m->upg[HUB_UPG_IMPLANT] = 1; m->upg[HUB_UPG_HAMMER] = 1; m->upg[HUB_UPG_SHOTGUN] = 1;
    run_start(&s_g, 78);
    EXPECT_EQ(pl()->hp_max, hp0 + 30);
    EXPECT_EQ(pl()->hp, pl()->hp_max);
    EXPECT_EQ(pl()->ram_max, ram0 + 4);
    EXPECT_EQ(pl()->ram, pl()->ram_max);
    EXPECT_EQ(s_g.pf.p.credits, cr0 + 80);
    EXPECT_EQ(s_g.pf.p.pending, pend0 + 2);
    EXPECT_EQ(pl()->od, 25 * FX_ONE);
    EXPECT(pl()->melee[1] == weapon_get(WPN_MONO_HAMMER)->melee);
    EXPECT(pl()->gun == weapon_get(WPN_SHOTGUN)->gun);
    EXPECT(s_g.pf.p.weapons_owned & (1u << PW_MELEE2));
    EXPECT(s_g.pf.p.weapons_owned & (1u << PW_RANGED2));
    int installed = 0;
    for (int k = 0; k < SLOT_COUNT; k++) installed += s_g.pf.p.installed[k] != IMP_NONE;
    EXPECT_EQ(installed, 1);
    /* the overdrive of R34 and COLD BOOT add up, never past 100 */
    m->unlocks |= META_UNLOCK_OD_START;
    m->upg[HUB_UPG_COLDBOOT] = 2;
    m->upg[HUB_UPG_IMPLANT] = 0;                       /* the random implant may bring HP of its own */
    run_start(&s_g, 79);
    EXPECT_EQ(pl()->od, 100 * FX_ONE);
    EXPECT_EQ(pl()->hp_max, hp0 + 30);
    pf_apply(&s_g);                                    /* a level-up keeps the bonus (pf_apply adds differences) */
    EXPECT_EQ(pl()->hp_max, hp0 + 30);
}

TEST(hub_upgrades_apply_in_an_infiltration_too) {
    game_init(&s_g);
    sf_start(&s_g, 55);
    int hp0 = pl()->hp_max, ram0 = pl()->ram_max;
    MetaState *m = &s_g.run.meta;
    m->upg[HUB_UPG_FRAME] = 1; m->upg[HUB_UPG_RAM] = 1; m->upg[HUB_UPG_COLDBOOT] = 1; m->upg[HUB_UPG_HAMMER] = 1;
    sf_start(&s_g, 56);
    EXPECT_EQ(pl()->hp_max, hp0 + 10);
    EXPECT_EQ(pl()->ram_max, ram0 + 2);
    EXPECT_EQ(pl()->od, 25 * FX_ONE);
    EXPECT(pl()->melee[1] == weapon_get(WPN_MONO_HAMMER)->melee);
}

TEST(hub_stealth_perks_quieter_dash_and_longer_loop) {
    MetaState m;
    meta_fresh(&m);
    EXPECT(fabsf(hub_perk_dash_noise(&m, SF_NOISE_DASH) - SF_NOISE_DASH) < 0.01f);
    EXPECT_EQ(hub_perk_cam_loop(&m), 0);
    m.upg[HUB_UPG_GHOST] = 2; m.upg[HUB_UPG_LOOP] = 2;
    EXPECT(fabsf(hub_perk_dash_noise(&m, SF_NOISE_DASH) - (SF_NOISE_DASH - 20)) < 0.01f);
    EXPECT_EQ(hub_perk_cam_loop(&m), 10 * 60);
    m.upg[HUB_UPG_MEDIC] = 2;
    EXPECT_EQ(hub_perk_heal_pct(&m), 20);
}

TEST(hub_medic_heals_more_on_a_cleared_area) {
    game_init(&s_g);
    s_g.run.meta.upg[HUB_UPG_MEDIC] = 2;
    run_start(&s_g, 31);
    pl()->hp = 10;
    for (int f = 0; f < 1000 && s_g.run.phase != RP_OPEN && s_g.run.phase != RP_WON; f++) { kill_all(); idle(1); }
    EXPECT_EQ(s_g.run.phase, RP_OPEN);
    EXPECT_EQ(pl()->hp, 10 + pl()->hp_max * (RUN_CLEAR_HEAL_PCT + 20) / 100);
}

/* ------------------------------------------------------------------ the room and its stations (H2-H5) */

TEST(hub_stations_are_found_only_in_reach) {
    for (int k = 0; k < HUB_STATIONS; k++) {
        const HubStation *s = &g_hub_stations[k];
        EXPECT(fabsf(s->x) < HUB_HW && fabsf(s->y) < HUB_HH);
        EXPECT_EQ(hub_station_near(s->x, s->y + s->bd / 2 + 10), k);
        EXPECT_EQ(hub_station_near(s->x + 200, s->y), -1);
    }
    EXPECT_EQ(hub_station_near(HUB_START_X, HUB_START_Y), -1);   /* nothing opens by itself */
}

TEST(hub_title_leads_to_a_quiet_room) {
    to_hub(4242);
    EXPECT_EQ(s_g.mode, GAME_MODE_HUB);
    EXPECT(pl()->alive);
    EXPECT_EQ(game_enemies_alive(&s_g), 0);
    EXPECT_EQ(s_g.hub.screen, HUB_SCR_NONE);           /* no run ended yet: no summary */
    EXPECT(fabsf(pl()->x - HUB_START_X) < 1 && fabsf(pl()->y - HUB_START_Y) < 1);
    for (int i = 0; i < 400; i++) game_update(&s_g, 0, 0, 255, 128);   /* walk into a wall */
    EXPECT(fabsf(pl()->x) <= HUB_HW && fabsf(pl()->y) <= HUB_HH);
    float x = pl()->x, y = pl()->y;
    for (int i = 0; i < 60; i++) game_update(&s_g, 0, 0, 0, 0);
    EXPECT(fabsf(pl()->x - x) + fabsf(pl()->y - y) > 10);   /* and away again */
    for (int i = 0; i < 2000; i++) game_update(&s_g, 0, 0, (i / 97) % 2 ? 0 : 255, (i / 61) % 2 ? 0 : 255);
    EXPECT(fabsf(pl()->x) <= HUB_HW && fabsf(pl()->y) <= HUB_HH);
    for (int k = 0; k < HUB_STATIONS; k++) {           /* never inside a station */
        const HubStation *s = &g_hub_stations[k];
        EXPECT(!(fabsf(pl()->x - s->x) < s->bw / 2 && fabsf(pl()->y - s->y) < s->bd / 2));
    }
}

TEST(hub_mission_terminal_starts_a_run_or_an_infiltration) {
    to_hub(4242);
    tap(PAD_UP);                                       /* not near a station: nothing */
    EXPECT_EQ(s_g.hub.screen, HUB_SCR_NONE);
    stand_at(HUB_ST_MISSION);
    EXPECT_EQ(s_g.hub.near, HUB_ST_MISSION);
    tap_sfx(PAD_UP, SFX_MENU_OK);
    EXPECT(had_sfx);
    EXPECT_EQ(s_g.hub.screen, HUB_SCR_MISSION);
    EXPECT_EQ(s_g.hub.sel, HUB_MIS_RUN);
    float x = pl()->x;
    game_update(&s_g, PAD_RIGHT, 0, 255, 128);         /* a screen stops the walking */
    EXPECT(fabsf(pl()->x - x) < 0.01f);
    tap(PAD_CIRCLE);                                   /* back out */
    EXPECT_EQ(s_g.hub.screen, HUB_SCR_NONE);
    tap(PAD_UP);
    uint32_t seed = hub_mission_seed(&s_g);
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.mode, GAME_MODE_RUN);
    EXPECT_EQ(s_g.run.seed, seed);
    EXPECT_EQ(s_g.run.phase, RP_FIGHT);
    EXPECT_EQ(s_g.hub.missions, 1);

    to_hub(4242);
    stand_at(HUB_ST_MISSION);
    tap(PAD_UP);
    tap_sfx(PAD_DOWN, SFX_MENU_MOVE);
    EXPECT(had_sfx);
    EXPECT_EQ(s_g.hub.sel, HUB_MIS_INFIL);
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.mode, GAME_MODE_STEALTH);
    EXPECT_EQ(s_g.sf.phase, SF_PLAY);

    to_hub(4242);
    stand_at(HUB_ST_MISSION);
    tap(PAD_UP); tap(PAD_UP);                          /* wraps to BACK */
    EXPECT_EQ(s_g.hub.sel, HUB_MIS_BACK);
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.mode, GAME_MODE_HUB);
    EXPECT_EQ(s_g.hub.screen, HUB_SCR_NONE);
}

TEST(hub_two_missions_get_different_seeds) {
    to_hub(4242);
    uint32_t a = hub_mission_seed(&s_g);
    stand_at(HUB_ST_MISSION);
    tap(PAD_UP); tap(PAD_CROSS);
    die();
    idle(RUN_DEAD_FRAMES + 1);
    EXPECT_EQ(s_g.mode, GAME_MODE_HUB);
    EXPECT(hub_mission_seed(&s_g) != a);
}

TEST(hub_fixer_sells_upgrades_for_data) {
    to_hub(4242);
    s_g.run.meta.data = 100;
    stand_at(HUB_ST_FIXER);
    tap(PAD_UP);
    EXPECT_EQ(s_g.hub.screen, HUB_SCR_UPGRADES);
    EXPECT_EQ(s_g.hub.sel, 0);
    s_g.run.meta_dirty = 0;
    tap_sfx(PAD_CROSS, SFX_BUY);                       /* REINFORCED FRAME tier 1: 40 */
    EXPECT(had_sfx);
    EXPECT_EQ(s_g.run.meta.upg[HUB_UPG_FRAME], 1);
    EXPECT_EQ(s_g.run.meta.data, 60);
    EXPECT(s_g.run.meta_dirty);                        /* H19: saved after every purchase */
    s_g.run.meta_dirty = 0;
    tap(PAD_CROSS);                                    /* tier 2 costs 90: too much */
    EXPECT_EQ(s_g.run.meta.upg[HUB_UPG_FRAME], 1);
    EXPECT_EQ(s_g.run.meta.data, 60);
    EXPECT(!s_g.run.meta_dirty);
    EXPECT(s_g.hub.msg != 0);
    for (int k = 0; k < HUB_UPG_COUNT + 3; k++) tap(PAD_DOWN);   /* the list wraps and scrolls */
    EXPECT_EQ(s_g.hub.sel, 3);
    EXPECT(s_g.hub.sel >= s_g.hub.scroll && s_g.hub.sel < s_g.hub.scroll + HUB_UPG_ROWS);
    tap(PAD_UP); tap(PAD_UP); tap(PAD_UP); tap(PAD_UP);
    EXPECT_EQ(s_g.hub.sel, HUB_UPG_COUNT - 1);
    EXPECT(s_g.hub.sel >= s_g.hub.scroll && s_g.hub.sel < s_g.hub.scroll + HUB_UPG_ROWS);
    tap(PAD_CIRCLE);
    EXPECT_EQ(s_g.hub.screen, HUB_SCR_NONE);
}

TEST(hub_records_wall_shows_the_numbers) {
    to_hub(4242);
    s_g.run.meta = full_meta();
    stand_at(HUB_ST_RECORDS);
    tap(PAD_UP);
    EXPECT_EQ(s_g.hub.screen, HUB_SCR_RECORDS);
    char all[512] = "", line[64];
    int k = 0;
    while (hub_records_line(&s_g.run.meta, k, line, sizeof(line))) {
        EXPECT(strlen(line) <= 44);
        strncat(all, line, sizeof(all) - strlen(all) - 2);
        strcat(all, "|");
        k++;
    }
    EXPECT(k >= 6);
    EXPECT(strstr(all, "123456") != 0);                /* kills */
    EXPECT(strstr(all, "8/9") != 0);                   /* best infiltration */
    EXPECT(strstr(all, "4321") != 0);                  /* DATA earned */
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.hub.screen, HUB_SCR_NONE);
}

/* ------------------------------------------------------------------ the flow back (H1, H21-H23) */

TEST(hub_run_death_returns_to_the_hub_with_a_summary) {
    to_hub(4242);
    stand_at(HUB_ST_MISSION);
    tap(PAD_UP); tap(PAD_CROSS);
    s_g.kills = 10;
    die();
    EXPECT_EQ(s_g.run.phase, RP_DEAD);
    idle(RUN_DEAD_FRAMES - 2);
    EXPECT_EQ(s_g.mode, GAME_MODE_RUN);
    idle(2);
    EXPECT_EQ(s_g.mode, GAME_MODE_HUB);
    EXPECT_EQ(s_g.hub.screen, HUB_SCR_SUMMARY);
    EXPECT_EQ(s_g.hub.sum.kind, HUB_SUM_RUN);
    EXPECT_EQ(s_g.hub.sum.kills, 10);
    EXPECT(pl()->alive);
    EXPECT_EQ(pl()->hp, pl()->hp_max);
    EXPECT_EQ(game_enemies_alive(&s_g), 0);
    tap(PAD_CROSS);                                    /* too early */
    EXPECT_EQ(s_g.hub.screen, HUB_SCR_SUMMARY);
    idle(HUB_SUMMARY_MIN);
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.hub.screen, HUB_SCR_NONE);
}

TEST(hub_won_run_returns_to_the_hub_after_the_results) {
    game_init(&s_g);
    run_start(&s_g, 31);
    run_debug_enter(&s_g, runmap_exit(&s_g.run.map));
    s_g.kills = 12;
    for (int f = 0; f < 3000 && s_g.run.phase != RP_WON; f++) { kill_all(); idle(1); }
    EXPECT_EQ(s_g.run.phase, RP_WON);
    EXPECT_EQ(s_g.hub.sum.won, 1);
    EXPECT(s_g.run.meta.data >= 50);
    idle(RUN_WON_MIN);
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.mode, GAME_MODE_HUB);
    EXPECT_EQ(s_g.hub.screen, HUB_SCR_SUMMARY);
    EXPECT_EQ(s_g.run.meta.wins, 1);
}

TEST(hub_infiltration_report_returns_to_the_hub) {
    game_init(&s_g);
    sf_start(&s_g, 55);
    die();
    idle(SF_DEAD_FRAMES);
    EXPECT_EQ(s_g.sf.phase, SF_REPORT);
    EXPECT_EQ(s_g.run.meta.infil_runs, 1);             /* counted once, when the report shows */
    EXPECT_EQ(s_g.hub.sum.kind, HUB_SUM_INFIL);
    EXPECT(s_g.run.meta_dirty);
    idle(SF_SCREEN_MIN);
    tap(PAD_CROSS);
    EXPECT_EQ(s_g.mode, GAME_MODE_HUB);
    EXPECT_EQ(s_g.hub.screen, HUB_SCR_SUMMARY);
    EXPECT_EQ(s_g.run.meta.infil_runs, 1);
    EXPECT(!s_g.to_title);
}

TEST(hub_pause_return_to_hub_needs_two_presses_and_counts_as_a_loss) {
    game_init(&s_g);
    run_start(&s_g, 31);
    s_g.kills = 6;
    tap(PAD_START);
    EXPECT(s_g.paused);
    tap(PAD_TRIANGLE);
    EXPECT_EQ(s_g.mode, GAME_MODE_RUN);
    EXPECT(s_g.hub.abandon_armed);
    tap(PAD_START);                                    /* continue: the question is gone */
    EXPECT(!s_g.paused);
    EXPECT(!s_g.hub.abandon_armed);
    tap(PAD_START);
    tap(PAD_TRIANGLE);
    tap(PAD_TRIANGLE);
    EXPECT_EQ(s_g.mode, GAME_MODE_HUB);
    EXPECT(!s_g.paused);
    EXPECT_EQ(s_g.run.meta.runs, 1);
    EXPECT_EQ(s_g.run.meta.wins, 0);
    EXPECT_EQ(s_g.run.meta.total_kills, 6);
    EXPECT_EQ(s_g.hub.sum.kind, HUB_SUM_RUN);
    EXPECT(s_g.run.meta_dirty);
    /* infiltration: the same, counted once */
    sf_start(&s_g, 57);
    tap(PAD_START); tap(PAD_TRIANGLE); tap(PAD_TRIANGLE);
    EXPECT_EQ(s_g.mode, GAME_MODE_HUB);
    EXPECT_EQ(s_g.run.meta.infil_runs, 1);
    EXPECT_EQ(s_g.run.meta.infil_wins, 0);
    /* on the death screen the run already counted: no second loss */
    run_start(&s_g, 33);
    die();
    tap(PAD_START); tap(PAD_TRIANGLE); tap(PAD_TRIANGLE);
    EXPECT_EQ(s_g.mode, GAME_MODE_HUB);
    EXPECT_EQ(s_g.run.meta.runs, 2);
}

TEST(hub_waves_mode_keeps_its_restart_and_has_no_return) {
    game_init(&s_g);                                   /* autotest and tests: the arena */
    EXPECT_EQ(s_g.mode, GAME_MODE_WAVES);
    tap(PAD_START); tap(PAD_TRIANGLE); tap(PAD_TRIANGLE);
    EXPECT_EQ(s_g.mode, GAME_MODE_WAVES);
}

/* B21 merge: the hideout plays the hub track */
#include "game/music_pick.h"
#include "audio/music.h"
TEST(music_in_the_hideout_is_the_hub_track) {
    static Game g;
    game_init(&g);
    hub_enter(&g, 99);
    EXPECT_EQ(music_pick(&g), MUS_HUB);
}
