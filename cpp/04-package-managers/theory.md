# 04 · Package managers and dependencies

## Goals

- Understand why C++ dependency management is harder than in most languages, and the main approaches.
- Consume third-party libraries with **FetchContent**, **vcpkg** and **Conan 2**, and by **vendoring**, all with the same `CMakeLists.txt`.
- Pin versions and verify downloads, for reproducible and trustworthy builds.

[C exercise 13](../../c/13-dependency-management/theory.md) covered pkg-config, `find_package` and vendoring for C. C++ adds two package managers built for it.

## Why it is hard

There is no standard C++ package format. A library can be:

- **header-only** (nlohmann/json, CLI11): just add the include path;
- **compiled** (fmt): it must be built with a compatible compiler, standard library, C++ standard and build type. Mixing a libc++ build with libstdc++ code, or a `_GLIBCXX_DEBUG` build with a normal one, breaks at link time or, worse, at run time.

So a C++ package manager does more than download: it **builds** each dependency for your exact configuration (compiler, flags, architecture), and caches the binaries.

## The options

| Approach | How | Good for | Watch out for |
|----------|-----|----------|---------------|
| System packages | `apt install libfmt-dev`, then `find_package`/pkg-config | quick starts, Linux distributions | versions differ per OS and release |
| Vendoring | sources copied into the repository (`third_party/`) | full control, offline builds | manual updates and security fixes |
| FetchContent | CMake downloads and builds the sources as part of your project | few dependencies, CMake-only | rebuilt for every build directory |
| vcpkg | Microsoft's manager, a `vcpkg.json` manifest | Windows and cross-platform, CMake-centric | the version baseline concept |
| Conan 2 | JFrog's manager, `conanfile.txt`/`.py`, profiles | many configurations, binary sharing in teams | more concepts (profiles, settings) |

## One `CMakeLists.txt` for all of them

Write the project against **`find_package` and imported targets**. Then the way the dependencies arrive does not matter:

```cmake
target_link_libraries(jsonstat PRIVATE fmt::fmt CLI11::CLI11 nlohmann_json::nlohmann_json)
```

`FetchContent_Declare(... FIND_PACKAGE_ARGS ...)` (CMake 3.24+) makes FetchContent a **fallback**: it first tries `find_package`, and only downloads if that fails.

```cmake
include(FetchContent)
FetchContent_Declare(fmt
  URL https://github.com/fmtlib/fmt/releases/download/12.2.1/fmt-12.2.1.zip
  URL_HASH SHA256=870a49acec5bcdab236aeea834ebd7f0b8548a7d8cea33c996b6873a37f2d50c
  FIND_PACKAGE_ARGS 12 CONFIG)              # = find_package(fmt 12 CONFIG) first
FetchContent_MakeAvailable(fmt)
```

- With vcpkg or Conan, their toolchain file makes `find_package(fmt)` succeed: nothing is downloaded by CMake.
- With neither, the archive is downloaded, its hash verified, and `fmt` is built as a subproject.
- `-DFETCHCONTENT_TRY_FIND_PACKAGE_MODE=NEVER` always downloads, ignoring installed copies.

## FetchContent

- Pin with `URL` + `URL_HASH`, or `GIT_REPOSITORY` + `GIT_TAG <full commit hash>`. A branch name, or a tag that can be moved, is not a pin.
- A tarball download is much faster than a git clone of a large repository.
- Options of the fetched project are set **before** `FetchContent_MakeAvailable`, as cache variables: `set(CLI11_BUILD_TESTS OFF CACHE BOOL "" FORCE)`.
- `-DFETCHCONTENT_SOURCE_DIR_FMT=~/src/fmt` uses a local checkout instead, for debugging a dependency.
- `-DFETCHCONTENT_FULLY_DISCONNECTED=ON` builds offline once the sources are in `_deps/`.
- The dependency's targets become part of your build: its warnings, its options, and its build time.

## vcpkg

```sh
git clone https://github.com/microsoft/vcpkg ~/vcpkg && ~/vcpkg/bootstrap-vcpkg.sh -disableMetrics
export VCPKG_ROOT=~/vcpkg
```

**Manifest mode**: a `vcpkg.json` next to `CMakeLists.txt` lists the dependencies.

```json
{
  "name": "jsonstat",
  "version": "1.0.0",
  "dependencies": ["fmt", "nlohmann-json", "cli11"],
  "builtin-baseline": "a883d1219da1209e38c5bec577673ae309788a89"
}
```

Configuring with vcpkg's toolchain installs the dependencies into the build tree (`vcpkg_installed/`), then `find_package` finds them:

```sh
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake
# or, with the solution's presets:
cmake --preset vcpkg && cmake --build --preset vcpkg
```

