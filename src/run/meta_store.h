/* Safe loading and saving of the meta save (B21, H16-H20 in docs/HUB_SPEC.md), without any PSP
 * call: the file operations come in a MetaIo table (core/meta_file.c gives the sceIo ones, the
 * tests an in-memory card). Files next to the EBOOT:
 *   meta.sav  the save          meta.tmp  a new save while it is written
 *   meta.bak  the save before the last write          meta.bad  a corrupt meta.sav, kept
 * Save: write meta.tmp and read it back; copy the good meta.sav to meta.bak; remove meta.sav;
 * rename meta.tmp to meta.sav (if the card refuses the rename: write meta.sav directly - the
 * backup already exists). Load: meta.sav, else meta.tmp (power lost between remove and rename),
 * else meta.bak, else fresh; a meta.sav that exists but is broken is copied to meta.bad first. */
#ifndef RUN_META_STORE_H
#define RUN_META_STORE_H
#include <stdint.h>
#include "run/meta.h"

#define META_SAV "meta.sav"
#define META_TMP "meta.tmp"
#define META_BAK "meta.bak"
#define META_BAD "meta.bad"

typedef struct {
    void *ctx;
    int (*read)(void *ctx, const char *name, uint8_t *buf, int cap);          /* bytes read, < 0 = no file */
    int (*write)(void *ctx, const char *name, const uint8_t *buf, int len);   /* bytes written, < 0 = error */
    int (*remove)(void *ctx, const char *name);                               /* < 0 = error */
    int (*rename)(void *ctx, const char *from, const char *to);              /* < 0 = error */
} MetaIo;

/* where the state came from */
enum { META_FROM_FRESH, META_FROM_SAV, META_FROM_TMP, META_FROM_BAK };

/* fills *m; returns META_FROM_*; *migrated (may be 0) = 1 if it was a version 1 save */
int meta_store_load(const MetaIo *io, MetaState *m, int *migrated);
/* bytes of the save on success, < 0 on error (meta.sav or meta.bak still holds a good save) */
int meta_store_save(const MetaIo *io, const MetaState *m);

#endif
