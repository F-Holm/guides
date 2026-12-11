#ifndef ERROR_H
#define ERROR_H

#include <stddef.h>

/* An error that accumulates context as it travels up the call stack. */
struct error {
    int code;      /* errno value, 0 if none */
    int exit_code; /* sysexits.h status for main() to return */
    char msg[1024];
};

#if defined(__GNUC__)
#define ERROR_PRINTF_LIKE(i, j) __attribute__((format(printf, i, j)))
#else
#define ERROR_PRINTF_LIKE(i, j)
#endif

/* Sets the innermost error: what failed, the errno, and the exit status. */
void error_set(struct error *e, int code, int exit_code, const char *fmt, ...)
    ERROR_PRINTF_LIKE(4, 5);

/* Prepends "<context>: " to the message. */
void error_wrap(struct error *e, const char *fmt, ...) ERROR_PRINTF_LIKE(2, 3);

/* Prints "prog: <message>: <strerror(code)>" to stderr. */
void error_print(const struct error *e, const char *prog);

#endif /* ERROR_H */
