# 01 · Exercise: `convert`, a unit converter in C and C++

## Dependencies

- `g++` ≥ 14 or `clang++` ≥ 18 (for C++23 `<print>`), a C compiler, `make` or `cmake`
- `nm` (binutils), which comes with the compiler

```sh
sudo apt install build-essential clang cmake     # Debian/Ubuntu
sudo dnf install gcc-c++ clang cmake             # Fedora
xcode-select --install && brew install cmake     # macOS
```

## Goal

Build a small converter whose library is written in C++ and uses some C code, and which C code can call in turn. Along the way, look at every compilation stage and at the symbol names.

## Requirements

1. A library `units` (`include/units.hpp`, `src/units.cpp`) in a namespace `units`:
   - `enum class Length { meter, kilometer, mile, foot }` and `enum class Temperature { celsius, fahrenheit, kelvin }`;
   - two **overloads** `double convert(double value, Length from, Length to)` and `double convert(double value, Temperature from, Temperature to)`;
   - `parse_length` / `parse_temperature` (`std::string_view` → `std::optional<...>`), and `symbol(...)` back to the text (`m km mi ft`, `C F K`);
   - helpers that other files must not see go in an **anonymous namespace**.
2. Celsius to Fahrenheit is done by "legacy" C code (`src/legacy.c`, `include/legacy.h`). The header must work from both C and C++.
3. `extern "C" double units_km_to_miles(double km) noexcept`, called from a **C** program `c_client.c`.
4. `convert <value> <from> <to>` prints the result with `std::println("{:.6g} {}", ...)`. Errors (bad number via `std::from_chars`, unknown unit, length to temperature) go to stderr with exit status 1.
5. `features`: prints the compiler, the standard library, `__cplusplus`, and whether `std::expected`, `std::print`, ranges and `import std;` are available (`<version>`).
6. Makefile targets:
   - `stages`: produces the `.ii`, `.s` and `.o` of `units.cpp`, and prints their line counts.
   - `symbols`: mangled vs demangled names (`nm`, `nm -C`).
   - `link-with-cc`: tries to link `convert` with `$(CC)`, to show the errors.
   - The usual `release`/`debug`/`asan` modes, plus `test`.
7. CMake: a static library target plus three executables. `-Wconversion -Wshadow` apply only to C++ sources (generator expression `$<COMPILE_LANGUAGE:CXX>`).
8. `tests/run.sh <build-dir>` checks conversions, errors and exit statuses.

## Example

```
$ ./build/release/convert 100 km mi
62.1371 mi
$ ./build/release/convert -40 F C
-40 C
$ ./build/release/convert 1 km C
convert: cannot convert km to C
$ ./build/release/c_client
42.195 km = 26.219 mi
$ ./build/release/features
compiler:  gcc 15.2.0
library:   libstdc++ 20260321
__cplusplus = 202302L
std::expected        yes (202211L)
...
```

## How to test

```sh
make test && make CXX=clang++ test
make symbols            # find the two convert overloads, and the unmangled units_km_to_miles
make link-with-cc       # undefined references to std:: symbols
cmake -S . -B build-cmake -G Ninja && cmake --build build-cmake && ctest --test-dir build-cmake
```

## Stretch goals

- Remove the `extern "C"` block from `legacy.h` and read the link error. Which name was the linker looking for?
- Demangle a name by hand, then check it with `c++filt _ZN5units6symbolENS_6LengthE`.
- Build with `clang++ -stdlib=libc++` (install `libc++-dev`), and compare `nm -C` of `std::string_view` in both libraries.
- Try `import std;` with GCC 15 (`-fmodules`) or Clang, and compare build times with the `#include` version.
