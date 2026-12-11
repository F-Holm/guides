#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sysexits.h>
#include <unistd.h>

#include "error.h"
#include "sys.h"

#define BUF_SIZE 65536

/* Writes all of buf, retrying short writes and EINTR. */
static int write_all(int fd, const char *buf, size_t len, const char *name, struct error *e) {
    while (len > 0) {
        ssize_t n = sys_write(fd, buf, len);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            error_set(e, errno, EX_IOERR, "writing '%s'", name);
            return -1;
        }
        buf += n;
        len -= (size_t)n;
    }
    return 0;
}

static int copy_file(const char *src, const char *dst, struct error *e) {
    int rc = -1;
    int in = -1;
    int out = -1;
    bool tmp_exists = false;
    char *buf = NULL;

    char tmp[4096];
    if ((size_t)snprintf(tmp, sizeof tmp, "%s.tmp", dst) >= sizeof tmp) {
        error_set(e, ENAMETOOLONG, EX_USAGE, "destination name");
        goto out;
    }

    in = sys_open(src, O_RDONLY, 0);
    if (in < 0) {
        error_set(e, errno, EX_NOINPUT, "opening '%s'", src);
        goto out;
    }
    struct stat st;
    if (fstat(in, &st) != 0) {
        error_set(e, errno, EX_NOINPUT, "inspecting '%s'", src);
        goto out;
    }
    if (!S_ISREG(st.st_mode)) {
        error_set(e, 0, EX_NOINPUT, "'%s' is not a regular file", src);
        goto out;
    }

    out = sys_open(tmp, O_WRONLY | O_CREAT | O_EXCL, st.st_mode & 0777);
    if (out < 0) {
        error_set(e, errno, EX_CANTCREAT, "creating '%s'", tmp);
        goto out;
    }
    tmp_exists = true;

    buf = sys_malloc(BUF_SIZE);
    if (buf == NULL) {
        error_set(e, ENOMEM, EX_OSERR, "allocating the copy buffer");
        goto out;
    }

    for (;;) {
        ssize_t n = sys_read(in, buf, BUF_SIZE);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            error_set(e, errno, EX_IOERR, "reading '%s'", src);
            goto out;
        }
        if (n == 0) {
            break;
        }
        if (write_all(out, buf, (size_t)n, tmp, e) != 0) {
            goto out;
        }
    }

    if (sys_fsync(out) != 0) {
        error_set(e, errno, EX_IOERR, "syncing '%s'", tmp);
        goto out;
    }
    int close_rc = sys_close(out);
    out = -1; /* closed (or released) either way: never close it twice */
    if (close_rc != 0) {
        error_set(e, errno, EX_IOERR, "closing '%s'", tmp);
        goto out;
    }
    if (sys_rename(tmp, dst) != 0) {
        error_set(e, errno, EX_IOERR, "renaming '%s' to '%s'", tmp, dst);
        goto out;
    }
    tmp_exists = false;
    rc = 0;

out: /* the single exit: release everything that was acquired, in reverse order */
    free(buf);
    if (out >= 0) {
        close(out);
    }
    if (tmp_exists) {
        unlink(tmp);
    }
    if (in >= 0) {
        close(in); /* read-only descriptor: a close error loses no data */
    }
    return rc;
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "usage: safecp <src> <dst>\n");
        return EX_USAGE;
    }

    struct error e = {0};
    if (copy_file(argv[1], argv[2], &e) != 0) {
        error_wrap(&e, "copying '%s' to '%s'", argv[1], argv[2]);
        error_print(&e, "safecp");
        return e.exit_code;
    }
    return EXIT_SUCCESS;
}
