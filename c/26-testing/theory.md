# 26 · Testing

## Goals

- Write unit tests in plain C: `assert`, then a minimal test framework of your own.
- Organize tests: table-driven cases, test names, one process per test.
- Run tests from `make` and from **CTest**, with labels, filters, parallelism and presets.
- Measure what the tests exercise (**coverage**), and whether they would catch bugs (**mutation testing**).

## Kinds of tests

| Kind | Tests | Here |
|------|-------|------|
| **Unit** | one function or module, in isolation, fast | `tests/test_semver.c` against the library |
| **Integration** | components together, often the real program | `tests/cli_test.sh` runs `semver` as a user would |
| **End-to-end / system** | the deployed thing | the servers' shell tests in exercises 17–23 |
| **Fuzz / property** | random or generated inputs, checking invariants | stretch goals |

A good unit test is **fast** (milliseconds), **deterministic** (no timing, network or randomness without a fixed seed), **independent** (any order, alone or together), and has a **name that says what is checked**: `compare_ignores_build`, not `test3`.

## Level 0: `assert`

```c
#include <assert.h>
int main(void) {
    assert(add(2, 2) == 4);
    assert(strcmp(trim("  x "), "x") == 0);
    return 0;          /* reaching here means every assert passed */
}
```

On failure: `test: test.c:3: main: Assertion 'add(2, 2) == 4' failed.`, then `abort()`. It is a fine start, but:

- **`NDEBUG` removes every `assert`.** CMake's Release build type defines it, so the tests silently test nothing (exercise 03 hit this). Put `#undef NDEBUG` before `#include <assert.h>` in test files.
- The first failure stops everything, and you do not see the actual values.
- Never put side effects in an `assert` (`assert(fread(...) == n)`): in a release build, the call disappears too.

In the *code under test*, `assert` is for **invariants** ("this cannot happen if my code is correct"), never for validating input.

## Level 1: a minimal framework

`solution/tests/minitest.h` is about 100 lines. Its ideas are the same as those of every C test framework:

```c
TEST(compare_ignores_build) {                 /* expands to: static void compare_ignores_build(void) */
    CHECK_INT_EQ(cmp("1.0.0+a", "1.0.0+b"), 0);   /* records a failure, and continues */
    REQUIRE(p != NULL);                           /* records a failure, and ends this test */
}

static const struct mt_test tests[] = {
    MT_ENTRY(compare_ignores_build),             /* {"compare_ignores_build", compare_ignores_build} */
};
int main(int argc, char **argv) { return MT_RUN(tests, argc, argv); }
```

The tricks worth knowing:

