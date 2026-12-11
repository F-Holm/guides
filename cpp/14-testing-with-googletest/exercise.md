# 14 · Exercise: test a URL shortener with GoogleTest and gMock

## Dependencies

- `g++` ≥ 14 or `clang++` ≥ 19, `make`, `cmake` ≥ 3.25, `curl` and `sha256sum` (the first build downloads GoogleTest 1.17.0)
- Optional: `gcov` (comes with GCC) for coverage

```sh
sudo apt install build-essential clang cmake ninja-build curl     # Debian/Ubuntu
sudo dnf install gcc-c++ clang cmake ninja-build curl             # Fedora
xcode-select --install && brew install cmake ninja coreutils      # macOS (sha256sum is in coreutils)
```

## Goal

Write a small URL shortener library designed for testing: pure functions where possible, and an injected storage interface everywhere else. Then test it thoroughly with GoogleTest, covering every feature from the theory, and integrate the tests with CTest.

## Requirements

1. **`shorty::encode`/`decode`** (base62, alphabet `0-9a-zA-Z`): `decode` rejects an empty string, foreign characters and 64-bit overflow, and accepts leading zeros.
2. **`shorty::parse_url`** → `std::expected<Url, std::string>`:
   - `http`/`https` only, case-insensitive scheme and host;
   - an optional port in 1–65535, defaulting to 80/443;
   - the path defaults to `/`, and must not contain whitespace;
   - each problem has a message: `missing scheme`, `unsupported scheme 'ftp'`, `bad host '...'`, `bad port '...'`, `whitespace in path`.

   **`to_string`** gives the canonical form, omitting default ports.
3. **`shorty::Store`** is an abstract interface (`put_if_absent`, `get`); **`MemoryStore`** implements it.
4. **`shorty::Shortener(Store&, std::function<uint64_t()> next_id)`**:
   - aborts with `next_id is empty` if given no generator;
   - `shorten` validates and canonicalizes the URL, then stores it under `encode(next_id())`, retrying on collisions up to 3 attempts;
   - `resolve` rejects invalid codes without calling the store.
5. **`shorty URL...`** shortens each argument (ids from 100000) and prints each code with its resolved URL.
6. **Tests**, in three files linked into one `unit_tests` binary with `gmock_main`:
   - plain `TEST`s with `EXPECT_*` and `ASSERT_*`;
   - parameterized round trips (`Values` and `Range`);
   - table-driven URL tests with struct parameters and `HasSubstr`;
   - a fixture with a `MemoryStore`;
   - `StrictMock`/`NiceMock` tests: retry order (`InSequence`), giving up after `Times(3)`, `Times(0)` for invalid codes, `ON_CALL`;
   - a death test.
7. Build: CMake uses `FetchContent` (pinned URL and SHA-256, `SYSTEM`, `FIND_PACKAGE_ARGS`) and `gtest_discover_tests`. The Makefile downloads and verifies the same release and compiles GoogleTest from source. `make coverage` reports line coverage with gcov.

## Example

```
$ ./build/release/shorty http://Example.org/a https://x.io:8443
q0U  http://example.org/a
q0V  https://x.io:8443/
$ ./build/release/unit_tests --gtest_brief=1
Running main() from gmock_main.cc
[==========] 55 tests from 9 test suites ran. (1 ms total)
[  PASSED  ] 55 tests.
$ ctest --test-dir build-cmake -R Base62 | tail -1
```

## How to test

```sh
make test && make MODE=asan CXX=clang++ test && make coverage
cmake -S . -B build-cmake -G Ninja && cmake --build build-cmake && ctest --test-dir build-cmake -j8
./build/release/unit_tests --gtest_filter='ShortenerWithMock.*' --gtest_repeat=50 --gtest_shuffle
```

Then break the code on purpose, one change at a time, and check that a test catches each:
- make `decode` accept `-`;
- retry only twice;
- call `store_.get` before validating the code;
- forget to lowercase the host.

## Stretch goals

- Add a `Clock` interface and expiring links; test the expiry with a fake clock instead of `sleep`.
- Write a typed test suite (`TYPED_TEST_SUITE`) that runs the same `Store` contract tests against `MemoryStore` and a second implementation backed by a file.
- Get coverage of `src/` to 100%, and decide whether each extra test was worth it.
- Port two of the test files to Catch2 or doctest, and compare.
