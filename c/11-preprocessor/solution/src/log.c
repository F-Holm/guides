#include "log.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#ifdef LOG_COLOR
static const char *const level_names[] = {
    "\033[36m[DEBUG]\033[0m", "\033[32m[INFO]\033[0m ", "\033[33m[WARN]\033[0m ",
    "\033[31m[ERROR]\033[0m",
};
#else
static const char *const level_names[] = {"[DEBUG]", "[INFO] ", "[WARN] ", "[ERROR]"};
#endif

void log_write(int level, const char *file, int line, const char *func, int errnum,
               const char *fmt, ...) {
    const char *slash = strrchr(file, '/');
    const char *base = slash != NULL ? slash + 1 : file;

    fprintf(stderr, "%s %s:%d %s(): ", level_names[level], base, line, func);

    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);

    if (errnum >= 0) {
        fprintf(stderr, ": %s", strerror(errnum));
    }
    fputc('\n', stderr);
}
