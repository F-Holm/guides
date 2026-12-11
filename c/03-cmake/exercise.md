# 03 · Exercise: the stats project, now with CMake

## Dependencies

- `cmake` ≥ 3.20 (≥ 3.25 for the presets file), `make`, `gcc` and `clang`
- `ninja` (optional, for the Ninja generator and the presets)

```sh
sudo apt install build-essential clang cmake ninja-build     # Debian/Ubuntu
sudo dnf install gcc clang make cmake ninja-build            # Fedora
brew install cmake ninja                                     # macOS
```

## Goal

Restructure the `stats` program from exercise 02 into a **library plus an application plus tests**, and build it with CMake (while keeping a Makefile that does the same).

## Layout

```
solution/
├── CMakeLists.txt          # top level
├── CMakePresets.json
├── Makefile
├── include/stats.h, input.h   # public headers of the library
├── lib/stats.c, input.c       # → static library "statslib"
├── app/main.c                 # → executable "stats"
└── tests/test_stats.c, input.txt, expected.txt
```

## Requirements

1. `statslib` is a `STATIC` library. Its include directory is `PUBLIC`, and its dependency on `libm` is linked with the correct scope (does the app need to know about it? Remember: with a *static* library, `libm` still has to reach the final link).
2. `stats` links `statslib` and has **no** `target_include_directories` of its own: the headers arrive through usage requirements.
3. Warnings (`-Wall -Wextra -Wpedantic`) are enabled with a generator expression, only for GCC and Clang.
4. C17 is required, with no extensions.
5. `CMAKE_BUILD_TYPE` defaults to `Release` when not set.
6. An option `SANITIZE` (default `OFF`) adds ASan and UBSan.
7. Tests registered with CTest:
   - `unit`: `tests/test_stats.c` uses `assert` to check the mean, stddev, min and max of known inputs, and that `read_numbers` skips invalid tokens (use `fmemopen` to create a `FILE *` from a string). The tests must still check things in `Release` builds (hint: `NDEBUG`).
   - `output`: runs `stats < tests/input.txt` and compares the output with `tests/expected.txt`.
8. `cmake --install` installs `bin/stats`, `lib/libstatslib.a` and the headers to `include/stats/`, using `GNUInstallDirs`.
9. `CMakePresets.json` defines `debug`, `release` and `asan` configure, build and test presets using Ninja.
10. The Makefile builds the same three artifacts (`libstatslib.a`, `stats`, `test_stats`) and has `make test`.

## How to test

```sh
cmake --preset debug && cmake --build --preset debug && ctest --preset debug
cmake -S . -B build-cmake && cmake --build build-cmake -j && ctest --test-dir build-cmake
CC=clang cmake -S . -B build-clang -DSANITIZE=ON && cmake --build build-clang && ctest --test-dir build-clang
cmake --install build-cmake --prefix /tmp/stats-install && find /tmp/stats-install
make test
```

## Stretch goals

- Add an option `STATS_SHARED` that builds the library as `SHARED` instead (or simply honor `BUILD_SHARED_LIBS`).
- Generate `version.h` with `configure_file()` from `PROJECT_VERSION`.
- Export a CMake package (`install(EXPORT ...)`) so that another project can call `find_package(stats)`. Exercise 13 covers the consumer side.
