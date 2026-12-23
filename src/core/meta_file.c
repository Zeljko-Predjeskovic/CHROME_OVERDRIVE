#include <pspiofilemgr.h>
#include <stdio.h>
#include "core/meta_file.h"

static char s_dir[200];

void meta_file_set_dir(const char *dir) { snprintf(s_dir, sizeof(s_dir), "%s", dir ? dir : ""); }

static const char *path(const char *name, char *buf, int n) {
    if (!s_dir[0]) return name;
    snprintf(buf, (size_t)n, "%s/%s", s_dir, name);
    return buf;
}

static int io_read(void *c, const char *name, uint8_t *buf, int cap) {
    (void)c;
    char p[256];
    SceUID fd = sceIoOpen(path(name, p, sizeof(p)), PSP_O_RDONLY, 0);
    if (fd < 0) return -1;
    int n = sceIoRead(fd, buf, (SceSize)cap);
    sceIoClose(fd);
    return n < 0 ? -1 : n;
}

static int io_write(void *c, const char *name, const uint8_t *buf, int len) {
    (void)c;
    char p[256];
    SceUID fd = sceIoOpen(path(name, p, sizeof(p)), PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) return fd;
    int n = sceIoWrite(fd, buf, (SceSize)len);
    sceIoClose(fd);   /* the size is recorded on close */
    return n;
}

static int io_remove(void *c, const char *name) {
    (void)c;
    char p[256];
    return sceIoRemove(path(name, p, sizeof(p)));
}

static int io_rename(void *c, const char *from, const char *to) {
    (void)c;
    char a[256], b[256];
    return sceIoRename(path(from, a, sizeof(a)), path(to, b, sizeof(b)));
}

static const MetaIo k_io = { 0, io_read, io_write, io_remove, io_rename };

int meta_file_load(MetaState *m, int *migrated) { return meta_store_load(&k_io, m, migrated); }

int meta_file_save(const MetaState *m) { return meta_store_save(&k_io, m); }
