#include "sys.h"

#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static struct {
    bool parsed;
    char call[16];
    long when;
    int err;
} inject;

static int errno_from_name(const char *name) {
    static const struct {
        const char *name;
        int value;
    } names[] = {
        {"EIO", EIO}, {"ENOSPC", ENOSPC}, {"EINTR", EINTR}, {"ENOMEM", ENOMEM}, {"EACCES", EACCES},
    };
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        if (strcmp(name, names[i].name) == 0) {
            return names[i].value;
        }
    }
    return EIO;
}

static void parse_spec(void) {
    inject.parsed = true;
    const char *spec = getenv("SAFECP_FAIL");
    if (spec == NULL) {
        return;
    }
    char name[16] = "";
    char err[16] = "EIO";
    long when = 0;
    /* %15[^:] reads up to 15 characters that are not ':' */
    if (sscanf(spec, "%15[^:]:%ld:%15s", name, &when, err) >= 2 && when > 0) {
        memcpy(inject.call, name, sizeof inject.call);
        inject.when = when;
        inject.err = errno_from_name(err);
    } else {
        fprintf(stderr, "warning: ignoring malformed SAFECP_FAIL='%s'\n", spec);
    }
}

/* Returns true (and sets errno) if this call of `call` should fail. */
static bool should_fail(const char *call, long *counter) {
    if (!inject.parsed) {
        parse_spec();
    }
    if (inject.when == 0 || strcmp(call, inject.call) != 0) {
        return false;
    }
    if (++*counter == inject.when) {
        errno = inject.err;
        return true;
    }
    return false;
}

int sys_open(const char *path, int flags, mode_t mode) {
    static long n;
    return should_fail("open", &n) ? -1 : open(path, flags, mode);
}

ssize_t sys_read(int fd, void *buf, size_t len) {
    static long n;
    return should_fail("read", &n) ? -1 : read(fd, buf, len);
}

ssize_t sys_write(int fd, const void *buf, size_t len) {
    static long n;
    return should_fail("write", &n) ? -1 : write(fd, buf, len);
}

int sys_fsync(int fd) {
    static long n;
    return should_fail("fsync", &n) ? -1 : fsync(fd);
}

int sys_close(int fd) {
    static long n;
    if (should_fail("close", &n)) {
        int saved = errno;
        close(fd); /* on Linux the descriptor is released even when close fails */
        errno = saved;
        return -1;
    }
    return close(fd);
}

int sys_rename(const char *from, const char *to) {
    static long n;
    return should_fail("rename", &n) ? -1 : rename(from, to);
}

void *sys_malloc(size_t size) {
    static long n;
    return should_fail("malloc", &n) ? NULL : malloc(size);
}
