# 10 · File I/O

## Goals

- Read and write text and binary files with `<stdio.h>`.
- Use the lower-level POSIX file descriptor API (`open`, `read`, `write`).
- Handle errors, short reads and writes, buffering and endianness.
- Write files safely (atomically).

## Two layers

```
your code ──▶ stdio: FILE *, fopen/fread/fprintf (buffered, portable ISO C)
                 │
                 ▼
             POSIX: int fd, open/read/write/close (system calls, unbuffered)
                 │
                 ▼
               kernel
```

`stdin`, `stdout` and `stderr` are `FILE *`s wrapping file descriptors 0, 1 and 2. `fileno(fp)` gives the descriptor behind a `FILE *`; `fdopen(fd, mode)` wraps a descriptor in a `FILE *`.

## stdio

```c
FILE *f = fopen("data.txt", "r");
if (f == NULL) {
    perror("data.txt");             /* "data.txt: No such file or directory" */
    return -1;
}
char line[256];
while (fgets(line, sizeof line, f) != NULL) { ... }
if (ferror(f)) { /* a read error, as opposed to end of file */ }
fclose(f);
```

| Mode | Meaning |
|------|---------|
| `"r"` | read; the file must exist |
| `"w"` | write; create or **truncate** |
| `"a"` | append; create if needed |
| `"r+"`, `"w+"`, `"a+"` | read and write |
| `"x"` (C11, with `w`) | `"wx"`: fail if the file exists |
| `"b"` | binary: no effect on POSIX, essential on Windows (no `\r\n` translation) |

Text: `fgets`, `fputs`, `fprintf`, `fscanf`, `getc`, `putc`.
Binary: `fread` and `fwrite`, which return the number of **elements** transferred.

```c
uint8_t buf[4096];
size_t n;
while ((n = fread(buf, 1, sizeof buf, in)) > 0) {
    if (fwrite(buf, 1, n, out) != n) { /* write error */ }
}
```

Seeking: `fseek(f, 0, SEEK_END)`, `ftell(f)` (returns a `long`; use `fseeko`/`ftello` for files over 2 GiB on 32-bit systems), `rewind(f)`.

### Buffering

stdio collects output in a buffer and calls `write` when it fills up. `stdout` is line-buffered on a terminal, and fully buffered when redirected to a file or pipe. `stderr` is unbuffered. Call `fflush(f)` to push data out now. This explains why output order sometimes changes when you redirect it.

## POSIX file descriptors

```c
#include <fcntl.h>
#include <unistd.h>

int fd = open("out.bin", O_WRONLY | O_CREAT | O_TRUNC, 0644);  /* permissions: rw-r--r-- */
if (fd < 0) { perror("open"); return -1; }
ssize_t w = write(fd, buf, len);
close(fd);
```

`read` and `write` may transfer **fewer bytes** than requested (signals, pipes, sockets, a full disk). Always loop:

```c
ssize_t write_all(int fd, const void *buf, size_t len) {
    const char *p = buf;
    size_t left = len;
    while (left > 0) {
        ssize_t n = write(fd, p, left);
        if (n < 0) {
            if (errno == EINTR) continue;   /* interrupted by a signal: retry */
            return -1;
        }
        p += n;
        left -= (size_t)n;
    }
    return (ssize_t)len;
}
```

`read` returns 0 at end of file. Other useful calls: `lseek`, `fstat` (size, type, permissions), `ftruncate`, `fsync` (force the data to disk), `unlink`, `rename`, `mkdir`, `opendir`/`readdir`.

## Binary formats and endianness

Integers are stored with their least significant byte first (*little-endian*, x86 and ARM) or most significant byte first (*big-endian*, the "network byte order"). To produce portable files, define the byte order and encode it explicitly:

```c
void put_u32le(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

uint32_t get_u32le(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
```

This works the same on every machine, and needs no `fwrite(&some_struct, ...)`.

Good binary formats start with a **magic number** (so the file type can be identified) and a **version**, and include lengths or checksums for validation. Treat every length you read as untrusted input.

## Writing files safely

If a program crashes halfway through overwriting `config.json`, the file is left corrupted. The standard fix:

1. Write to `config.json.tmp`.
2. `fflush` + `fsync` (or `fsync(fd)`).
3. `rename("config.json.tmp", "config.json")`. On POSIX, `rename` atomically replaces the target.

## Untrusted file names

When extracting names from a file (archives!), reject absolute paths and `..` components. Otherwise an archive can write `../../.bashrc` (a *path traversal*, or "Zip Slip", vulnerability).

## Debugging tips

- `strace -e trace=openat,read,write ./prog` shows every system call (`dtruss` on macOS).
- `xxd file | head` or `hexdump -C file` shows binary files.
- `ls -l /proc/<pid>/fd` lists a running process's open files (`lsof -p <pid>`).
- gdb: `catch syscall write` stops at every `write`; lldb: `breakpoint set -n write`.

## Common pitfalls

- Using `feof` as the loop condition (`while (!feof(f))`): the loop runs once too often. Check the return value of the read function instead.
- Storing `getc`'s result in a `char`: it returns `int`, so that `EOF` (-1) is distinguishable from the byte 0xFF.
- Ignoring the return value of `fclose`: buffered write errors can surface there.
- Assuming one `read` returns the whole file or the whole message.
- `fwrite`-ing structs directly (padding, endianness).

## Further reading

- `man 3 fopen`, `man 2 open`, `man 2 read`, `man 2 write`, `man 2 rename`
- *The Linux Programming Interface* (Michael Kerrisk), chapters 4–5
