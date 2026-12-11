# Solution notes

- `src/` contains the fixed programs. The `Makefile`, `CMakeLists.txt` and `.clang-tidy` are the same as the starter's.
- `make test` runs `tests/run.sh` (the behavior of the fixed programs), then `tests/tools.sh . --expect-clean` (every tool, on every program: nothing may be reported).
- `make matrix` runs every tool against `../starter`, and checks the findings listed in `tests/expected-starter.txt`.

## The matrix (starter)

Output of `tests/tools.sh ../starter`: gcc 15, clang 21, valgrind 3.26, cppcheck 2.19, on Linux. Dynamic tools run the program with the inputs from the exercise's table; `config` runs with a file whose first line is 400 characters long.

```
program   address    undefined  thread     memory     valgrind   fanalyzer  clang-analyzer clang-tidy cppcheck
shout     found      found      -          -          found      -          -          found      -
history   found      -          found      found      found      found      found      found      -
words     found      -          -          -          found      -          found      found      -
stats     -          found      -          -          -          -          -          found      -
counter   -          -          found      -          found      -          -          -          -
options   -          -          -          found      found      -          found      found      -
config    -          -          -          -          found      -          found      found      found
```

(The `valgrind` column uses memcheck, and helgrind for `counter`. A clang-tidy "found" includes style checks such as `cert-err34-c` for `atoi`, so not every "found" in that column is the bug itself; see below.)

For the fixed programs, every cell is `-`.

### Surprises worth understanding

- **UBSan finds the heap overflow in `shout`**: `-fsanitize=undefined` includes `object-size`, which checks accesses against `__builtin_object_size`. `runtime error: load of address ... with insufficient space for an object of type 'char'`.
- **TSan and MSan find the use after free in `history`**: TSan intercepts `free` and reports `heap-use-after-free` itself; MSan marks freed memory as uninitialized, so reading it is a "use-of-uninitialized-value".
- **ASan misses the `config` leak, and valgrind finds it**: LeakSanitizer is conservative. In the gcc `-O1` build, a copy of the leaked pointer survived in a stack slot, so the block looked reachable. The same program at `-O0`, or built with clang, reports it.
- **`gcc -fanalyzer` misses most leaks**: it found the use after free in `history`, but gave up on the loops in `words` and `config` (`-Wanalyzer-too-complex` shows `terminating analysis for this program point`). The clang analyzer and cppcheck found the `config` leaks.
- **clang-tidy on `stats` and `shout` does not find the bugs**: it reports `cert-err34-c` (`atoi` cannot report errors) and `clang-analyzer-security.insecureAPI.strcpy`. They are good advice, and the fixes address them, but they are not the overflows.
- **`shout` without the sanitizers**: Ubuntu's GCC enables `_FORTIFY_SOURCE=3` at `-O1` and above, which replaced `strcpy` with `__strcpy_chk`. A plain optimized build aborts with `*** buffer overflow detected ***: terminated`, and an ASan build without `-U_FORTIFY_SOURCE` aborts the same way, before ASan can print its report.

## The bugs and their fixes

### `shout`: heap buffer overflow (ASan, valgrind, UBSan `object-size`)

```
==57213==ERROR: AddressSanitizer: heap-buffer-overflow on address 0x7627654e0015 ...
WRITE of size 6 at 0x7627654e0015 thread T0
    #0 in strcpy
    #1 in upper_copy src/shout.c:13
0x7627654e0015 is located 0 bytes after 5-byte region [0x7627654e0010,0x7627654e0015)
```

`malloc(strlen(s))` has no room for the `'\0'`, and `strcpy` writes 6 bytes into 5. **Fix**: `malloc(len + 1)`, then `memcpy(copy, s, len + 1)`: the length is already known.

### `history`: use after free (ASan, valgrind, TSan, MSan, `-fanalyzer`, clang analyzer)

ASan's report (shown in the theory) has three stack traces: the read at `history.c:38`, the free inside `realloc` in `push`, and the original allocation. `first` points into the array that `realloc` moved. **Fix**: remember the *index* (`h.values[0]` at the end). Plus `strtol` with error checks instead of `atoi`.

