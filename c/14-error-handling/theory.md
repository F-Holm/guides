# 14 · Error handling

## Goals

- Know the conventions C libraries use to report errors, and pick one for your own code.
- Use `errno` correctly.
- Release every resource on every error path, with the `goto cleanup` pattern.
- Add context to errors, and test error paths with fault injection.

## C has no exceptions

Errors are reported through **return values**, so every call that can fail must be checked. Common conventions:

| Convention | Examples | Notes |
|------------|----------|-------|
| `-1` + `errno` | `open`, `read`, `write`, `close` | the POSIX system-call style |
| `NULL` (+ `errno`) | `malloc`, `fopen`, `strdup` | |
| a special value + another check | `fgets` returns `NULL` for both EOF and errors: use `ferror` | |
| a negative error code | `return -ENOENT;` (Linux kernel, many libraries) | no global state |
| an error enum | `enum app_error` (exercise 11) | self-documenting |
| `bool` + output parameter | `bool parse(const char *s, int *out)` | |
| an error struct | `struct error { int code; char msg[256]; }` | can carry context |

Whatever you choose, be **consistent** within a module, and document it in the header.

## `errno`

```c
#include <errno.h>
#include <string.h>

int fd = open(path, O_RDONLY);
if (fd < 0) {
    int saved = errno;                          /* save it before calling anything else */
    fprintf(stderr, "open %s: %s\n", path, strerror(saved));
    errno = saved;
    return -1;
}
```

Rules:

- `errno` is only meaningful **right after** a call has **reported** a failure. Successful calls may change it, or leave garbage in it.
- Any later library call (even `printf`) may overwrite it, so save it first.
- For functions with no other way to signal an error, such as `strtol`, set `errno = 0` before the call and check it afterwards.
- `errno` is thread-local, so threads do not interfere with each other.
- `perror("msg")` prints `msg: <description>`. `strerror(e)` returns the description (it is not thread-safe; use `strerror_r` in threaded code).

Common values: `ENOENT` (no such file), `EACCES` (permission denied), `EEXIST`, `EINTR` (interrupted by a signal: usually retry), `EAGAIN` (try again later, with non-blocking I/O), `ENOMEM`, `ENOSPC` (disk full), `EPIPE` (the reader has closed the pipe or socket).

## Single exit with `goto cleanup`

Without exceptions or destructors, cleanup code tends to be duplicated on every error path. The idiomatic fix, used throughout the Linux kernel and most C codebases:

```c
int process(const char *path) {
    int rc = -1;
    char *buf = NULL;
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        goto out;
    }
    buf = malloc(BUF_SIZE);
    if (buf == NULL) {
        goto out;
    }
    if (do_work(f, buf) != 0) {
        goto out;
    }
    rc = 0;                     /* success */
out:
    free(buf);                  /* free(NULL) is fine */
    if (f != NULL) {
        fclose(f);
    }
    return rc;
}
```

Initialize every resource to an "empty" value (`NULL`, `-1`) at the top, so the cleanup block can always run. With several resources acquired in order, you can also use multiple labels that unwind in reverse order (`out_close:`, `out_free:`).

## Adding context

`No such file or directory` alone is not helpful. *Which* file, and while doing *what*? Build the message as the error travels up:

```
safecp: copying 'a.txt' to 'out/a.txt': creating 'out/a.txt.tmp': Permission denied
```

One way is an error struct that each layer prefixes:

```c
struct error {
    int code;          /* an errno value */
    char msg[512];
};

void error_set(struct error *e, int code, const char *fmt, ...);     /* innermost layer */
void error_wrap(struct error *e, const char *fmt, ...);              /* prepends "context: " */
```

## Exit statuses

Return `EXIT_SUCCESS` (0) or a non-zero status from `main`. Scripts and CI depend on this. `<sysexits.h>` (BSD, available on Linux) defines conventional codes: `EX_USAGE` (64), `EX_NOINPUT` (66), `EX_CANTCREAT` (73), `EX_IOERR` (74). Print error messages to `stderr`, never to `stdout`.

## `assert` is not error handling

`assert(cond)` checks **programmer errors**: conditions that can only be false if the code is buggy. It disappears when `NDEBUG` is defined. Never use it for things that can legitimately fail at run time: user input, files, the network, memory allocation.

```c
assert(index < len);                 /* a bug if false: fine */
assert(fopen(path, "r") != NULL);    /* WRONG: a missing file is not a bug, and the call vanishes with NDEBUG */
```

`abort()` ends the program immediately and produces a core dump. Use it for "impossible" states where continuing would cause more damage.

## Retrying `EINTR`

A blocking call interrupted by a signal handler can fail with `EINTR`. Retry it (or install the handler with `SA_RESTART`, see exercise 15):

```c
ssize_t n;
do {
    n = read(fd, buf, len);
} while (n < 0 && errno == EINTR);
```

## Testing error paths: fault injection

Error paths are the least tested code in most programs. Make failures happen on demand:

- Call system functions through thin wrappers (`xwrite`) that can be told to fail, for example through an environment variable: `FAIL_WRITE_AT=3`.
- Use special files: writing to `/dev/full` always fails with `ENOSPC`.
- Use limits: `ulimit -v 50000` limits memory, `ulimit -n 5` limits open files.
- Use `strace -e inject=write:error=EIO:when=3 ./prog` (Linux), which injects a failure into the third `write` without changing the code.

## setjmp/longjmp

`<setjmp.h>` can jump out of deeply nested calls, a primitive form of exceptions. It skips all cleanup in between, and is easy to misuse. Avoid it outside of very specific cases, such as interpreters and some parsers.

## Debugging tips

- gdb: `catch syscall open` or `catch syscall openat`; `print errno` (with glibc debug info, or use `print (int)*__errno_location()`).
- lldb: `expr -- (int)errno`.
- `strace -f -e trace=%file ./prog` shows every failing call with its errno name: `openat(..., "x") = -1 ENOENT`.

## Common pitfalls

- Not checking return values (`close`, `fclose` and `write` included).
- Reading `errno` after an intervening call.
- Leaking resources on early `return`s.
- `if (ptr = malloc(n) == NULL)`: the precedence is wrong. Write `if ((ptr = malloc(n)) == NULL)`.
- Printing an error *and* returning it, so that every layer prints it again.

## Further reading

- `man 3 errno`, `man 3 strerror`, `man 3 sysexits`
- SEI CERT C: ERR30-C to ERR34-C
- *The Linux Programming Interface*, section 3.4
