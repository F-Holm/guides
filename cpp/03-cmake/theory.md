# 03 · CMake for C++ libraries

## Goals

- Write target-based CMake where every requirement (include paths, C++ standard, definitions) travels with its target.
- Build a library as static or shared, and control which symbols a shared library exports.
- **Install and export** a library as a CMake package, so other projects use it with `find_package`.
- Drive configure, build and test with **presets** and **workflows**.

The basics (`add_executable`, `add_library`, build types, CTest, simple presets) are in [C exercise 03](../../c/03-cmake/theory.md). This page goes further, into what a reusable C++ library needs.

## Usage requirements, again

Everything is a property of a target, with a scope:

| Scope | Used to build the target | Passed on to targets that link to it |
|-------|--------------------------|--------------------------------------|
| `PRIVATE` | yes | no |
| `INTERFACE` | no | yes |
| `PUBLIC` | yes | yes |

```cmake
target_compile_features(geometry PUBLIC cxx_std_23)   # geometry's headers use C++23: consumers need it too
target_link_libraries(geometry PRIVATE geometry_warnings)   # our warnings are our business
```

Prefer `target_compile_features(... cxx_std_23)` over setting `CMAKE_CXX_STANDARD` for a library: it is a requirement that propagates, not a global setting. `CMAKE_CXX_EXTENSIONS OFF` turns `-std=gnu++23` into `-std=c++23`.

## INTERFACE libraries

An `INTERFACE` library has no sources and produces no file. It only carries usage requirements. Two common uses:

```cmake
# A header-only library
add_library(geometry_format INTERFACE)
target_link_libraries(geometry_format INTERFACE geometry)

# A bundle of flags, applied by linking to it
add_library(geometry_warnings INTERFACE)
target_compile_options(geometry_warnings INTERFACE
  $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic -Wconversion>
  $<$<CXX_COMPILER_ID:MSVC>:/W4>)
```

## ALIAS targets and namespaces

```cmake
add_library(geometry::geometry ALIAS geometry)
```

Consumers always write `geometry::geometry`, whether the library comes from `add_subdirectory`, `FetchContent` or an installed package. A name with `::` is known to be a target: if it is misspelled, CMake reports an error, instead of silently passing `-lgeometry::geometry` to the linker.

## Generator expressions

`$<...>` expressions are evaluated at **generate** time, once the configuration, compiler and target are known:

```cmake
$<$<CONFIG:Debug>:-O0>                         # only in Debug
$<$<CXX_COMPILER_ID:MSVC>:/W4>                 # only with MSVC
$<$<COMPILE_LANGUAGE:CXX>:-Wshadow>            # only for C++ sources
$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>   # while building this project
$<INSTALL_INTERFACE:include>                       # once installed (relative to the prefix)
```

The last two matter most for packaging. The include directory differs between the source tree and the install prefix, and the installed package must not refer to your source tree.

## Static or shared: `BUILD_SHARED_LIBS`

`add_library(geometry src/...)` without `STATIC` or `SHARED` follows the standard option `BUILD_SHARED_LIBS`. Users choose with `-DBUILD_SHARED_LIBS=ON`.

A shared library has an **ABI** to keep stable, and a version scheme:

```cmake
set_target_properties(geometry PROPERTIES
  VERSION ${PROJECT_VERSION}            # libgeometry.so.1.2.0, the real file
  SOVERSION ${PROJECT_VERSION_MAJOR})   # libgeometry.so.1, the soname programs record
```

### Symbol visibility

By default, every non-static function of a shared library is exported, including inline functions from headers and template instantiations. With hidden visibility, only what you mark is exported:

```cmake
set_target_properties(geometry PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
```

```cpp
#define GEOMETRY_API __attribute__((visibility("default")))   // see include/geometry/export.hpp
class GEOMETRY_API Circle final : public Shape { ... };
GEOMETRY_API std::unique_ptr<Shape> parse_shape(std::string_view line);
```

In this exercise's solution, `nm -DC --defined-only libgeometry.so` lists **22** symbols with hidden visibility, and **39** without. The difference is mostly inline functions such as `Circle::name()` and implicitly defined destructors, which consumers compile themselves anyway. A smaller export table means faster loading, fewer accidental ABI commitments, and the same behavior as Windows DLLs, which export nothing by default. CMake's `generate_export_header()` writes such a header for you. The solution writes it by hand to show what it contains.

## Install

```cmake
include(GNUInstallDirs)   # standard directories: bin, lib (or lib64), include
install(TARGETS geometry geometry_format shapes
        EXPORT geometryTargets                       # remember them for the package
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}  # .so
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}) # .a
install(DIRECTORY include/geometry DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
```

```sh
cmake --build build && cmake --install build --prefix /tmp/geo
```

The installed `bin/shapes` must find `lib/libgeometry.so`. An RPATH relative to the binary's own location does that, without `LD_LIBRARY_PATH`:

```cmake
set_target_properties(shapes PROPERTIES INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}")
```

## Export: becoming a CMake package

Three more files turn an installed library into something `find_package` understands:

