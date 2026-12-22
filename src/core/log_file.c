#include <pspiofilemgr.h>
#include "core/log.h"
#include "core/log_file.h"

typedef struct { SceUID fd; int bytes; } FileSink;

static int file_sink(const char *data, int len, void *user) {
    FileSink *s = (FileSink *)user;
    int n = sceIoWrite(s->fd, data, (SceSize)len);
    if (n != len) return -1;
    s->bytes += n;
    return 0;
}

int log_save_file(void) {
    FileSink s = { sceIoOpen(LOG_FILE_PATH, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777), 0 };
    if (s.fd < 0) return s.fd;
    int r = log_flush(file_sink, &s);
    sceIoClose(s.fd);   /* the size is recorded on close: never leave the log open */
    return r < 0 ? r : s.bytes;
}
