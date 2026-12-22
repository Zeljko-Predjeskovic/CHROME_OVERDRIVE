/* Development log, cached in RAM.
 *
 * Lines go into a fixed ring buffer; nothing touches the Memory Stick while the game runs.
 * log_flush() hands the buffered text, oldest line first, to a sink; the PSP glue opens the
 * file once, flushes, and closes it (exit, sleep, debug menu). When the ring is full the
 * oldest whole lines are dropped and counted.
 *
 * Integers only: on the PSP every float passed to printf becomes a soft-float double, so
 * print fixed-point values (e.g. microseconds) instead. Pure C, unit-tested on the PC. */
#ifndef CORE_LOG_H
#define CORE_LOG_H

typedef enum { LOG_DEBUG, LOG_INFO, LOG_WARN, LOG_ERROR } LogLevel;

#define LOG_RING_BYTES (64 * 1024)
#define LOG_LINE_MAX 160

/* Levels below LOG_MIN_LEVEL compile to nothing (release builds set it to LOG_WARN). */
#ifndef LOG_MIN_LEVEL
#define LOG_MIN_LEVEL LOG_DEBUG
#endif

/* receives consecutive pieces of the log; returns 0 on success */
typedef int (*LogSink)(const char *data, int len, void *user);

void log_init(unsigned build);
void log_set_frame(unsigned frame);
void log_write(LogLevel level, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
int  log_flush(LogSink sink, void *user);   /* header + all buffered lines; the ring is kept */
int  log_bytes_used(void);
unsigned log_lines_dropped(void);

#define LOG_D(...) do { if (LOG_DEBUG >= LOG_MIN_LEVEL) log_write(LOG_DEBUG, __VA_ARGS__); } while (0)
#define LOG_I(...) do { if (LOG_INFO  >= LOG_MIN_LEVEL) log_write(LOG_INFO,  __VA_ARGS__); } while (0)
#define LOG_W(...) do { if (LOG_WARN  >= LOG_MIN_LEVEL) log_write(LOG_WARN,  __VA_ARGS__); } while (0)
#define LOG_E(...) do { if (LOG_ERROR >= LOG_MIN_LEVEL) log_write(LOG_ERROR, __VA_ARGS__); } while (0)

#endif
