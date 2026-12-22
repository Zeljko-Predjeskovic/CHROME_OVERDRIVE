#include <string.h>
#include "test.h"
#include "core/log.h"

/* sink that collects everything into one string */
static char s_out[LOG_RING_BYTES + 1024];
static int s_outN, s_calls;
static int mem_sink(const char *d, int n, void *user) {
    (void)user;
    memcpy(s_out + s_outN, d, (size_t)n);
    s_outN += n; s_out[s_outN] = 0; s_calls++;
    return 0;
}
static const char *flushed(void) { s_outN = 0; s_calls = 0; s_out[0] = 0; log_flush(mem_sink, 0); return s_out; }

TEST(log_lines_come_out_in_order_with_frame_and_level) {
    log_init(7);
    log_set_frame(12); log_write(LOG_INFO, "first %d", 1);
    log_set_frame(13); log_write(LOG_WARN, "second");
    const char *o = flushed();
    const char *a = strstr(o, "12 I first 1\n"), *b = strstr(o, "13 W second\n");
    EXPECT(a != 0);
    EXPECT(b != 0);
    EXPECT(a && b && a < b);
}

TEST(log_header_names_build_and_dropped_count) {
    log_init(42);
    const char *o = flushed();
    EXPECT(strstr(o, "build 42") != 0);
    EXPECT(strstr(o, "dropped 0") != 0);
}

TEST(log_write_does_not_call_the_sink) {
    log_init(1);
    s_calls = 0;
    for (int i = 0; i < 100; i++) log_write(LOG_DEBUG, "line %d", i);
    EXPECT_EQ(s_calls, 0);           /* buffered in RAM: no I/O until flush */
    EXPECT(log_bytes_used() > 0);
}

TEST(log_full_ring_drops_oldest_whole_lines) {
    log_init(1);
    for (int i = 0; i < 5000; i++) log_write(LOG_INFO, "line %05d padding padding padding", i);
    EXPECT(log_lines_dropped() > 0);
    EXPECT(log_bytes_used() <= LOG_RING_BYTES);
    const char *o = flushed();
    EXPECT(strstr(o, "line 04999") != 0);   /* newest kept */
    EXPECT(strstr(o, "line 00000") == 0);   /* oldest dropped */
    /* after the header, every line is whole: the body starts at a line start */
    const char *body = strchr(o, '\n');
    EXPECT(body && body[1] >= '0' && body[1] <= '9');
}

TEST(log_long_line_is_truncated_not_overflowed) {
    log_init(1);
    char big[400];
    memset(big, 'x', sizeof(big) - 1); big[sizeof(big) - 1] = 0;
    log_write(LOG_ERROR, "%s", big);
    const char *o = flushed();
    const char *l = strstr(o, " E x");
    EXPECT(l != 0);
    EXPECT(l && (int)(strchr(l, '\n') - l) < LOG_LINE_MAX);
}

TEST(log_flush_keeps_the_ring) {
    log_init(1);
    log_write(LOG_INFO, "kept");
    flushed();
    EXPECT(strstr(flushed(), "kept") != 0);
}
