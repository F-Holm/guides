#include "error.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

void error_set(struct error *e, int code, int exit_code, const char *fmt, ...) {
    e->code = code;
    e->exit_code = exit_code;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(e->msg, sizeof e->msg, fmt, ap);
    va_end(ap);
}

void error_wrap(struct error *e, const char *fmt, ...) {
    char context[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(context, sizeof context, fmt, ap);
    va_end(ap);

    char old[sizeof e->msg];
    memcpy(old, e->msg, sizeof old);
    int n = snprintf(e->msg, sizeof e->msg, "%s: %s", context, old);
    if (n < 0 || (size_t)n >= sizeof e->msg) {
        /* Too long: keep what fits, and make the cut visible. */
        memcpy(e->msg + sizeof e->msg - 4, "...", 4);
    }
}

void error_print(const struct error *e, const char *prog) {
    if (e->code != 0) {
        fprintf(stderr, "%s: %s: %s\n", prog, e->msg, strerror(e->code));
    } else {
        fprintf(stderr, "%s: %s\n", prog, e->msg);
    }
}
