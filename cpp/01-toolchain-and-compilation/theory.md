# 01 · Toolchain and compilation

## Goals

- Know what `g++` and `clang++` do at each stage: preprocess, compile, assemble, link.
- Choose a C++ standard and a sensible set of warnings.
- Understand **name mangling**, and use `extern "C"` to mix C and C++.
- Know the two standard libraries (libstdc++ and libc++), and query which features your toolchain supports.

## Two compilers, one model

| | GCC | LLVM |
|---|---|---|
| C++ driver | `g++` | `clang++` |
| standard library (default on Linux) | libstdc++ | libstdc++ (or libc++ with `-stdlib=libc++`) |
| debugger | gdb | lldb |

`g++` and `gcc` are the same compiler. The difference is the **driver**: `g++` treats `.c` files as C++ and links the C++ standard library (`-lstdc++`) and runtime. That is why C++ programs are linked with `g++`/`clang++`, never with `gcc`/`cc`.

```cpp
// hello.cpp
#include <print>

int main() {
    std::println("Hello, {}!", "world");   // C++23
}
```

```sh
g++ -std=c++23 -Wall -Wextra -o hello hello.cpp && ./hello
clang++ -std=c++23 -Wall -Wextra -o hello hello.cpp && ./hello
```

## The stages

Exactly as in C (see [C exercise 01](../../c/01-toolchain-and-compilation/theory.md)):

```sh
g++ -std=c++23 -E units.cpp -o units.ii     # 1. preprocess: #include and macros expanded
g++ -std=c++23 -S units.cpp -o units.s      # 2. compile to assembly
g++ -c units.s -o units.o                   # 3. assemble to an object file
g++ main.o units.o -o convert               # 4. link
```

The preprocessed file shows what `#include` really costs. In the solution of this exercise, `units.cpp` has 89 lines, but `units.ii` has more than **22,000** after `<optional>`, `<string_view>` and `<array>` are pasted in. This is why C++ builds are slow, and why precompiled headers and **modules** (`import std;`, C++23) exist.

## Standards and extensions

```sh
g++ -std=c++23 ...      # ISO C++23
g++ -std=gnu++23 ...    # C++23 plus GNU extensions (GCC's default flavor)
```

Use the ISO mode: code that depends on extensions breaks on other compilers. In CMake, set `CMAKE_CXX_EXTENSIONS OFF`.

Standards are not all-or-nothing. A compiler may support most of C++23 but not every library feature. **Feature-test macros** answer precisely:

```cpp
#include <version>

#ifdef __cpp_lib_expected
    // std::expected is available
#endif
static_assert(__cplusplus >= 202302L, "C++23 required");
```

## Warnings

A good baseline:

```sh
-Wall -Wextra -Wpedantic          # the usual three
-Wconversion -Wshadow             # implicit narrowing; a name hiding another
-Wnon-virtual-dtor -Wold-style-cast -Woverloaded-virtual   # C++-specific
-Werror                           # in CI: warnings fail the build
```

```cpp
int total(const std::vector<int> &v) {
    long sum = 0;
    for (int x : v) sum += x;
    return sum;        // -Wconversion: conversion from 'long int' to 'int' may change value
}
```

## Name mangling

C++ allows overloading (`convert(double, Length, Length)` and `convert(double, Temperature, Temperature)`), namespaces, and classes. The linker only knows flat names, so the compiler **encodes** the full signature into each symbol:

```
$ nm units.o            # raw
0000000000000000 T _ZN5units7convertEdNS_6LengthES0_
0000000000000040 T _ZN5units7convertEdNS_11TemperatureES0_
00000000000001f0 T units_km_to_miles
$ nm -C units.o         # demangled (c++filt does the same)
0000000000000000 T units::convert(double, units::Length, units::Length)
0000000000000040 T units::convert(double, units::Temperature, units::Temperature)
00000000000001f0 T units_km_to_miles
```

`_ZN5units7convertEd...` reads as: nested name (`N`), `units` (5 characters), `convert` (7), parameters `double` (`d`), ... The scheme is the Itanium C++ ABI, which GCC and Clang share on Linux and macOS, so their object files link together.

Link errors show mangled or demangled names. `undefined reference to units::convert(double, units::Length, units::Length)` tells you exactly which overload is missing.

## `extern "C"`: mixing C and C++

`extern "C"` turns mangling off, giving a function a plain C name:

```cpp
// C++ code that C can call: no overloading, and no exceptions may escape
extern "C" double units_km_to_miles(double km) noexcept;
```

To call C from C++, the C header must declare its functions `extern "C"` when included from C++:

```c
#ifdef __cplusplus
extern "C" {
#endif

double legacy_celsius_to_fahrenheit(double celsius);

#ifdef __cplusplus
}
#endif
```

Without it, the C++ compiler looks for the mangled `_Z28legacy_celsius_to_fahrenheitd`, while the C object defines `legacy_celsius_to_fahrenheit`. The result is an `undefined reference` at link time.

## Linking: why the C++ driver

C++ code depends on the C++ runtime: `operator new`, exceptions (`__cxa_throw`), RTTI, locales, `std::print`. Link C++ objects with `cc` and they are missing:

```
$ cc main.o units.o legacy.o -o convert
main.cpp:(.text+0x392): undefined reference to `std::locale::classic()'
main.cpp:(.text+0x39d): undefined reference to `std::locale::operator==(std::locale const&) const'
```

`g++ main.o units.o legacy.o -o convert` works. The rule also holds when `main` is written in C but some object is C++.

## Two standard libraries

- **libstdc++** (GNU) is the default on Linux for both `g++` and `clang++`.
- **libc++** (LLVM) is the default on macOS. On Linux: `clang++ -stdlib=libc++` (package `libc++-dev`).

They are **not ABI-compatible**: a `std::string` from one cannot be passed to code built with the other. All the objects and libraries of a program must use the same one.

## Optimization and debug information

Same flags as in C: `-O0 -g3` for debugging, `-O2` for release, `-O1 -g -fsanitize=address,undefined` for sanitizer builds. C++ adds one practical concern: at `-O0`, the many small template functions are not inlined, so debug builds of heavily templated code are much slower than release builds.

## Debugging tips

```sh
# gdb                                   # lldb
gdb ./build/debug/convert               lldb ./build/debug/convert
(gdb) break units::convert              (lldb) breakpoint set -n convert
(gdb) info functions convert            (lldb) image lookup -r -n convert
(gdb) run 100 km mi                     (lldb) run 100 km mi
```

Both debuggers demangle names. `break units::convert` matches **both overloads**; pick one with its parameter list: `break 'units::convert(double, units::Length, units::Length)'`.

## Common pitfalls

- Linking C++ objects with `gcc`/`cc` (undefined references to `std::` and `__cxa_` symbols).
- A C header used from C++ without `extern "C"` (undefined reference to a mangled name).
- An exception escaping an `extern "C"` function into C code (undefined behavior): mark them `noexcept`.
- Mixing libstdc++ and libc++ objects, or objects built with different `-std` flags where the ABI differs.
- Relying on `-std=gnu++23` extensions (variable-length arrays, statement expressions) without noticing.

## Further reading

- `man g++`, `man clang++`, `man nm`, `man c++filt`
- GCC, *Options Controlling C++ Dialect*: <https://gcc.gnu.org/onlinedocs/gcc/C_002b_002b-Dialect-Options.html>
- cppreference, *Feature testing*: <https://en.cppreference.com/w/cpp/feature_test>
- Itanium C++ ABI, mangling: <https://itanium-cxx-abi.github.io/cxx-abi/abi.html#mangling>