### `words`: memory leak (LSan, valgrind, clang analyzer)

```
==63841==ERROR: LeakSanitizer: detected memory leaks
Direct leak of 5 byte(s) in 1 object(s) allocated from:
    #0 in strdup
    #1 in count_words src/words.c:8
```

**Fix**: `free(copy)` before returning. The program's output was always correct, so only a leak detector notices.

### `stats`: signed integer overflow (UBSan)

```
src/stats.c:11:15: runtime error: signed integer overflow: 1477264190 * 31 cannot be represented in type 'int'
src/stats.c:24:13: runtime error: signed integer overflow: 2000000000 + 2000000000 cannot be represented in type 'int'
```

There are two overflows. With `-fno-sanitize-recover=all`, the run stops at the first one (the hash, because the 10-digit argument overflows it right away). Build without that flag, as above, to see both. **Fix**: the hash uses `unsigned`, where wrap-around is defined (`h * 31u`); the sum is a `long long` of `int`-range values, which cannot overflow for any realistic number of arguments; and the input is parsed with `strtol` and range-checked. valgrind sees nothing: overflow is not a memory error.

### `counter`: data race (TSan, helgrind)

```
WARNING: ThreadSanitizer: data race (pid=63850)
  Write of size 8 at 0x555555558018 by thread T1:
    #0 work src/counter.c:13
  Previous read of size 8 at 0x555555558018 by thread T2:
    #0 work src/counter.c:13
  Location is global 'total' of size 8 at 0x555555558018
```

`total++` is load, add, store: two threads interleave and lose updates (`total 1764253 (expected 4000000)` in one plain run). **Fix**: count in a local variable, then add the result once per thread with `atomic_fetch_add` (`<stdatomic.h>`). A mutex around every increment would be correct, but very slow.

### `options`: uninitialized read (MSan, valgrind, clang analyzer)

```
==65507==WARNING: MemorySanitizer: use-of-uninitialized-value
    #0 in main src/options.c:18:9
  Uninitialized value was created by an allocation of 'o' in the stack frame
    #0 in main src/options.c:16:5
```

valgrind (`--track-origins=yes`) agrees: `Conditional jump or move depends on uninitialised value(s) at main (options.c:18) ... created by a stack allocation`. The clang analyzer finds it without running anything: `Branch condition evaluates to a garbage value`. The compilers' warnings do not, because `parse_options` is a separate, non-static function whose effects they cannot see. (MSan builds use `-O0`: at `-O1` the branch became branchless code, and MSan reported line 21 with `ORIGIN: invalid`.)

**Fix**: initialize the struct with its defaults (`{.verbose = 0, .count = 1}`), and reject unknown options and invalid numbers.

### `config`: leaks on error paths (clang analyzer, cppcheck, valgrind with the right input)

```
src/config.c:18:16: warning: Opened stream never closed. Potential resource leak [unix.Stream]
src/config.c:26:9: warning: Potential leak of memory pointed to by 'buf' [unix.Malloc]
src/config.c:18:9: error: Resource leak: f [resourceLeak]                    (cppcheck)
src/config.c:27:9: error: Memory leak: buf [memleak]                         (cppcheck)
```

- When `malloc` fails, the function returns without closing `f`. No normal run triggers this, so only static analysis (or fault injection, as in exercise 14's `SAFECP_FAIL`) finds it.
- When the first line does not fit in the buffer, the function returns without freeing `buf`. A file with a long first line makes it visible to valgrind: `256 bytes in 1 blocks are definitely lost`.

**Fix**: a single exit path. Close the file once, after reading, then free the buffer if the result is not usable.

## Choosing tools for a real project

1. Always: `-Wall -Wextra` (plus `-Werror` in CI).
2. Tests run under `-fsanitize=address,undefined` (cheap, and finds the most).
3. Threaded code: a separate TSan build for the tests.
4. One static analyzer in CI (clang-tidy with `clang-analyzer-*` covers a lot), plus a second one now and then.
5. valgrind for binaries you cannot rebuild, and MSan only when you control the whole stack.
