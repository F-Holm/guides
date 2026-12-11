# 02 · Exercise: `shapes`, a library and two programs with one Makefile

## Dependencies

- `g++` ≥ 14 or `clang++` ≥ 18, GNU `make`, `ar` (binutils), `git` (for the version)
- `cmake` ≥ 3.24 (for the CMake build)

```sh
sudo apt install build-essential clang cmake git     # Debian/Ubuntu
sudo dnf install gcc-c++ make clang cmake git        # Fedora
xcode-select --install && brew install cmake         # macOS (use gmake if make is too old)
```

## Goal

Write a Makefile for a project with a source tree: a static library, a program and a test program, with exact dependencies, safe parallel builds and a generated version header.

## Requirements

1. **Library `geometry`** (`include/geometry/shape.hpp`, `src/geometry/*.cpp`):
   - an abstract `Shape` with a **virtual destructor** and `name()`, `area()`, `perimeter()`;
   - `Circle`, `Rectangle` and `Polygon` (shoelace formula), whose constructors throw `std::invalid_argument` on invalid sizes, including NaN;
   - `std::unique_ptr<Shape> parse_shape(std::string_view)` for `circle R`, `rect W H` and `polygon X1 Y1 X2 Y2 ...`, with extra spaces tolerated.
2. **`shapes`** reads shapes from stdin and prints `name / area / perimeter` with `std::println`, then a `total` line. It skips blank lines and `#` comments. Bad lines go to stderr as `shapes: line N: <message>`, and make the exit status 1. `shapes --version` prints the version.
3. **`test_geometry`**: checks with a small `CHECK` macro (no framework yet), including exception cases.
4. **Makefile**:
   - objects mirror the source tree under `build/<mode>/` (one pattern rule, `$(@D)`);
   - `libgeometry.a` is built with `$(AR) rcs`; `shapes` links with `-L... -lgeometry` placed after the objects;
   - `-MMD -MP` and `-include` of the `.d` files;
   - `build/<mode>/gen/version.hpp` holds `git describe --tags --always --dirty` (or `unknown`), and its timestamp only changes when its content changes;
   - `make -j16` from scratch always succeeds;
   - targets `all debug asan test run clean`, and `print-VAR`.
5. **CMake** builds the same targets, and generates the header with `file(CONFIGURE ...)`.
6. Test that incremental builds are exact:
   - right after a build, `make` does nothing;
   - touching a `.cpp` rebuilds only that object, the archive and the programs;
   - touching `shape.hpp` rebuilds every object that includes it.

## Example

```
$ make -j8 run
generated build/release/gen/version.hpp (10fe1b1)
...
circle     area      7.069  perimeter      9.425
rectangle  area     10.000  perimeter     13.000
polygon    area     21.000  perimeter     18.485
total      area     38.069
$ printf 'circle 1\nrect 2\n' | ./build/release/shapes
circle     area      3.142  perimeter      6.283
shapes: line 2: unknown shape or wrong number of values: rect 2
total      area      3.142
$ make print-LIB_OBJS
LIB_OBJS = build/release/geometry/circle.o build/release/geometry/parse.o build/release/geometry/polygon.o
```

## How to test

```sh
make test && make CXX=clang++ MODE=asan test
make && make --trace                         # nothing rebuilt
touch src/geometry/circle.cpp && make        # one compile, ar, two links
for i in 1 2 3 4 5; do make clean && make -s -j16 || echo RACE; done
```

## Stretch goals

- Put `-lgeometry` before the objects and read the error.
- Add a shared-library mode (`-fPIC`, `libgeometry.so`, rpath; see [C exercise 12](../../c/12-static-and-shared-libraries/theory.md)).
- Use `ccache` and time a clean rebuild with and without it.
- Add an `install` target honoring `PREFIX` and `DESTDIR`.
