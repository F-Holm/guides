# 03 · CMake

## Goals

- Understand what CMake is (and is not), and the configure → generate → build cycle.
- Write *modern*, target-based CMake: libraries, executables, usage requirements.
- Use build types, options, tests (CTest), install rules and presets.

## What CMake is

CMake is a **build system generator**. It does not compile anything itself: it reads `CMakeLists.txt` and *generates* a build system (Makefiles, Ninja files, Visual Studio or Xcode projects), which then does the actual building. This makes the same project buildable on Linux, macOS and Windows with any compiler.

```
CMakeLists.txt ──configure+generate──▶ build-cmake/ (Makefile or build.ninja) ──build──▶ binaries
                 cmake -S . -B build-cmake            cmake --build build-cmake
```

Always build **out of source**: every generated file goes into the build directory, so `rm -rf build-cmake` is a full clean, and you can keep several builds side by side:

```sh
cmake -S . -B build-cmake                               # configure (default generator: Unix Makefiles)
cmake --build build-cmake -j                            # build in parallel
cmake -S . -B build-ninja -G Ninja                      # a different generator
CC=clang cmake -S . -B build-clang                      # a different compiler (only on first configure)
cmake -S . -B build-dbg -DCMAKE_BUILD_TYPE=Debug        # a different build type
```

## A minimal project

```cmake
cmake_minimum_required(VERSION 3.20)       # enables the policies (behaviors) of this version
project(hello VERSION 1.0 LANGUAGES C)

add_executable(hello src/main.c)
```

## Targets and usage requirements

Modern CMake is built around **targets**. Every property (include directories, definitions, compile options, libraries to link) is attached to a target with a `target_*` command and a scope:

| Scope | Applies to the target itself | Propagates to targets that link it |
|-------|------------------------------|-------------------------------------|
| `PRIVATE` | yes | no |
| `INTERFACE` | no | yes |
| `PUBLIC` | yes | yes |

```cmake
add_library(geometry STATIC src/vec.c src/shape.c)
target_include_directories(geometry PUBLIC include)        # users of geometry need include/ too
target_compile_definitions(geometry PRIVATE GEOMETRY_INTERNAL=1)
target_link_libraries(geometry PRIVATE m)                  # libm is an implementation detail

add_executable(app src/main.c)
target_link_libraries(app PRIVATE geometry)                # app automatically gets -Iinclude
```

Prefer this over the old directory-wide commands (`include_directories`, `add_definitions`, `link_libraries`, setting `CMAKE_C_FLAGS`), which leak settings into every target.

## Library types

```cmake
add_library(foo STATIC ...)     # libfoo.a
add_library(foo SHARED ...)     # libfoo.so / .dylib / .dll
add_library(foo ...)            # STATIC or SHARED depending on BUILD_SHARED_LIBS
add_library(foo INTERFACE)      # header-only: no sources, only usage requirements
add_library(foo OBJECT ...)     # just compiled objects, to reuse in other targets
```

## Variables, cache and options

```cmake
set(SOURCES src/a.c src/b.c)                 # a normal variable
message(STATUS "Sources: ${SOURCES}")

option(WITH_LOGGING "Enable logging" ON)     # a boolean cache variable: -DWITH_LOGGING=OFF
set(MAX_CLIENTS 64 CACHE STRING "Max clients")
if(WITH_LOGGING)
  target_compile_definitions(app PRIVATE WITH_LOGGING)
endif()
```

*Cache* variables persist in `build-cmake/CMakeCache.txt` between runs and are set with `-D` on the command line. Run `ccmake build-cmake` or `cmake -LH build-cmake` to see them.

## The language standard

```cmake
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)   # fail instead of silently falling back to an older standard
set(CMAKE_C_EXTENSIONS OFF)         # -std=c17 instead of -std=gnu17
```

Or per target: `target_compile_features(app PRIVATE c_std_17)`.

## Build types

For single-configuration generators (Makefiles, Ninja), `CMAKE_BUILD_TYPE` selects the flags:

| Build type | Typical flags |
|------------|---------------|
| `Debug` | `-g` |
| `Release` | `-O3 -DNDEBUG` |
| `RelWithDebInfo` | `-O2 -g -DNDEBUG` |
| `MinSizeRel` | `-Os -DNDEBUG` |

When it is empty you get *no* optimization and *no* debug info, so set a default:

```cmake
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
```

## Generator expressions

These are evaluated at *generate* time, written `$<...>`:

```cmake
target_compile_options(app PRIVATE
  $<$<C_COMPILER_ID:GNU,Clang>:-Wall -Wextra>
  $<$<CONFIG:Debug>:-O0 -g3>)
add_test(NAME run COMMAND $<TARGET_FILE:app> --selftest)
```

## Testing with CTest

```cmake
enable_testing()                                  # or include(CTest)
add_executable(test_vec tests/test_vec.c)
target_link_libraries(test_vec PRIVATE geometry)
add_test(NAME vec COMMAND test_vec)               # passes if the exit status is 0
```

```sh
ctest --test-dir build-cmake --output-on-failure
```

## Installing

```cmake
include(GNUInstallDirs)                            # CMAKE_INSTALL_BINDIR, LIBDIR, INCLUDEDIR
install(TARGETS app geometry
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
```

```sh
cmake --install build-cmake --prefix "$HOME/.local"
```

## Presets

`CMakePresets.json` stores named configurations, so nobody has to remember long command lines:

```json
{
  "version": 6,
  "configurePresets": [
    { "name": "debug", "binaryDir": "build-debug", "generator": "Ninja",
      "cacheVariables": { "CMAKE_BUILD_TYPE": "Debug" } }
  ],
  "buildPresets": [ { "name": "debug", "configurePreset": "debug" } ],
  "testPresets":  [ { "name": "debug", "configurePreset": "debug",
                      "output": { "outputOnFailure": true } } ]
}
```

```sh
cmake --list-presets
cmake --preset debug && cmake --build --preset debug && ctest --preset debug
```

## Splitting a project into directories

```cmake
# CMakeLists.txt (top level)
add_subdirectory(lib)       # runs lib/CMakeLists.txt; its targets are visible everywhere
add_subdirectory(app)
```

## `compile_commands.json`

`set(CMAKE_EXPORT_COMPILE_COMMANDS ON)` writes the exact compile command for every file. Editors (clangd), `clang-tidy` and other tools read it.

## Common pitfalls

- **In-source builds** (`cmake .`) litter the source tree. Always use `-B`.
- **Changing the compiler on an existing build directory** does not work. Delete the directory or use a new one.
- **`file(GLOB ...)` for sources** means CMake does not notice new files until you re-run configure. Listing sources explicitly is the common recommendation.
- **Setting `CMAKE_C_FLAGS` in the CMakeLists.txt** overrides what users pass in. Use `target_compile_options`.
- **`assert` in Release builds.** `Release`, `RelWithDebInfo` and `MinSizeRel` define `NDEBUG`, which removes every `assert()`. A test executable that relies on `assert` then passes without checking anything. Put `#undef NDEBUG` before `#include <assert.h>` in test files, or use a real test framework (exercise 26).
- **Forgetting the scope keyword** (`PRIVATE`/`PUBLIC`) in `target_link_libraries` mixes two signatures and causes an error.

## Further reading

- Official tutorial: <https://cmake.org/cmake/help/latest/guide/tutorial/index.html>
- *Professional CMake* by Craig Scott
- `cmake --help-command target_link_libraries`
