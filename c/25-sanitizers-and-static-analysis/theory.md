# 25 · Sanitizers and static analysis

## Goals

- Know which tool finds which class of bug, and what it costs.
- Use the compiler's sanitizers: **ASan** (with LSan), **UBSan**, **TSan** and **MSan**.
- Use **valgrind** when you cannot recompile.
- Use static analyzers: **`gcc -fanalyzer`**, the **clang static analyzer**, **clang-tidy** and **cppcheck**.
- Read their reports, and understand their blind spots.

## Dynamic vs static analysis

| | Dynamic (sanitizers, valgrind) | Static (analyzers, linters) |
|---|---|---|
| How | instrument the program, and **run** it | examine the **source**, without running it |
| Finds | bugs on the paths **your inputs actually execute** | bugs on paths no test ever runs (error handling!) |
| False positives | almost never: if it reports, it happened | some: it may imagine impossible paths |
| False negatives | everything you did not execute | whatever is too complex, or outside its model |

They complement each other. In practice: warnings always on (`-Wall -Wextra`, often `-Werror` in CI); tests run under ASan+UBSan, and under TSan if there are threads; and a static analyzer in CI.

Do not underestimate the compiler warnings. While writing this exercise, GCC 15's ordinary `-Wall` caught an obvious double `free` and a double `fclose` (`-Wuse-after-free`) before any special tool was involved.

## AddressSanitizer (ASan) and LeakSanitizer (LSan)

```sh
gcc -g -O1 -fno-omit-frame-pointer -fsanitize=address prog.c      # clang: the same flags
```

Each byte of memory gets **shadow memory** saying whether it is addressable. *Redzones* are placed around every heap block, stack variable and global; freed memory is kept in **quarantine** for a while. Each load and store checks the shadow first.

It finds: heap/stack/global **buffer overflows**, **use after free**, use after return/scope, **double free**, invalid free, and (with LSan, enabled by default on Linux) **memory leaks** at exit. Cost: ~2× CPU, ~3× memory.

```
==63834==ERROR: AddressSanitizer: heap-use-after-free on address 0x6eeae7ce0010 ...
READ of size 4 at 0x6eeae7ce0010 thread T0
    #0 0x5ee3a488c805 in main src/history.c:38                ← where the bad access happened
0x6eeae7ce0010 is located 0 bytes inside of 8-byte region [...)
freed by thread T0 here:
    #0 ... in realloc
    #1 ... in push src/history.c:15                           ← who freed it
previously allocated by thread T0 here:
    #1 ... in push src/history.c:15                           ← who allocated it
SUMMARY: AddressSanitizer: heap-use-after-free src/history.c:38 in main
```

Three stack traces: **the access, the free, and the allocation**. That is usually enough to understand the bug without a debugger.

Options go through environment variables: `ASAN_OPTIONS=detect_leaks=0:abort_on_error=1:halt_on_error=0`, and `LSAN_OPTIONS=suppressions=lsan.supp`. Set `ASAN_OPTIONS=help=1` to list them all.

Blind spots:
- An overflow **inside** an object (`struct { int a[5]; int b; }`, writing `a[5]`) is invisible: the memory is valid, it just belongs to another field. UBSan's `bounds` check catches the array index.
- LSan scans memory *conservatively*: if a copy of a pointer survives anywhere (a stack slot, a register), the block counts as reachable. In this exercise, LSan missed a leak in a gcc `-O1` build, and found it with clang and at `-O0`.
- Only one of ASan, TSan and MSan can be used per build.

## UndefinedBehaviorSanitizer (UBSan)

```sh
gcc -g -fsanitize=undefined -fno-sanitize-recover=all prog.c
```

It finds **undefined behavior** that the compiler can check cheaply: signed integer overflow, shifts by negative or too-large amounts, division by zero, out-of-bounds array indices with a known bound (`bounds`), misaligned pointers, NULL dereferences, invalid `bool`/`enum` values, and reaching `__builtin_unreachable`.

```
src/stats.c:11:15: runtime error: signed integer overflow: 1450575459 * 31 cannot be represented in type 'int'
```

- By default it prints and **continues**. `-fno-sanitize-recover=all` makes it stop with an error, which is what tests need.
- It is cheap: you can combine it with ASan (`-fsanitize=address,undefined`), and even ship it in production with `-fsanitize-minimal-runtime`.
- Why it matters: the optimizer *assumes* UB never happens. A signed overflow check written as `if (x + 1 < x)` may be deleted entirely at `-O2`. Undefined behavior is not "whatever the hardware does".

