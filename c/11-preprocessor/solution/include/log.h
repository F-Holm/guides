#ifndef LOG_H
#define LOG_H

/* Compile-time log level: 0 debug, 1 info, 2 warn, 3 error. */
#ifndef LOG_LEVEL
#define LOG_LEVEL 1
#endif

#if defined(__GNUC__) /* GCC and Clang: check format strings like printf's */
#define LOG_PRINTF_LIKE(fmt_idx, first_arg) __attribute__((format(printf, fmt_idx, first_arg)))
#else
#define LOG_PRINTF_LIKE(fmt_idx, first_arg)
#endif

/* errnum < 0 means "no errno suffix". Use the macros below instead. */
void log_write(int level, const char *file, int line, const char *func, int errnum,
               const char *fmt, ...) LOG_PRINTF_LIKE(6, 7);

/* The format string travels inside __VA_ARGS__, so LOG_INFO("text") with no
 * extra arguments is valid ISO C17 (no dangling comma). */
#define LOG_AT_(level, errnum, ...) log_write(level, __FILE__, __LINE__, __func__, errnum, __VA_ARGS__)

/* Disabled levels expand to ((void)0): no call, arguments never evaluated. */
#if LOG_LEVEL <= 0
#define LOG_DEBUG(...) LOG_AT_(0, -1, __VA_ARGS__)
#else
#define LOG_DEBUG(...) ((void)0)
#endif

#if LOG_LEVEL <= 1
#define LOG_INFO(...) LOG_AT_(1, -1, __VA_ARGS__)
#else
#define LOG_INFO(...) ((void)0)
#endif

#if LOG_LEVEL <= 2
#define LOG_WARN(...) LOG_AT_(2, -1, __VA_ARGS__)
#else
#define LOG_WARN(...) ((void)0)
#endif

#define LOG_ERROR(...) LOG_AT_(3, -1, __VA_ARGS__)
#define LOG_ERRNO(msg) LOG_AT_(3, errno, "%s", msg)

#endif /* LOG_H */
