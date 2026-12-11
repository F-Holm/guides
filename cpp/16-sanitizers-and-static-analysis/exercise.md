# 16 · Exercise: seven C++ bugs, nine tools

## Dependencies

- `g++` ≥ 14 and `clang++` ≥ 18, `make` or `cmake`
- `valgrind`, `clang-tidy`, `cppcheck`

```sh
sudo apt install build-essential clang clang-tidy valgrind cppcheck cmake ninja-build      # Debian/Ubuntu
sudo dnf install gcc-c++ clang clang-tools-extra valgrind cppcheck cmake ninja-build      # Fedora
brew install llvm cppcheck cmake ninja        # macOS: clang-tidy is in llvm; valgrind does not run on macOS
```

## Goal

The [`starter/`](starter/) folder has seven small programs, each with one bug that is typical of C++. Find each bug with the tools, not by reading the code first, and learn which tool sees which kind of bug, and why.

```sh
cd starter
make                         # plain -O0 -g build (for valgrind)
make SAN=address             # also: undefined, thread, libdebug, release
make warnings | scan | tidy | cppcheck
cmake -B build-asan -DSANITIZER=address && cmake --build build-asan
```

| Program | Symptom (plain build) |
|---------|-----------------------|
| `greet` | garbage instead of the name |
| `team` | `added  with 0 roles` |
| `average` | `sum -294967295` |
| `podium` | aborts with an assertion; at `-O2`, prints `3. 0` |
| `ready` | works at `-O0`; try `-O1` and `-O2` with both compilers |
| `import` | looks right |
| `meter` | a random number of readings |

## Tasks

1. For each program, find the bug with at least one **dynamic** and one **static** tool, where possible. Record the tool, the key lines of its report, and your explanation in `NOTES.md`.
2. Build a **matrix**: the rows are the programs; the columns are ASan, UBSan, TSan, the libstdc++ debug mode, valgrind (memcheck; helgrind for `ready`), compiler warnings, the Clang static analyzer, clang-tidy, and cppcheck. Fill each cell with "found" or "-". Explain at least three surprises, for example:
   - why only one tool sees `team`'s bug;
   - why TSan reports a bug in a single-threaded program;
   - why valgrind sees nothing in `podium`.
3. `podium` aborts at `-O0`, but not at `-O2`, without any special flag. Find out why: look for `_GLIBCXX_ASSERTIONS` in `bits/c++config.h`.
4. Run `ready` built with `g++ -O0`, `-O1` and `-O2`, and with `clang++ -O1`. Explain each result from the C++ rules (a data race; loops without side effects).
5. Fix all seven bugs. Your fixed versions must:
   - keep the documented behavior (see the table below);
   - produce no report from any tool in the matrix, with the provided `.clang-tidy` configuration.

   Which fix for `ready` keeps helgrind quiet? Is `std::atomic<bool>` with `wait()` correct, and what does helgrind say about it?
6. Automate it: write a script that runs every tool on every program and prints the matrix. Run it in "must be clean" mode on your fixed code.

## Expected behavior after the fixes

| Command | Output |
|---------|--------|
| `greet` / `greet Grace Hopper` | `hello, Augusta Ada King-Noel` / `hello, Grace Hopper` |
| `team` | `added ana with 2 roles`, `added bo with 2 roles`, `2 members` |
| `average` / `average 1 2 3` | `sum 4000000001, mean 1.33333e+09` / `sum 6, mean 2` |
| `podium` / `podium 5 9 1 7` | `1. 93`, `2. 71` / `1. 9`, `2. 7`, `3. 5` |
| `ready` | `prepared by the worker`, with every compiler and optimization level |
| `import` | `total 65`, and `import: skipping 'nuts:abc'` on stderr; no leak |
| `meter` | `2 readings, mean 10` |

The [solution](solution/) has the fixed programs, `NOTES.md` with the matrix and every report, and `tests/tools.sh`. `make matrix` checks the starter's findings, and `make test` checks that the fixes are clean.

## Stretch goals

- Rebuild `podium` with spare capacity (`scores.reserve(10)`) and ASan: what changes? Then add `-D_GLIBCXX_SANITIZE_VECTOR`.
- Build `meter` with MemorySanitizer (`clang++ -fsanitize=memory`). How many reports come from inside the standard library, and why?
- Add `-fsanitize=vptr` (part of `-fsanitize=undefined`) and write a program it catches: a `static_cast` to the wrong derived class.
- Turn on `modernize-*` in `.clang-tidy`, run `clang-tidy --fix` on a copy of the starter, and review the diff.
- Add the solution's `tests/tools.sh` to a CI workflow (GitHub Actions: `ubuntu-latest`, apt packages, `make test`).