## ThreadSanitizer (TSan)

```sh
gcc -g -O1 -fsanitize=thread -pthread prog.c
```

It finds **data races**: two threads accessing the same memory, at least one of them writing, with no *happens-before* ordering (no mutex, atomic or join between them). It also detects lock-order inversions (potential deadlocks) and some misuse of mutexes.

```
WARNING: ThreadSanitizer: data race (pid=63850)
  Write of size 8 at 0x555555558018 by thread T1:
    #0 work src/counter.c:13
  Previous read of size 8 at 0x555555558018 by thread T2:
    #0 work src/counter.c:13
  Location is global 'total' of size 8 at 0x555555558018
```

TSan reports races that **could** happen, given the synchronization it saw. The bad interleaving does not have to occur in this particular run, which is what makes it so much better than "run it 100 times". Cost: 5–15× CPU, 5–10× memory.

## MemorySanitizer (MSan, clang only)

```sh
clang -g -O0 -fsanitize=memory -fsanitize-memory-track-origins=2 prog.c
```

It finds reads of **uninitialized memory** that affect behavior: a branch, a pointer, or data passed to a system call. With origin tracking, it also says where the memory came from:

```
WARNING: MemorySanitizer: use-of-uninitialized-value
    #0 in main src/options.c:18:9
  Uninitialized value was created by an allocation of 'o' in the stack frame
    #0 in main src/options.c:16:5
```

MSan requires **every** piece of code in the program to be instrumented, libraries included; otherwise it reports false positives. Plain libc is handled through interceptors, but C++ programs need an MSan-built libc++. Optimization affects the report: at `-O1`, clang turned the branch on the uninitialized field into branchless code, so MSan reported a later line and lost the origin. Use `-O0` for MSan when the report looks odd.

## Valgrind

```sh
valgrind --leak-check=full --track-origins=yes ./prog args     # memcheck, the default tool
valgrind --tool=helgrind ./prog                                # races and lock-order problems
valgrind --tool=massif ./prog && ms_print massif.out.*         # heap profiling
valgrind --tool=callgrind ./prog                               # CPU profiling (kcachegrind)
```

Valgrind runs the **unmodified** binary on a synthetic CPU. That means no recompiling, and it even works on third-party binaries (build with `-g` for line numbers). Cost: 20–50× slower. It finds invalid reads and writes on the heap (but **not** stack or global overflows), uses of uninitialized values (like MSan), invalid or double frees, and leaks:

```
==56920== 8 bytes in 2 blocks are definitely lost in loss record 1 of 1
==63901== Conditional jump or move depends on uninitialised value(s)
==63901==    at 0x40011E5: main (options.c:18)
==63901==  Uninitialised value was created by a stack allocation
```

Leak categories: *definitely lost* (no pointer to the block remains: fix it), *indirectly lost* (reachable only from a lost block), *possibly lost* (only interior pointers), and *still reachable* (pointers remain at exit; usually fine). Do not combine valgrind with sanitizer builds.

## Which runtime tool for which bug?

| Bug | ASan | UBSan | TSan | MSan | valgrind |
|-----|:----:|:-----:|:----:|:----:|:--------:|
| heap overflow | ✔ | partly (`object-size`) | | | ✔ |
| stack / global overflow | ✔ | partly (`bounds`) | | | |
| use after free | ✔ | | ✔ | ✔ (freed memory = uninitialized) | ✔ |
| leak | ✔ (LSan) | | | | ✔ |
| uninitialized read | | | | ✔ | ✔ |
| signed overflow, bad shift, ... | | ✔ | | | |
| data race | | | ✔ | | ✔ (helgrind) |
| recompile needed | yes | yes | yes | yes, everything | **no** |
| typical slowdown | 2× | 1.2× | 5–15× | 3× | 20–50× |

## Static analysis

### `gcc -fanalyzer`

```sh
gcc -fanalyzer -c prog.c
```

GCC's interprocedural, path-sensitive analyzer. It explores paths through the program and reports double frees, use after free, leaks of memory and `FILE*`, NULL dereferences, unsafe calls in signal handlers, and more. Every warning comes with the **path** that leads to it (the events `(1)`, `(2)`, ... in the output). Its limits: it gives up on paths it considers too complex, silently (`-Wanalyzer-too-complex` shows where). Here, it found the use after free in `history.c`, but missed the leaks that the clang analyzer found.

### The clang static analyzer

```sh
clang --analyze -Xclang -analyzer-output=text prog.c     # one file
scan-build make                                          # a whole build (package clang-tools)
```