- **`#cond` stringification and `__FILE__`/`__LINE__`** make a failure report itself: `tests/test_semver.c:135: cmp(1.0.0-alpha.1, 1.0.0-alpha.beta) = 1, expected -1`.
- **Evaluate macro arguments once**: `CHECK_INT_EQ(f(), 3)` stores `f()` in a local variable, then compares and prints that variable.
- **`do { ... } while (0)`** makes a multi-statement macro behave like one statement (exercise 11).
- **A table of tests**, so that `main` can list them, select them by name, and count them. Larger frameworks register tests automatically: with `__attribute__((constructor))` (Criterion), linker sections, or code generation (Unity's scripts).
- **Exit status**: 0 means everything passed. That is all `make`, CTest and CI look at.

### TAP output

The runner prints the **Test Anything Protocol**, a simple, standard text format:

```
TAP version 13
1..16
ok 1 - parse_core
not ok 9 - compare_spec_example
    # tests/test_semver.c:135: cmp(1.0.0-alpha.1, 1.0.0-alpha.beta) = 1, expected -1
```

Any TAP harness can consume it: `prove` (Perl, installed nearly everywhere), and CI plugins. `prove -v --exec '' ./test_semver` runs it and summarizes.

### Table-driven tests

When many inputs share one check, make the inputs data:

```c
static const struct { const char *text; enum semver_error expected; } cases[] = {
    {"1.2",      SEMVER_SYNTAX},
    {"01.2.3",   SEMVER_LEADING_ZERO},
    {"1.2.3-",   SEMVER_EMPTY},
};
for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) { ... report the failing row ... }
```

Adding a case is then one line, and the failure message must say **which row** failed.

### Real frameworks

| Framework | Style |
|-----------|-------|
| **Unity** (+ CMock) | tiny and portable, popular in embedded C |
| **cmocka** | mocks through linker wrapping, used by Samba and libssh |
| **Criterion** | automatic registration, parameterized tests, isolates tests in processes |
| **greatest**, **µnit**, **acutest** | single header, like `minitest.h` |
| GoogleTest, Catch2 | C++, but they can test C code (see the C++ guide) |

## Test doubles in C

C has no mocking built in, but you can still replace dependencies:

- **Function pointers**: pass `int (*read_fn)(void *, size_t)` instead of calling `read` directly; tests pass a fake.
- **Link seams**: the test executable links `fake_time.c`, which defines `time()` (or uses `-Wl,--wrap=time`, which renames the real one to `__real_time`).
- **Fault injection**: an environment variable that makes the *n*-th allocation fail (exercise 14's `SAFECP_FAIL`) tests error paths that are otherwise unreachable.
- **Dependency inversion**: modules take a struct of callbacks (a "vtable") instead of calling the OS.

## Tests in the build

### Make

```make
test: all
	./$(TESTS)                         # unit
	./tests/cli_test.sh $(PROGRAM)     # integration
```

`make test MODE=asan` runs the same tests under ASan and UBSan, and you should do that (exercise 25).

### CTest

```cmake
include(CTest)                        # adds BUILD_TESTING (ON) and enable_testing()
add_test(NAME unit.parse_core COMMAND test_semver parse_core)
set_tests_properties(unit.parse_core PROPERTIES LABELS unit TIMEOUT 10)
add_test(NAME runner.unknown_test_fails COMMAND test_semver no_such_test)
set_tests_properties(runner.unknown_test_fails PROPERTIES WILL_FAIL TRUE)
```

```sh
ctest --test-dir build                       # everything
ctest --test-dir build --output-on-failure   # show the output of failing tests
ctest --test-dir build -j 8                  # in parallel
ctest --test-dir build -R compare            # name matches a regex
ctest --test-dir build -L integration        # by label
ctest --test-dir build -N                    # list without running
ctest --test-dir build --rerun-failed
ctest --test-dir build --repeat until-fail:50   # hunt flaky tests
```

Registering **each test case** as a CTest test means that each one runs in its own process (a crash in one does not hide the others), can be selected, and runs in parallel. The solution reads the `TEST(name)` lines from the source at configure time. CMake's `gtest_discover_tests()` does the same for GoogleTest by running the test binary at build time.

**Presets** (`CMakePresets.json`, exercise 03) can define test settings too, and a *workflow* that configures, builds and tests in one command:

```sh
cmake --workflow --preset dev        # Debug + sanitizers: configure, build, ctest
ctest --preset dev -L unit
```

## Coverage

Coverage says which code the tests **executed**. It does not say whether the tests **checked** anything.

```sh
gcc --coverage -O0 -g ...               # .gcno files at compile time, .gcda files when the program runs
./test_semver && ./tests/cli_test.sh ./semver
gcov -b -o build/coverage src/semver.c  # summary, plus semver.c.gcov annotated with counts
lcov --capture --directory build/coverage -o cov.info && genhtml cov.info -o html
```

```
Lines executed:100.00% of 146
Branches executed:100.00% of 119
Taken at least once:98.32% of 119
```

In the `.gcov` file, `#####` marks lines that never ran. With clang: `-fprofile-instr-generate -fcoverage-mapping`, then `llvm-profdata merge` and `llvm-cov report` (or `llvm-cov show`). Branch coverage (was each condition both true and false?) is stricter than line coverage.

What coverage found while writing this exercise: a line that never ran because it **could** never run (dead code, now deleted), and an error string that no test asked for.

Use coverage to find **untested** code. Do not chase 100% for its own sake: covered lines can still be wrong.

## Mutation testing: do the tests actually check things?

Change the code slightly (flip a comparison, delete a line, return a constant) and run the tests. If they still pass, that *mutant* **survived**: some behavior is not pinned down by any test.

```
caught   return a_num ? -1 : 1; -> return a_num ? 1 : -1;   [- compare_spec_example]
SURVIVED return cmp_ull(an, bn); -> return 0;
```

The surviving mutant above showed that no test compared `rc` with `rc1`. Line coverage was already high, because the line *ran*, but no test **checked** its result. `solution/tests/mutate.sh` does this with a hand-written list of mutants. Tools generate them automatically: Mull (C/C++, LLVM-based), Dextool, and mutmut or cargo-mutants in other languages.

## Debugging tips

- Run a single test under the debugger: `gdb --args ./test_semver compare_spec_example`, then `break tests/test_semver.c:135` (the failing check's line).
- A test that passes alone but fails with others: shared state (static variables, files, the environment). Run it alone with `ctest -R name`, and in a different order.
- Flaky tests (timing, threads): `ctest --repeat until-fail:100 -R name`, then use TSan.
- `ctest -V` shows the exact command of each test, so you can copy it and run it by hand.

## Common pitfalls

- Tests built with `NDEBUG`, so the `assert`s vanish.
- Tests that depend on each other's order or leftovers.
- Testing implementation details (private struct layouts) instead of behavior, so every refactoring breaks them.
- Only testing the "happy path": most bugs live in edge cases and error handling.
- A test suite that is never run: wire it into `make test`, CTest and CI.
- Snapshot-style expected outputs that nobody reviews when they change.

## Further reading

- *Test Driven Development for Embedded C*, James Grenning (Unity, CppUTest, test doubles in C)
- TAP specification: <https://testanything.org>
- CTest: `man ctest`, and the CMake documentation for `add_test` and `set_tests_properties`
- gcov: `man gcov`; lcov: <https://github.com/linux-test-project/lcov>
- SemVer 2.0.0, the specification being tested here: <https://semver.org>