```cmake
install(EXPORT geometryTargets NAMESPACE geometry:: DESTINATION lib/cmake/geometry)  # imported targets

include(CMakePackageConfigHelpers)
configure_package_config_file(cmake/geometryConfig.cmake.in            # the entry point
  ${PROJECT_BINARY_DIR}/geometryConfig.cmake INSTALL_DESTINATION lib/cmake/geometry)
write_basic_package_version_file(${PROJECT_BINARY_DIR}/geometryConfigVersion.cmake
  COMPATIBILITY SameMajorVersion)                                      # which versions satisfy a request
```

The installed tree of the solution, with a shared library:

```
bin/shapes
include/geometry/{export,format,shape,version}.hpp
lib/libgeometry.so -> libgeometry.so.1 -> libgeometry.so.1.2.0
lib/cmake/geometry/geometryConfig.cmake
lib/cmake/geometry/geometryConfigVersion.cmake
lib/cmake/geometry/geometryTargets.cmake           # defines geometry::geometry and geometry::format
lib/cmake/geometry/geometryTargets-release.cmake   # the file locations for the Release configuration
```

`geometryTargets.cmake` holds the usage requirements, rewritten for the install location:

```cmake
  INTERFACE_COMPILE_DEFINITIONS "GEOMETRY_SHARED"
  INTERFACE_COMPILE_FEATURES "cxx_std_23"
  INTERFACE_INCLUDE_DIRECTORIES "${_IMPORT_PREFIX}/include"
```

A consumer project needs only:

```cmake
find_package(geometry 1.2 CONFIG REQUIRED)
target_link_libraries(consumer PRIVATE geometry::geometry geometry::format)
```

```sh
cmake -S consumer -B build-consumer -DCMAKE_PREFIX_PATH=/tmp/geo
```

With `SameMajorVersion`, a request for `1.2` accepts 1.2.0 and later 1.x versions, while `find_package(geometry 2.0)` fails and reports the version it found.

## Being a good subproject

The same project can be built on its own, or included in another with `add_subdirectory`/`FetchContent` (exercise 04). In the second case, it must not change its parent's settings:

```cmake
if(PROJECT_IS_TOP_LEVEL)
  set(CMAKE_EXPORT_COMPILE_COMMANDS ON)        # global settings only when we are the main project
endif()
option(GEOMETRY_BUILD_TESTS "Build the tests" ${PROJECT_IS_TOP_LEVEL})   # prefixed option names
```

## Presets and workflows

`CMakePresets.json` (committed to git) names the configurations everyone uses. `CMakeUserPresets.json` holds personal ones, and is ignored by git.

```sh
cmake --list-presets
cmake --preset dev && cmake --build --preset dev && ctest --preset dev
cmake --workflow --preset dev          # configure + build + test, in one command
ctest --preset fast                    # a test preset that filters by label
```

Presets can inherit (`"inherits": "dev"`), set cache variables, the generator, the binary and install directories, and environment variables.

## Generators

- **Ninja**: faster than make, and it parallelizes automatically. Use `-G Ninja`.
- **Ninja Multi-Config**: one build tree for all configurations: `cmake --build build --config Debug`.
- Visual Studio and Xcode generators are multi-config too. That is why `CMAKE_BUILD_TYPE` only means something for single-config generators.

## C++20 modules

CMake 3.28+ with Ninja can build named modules:

```cmake
add_library(geometry_mod)
target_sources(geometry_mod PUBLIC FILE_SET CXX_MODULES FILES src/geometry.cppm)
target_compile_features(geometry_mod PUBLIC cxx_std_23)
```

Support in compilers and tools is still maturing (GCC 15 and Clang 21 build simple cases). Modules change how a project is built, so try them in a stretch goal before relying on them.

## Debugging CMake

```sh
cmake -S . -B build --trace-expand 2>&1 | less   # every command, with variables expanded
cmake -S . -B build --graphviz=deps.dot          # the target dependency graph (dot -Tsvg)
cmake --build build --verbose                    # the real compiler and linker commands
# message() does not evaluate $<...>; write a generator expression to a file to see it:
#   file(GENERATE OUTPUT includes.txt CONTENT "$<TARGET_PROPERTY:geometry,INCLUDE_DIRECTORIES>")
cmake -LAH build | less                          # every cache variable, with its help text
```

And for the program, configure a debug build (`--preset dev`) and use gdb or lldb on `build-cmake/dev/shapes`.

## Common pitfalls

- `include_directories()`, `add_definitions()`, `link_libraries()`: directory-wide commands that leak into every target. Use the `target_*` versions.
- An absolute source path in `target_include_directories(... PUBLIC ...)` without `BUILD_INTERFACE`: CMake refuses to export it.
- Forgetting the `NAMESPACE` in `install(EXPORT)`, so consumers get `geometry` instead of `geometry::geometry`.
- Shared library installed without an RPATH (or `ldconfig`): the program fails with `cannot open shared object file`.
- Setting `CMAKE_CXX_FLAGS` for warnings: it applies to every target, including third-party code from `FetchContent`.

## Further reading

- *Professional CMake* by Craig Scott (the most complete reference)
- `cmake --help-command install`, `cmake --help-module CMakePackageConfigHelpers`, `cmake --help-manual cmake-presets`
- CMake documentation, *Importing and Exporting Guide*: <https://cmake.org/cmake/help/latest/guide/importing-exporting/>
