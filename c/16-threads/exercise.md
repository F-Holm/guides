# 16 · Exercise: a parallel `wc` with a worker pool

## Dependencies

- `make` or `cmake`, `gcc` or `clang`, and POSIX threads (part of libc on Linux and macOS)
- Optional: `valgrind` (for helgrind)

## Goal

Build a thread-safe bounded queue and a pool of worker threads, then use them to count the lines, words and bytes of many files in parallel.

## Requirements

1. **Bounded queue** (`queue.h/.c`), storing `void *` items in a ring buffer:
   - `int queue_init(struct queue *q, size_t capacity)` / `void queue_destroy(struct queue *q)`
   - `int queue_push(struct queue *q, void *item)`: blocks while the queue is full; returns -1 if the queue has been closed.
   - `void *queue_pop(struct queue *q)`: blocks while the queue is empty; returns `NULL` once the queue is closed **and** drained.
   - `void queue_close(struct queue *q)`: wakes everybody (`broadcast`).
   - One mutex and two condition variables. Every wait is in a `while` loop.
2. **`pwc [-j N] <file>...`** (N defaults to 4):
   - The main thread pushes one job per file into a queue with capacity 8, then closes it.
   - N workers pop jobs and count lines, words and bytes, reading with a 64 KiB buffer. A word is a maximal run of non-whitespace characters, as in `wc`.
   - Each job writes its result into **its own slot** of a results array, so no lock is needed. After joining all workers, the main thread prints the results **in argument order**, then a `total` line, all formatted like `wc`.
   - A file that cannot be opened prints `pwc: <file>: <error>` (use `strerror_r`, not `strerror`), and the exit status is 1.
   - A shared `atomic_size_t` counts the processed files, and is checked against the number of files at the end.
3. **`pwc race-demo`**: 4 threads each increment a counter 1,000,000 times in three ways: a plain `long` (a deliberate data race, which is undefined behavior, clearly commented), an `atomic_long`, and a `long` protected by a mutex. Print the three final values and the time each method took.
4. Build with `-pthread` in both make and CMake (CMake: `find_package(Threads)` and `Threads::Threads`).
5. Under `make asan`, and under `valgrind --tool=helgrind` for the `wc` mode, no errors are reported.

## Example

```
$ ./build/release/pwc -j 8 /etc/passwd /etc/hosts /nope src/*.c
pwc: /nope: No such file or directory
     48      80    2802 /etc/passwd
      9      25     231 /etc/hosts
    ...
    523    1610   13777 total
$ wc /etc/passwd /etc/hosts src/*.c | tail -1          # the same totals
$ ./build/release/pwc race-demo
plain (racy):  1342071   (expected 4000000)   2 ms
atomic:        4000000                        39 ms
mutex:         4000000                        121 ms
```

## How to test

```sh
diff <(./build/release/pwc /usr/include/*.h 2>/dev/null) <(wc /usr/include/*.h)
for j in 1 2 4 8 16; do time ./build/release/pwc -j $j /usr/include/*/*.h > /dev/null; done
valgrind --tool=helgrind ./build/debug/pwc -j 4 src/*.c
```

## Stretch goals

- Add a `--progress` flag: a separate thread prints `processed/total` every 100 ms, reading the atomic counter, and stops cleanly at the end.
- Find the bug: replace the `while` around `pthread_cond_wait` with `if`, and use several consumers. Can you make it fail?
- Port the queue to C11 `<threads.h>` (`mtx_t`, `cnd_t`).
