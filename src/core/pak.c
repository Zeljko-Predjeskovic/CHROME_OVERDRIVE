/* chrome.pak parser (format: tools/sprite_pack/pak.py). Pure C, host-tested in tests/test_pak.c. */
#include <string.h>
#include "core/pak.h"

_Static_assert(sizeof(PakPage) == 32, "pak page record");
_Static_assert(sizeof(PakSprite) == 48, "pak sprite record");
_Static_assert(sizeof(PakFrame) == 16, "pak frame record");

static uint16_t rd16(const uint8_t *b) { return (uint16_t)(b[0] | (b[1] << 8)); }
static uint32_t rd32(const uint8_t *b) { return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24); }

uint32_t pak_checksum(const uint8_t *d, uint32_t n) {
    uint32_t a = 1, b = 0;
    while (n > 0) {
        uint32_t k = n < 5552 ? n : 5552;   /* largest run without overflow before the modulo */
        n -= k;
        while (k--) { a += *d++; b += a; }
        a %= 65521u; b %= 65521u;
    }
    return (b << 16) | a;
}

const char *pak_error(int code) {
    switch (code) {
    case PAK_OK: return "ok";
    case PAK_ERR_SHORT: return "too short";
    case PAK_ERR_MAGIC: return "not a chrome.pak";
    case PAK_ERR_VERSION: return "wrong version";
    case PAK_ERR_SIZE: return "size mismatch";
    case PAK_ERR_CHECKSUM: return "checksum mismatch";
    case PAK_ERR_RANGE: return "entry out of range";
    case PAK_ERR_ALIGN: return "buffer not aligned";
    case -100: return "no chrome.pak next to the EBOOT";
    case -101: return "out of memory";
    case -102: return "read failed";
    }
    return "?";
}

static int block_ok(uint32_t off, uint32_t bytes, uint32_t size) {
    return off % 16 == 0 && off >= PAK_HEADER_BYTES && off <= size && bytes <= size - off;
}
static int pow2(unsigned v) { return v >= 1 && v <= 512 && (v & (v - 1)) == 0; }

static int check(Pak *p, const uint8_t *b, uint32_t len) {
    if (((uintptr_t)b & 15) != 0) return PAK_ERR_ALIGN;
    if (len < PAK_HEADER_BYTES) return PAK_ERR_SHORT;
    if (memcmp(b, "CHPK", 4) != 0) return PAK_ERR_MAGIC;
    if (rd16(b + 4) != PAK_VERSION || rd16(b + 6) != PAK_HEADER_BYTES) return PAK_ERR_VERSION;
    uint32_t size = rd32(b + 8);
    if (size != len || size % 16) return PAK_ERR_SIZE;
    if (pak_checksum(b + PAK_HEADER_BYTES, size - PAK_HEADER_BYTES) != rd32(b + 12)) return PAK_ERR_CHECKSUM;
    uint32_t npg = rd16(b + 16), nsp = rd16(b + 18), nfr = rd32(b + 20);
    uint32_t opg = rd32(b + 24), osp = rd32(b + 28), ofr = rd32(b + 32);
    if (nfr > size / sizeof(PakFrame)) return PAK_ERR_RANGE;
    if (!block_ok(opg, npg * (uint32_t)sizeof(PakPage), size) || !block_ok(osp, nsp * (uint32_t)sizeof(PakSprite), size) ||
        !block_ok(ofr, nfr * (uint32_t)sizeof(PakFrame), size)) return PAK_ERR_RANGE;
    p->base = b; p->size = size;
    p->pages = (const PakPage *)(b + opg);
    p->sprites = (const PakSprite *)(b + osp);
    p->frames = (const PakFrame *)(b + ofr);
    p->npages = (int)npg; p->nsprites = (int)nsp; p->nframes = nfr;
    for (int i = 0; i < p->npages; i++) {
        const PakPage *g = &p->pages[i];
        if ((g->fmt != 4 && g->fmt != 8) || !pow2(g->w) || !pow2(g->h)) return PAK_ERR_RANGE;
        if (g->pixel_bytes != (uint32_t)g->w * g->h * g->fmt / 8 || !block_ok(g->off_pixels, g->pixel_bytes, size)) return PAK_ERR_RANGE;
        if ((g->clut_entries != 16 && g->clut_entries != 256) || !block_ok(g->off_clut, g->clut_entries * 4u, size)) return PAK_ERR_RANGE;
    }
    for (uint32_t i = 0; i < nfr; i++) {
        const PakFrame *f = &p->frames[i];
        if (f->w == 0) continue;
        if (f->page >= npg || f->u + f->w > p->pages[f->page].w || f->v + f->h > p->pages[f->page].h) return PAK_ERR_RANGE;
    }
    for (int i = 0; i < p->nsprites; i++) {
        const PakSprite *s = &p->sprites[i];
        if (!memchr(s->name, 0, sizeof(s->name)) || s->dir >= PAK_DIRS) return PAK_ERR_RANGE;
        if (s->first_frame > nfr || s->n_frames > nfr - s->first_frame) return PAK_ERR_RANGE;
        if (i > 0) {   /* sorted by (name, dir): the binary search relies on it */
            const PakSprite *q = &p->sprites[i - 1];
            int c = strcmp(q->name, s->name);
            if (c > 0 || (c == 0 && q->dir >= s->dir)) return PAK_ERR_RANGE;
        }
    }
    return PAK_OK;
}

int pak_open(Pak *p, const void *buf, uint32_t len) {
    memset(p, 0, sizeof(*p));
    int r = check(p, (const uint8_t *)buf, len);
    if (r != PAK_OK) memset(p, 0, sizeof(*p));
    return r;
}

const PakSprite *pak_find(const Pak *p, const char *name, int dir) {
    int lo = 0, hi = p->nsprites - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        const PakSprite *s = &p->sprites[mid];
        int c = strncmp(s->name, name, sizeof(s->name));
        if (c == 0) c = (int)s->dir - dir;
        if (c == 0) return s;
        if (c < 0) lo = mid + 1; else hi = mid - 1;
    }
    return 0;
}

const PakFrame *pak_frame(const Pak *p, const PakSprite *s, int i) {
    if (!s || i < 0 || i >= s->n_frames) return 0;
    return &p->frames[s->first_frame + (uint32_t)i];
}

const void *pak_pixels(const Pak *p, int page) {
    return page >= 0 && page < p->npages ? p->base + p->pages[page].off_pixels : 0;
}

const uint32_t *pak_clut(const Pak *p, int page) {
    return page >= 0 && page < p->npages ? (const uint32_t *)(p->base + p->pages[page].off_clut) : 0;
}