Key ideas:
- **Baseline**: a commit of the vcpkg registry. It fixes the version of every port, so the same manifest gives the same versions next year. `vcpkg x-update-baseline` moves it forward.
- **Constraints and overrides**: `{"name": "fmt", "version>=": "12.0.0"}` sets a minimum; `"overrides": [{"name": "fmt", "version": "12.1.0"}]` forces an exact version.
- **Triplets** describe the target: `x64-linux` (static libraries), `x64-linux-dynamic`, `arm64-osx`, `x64-windows`. Set one with `-DVCPKG_TARGET_TRIPLET=...`.
- **Binary caching**: built packages are cached (by default in `~/.cache/vcpkg/archives`), so the next build directory reuses them.
- **Classic mode** (`vcpkg install fmt`) installs globally, without a manifest. Prefer the manifest: it is versioned with the project.

## Conan 2

```sh
pipx install conan
conan profile detect          # writes ~/.conan2/profiles/default from your compiler
```

A `conanfile.txt` declares the requirements and the generators:

```ini
[requires]
fmt/12.2.1
nlohmann_json/3.12.0
cli11/2.7.2

[generators]
CMakeDeps          # writes fmt-config.cmake & co. for find_package
CMakeToolchain     # writes conan_toolchain.cmake and CMake presets
```

```sh
conan install . --output-folder=build-conan --build=missing
cmake --preset conan-release           # a preset generated by CMakeToolchain
cmake --build --preset conan-release
ctest --preset conan-release
```

`conan install` writes the presets into `build-conan/CMakePresets.json`, and a `CMakeUserPresets.json` in the source directory that includes them. The generated presets use Unix Makefiles; add `-c tools.cmake.cmaketoolchain:generator=Ninja` to `conan install` for Ninja.

Key ideas:
- **Profiles** hold the *settings*: OS, architecture, compiler and version, `compiler.cppstd`, `build_type`. Each distinct combination is a different binary package.
- `--build=missing` builds from source what ConanCenter has no binary for.
- **Lockfiles** (`conan lock create .`) pin the exact revisions of the whole graph.
- `conanfile.py` (Python) replaces the `.txt` when you need logic, options, or to **create** packages yourself.
- `conan graph info .` shows the dependency graph, and `conan list "fmt/*"` the cache.

## Vendoring

The solution's Makefile vendors: `scripts/vendor.sh` downloads the same three archives, checks them with `sha256sum --check`, and extracts them into `third_party/`. The Makefile compiles fmt's two source files like project files, and includes the headers with `-isystem`, so warnings in third-party headers are silenced.

Many projects instead **commit** `third_party/`, sometimes through `git subtree` or `git submodule`. Builds are then fully offline and reproducible, and updating becomes an explicit commit you can review.

## Trust and reproducibility

- **Pin** every dependency, to an exact version or commit, so builds do not change by themselves.
- **Verify** downloads with a hash (`URL_HASH`, `sha256sum --check`). A compromised or replaced archive then fails the build, instead of being compiled into your program.
- **Lock** the whole graph (vcpkg baseline, Conan lockfile).
- Check **licenses**: fmt and nlohmann/json are MIT, CLI11 is BSD-3-Clause; all three allow commercial use with attribution.
- Update deliberately, and read the changelogs.

## Debugging dependency problems

```sh
cmake -S . -B build --debug-find-pkg=fmt      # where find_package looked, and why it failed
cmake --build build --verbose                 # which -I and -l flags were really used
vcpkg depend-info fmt                         # a port's dependencies
conan graph info . --format=html > graph.html # Conan's resolved graph
```

A dependency's code can be stepped into with gdb/lldb like your own when it is built from source in Debug (FetchContent, vendoring). Package managers usually build Release; ask for Debug (`-DCMAKE_BUILD_TYPE=Debug` with vcpkg, `-s build_type=Debug` with Conan) when you need to debug inside them.

## Common pitfalls

- Mixing sources: a system `libfmt-dev` found by one target and a fetched fmt built by another, with different versions in one program (ODR violations).
- `GIT_TAG main` in FetchContent: a different build every day.
- Forgetting that a package manager's binaries were built with different flags (`_GLIBCXX_ASSERTIONS`, sanitizers): build the dependencies with the same settings when sanitizing.
- Committing `vcpkg_installed/`, `build-conan/` or the generated `CMakeUserPresets.json` (all ignored in this unit's `.gitignore`).

## Further reading

- CMake, *Using Dependencies Guide*: <https://cmake.org/cmake/help/latest/guide/using-dependencies/>
- vcpkg documentation: <https://learn.microsoft.com/vcpkg/>, especially *Versioning*
- Conan 2 documentation: <https://docs.conan.io/2/>, *Tutorial: consuming packages*
