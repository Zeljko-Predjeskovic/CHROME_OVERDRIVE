/* chrome.pak parser (src/core/pak.c) against tests/data/mini.pak, which tools/sprite_pack builds
 * (tools/sprite_pack/test_pak.py keeps the file current): the C and Python sides agree. */
#include <stdio.h>
#include <string.h>
#include "test.h"
#include "core/pak.h"

#define MINI_MAX (64 * 1024)
static uint8_t __attribute__((aligned(16))) s_buf[MINI_MAX + 16];
static uint8_t __attribute__((aligned(16))) s_work[MINI_MAX + 16];

static uint32_t load_mini(void) {
    FILE *f = fopen("tests/data/mini.pak", "rb");
    if (!f) return 0;
    uint32_t n = (uint32_t)fread(s_buf, 1, MINI_MAX, f);
    fclose(f);
    return n;
}

/* a copy to damage */
static void work_copy(uint32_t n) { memcpy(s_work, s_buf, n); }
/* recompute the checksum so only the damaged field is wrong */
static void reseal(uint32_t n) {
    uint32_t c = pak_checksum(s_work + PAK_HEADER_BYTES, n - PAK_HEADER_BYTES);
    s_work[12] = (uint8_t)c; s_work[13] = (uint8_t)(c >> 8); s_work[14] = (uint8_t)(c >> 16); s_work[15] = (uint8_t)(c >> 24);
}

TEST(pak_opens_the_python_built_fixture) {
    uint32_t n = load_mini();
    EXPECT(n > PAK_HEADER_BYTES);
    Pak p;
    EXPECT_EQ(pak_open(&p, s_buf, n), PAK_OK);
    EXPECT_EQ(p.nsprites, 4);
    EXPECT_EQ(p.npages, 3);
    EXPECT_EQ(p.nframes, 13);
    if (p.npages != 3) return;
    EXPECT_EQ(p.pages[0].fmt, 4);
    EXPECT_EQ(p.pages[0].clut_entries, 16);
    EXPECT_EQ(p.pages[2].fmt, 8);
    EXPECT_EQ(p.pages[2].kind, PAK_PAGE_TEXTURE);
    EXPECT_EQ(p.pages[2].w, 64);
    EXPECT_EQ(pak_clut(&p, 0)[0], 0);                 /* index 0 is transparent */
    EXPECT_EQ(pak_clut(&p, 0)[1] >> 24, 0xFF);        /* ABGR: alpha in the top byte */
    EXPECT(((uintptr_t)pak_pixels(&p, 1) & 15) == 0);
}

TEST(pak_finds_sprites_by_name_and_direction) {
    uint32_t n = load_mini();
    Pak p;
    EXPECT_EQ(pak_open(&p, s_buf, n), PAK_OK);
    const PakSprite *s = pak_find(&p, "player_idle", PAK_DIR_E);
    EXPECT(s != 0);
    if (s) {
        EXPECT_EQ(s->dir, PAK_DIR_E);
        EXPECT_EQ(s->n_frames, 4);
        EXPECT_EQ(s->cell_w, 64); EXPECT_EQ(s->cell_h, 64);
        EXPECT_EQ(s->ax, 32); EXPECT_EQ(s->ay, 58);
        const PakFrame *f = pak_frame(&p, s, 0);
        EXPECT(f != 0);
        if (f) { EXPECT_EQ(f->page, 0); EXPECT_EQ(f->oy + f->h, 59); EXPECT(f->w > 0); }
        const PakFrame *f2 = pak_frame(&p, s, 2);       /* the gun hand from player_anchors.json */
        EXPECT(f2 != 0 && f2->hand == (42 | (33 << 8)));
        EXPECT(pak_frame(&p, s, 4) == 0);
        EXPECT(pak_frame(&p, s, -1) == 0);
    }
    EXPECT(pak_find(&p, "player_idle", PAK_DIR_S) != 0);
    if (pak_find(&p, "player_idle", PAK_DIR_S)) EXPECT_EQ(pak_frame(&p, pak_find(&p, "player_idle", PAK_DIR_S), 0)->hand, PAK_NO_HAND);
    EXPECT(pak_find(&p, "player_idle", PAK_DIR_N) == 0);       /* not drawn: the caller falls back */
    EXPECT(pak_find(&p, "player_idl", PAK_DIR_E) == 0);
    EXPECT(pak_find(&p, "player_idle_e", PAK_DIR_NONE) == 0);
    const PakSprite *fx = pak_find(&p, "fx_hit_spark", PAK_DIR_NONE);
    EXPECT(fx != 0 && (fx->flags & PAK_SF_FX));
    const PakSprite *t = pak_find(&p, "tex_floor_test_a", PAK_DIR_NONE);
    EXPECT(t != 0 && (t->flags & PAK_SF_TEXTURE));
    EXPECT(pak_find(&p, "zzz", PAK_DIR_NONE) == 0);
    EXPECT(pak_find(&p, "aaa", PAK_DIR_NONE) == 0);
}

