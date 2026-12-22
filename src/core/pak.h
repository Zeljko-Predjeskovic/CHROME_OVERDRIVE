/* chrome.pak (B18): the sprite and texture archive built on the Mac by tools/sprite_pack
 * (format documented in tools/sprite_pack/pak.py). Pure C, no PSP calls: parsed from a memory
 * buffer, host-tested. Everything stays in the buffer; the structs below point into it.
 * Little-endian on both the PSP and the Mac; every block 16-byte aligned. */
#ifndef CORE_PAK_H
#define CORE_PAK_H
#include <stdint.h>

#define PAK_VERSION      1
#define PAK_HEADER_BYTES 64
#define PAK_NAME_MAX     31
#define PAK_NO_HAND      0xFFFF

enum { PAK_OK = 0, PAK_ERR_SHORT = -1, PAK_ERR_MAGIC = -2, PAK_ERR_VERSION = -3, PAK_ERR_SIZE = -4,
       PAK_ERR_CHECKSUM = -5, PAK_ERR_RANGE = -6, PAK_ERR_ALIGN = -7 };
enum { PAK_DIR_NONE, PAK_DIR_S, PAK_DIR_SE, PAK_DIR_E, PAK_DIR_NE, PAK_DIR_N, PAK_DIRS };
enum { PAK_PAGE_ATLAS = 0, PAK_PAGE_TEXTURE = 1 };
enum { PAK_SF_TEXTURE = 1, PAK_SF_FX = 2 };

typedef struct {
    uint8_t fmt, kind;            /* 4 = T4, 8 = T8; PAK_PAGE_* */
    uint16_t clut_entries;        /* 16 or 256, 32-bit ABGR */
    uint16_t w, h;                /* powers of two, <= 512 */
    uint32_t off_pixels, pixel_bytes, off_clut;   /* pixels are swizzled */
    uint8_t reserved[12];
} PakPage;

typedef struct {
    char name[32];                /* NUL padded, without the direction */
    uint8_t dir, flags;           /* PAK_DIR_*, PAK_SF_* */
    uint16_t n_frames;
    uint16_t cell_w, cell_h;
    int16_t ax, ay;               /* anchor in the cell: feet (characters), bottom centre (props) */
    uint32_t first_frame;
} PakSprite;

typedef struct {
    uint16_t page, u, v, w, h;    /* trimmed rectangle on the page; w == 0: empty frame */
    int16_t ox, oy;               /* where the rectangle sits in the cell */
    uint16_t hand;                /* x | y << 8 in the cell: the hand that holds a gun; PAK_NO_HAND */
} PakFrame;

typedef struct {
    const uint8_t *base;
    uint32_t size;
    const PakPage *pages;
    const PakSprite *sprites;
    const PakFrame *frames;
    int npages, nsprites;
    uint32_t nframes;
} Pak;

/* checks everything (magic, version, size, checksum, every offset and index); PAK_OK or PAK_ERR_*.
 * buf must be 16-byte aligned and stay alive as long as the Pak is used. On error *p is zeroed. */
int pak_open(Pak *p, const void *buf, uint32_t len);
const char *pak_error(int code);
uint32_t pak_checksum(const uint8_t *d, uint32_t n);          /* Adler-32 */
/* sprite by name and direction (PAK_DIR_NONE for single images), NULL if missing */
const PakSprite *pak_find(const Pak *p, const char *name, int dir);
const PakFrame *pak_frame(const Pak *p, const PakSprite *s, int i);   /* NULL if i is out of range */
const void *pak_pixels(const Pak *p, int page);
const uint32_t *pak_clut(const Pak *p, int page);
#endif
