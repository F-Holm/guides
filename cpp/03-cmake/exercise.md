# 03 · Exercise: package `geometry` for `find_package`

## Dependencies

- `cmake` ≥ 3.24 and `ninja`
- `g++` ≥ 14 or `clang++` ≥ 18, and `make` for the Makefile build
- `nm` (binutils) for the visibility check

```sh
sudo apt install build-essential clang cmake ninja-build     # Debian/Ubuntu
sudo dnf install gcc-c++ clang cmake ninja-build             # Fedora
brew install cmake ninja                                     # macOS
```

## Goal

Turn exercise 02's `geometry` library into a proper CMake package. It should build static or shared, export only its API, install, and be usable from a separate project through `find_package(geometry 1.2 CONFIG REQUIRED)`.

## Requirements

1. `project(geometry VERSION 1.2.0 ...)`. `include/geometry/version.hpp.in` is turned into `version.hpp` by `configure_file`, in the **build** tree.
2. Targets:
   - `geometry`: the compiled library; static or shared depending on `BUILD_SHARED_LIBS`; alias `geometry::geometry`; `target_compile_features(... PUBLIC cxx_std_23)`; include directories through `BUILD_INTERFACE`/`INSTALL_INTERFACE`.
   - `geometry_format`: a header-only `INTERFACE` library (`describe(const Shape&)`), exported as `geometry::format`.
   - `geometry_warnings`: an `INTERFACE` target with per-compiler warnings (generator expressions), used privately and never installed.
   - `shapes` (the program, now printing with `describe`) and `test_geometry`.
3. Shared builds use **hidden visibility**: a `GEOMETRY_API` macro in `include/geometry/export.hpp` marks the public classes and functions; `VERSION`/`SOVERSION` produce `libgeometry.so.1.2.0` and its soname link.
4. `install()` the library, the headers, `version.hpp` and `shapes` (with an `$ORIGIN`-relative `INSTALL_RPATH`), plus `geometryTargets.cmake`, `geometryConfig.cmake` and `geometryConfigVersion.cmake` (`SameMajorVersion`).
5. `consumer/`: a separate project that only knows `find_package(geometry ...)` and the `geometry::` targets.
6. Tests registered with CTest, with labels: `unit` and `cli` (`fast`), and `package` (`slow`), which runs `tests/package_test.sh`. For both static and shared builds, the package test:
   - installs into a temporary prefix, then builds and runs the consumer;
   - runs the installed `shapes`.

   It also checks:
   - the soname link;
   - that the API is exported and inline functions are not;
   - that `find_package(geometry 2.0)` is refused.
7. `CMakePresets.json`:
   - configure presets `dev`, `release`, `shared`, `asan` and `clang`, all using Ninja under `build-cmake/<preset>`;
   - matching build presets;
   - test presets, one of which runs only the `fast` label;
   - workflow presets `dev` and `release`.
8. Settings that would affect a parent project are guarded with `PROJECT_IS_TOP_LEVEL`. `GEOMETRY_BUILD_TESTS` defaults to on only at the top level.
9. A Makefile builds the same static library and programs, and reads the version from `CMakeLists.txt`.

## Example

```
$ cmake --workflow --preset dev
...
100% tests passed, 0 tests failed out of 3
Label Time Summary:
fast    =   0.02 sec*proc (2 tests)
slow    =  13.60 sec*proc (1 test)

$ ./tests/package_test.sh .
ok   static: installed, found by find_package, consumer runs
ok   static: installed shapes runs
ok   shared: installed, found by find_package, consumer runs
ok   shared: installed shapes runs
ok   shared: libgeometry.so.1.2.0 with the libgeometry.so.1 soname link
ok   shared: GEOMETRY_API symbols exported, inline functions hidden
ok   find_package(geometry 2.0) is refused (SameMajorVersion)
all package tests passed
```

## How to test

```sh
cmake --workflow --preset dev
cmake --workflow --preset release
cmake --preset asan && cmake --build --preset asan && ctest --preset asan
make test && make CXX=clang++ test
```

## Stretch goals

- Use `generate_export_header()` instead of the hand-written `export.hpp`, and compare the result.
- Add a `geometry.pc` file for pkg-config users (`configure_file` plus `install(FILES ...)`).
- Make the consumer build with `add_subdirectory(../ geometry)` instead of `find_package`, without changing its `target_link_libraries` line.
- Move `describe` into a C++20 module (`FILE_SET CXX_MODULES`) and `import` it from `shapes`.
- Generate a `.deb` or `.tar.gz` with CPack.
