# 15 · Exercise: five C++ bugs, two debuggers

## Dependencies

- `g++` + `gdb` (the GCC toolchain) and/or `clang++` + `lldb` (the LLVM toolchain), plus `make` or `cmake`
- Optional: `systemd-coredump` (for `coredumpctl`)

```sh
sudo apt install build-essential gdb clang lldb cmake      # Debian/Ubuntu
sudo dnf install gcc-c++ gdb clang lldb make cmake         # Fedora
xcode-select --install                                     # macOS: clang + lldb (gdb is not supported on Apple silicon)
```

If a debugger hangs at `run` or takes minutes to start, it is downloading symbols through debuginfod: run `export DEBUGINFOD_URLS=` first.

## Goal

The [`starter/`](starter/) folder contains five small C++ programs, each with one bug that is typical of C++. Find every bug **with a debugger, not by reading the code first**: with gdb on the g++ build, and with lldb on the clang++ build. Then fix the bugs.

```sh
cd starter
make                 # g++ debug build (-O0 -g3) in build/debug/: use with gdb
make clang           # clang++ debug build in build/clang-debug/: use with lldb
cmake -S . -B build-cmake && cmake --build build-cmake   # CMake defaults to Debug here
```

## Tasks

For each program, write down in `NOTES.md`: the symptom, the debugger commands you used (gdb **and** lldb), what they showed, the root cause, and the fix.

1. **`orders`** dies with `terminate called after throwing an instance of 'std::invalid_argument'`.
   Stop where the exception is **thrown**. Which function threw, which caller passed the bad value, and which input line was it?
2. **`sessions`** is supposed to remove every session that expired at time 100, but `bo` and `ed` survive.
   Break on the `erase` call, print the whole vector with the pretty-printer, and follow the iterator across `erase` and `++it`. Which elements are never checked, and why? (lldb cannot dereference this iterator: find another way to see the element.)
3. **`shapes`** prints `shape 0.00` for every shape.
   Inspect an element inside `report`. Which vtable does it point to? Compare `sizeof(Shape)` and `sizeof(Circle)`, and explain where the circle went.
4. **`ledger`** prints `audit: balance` and hangs.
   Start it in the background, **attach**, and get the backtrace. Print the mutex it waits for. Which thread owns it? Detach without killing the process, then kill it from the shell. (The program calls `prctl(PR_SET_PTRACER, ...)`: find out why.)
5. **`stats`** prints the right mean for `double`s, but not for `int`s or `long`s.
   List the instantiations of `mean`, set a breakpoint on **only** `mean<int>`, look at `sum` before the return, and use `finish` to see the returned value.
6. **Core dump**: make `orders` leave a core file (`ulimit -c unlimited`; check `/proc/sys/kernel/core_pattern`). With both debuggers, and **without** re-running the program, find the function that threw and its argument. Why is the throw site still on the stack?
7. **Batch mode**: turn your sessions into script files (`.gdb`, `.lldb`) that run non-interactively (`gdb -batch -x`, `lldb -b -s`).
8. Fix all five bugs in your own copy, and write a script that proves each one is fixed.

## Expected results

| Program | Before | After the fix |
|---------|--------|---------------|
| `orders` | `terminate called ...`, aborts | `apple 7`, `pear 3`, plus `orders: line 4: bad quantity 'x2'` on stderr; exit status 1 |
| `sessions` | `bo`, `cy`, `ed`, `flo` | `cy until 120`, `flo until 200` |
| `shapes` | `shape 0.00` three times, `total 0.00` | `circle 3.14`, `rect 6.00`, `circle 0.79`, `total 9.93` |
| `ledger` | hangs after `audit: balance` | `audit: balance 175` (stderr), `balance 175` |
| `stats` | `mean age 33`, `mean size 1500` | `mean age 33.5`, `mean size 1500.5` |

The [solution](solution/) has the fixed programs, `NOTES.md`, and every session as a script: `make sessions` replays them against the starter, and `make test` checks the fixes.

## Stretch goals

- Rebuild `sessions` with `-D_GLIBCXX_DEBUG`, and run it: what does libstdc++'s debug mode report? Then try `-fsanitize=address`: why does ASan not see this bug?
- Make `Shape` impossible to slice (deleted copy operations, or an abstract class), and read the compiler error for the original `push_back(Circle(1.0))`.
- In gdb, use `skip -rfu ^std::` and step through `totals` in `orders` with `step` only. Compare with lldb's default behavior.
- Write a gdb `commands` block (or an lldb `breakpoint command add`) that prints `values.size()` and the return value of every `mean` instantiation without stopping.
- Run `ledger` under ThreadSanitizer (`-fsanitize=thread`). Does it report the double lock before hanging?
