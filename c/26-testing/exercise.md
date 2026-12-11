# 26 · Exercise: test a SemVer library

## Dependencies

- `make` and/or `cmake` (≥ 3.25 for `cmake --workflow`), and `gcc` or `clang`
- `gcov` (comes with GCC); optional: `lcov` (HTML coverage reports), `prove` (part of Perl, for TAP), `python3` (for the mutation script)

```sh
sudo apt install build-essential cmake lcov perl python3       # Debian/Ubuntu
sudo dnf install gcc make cmake lcov perl python3              # Fedora
brew install cmake lcov                                        # macOS (perl and python3 are preinstalled)
```

## Goal

Write a small library, **test-first where you can**, together with its test framework, its integration tests, and the build integration needed to run everything with one command.

The library implements [Semantic Versioning 2.0.0](https://semver.org): versions like `1.2.3`, `1.0.0-rc.1` and `2.0.0+build.5`.

## Requirements

### The library: `include/semver.h`, `src/semver.c`

1. `semver_parse(text, &v)` fills `struct semver {major, minor, patch, pre, build}` and returns an error code that distinguishes: an empty version or part, a syntax error, a leading zero (`01.2.3`, or `1.0.0-alpha.01`), a number too large, and prerelease/build text over 64 characters. Build metadata **may** have leading zeros (`1.0.0+001`). Numbers must fit in `unsigned long long`.
2. `semver_compare(a, b)` implements SemVer precedence (spec section 11):
   - major, minor, patch numerically;
   - a version with a prerelease is *lower* (`1.0.0-rc.1 < 1.0.0`);
   - prerelease identifiers compare left to right: numeric ones by value, alphanumeric ones in ASCII order, numeric before alphanumeric, and a shorter list is lower when all shared identifiers are equal;
   - build metadata is ignored.
3. `semver_format`, `semver_bump(v, MAJOR|MINOR|PATCH)` (resets the lower parts and clears prerelease and build; fails on overflow), and `semver_strerror`.

### The CLI: `src/main.c`

4. `semver sort` (sorts stdin; reports each invalid line with its number; exit status 1 if any line was invalid), `semver cmp A B` (prints `<`, `=` or `>`), and `semver bump PART VERSION`.

### The tests

5. `tests/minitest.h`: a header-only framework with `TEST`, `CHECK`, `REQUIRE`, `CHECK_INT_EQ` and `CHECK_STR_EQ`; failure messages with file, line and both values; TAP output; running only the tests named on the command line; `--list`; exit status 0 or 1.
6. `tests/test_semver.c`: unit tests, including **table-driven** tests of valid and invalid versions, and the full precedence example from the spec (check every *pair*, not just neighbors).
7. `tests/cli_test.sh`: integration tests of the three commands, in TAP format.
8. The tests must keep working in Release builds (`NDEBUG`!).

### Build integration

9. Make: `make test` (unit + integration), `make MODE=asan test`, `make coverage` (gcov summary; plus an lcov HTML report if lcov is installed), and `make prove`.
10. CMake + CTest: **one CTest test per `TEST()`**, discovered automatically from the source; labels `unit` and `integration`; a timeout; one `WILL_FAIL` test (asking the runner for a test that does not exist must fail); and a `CMakePresets.json` with a `dev` workflow (Debug, sanitizers, configure + build + test).

### Quality of the tests

11. Reach 100% **line** coverage of `semver.c`, or explain each remaining line.
12. Write a mutation script: apply a list of small source changes one at a time, and report which ones the unit tests do **not** catch. Use at least 10 mutants, and add tests until none survives.

## Example

```
$ printf '1.10.0\n1.0.0\n1.0.0-rc.1\n1.2.0\n1.0.0-beta.11\n1.0.0-beta.2\n' | ./build/release/semver sort
1.0.0-beta.2
1.0.0-beta.11
1.0.0-rc.1
1.0.0
1.2.0
1.10.0
$ ./build/release/semver bump minor 1.2.3-rc.1+b
1.3.0
$ ./build/release/test_semver compare_spec_example
TAP version 13
1..1
ok 1 - compare_spec_example
$ ctest --test-dir build-cmake -L unit -j 8
```

## Stretch goals

- **Property-based tests**: generate random valid versions, and check that `compare` is antisymmetric (`cmp(a,b) == -cmp(b,a)`) and transitive, and that `parse(format(v)) == v`.
- **Fuzzing**: a libFuzzer target (`clang -fsanitize=fuzzer,address`) that feeds arbitrary bytes to `semver_parse`, and checks that any version it accepts round-trips through `semver_format`.
- Port the tests to Unity or cmocka, and compare the result with `minitest.h`.
- Add `semver_satisfies("^1.2.0", v)` (npm-style ranges) test-first: write the tests, see them fail, then implement.
