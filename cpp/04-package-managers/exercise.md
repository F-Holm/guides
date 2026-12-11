# 04 · Exercise: `jsonstat`, one project and four ways to get its dependencies

## Dependencies

- `g++` ≥ 14 or `clang++` ≥ 18, `cmake` ≥ 3.24, `ninja`, `make`, `curl`, `tar`, `sha256sum`
- vcpkg (needs `git`, `curl`, `zip`, `unzip`, `tar`) and Conan 2 (needs `pipx`)

```sh
sudo apt install build-essential clang cmake ninja-build curl zip unzip tar pipx   # Debian/Ubuntu
sudo dnf install gcc-c++ clang cmake ninja-build curl zip unzip tar pipx           # Fedora
brew install cmake ninja pipx                                                      # macOS

pipx install conan && conan profile detect
git clone https://github.com/microsoft/vcpkg ~/vcpkg && ~/vcpkg/bootstrap-vcpkg.sh -disableMetrics
export VCPKG_ROOT=~/vcpkg
```

## Goal

Write a small tool that uses three popular libraries, and build it with each of the main ways of getting C++ dependencies, without changing the code or the CMake target definitions.

## Requirements

1. **`jsonstat [-f FIELD]... [--json] [FILE]`** reads a JSON array of objects (from a file, or from stdin by default). For every numeric field, or only the selected ones, it prints count, min, max and mean.
   - Text output: a table, with `fmt` (bold headers only on a terminal). `--json` output: an object per field, with `nlohmann::json`.
   - The arguments are parsed with **CLI11**. `-f` can be repeated, and each occurrence takes one value. `--help` and `--version` come from CLI11.
   - Errors (`invalid JSON: byte N`, `expected a JSON array of objects`, `cannot open FILE`) go to stderr, with exit status 1.
2. The statistics live in a separate library target (`stats`) with a unit test.
3. **FetchContent**: the three dependencies are pinned by URL and SHA-256, with `FIND_PACKAGE_ARGS`, so the same file works with package managers. The configure step reports, for each dependency, whether it was found or built from source.
4. **vcpkg**: a `vcpkg.json` manifest with a `builtin-baseline`, and a `vcpkg` configure preset using `$env{VCPKG_ROOT}`.
5. **Conan 2**: a `conanfile.txt` with the same versions (fmt 12.2.1, nlohmann_json 3.12.0, cli11 2.7.2) and the `CMakeDeps` and `CMakeToolchain` generators.
6. **Vendoring**: `scripts/vendor.sh` downloads the same archives into `third_party/`, verifies their SHA-256 (failing, and deleting the archive, on a mismatch), and extracts them. The Makefile builds everything from there, including fmt's sources, with `-isystem` for third-party headers.
7. `tests/cli.sh` checks the table, `--json`, field selection from stdin, the errors, `--version`, `--help` and an unknown option. Every command runs with `</dev/null`, so a bug that reads stdin fails instead of hanging.
8. Nothing generated is committed: build directories, `third_party/`, `vcpkg_installed/`, `build-conan/`, `CMakeUserPresets.json`.

## Example

```
$ ./build/release/jsonstat tests/sales.json
field         count        min        max       mean
discount          1       0.10       0.10       0.10
price             4       8.25      99.90      32.41
units             4       1.00      30.00      12.50
$ ./build/release/jsonstat --json -f units tests/sales.json
{
  "units": {
    "count": 4,
    "max": 30.0,
    "mean": 12.5,
    "min": 1.0
  }
}
$ cmake --preset vcpkg | grep found
-- fmt: found package in .../build-cmake/vcpkg/vcpkg_installed/x64-linux/share/fmt
...
```

## How to test

```sh
make test                                                      # vendoring
cmake --preset fetch && cmake --build --preset fetch && ctest --preset fetch
cmake --preset vcpkg && cmake --build --preset vcpkg && ctest --preset vcpkg
conan install . --output-folder=build-conan --build=missing
cmake --preset conan-release && cmake --build --preset conan-release && ctest --preset conan-release
git status --ignored                                           # only ignored files were added
```

## Stretch goals

- Add GoogleTest as a test-only dependency in all four setups (a vcpkg *feature* named `tests`, Conan's `test_requires`).
- Create a Conan lockfile and a vcpkg `overrides` entry that pin fmt to 12.1.0, and check that both builds use it.
- Build with the `x64-linux-dynamic` triplet, and inspect `ldd build-cmake/vcpkg/jsonstat`.
- Replace `conanfile.txt` with a `conanfile.py` that uses `cmake_layout` and a `tests` option.
