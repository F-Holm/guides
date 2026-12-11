# 14 · Exercise: `safecp`, a paranoid file copy

## Dependencies

- `make` or `cmake`, and `gcc` or `clang` (see the [C README](../README.md#install))
- `strace` (optional, Linux): `sudo apt install strace`

## Goal

Copy a file so that **every** possible failure is detected, reported with full context, and cleaned up. Then prove it by injecting failures.

## Requirements

1. `safecp <src> <dst>` copies `src` to `dst`:
   1. opens `src` and checks that it is a regular file (`fstat`);
   2. creates `dst.tmp` with `O_WRONLY | O_CREAT | O_EXCL` and the source's permission bits;
   3. allocates a 64 KiB buffer with `malloc`;
   4. copies with `read`/`write`, handling `EINTR` and short writes;
   5. calls `fsync` on the temporary file, then `close`s it (checking the result);
   6. renames `dst.tmp` to `dst`.
2. On any failure: the temporary file is removed, every descriptor is closed, the buffer is freed, and `dst` is left untouched. One `goto`-based cleanup block, no duplicated cleanup code.
3. Errors carry context with an error struct (`error_set` / `error_wrap`), and print as one line:

   ```
   safecp: copying 'a.txt' to 'b.txt': writing 'b.txt.tmp': No space left on device
   ```

4. Exit statuses from `<sysexits.h>`: `EX_USAGE` for bad arguments, `EX_NOINPUT` when the source cannot be opened or is not a regular file, `EX_CANTCREAT` when the temporary file cannot be created, `EX_IOERR` for read, write, fsync, close or rename errors, and `EX_OSERR` when malloc fails.
5. **Fault injection**: all system calls go through wrappers in `sys.c` (`sys_open`, `sys_read`, `sys_write`, `sys_fsync`, `sys_close`, `sys_rename`, `sys_malloc`). The environment variable `SAFECP_FAIL=<call>:<n>[:<errno>]` makes the n-th call of that function fail with that errno (default `EIO`). Examples: `SAFECP_FAIL=write:2:ENOSPC` and `SAFECP_FAIL=malloc:1`. Supported errno names: `EIO`, `ENOSPC`, `EINTR`, `ENOMEM` and `EACCES`.
6. An injected `EINTR` on `read` or `write` must be **retried transparently**: the copy succeeds.
7. A test script `tests/run.sh` checks, for every injectable call, that `safecp` exits with the right status, prints a message, and leaves no `.tmp` file behind, and that the `EINTR` cases succeed with an identical copy (`cmp`).

## How to test

```sh
make asan && ./tests/run.sh build/asan/safecp
SAFECP_FAIL=write:2:ENOSPC ./build/release/safecp big.bin out.bin; echo $?; ls out.bin*
./build/release/safecp /etc /tmp/x         # not a regular file: exit 66
strace -e inject=fsync:error=EIO ./build/release/safecp a.txt b.txt   # the same, without the wrappers
```

## Stretch goals

- Preserve timestamps with `futimens`.
- Support copying into a directory (`safecp a.txt dir/`).
- Also `fsync` the destination *directory* after the rename, which is needed for the rename itself to survive a power loss.
