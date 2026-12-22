#include <pspiofilemgr.h>
#include "core/meta_file.h"

int meta_file_load(MetaState *m) {
    uint8_t buf[META_BYTES * 2];          /* a longer file is not ours: deserialize rejects it */
    int n = 0;
    SceUID fd = sceIoOpen(META_FILE_PATH, PSP_O_RDONLY, 0);
    if (fd >= 0) {
        n = sceIoRead(fd, buf, sizeof(buf));
        sceIoClose(fd);
    }
    return meta_deserialize(m, buf, n > 0 ? n : 0);
}

int meta_file_save(const MetaState *m) {
    uint8_t buf[META_BYTES];
    int len = meta_serialize(m, buf, sizeof(buf));
    SceUID fd = sceIoOpen(META_FILE_PATH, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) return fd;
    int n = sceIoWrite(fd, buf, (SceSize)len);
    sceIoClose(fd);   /* the size is recorded on close */
    return n == len ? n : -1;
}
