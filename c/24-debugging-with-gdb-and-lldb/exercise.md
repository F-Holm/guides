# 24 · Exercise: five bugs, two debuggers

## Dependencies

- `gcc` + `gdb` (the GCC toolchain) and/or `clang` + `lldb` (the LLVM toolchain), plus `make` or `cmake`
- Optional: `systemd-coredump` (for `coredumpctl`)

```sh
sudo apt install build-essential gdb clang lldb cmake      # Debian/Ubuntu
sudo dnf install gcc gdb clang lldb make cmake             # Fedora
xcode-select --install                                     # macOS: clang + lldb (gdb is not supported on Apple silicon)
```

If a debugger hangs at `run` or takes minutes to start, it is downloading symbols through debuginfod: run `export DEBUGINFOD_URLS=` first (see the theory).

## Goal

The [`starter/`](starter/) folder contains five small programs, each with one bug. Find every bug **with a debugger, not by reading the code first**. Do it with gdb and with lldb (or with whichever one your platform has, twice). Then fix the bugs.

```sh
cd starter
make                 # debug build (-O0 -g3) in build/debug/
make CC=clang        # the same with the LLVM toolchain
cmake -S . -B build-cmake && cmake --build build-cmake   # CMake defaults to Debug here
```

## Tasks

For each program, write down in `NOTES.md`: the symptom, the debugger commands you used (gdb **and** lldb), what they showed, the root cause, and the fix.

1. **`inventory banana kiwi`** crashes with a segmentation fault.
   Run it under the debugger, get a backtrace, and move to the first frame of *your* code. Which pointer is bad, and why?
2. **`scores`** with the default input `"90 85 77 64 88 93"` reports `94 scores`, but there are 6.
   Use a **conditional watchpoint** on `s->count` that only stops when it becomes greater than 5. Which line wrote to it? Prove that `&s->scores[5] == &s->count`.
3. **`primes`** says there are 29 primes below 100 (there are 25).
   Use a **conditional breakpoint** so you stop only while checking 9, step through the loop, and use `finish` to see the return value.
4. **`bank`** never finishes.
   Start it in the background, **attach** to its PID, list the threads, get every thread's backtrace, and show which thread owns each mutex. Detach without killing it, then kill it from the shell.
   (On Linux with `ptrace_scope = 1`, `bank` allows attaching with `prctl`. Find that call and explain it.)
5. **`spawner`** prints `worker died with signal 11`, but running the parent under the debugger shows nothing wrong.
   Make the debugger **follow the child** after `fork`, and find the crash.
6. **Core dump**: make `inventory banana kiwi` leave a core file (`ulimit -c unlimited`; check `/proc/sys/kernel/core_pattern`), and get the same backtrace from the core with both debuggers, **without** re-running the program.
7. **Optimized code**: build with `make release` (`-O2 -g`) and break in `is_prime`. Which variables are `<optimized out>`? Why does the backtrace show `main` without an address?
8. **Batch mode**: turn at least two of your sessions into script files (`.gdb`, `.lldb`) that run non-interactively (`gdb -batch -x`, `lldb -b -s`).
9. Fix all five bugs in your own copy, and write a script that proves each one is fixed.

## Expected results

| Program | Before | After the fix |
|---------|--------|---------------|
| `inventory banana kiwi` | `Segmentation fault` | `banana: 12`, then `inventory: kiwi: no such item` on stderr; exit status 1 |
| `scores` | `94 scores, average <garbage>` | `5 scores, average 80.80`, plus a warning about the ignored sixth score |
| `primes 100` | `29 primes below 100` | `25 primes below 100` |
| `bank` | hangs | `alice 90, bob 110` |
| `spawner` (no `WORKER_NAME`) | `worker died with signal 11` | `worker anonymous (9 chars) handled 3 jobs` |

## Stretch goals

- Use gdb's TUI (`gdb -tui`, `layout split`) or lldb's `gui` for one of the sessions.
- `scores` corrupts memory without crashing. Build it with `-fsanitize=address`, then with `-fsanitize=undefined`. Which one points at the line that does the bad write, and why does the other only complain later? (Exercise 25.)
- Write a gdb `commands` block (or an lldb `breakpoint command add`) that prints `n` and the return value of every `is_prime` call, without stopping.
- Use `rr` (`rr record ./primes`, then `rr replay`) to step **backwards** from the wrong result to its cause (`reverse-next`, `reverse-continue`). Linux, Intel/AMD CPUs only.