Symbolic execution over many checkers: `core.*` (NULL dereference, uninitialized values, division by zero), `unix.Malloc` (leaks, double free, use after free), `unix.Stream` (`FILE*` leaks, use after `fclose`), `deadcode`, `security`, and more. Like `-fanalyzer`, it explains its reasoning step by step (`Assuming 'buf' is equal to NULL`, `Taking false branch`, ...).

### clang-tidy

```sh
clang-tidy src/*.c -- -std=c17 -D_POSIX_C_SOURCE=200809L   # flags after --
clang-tidy -p build src/*.c                                 # or: read compile_commands.json
clang-tidy --fix ...                                        # apply automatic fixes (review them!)
```

A linter with hundreds of checks, configured with a **`.clang-tidy`** file that applies to the files below it:

```yaml
Checks: >
  -*,
  bugprone-*,
  cert-*,
  -cert-err33-c,          # unchecked printf/fprintf return values: too noisy here
  clang-analyzer-*,       # the whole clang static analyzer is included
  performance-*,
  portability-*
```

Useful groups: `bugprone-*` (suspicious constructs), `cert-*` (the CERT C secure coding rules: `atoi` cannot report errors → `cert-err34-c`), `clang-analyzer-*`, `misc-*`, `readability-*`, and `concurrency-*`. Start with few checks, then add more. Disable a check for one line with `// NOLINT(check-name)` and a comment saying why. CMake can run it during the build: `set(CMAKE_C_CLANG_TIDY clang-tidy)`.

### cppcheck

```sh
cppcheck --enable=warning,performance,portability --error-exitcode=1 src/
```

An independent analyzer with its own engine, and few false positives. Here it found both leaks in `config.c`.

### No tool finds everything

The matrix in `solution/NOTES.md` shows each tool on each bug. Every bug was found by at least two tools, and no tool found every bug.

## Hardening is not sanitizing

These are production flags that turn some bugs into clean crashes, rather than tools for finding bugs:

- `-D_FORTIFY_SOURCE=3` (with `-O1` or higher): checked versions of `strcpy`, `memcpy`, `sprintf`, ... when the buffer size is known. **Ubuntu enables it by default.** It aborts with `*** buffer overflow detected ***`, and it **preempts ASan's** much more detailed report. That is why sanitizer builds here use `-U_FORTIFY_SOURCE`.
- `-fstack-protector-strong` (stack canaries), `-fstack-clash-protection`, `-fcf-protection` (CET), `-D_GLIBCXX_ASSERTIONS`, and PIE + RELRO: `-pie -Wl,-z,relro,-z,now`.

## Debugging tips

- **Sanitizer reports show `??` or raw addresses**: build with `-g`, and make sure `llvm-symbolizer` is in `PATH` (or `ASAN_SYMBOLIZER_PATH=...`).
- **A report takes 15+ seconds to appear**: the symbolizer is trying to download libc symbols through debuginfod. Set `export DEBUGINFOD_URLS=` (the same problem as gdb/lldb in exercise 24).
- Stop in the debugger at the moment of the error: `ASAN_OPTIONS=abort_on_error=1`, or a breakpoint on `__asan_report_error` (ASan), `__ubsan_handle_*` (UBSan), or `__tsan_on_report` (TSan).
- A sanitizer build behaves differently? You have UB: the program's behavior was never defined in the first place.
- After changing flags, `make clean`: Makefiles do not track flags, so old objects are reused.

## Common pitfalls

- Testing only the release build. Run the test suite under ASan+UBSan in CI, and under TSan for threaded code.
- Mixing sanitizers and valgrind, or linking a sanitizer object with a non-sanitizer one.
- Treating "valgrind/ASan is clean" as "no bugs": they only saw the paths that ran.
- Ignoring "possibly lost" leaks, or a flood of warnings: fix or suppress them, so new ones stand out.
- Silencing analyzers globally instead of fixing the code, or suppressing per line with a reason.

## Further reading

- Clang docs: AddressSanitizer, UndefinedBehaviorSanitizer, ThreadSanitizer, MemorySanitizer: <https://clang.llvm.org/docs/>
- The google/sanitizers wiki: <https://github.com/google/sanitizers/wiki>
- Valgrind manual: <https://valgrind.org/docs/manual/>
- GCC static analyzer: `man gcc` (the `-fanalyzer` section), <https://gcc.gnu.org/wiki/StaticAnalyzer>
- clang-tidy checks list: <https://clang.llvm.org/extra/clang-tidy/checks/list.html>
- John Regehr, *A Guide to Undefined Behavior in C and C++*
