#include <pspiofilemgr.h>
#include <pspkernel.h>
#include <malloc.h>
#include "core/pak_file.h"

int pak_file_load(Pak *p, uint32_t *bytes) {
    *bytes = 0;
    SceUID fd = sceIoOpen(PAK_FILE_PATH, PSP_O_RDONLY, 0);
    if (fd < 0) return PAK_ERR_OPEN;
    SceOff size = sceIoLseek(fd, 0, PSP_SEEK_END);
    sceIoLseek(fd, 0, PSP_SEEK_SET);
    if (size < PAK_HEADER_BYTES || size > (SceOff)PAK_FILE_MAX) { sceIoClose(fd); return PAK_ERR_SIZE; }
    uint32_t n = (uint32_t)size;
    uint8_t *buf = memalign(64, n);
    if (!buf) { sceIoClose(fd); return PAK_ERR_NOMEM; }
    uint32_t got = 0;
    while (got < n) {   /* 256 KB requests: the Memory Stick's fast size */
        uint32_t want = n - got < 256u * 1024 ? n - got : 256u * 1024;
        int r = sceIoRead(fd, buf + got, want);
        if (r <= 0) break;
        got += (uint32_t)r;
    }
    sceIoClose(fd);
    *bytes = n;
    if (got != n) { free(buf); return PAK_ERR_READ; }
    sceKernelDcacheWritebackRange(buf, n);   /* the GE reads RAM pages and CLUTs from here */
    int r = pak_open(p, buf, n);
    if (r != PAK_OK) free(buf);
    return r;
}
