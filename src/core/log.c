#include <stdarg.h>
#include <stdio.h>
#include "core/log.h"

/* Ring of whole lines: [s_head, s_head + s_len) modulo the buffer size. */
static char s_ring[LOG_RING_BYTES];
static int s_head, s_len;
static unsigned s_frame, s_build, s_dropped;

static const char k_level_char[] = { 'D', 'I', 'W', 'E' };

void log_init(unsigned build) {
    s_head = s_len = 0;
    s_frame = 0;
    s_dropped = 0;
    s_build = build;
}

void log_set_frame(unsigned frame) { s_frame = frame; }

static void drop_oldest_line(void) {
    while (s_len > 0) {
        char c = s_ring[s_head];
        s_head = (s_head + 1) % LOG_RING_BYTES;
        s_len--;
        if (c == '\n') break;
    }
    s_dropped++;
}

void log_write(LogLevel level, const char *fmt, ...) {
    char line[LOG_LINE_MAX];
    int n = snprintf(line, sizeof(line), "%u %c ", s_frame, k_level_char[level & 3]);
    va_list ap;
    va_start(ap, fmt);
    int m = vsnprintf(line + n, sizeof(line) - (size_t)n, fmt, ap);
    va_end(ap);
    n += m < 0 ? 0 : m;
    if (n > LOG_LINE_MAX - 2) n = LOG_LINE_MAX - 2;   /* truncated: keep room for '\n' */
    line[n++] = '\n';

    while (s_len + n > LOG_RING_BYTES) drop_oldest_line();
    int tail = (s_head + s_len) % LOG_RING_BYTES;
    for (int i = 0; i < n; i++) s_ring[(tail + i) % LOG_RING_BYTES] = line[i];
    s_len += n;
}

int log_flush(LogSink sink, void *user) {
    char header[96];
    int n = snprintf(header, sizeof(header), "CHROME log  build %u  frame %u  dropped %u\n", s_build, s_frame, s_dropped);
    if (sink(header, n, user)) return -1;
    /* the ring holds at most two contiguous pieces */
    int first = s_len;
    if (s_head + first > LOG_RING_BYTES) first = LOG_RING_BYTES - s_head;
    if (first > 0 && sink(s_ring + s_head, first, user)) return -1;
    if (s_len - first > 0 && sink(s_ring, s_len - first, user)) return -1;
    return 0;
}

int log_bytes_used(void) { return s_len; }
unsigned log_lines_dropped(void) { return s_dropped; }
