/* Safe load / save of the meta save (meta_store.h, H16-H20 in docs/HUB_SPEC.md). Pure C. */
#include <string.h>
#include "run/meta_store.h"

#define FILE_MAX (META_BYTES * 2)      /* a longer file is not ours: deserialize rejects it */

static int read_meta(const MetaIo *io, const char *name, MetaState *m, int *migrated, int *exists) {
    uint8_t buf[FILE_MAX];
    int n = io->read(io->ctx, name, buf, sizeof(buf));
    if (exists) *exists = n >= 0;
    int r = meta_deserialize(m, buf, n > 0 ? n : 0);
    if (migrated) *migrated = r == META_LOAD_MIGRATED;
    return r != META_LOAD_FRESH;
}

/* copies a file byte for byte; returns its length, < 0 if there is none or the write failed */
static int copy_file(const MetaIo *io, const char *from, const char *to) {
    uint8_t buf[FILE_MAX];
    int n = io->read(io->ctx, from, buf, sizeof(buf));
    if (n < 0) return n;
    return io->write(io->ctx, to, buf, n) == n ? n : -1;
}

int meta_store_load(const MetaIo *io, MetaState *m, int *migrated) {
    int mig = 0, exists = 0;
    if (migrated) *migrated = 0;
    if (read_meta(io, META_SAV, m, &mig, &exists)) { if (migrated) *migrated = mig; return META_FROM_SAV; }
    if (exists) copy_file(io, META_SAV, META_BAD);   /* H20: the broken file stays for the player */
    if (read_meta(io, META_TMP, m, &mig, 0)) { if (migrated) *migrated = mig; return META_FROM_TMP; }
    if (read_meta(io, META_BAK, m, &mig, 0)) { if (migrated) *migrated = mig; return META_FROM_BAK; }
    meta_fresh(m);
    return META_FROM_FRESH;
}

int meta_store_save(const MetaIo *io, const MetaState *m) {
    uint8_t buf[META_BYTES];
    int len = meta_serialize(m, buf, sizeof(buf));
    /* 1. the new save into meta.tmp, read back: only a good copy goes on */
    if (io->write(io->ctx, META_TMP, buf, len) != len) { io->remove(io->ctx, META_TMP); return -1; }
    MetaState check;
    if (!read_meta(io, META_TMP, &check, 0, 0) || memcmp(&check, m, sizeof(check)) != 0) {
        io->remove(io->ctx, META_TMP);
        return -2;
    }
    /* 2. the old save (if it is a good one) becomes the backup */
    MetaState old;
    if (read_meta(io, META_SAV, &old, 0, 0)) copy_file(io, META_SAV, META_BAK);
    /* 3. swap: remove, rename; a card that refuses the rename gets a direct write */
    io->remove(io->ctx, META_SAV);
    if (io->rename(io->ctx, META_TMP, META_SAV) >= 0) return len;
    if (io->write(io->ctx, META_SAV, buf, len) != len) return -3;   /* meta.tmp stays: the next load takes it */
    io->remove(io->ctx, META_TMP);
    return len;
}