TEST(pak_rejects_corrupt_and_wrong_files) {
    uint32_t n = load_mini();
    Pak p;
    work_copy(n); s_work[n / 2] ^= 0x5A;
    EXPECT_EQ(pak_open(&p, s_work, n), PAK_ERR_CHECKSUM);
    EXPECT(p.nsprites == 0 && p.base == 0);           /* nothing half-open */
    work_copy(n); s_work[4] = PAK_VERSION + 1;
    EXPECT_EQ(pak_open(&p, s_work, n), PAK_ERR_VERSION);
    work_copy(n); s_work[0] = 'X';
    EXPECT_EQ(pak_open(&p, s_work, n), PAK_ERR_MAGIC);
    EXPECT_EQ(pak_open(&p, s_buf, n - 16), PAK_ERR_SIZE);
    EXPECT_EQ(pak_open(&p, s_buf, 10), PAK_ERR_SHORT);
    EXPECT_EQ(pak_open(&p, s_buf + 4, n - 4), PAK_ERR_ALIGN);
}

TEST(pak_rejects_entries_out_of_range_even_with_a_good_checksum) {
    uint32_t n = load_mini();
    Pak p;
    EXPECT_EQ(pak_open(&p, s_buf, n), PAK_OK);
    if (!p.sprites) return;
    uint32_t osp = (uint32_t)((const uint8_t *)p.sprites - s_buf), ofr = (uint32_t)((const uint8_t *)p.frames - s_buf);
    uint32_t opg = (uint32_t)((const uint8_t *)p.pages - s_buf);
    uint8_t too_many = (uint8_t)(p.nframes - p.sprites[0].first_frame + 1);
    work_copy(n); s_work[osp + 44] = 200; reseal(n);                /* first frame past the table */
    EXPECT_EQ(pak_open(&p, s_work, n), PAK_ERR_RANGE);
    work_copy(n); s_work[osp + 34] = too_many; reseal(n);   /* one frame too many */
    EXPECT_EQ(pak_open(&p, s_work, n), PAK_ERR_RANGE);
    work_copy(n); s_work[ofr + 2] = 250; reseal(n);                 /* frame 0 u beyond its page */
    EXPECT_EQ(pak_open(&p, s_work, n), PAK_ERR_RANGE);
    work_copy(n); s_work[opg + 4] = 48; reseal(n);                  /* page width not a power of two */
    EXPECT_EQ(pak_open(&p, s_work, n), PAK_ERR_RANGE);
    work_copy(n); memset(s_work + osp, 'a', 32); reseal(n);         /* name without its NUL */
    EXPECT_EQ(pak_open(&p, s_work, n), PAK_ERR_RANGE);
    work_copy(n); s_work[osp + 48 + 32] = PAK_DIR_N; reseal(n);     /* player_idle s -> n: order broken */
    EXPECT_EQ(pak_open(&p, s_work, n), PAK_ERR_RANGE);
    work_copy(n); reseal(n);                                        /* resealing alone changes nothing */
    EXPECT_EQ(pak_open(&p, s_work, n), PAK_OK);
}

TEST(pak_checksum_is_adler32) {
    EXPECT_EQ(pak_checksum((const uint8_t *)"Wikipedia", 9), 0x11E60398u);
    EXPECT_EQ(pak_checksum((const uint8_t *)"", 0), 1u);
    static uint8_t big[20000];
    memset(big, 0xFF, sizeof(big));                    /* crosses the 5552-byte modulo step */
    EXPECT_EQ(pak_checksum(big, sizeof(big)), 0x9F51D664u);
}
