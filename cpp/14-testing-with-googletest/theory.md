# 14 · Testing with GoogleTest

## Goals

- Write unit tests with GoogleTest: assertions, fixtures, parameterized tests and death tests.
- Isolate the code under test with gMock mocks.
- Integrate the tests with CTest, and get GoogleTest itself through FetchContent or from source.
- Measure line coverage.

Exercises 01–13 tested with a hand-written `CHECK` macro. It works, but a framework adds readable failure messages, test discovery, filtering, fixtures, mocks, and integration with IDEs and CI.

## Getting GoogleTest

GoogleTest is meant to be built **with your project**, using the same compiler and flags: a prebuilt `libgtest` built with different flags (or a different standard library) can fail to link or misbehave. The solution uses two methods:

```cmake
include(FetchContent)
FetchContent_Declare(googletest
  URL https://github.com/google/googletest/releases/download/v1.17.0/googletest-1.17.0.tar.gz
  URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
  SYSTEM                              # its headers become system headers: no warnings from them
  FIND_PACKAGE_ARGS NAMES GTest)      # use an installed GoogleTest if there is one (exercise 04)
FetchContent_MakeAvailable(googletest)
target_link_libraries(unit_tests PRIVATE shorty_core GTest::gmock_main)
```

The Makefile downloads the same release, checks its hash (`scripts/fetch-googletest.sh`), and compiles `gtest-all.cc`, `gmock-all.cc` and `gmock_main.cc` itself. Distributions also package the sources (`libgtest-dev`, `googletest` on Homebrew).

Link `GTest::gtest_main` (or `gmock_main`) to get a `main()`, or write your own that calls `testing::InitGoogleTest(&argc, argv)` and `RUN_ALL_TESTS()`.

### Warnings in third-party code

Never put `-Werror` in a **global** `CXXFLAGS`: it also applies to the dependencies you build. Clang 21 added `-Wcharacter-conversion`, and GoogleTest 1.17's own sources trigger it:

```
gtest-printers.h:528:35: error: implicit conversion from 'char8_t' to 'char32_t' may change the meaning
of the represented code unit [-Werror,-Wcharacter-conversion]
```

Set warnings and `-Werror` **per target**, on your own code, and include third-party headers as system headers (`SYSTEM` in CMake, `-isystem` in the Makefile).

## Tests and assertions

```cpp
#include <gtest/gtest.h>

TEST(Base62, EncodesKnownValues) {        // TEST(SuiteName, TestName)
    EXPECT_EQ(encode(0), "0");
    EXPECT_EQ(encode(62), "10");
}
```

| Family | On failure |
|--------|-----------|
| `EXPECT_*` | records the failure, and **continues** the test |
| `ASSERT_*` | records the failure, and **returns** from the current function |

Use `ASSERT_*` when continuing makes no sense, typically before dereferencing:

```cpp
auto v = decode("0010");
ASSERT_TRUE(v.has_value());
EXPECT_EQ(*v, 62u);
```

Common assertions: `EXPECT_TRUE`/`FALSE`, `EXPECT_EQ`/`NE`/`LT`/`LE`/`GT`/`GE`, `EXPECT_STREQ` (C strings), `EXPECT_DOUBLE_EQ`/`EXPECT_NEAR` (floating point), `EXPECT_THROW(stmt, type)`/`EXPECT_NO_THROW`, and `EXPECT_THAT(value, matcher)`. Add context with `<<`: `EXPECT_EQ(a, b) << "for input " << x;`.

A failure prints both values. GoogleTest uses `operator<<` or a `PrintTo` function, if the type has one:

```
tests/test_base62.cpp:16: Failure
Expected equality of these values:
  encode(62)
    Which is: "10"
  "01"
```

### Matchers

```cpp
using testing::HasSubstr;
EXPECT_THAT(url.error(), HasSubstr("bad port"));
EXPECT_THAT(names, testing::ElementsAre("a", "b"));
EXPECT_THAT(names, testing::UnorderedElementsAre("b", "a"));
EXPECT_THAT(n, testing::AllOf(testing::Gt(0), testing::Lt(10)));
```

Matchers compose, and produce better messages than `EXPECT_TRUE(s.find("x") != npos)`.

## Fixtures

A fixture class holds the setup shared by several tests. **Each test gets a fresh instance**, so tests cannot affect each other:

```cpp
class ShortenerWithMemoryStore : public testing::Test {
protected:
    MemoryStore store;
    std::uint64_t next = 62;
    Shortener shortener{store, [this] { return next++; }};
};

TEST_F(ShortenerWithMemoryStore, ShortensAndResolves) {
    EXPECT_EQ(shortener.shorten("http://example.org"), "10");
}
```

Use the constructor and destructor (or `SetUp()`/`TearDown()`) for per-test setup, and `static SetUpTestSuite()` for expensive setup shared by the whole suite.

## Parameterized tests

The same test body runs for every value in a list:

```cpp
class Base62RoundTrip : public testing::TestWithParam<std::uint64_t> {};

TEST_P(Base62RoundTrip, DecodeInvertsEncode) {
    EXPECT_EQ(decode(encode(GetParam())), GetParam());
}

INSTANTIATE_TEST_SUITE_P(Boundaries, Base62RoundTrip, testing::Values(0, 61, 62, 3843, UINT64_MAX));
INSTANTIATE_TEST_SUITE_P(Spread, Base62RoundTrip, testing::Range<std::uint64_t>(1, 14776336, 738817));
```

Parameters can be structs, for table-driven tests (`ValidUrl` and `InvalidUrl` in the solution). Give them an `operator<<`, so that failures show which row failed. Generators include `Values`, `ValuesIn(container)`, `Range`, `Bool()` and `Combine(...)`, the Cartesian product. Typed tests (`TYPED_TEST`) do the same over a list of **types**.

## Death tests

A death test checks that a statement **terminates** the process, with a message on stderr matching a regular expression:

```cpp
TEST(ShortenerDeathTest, AbortsWithoutAnIdGenerator) {
    MemoryStore store;
    EXPECT_DEATH(Shortener(store, nullptr), "next_id is empty");
}
```

The statement runs in a child process (`fork`), so the test runner survives. Use death tests for `assert`s and other deliberate aborts. Name the suite `*DeathTest`; GoogleTest runs those suites first, before other threads exist.

## Mocks with gMock

Code that depends on a database, the network or the clock is hard to test. If it depends on an **interface** instead (dependency injection), tests can pass a mock:

```cpp
class MockStore : public Store {
public:
    MOCK_METHOD(bool, put_if_absent, (const std::string &key, const std::string &value), (override));
    MOCK_METHOD(std::optional<std::string>, get, (const std::string &key), (const, override));
};

TEST(ShortenerWithMock, RetriesOnCollision) {
    StrictMock<MockStore> store;
    ...
    InSequence order;
    EXPECT_CALL(store, put_if_absent("1", "http://a.com/")).WillOnce(Return(false));
    EXPECT_CALL(store, put_if_absent("2", "http://a.com/")).WillOnce(Return(true));
    EXPECT_EQ(s.shorten("http://a.com"), "2");
}
```

- `EXPECT_CALL(mock, method(matchers...))` sets an expectation: the arguments, `.Times(n)`, and the actions `.WillOnce(Return(x))` / `.WillRepeatedly(...)`. Expectations are verified when the mock is destroyed.
- `ON_CALL(...).WillByDefault(...)` sets behavior without requiring the call.
- `testing::_` matches any argument.
- `StrictMock<T>` fails on any call without an expectation; `NiceMock<T>` allows them silently; a plain mock warns ("uninteresting call").
- `InSequence` makes the order of the expectations significant.

When one is violated, gMock explains what happened:

```
tests/test_shortener.cpp:76: Failure
Mock function called more times than expected - returning default value.
    Function call: put_if_absent(@0x7ffe72bdf250 "2", @0x7ffe72bdf230 "http://a.com/")
          Returns: false
         Expected: to be called twice
           Actual: called 3 times - over-saturated and active
```

Mock **interfaces you own**, at the boundaries of your system. Over-mocking makes tests assert on implementation details, so they break on every refactoring. Prefer a real lightweight implementation (`MemoryStore`) when one exists.

## Running tests

```sh
./build/release/unit_tests                                   # everything
./build/release/unit_tests --gtest_filter='ShortenerWithMock.*'      # by name (wildcards; '-' excludes)
./build/release/unit_tests --gtest_list_tests
./build/release/unit_tests --gtest_repeat=100 --gtest_shuffle        # find order dependencies and flakiness
./build/release/unit_tests --gtest_break_on_failure                  # trap into the debugger at the failure
./build/release/unit_tests --gtest_output=xml:report.xml             # JUnit XML for CI
./build/release/unit_tests --gtest_brief=1                           # print failures only
```

With CMake, `include(GoogleTest)` and `gtest_discover_tests(unit_tests)` register **each test case** with CTest. Then `ctest -R Base62`, `ctest -j8` and IDE test explorers work per test: the solution's suite appears as 56 CTest tests (55 cases plus the CLI script).

## Coverage

Coverage shows which lines the tests executed. With GCC, compile and link with `--coverage`, run the tests, and ask `gcov` (`make coverage` in the solution):

```
File 'src/base62.cpp'
Lines executed:96.15% of 26
File 'src/url.cpp'
Lines executed:97.37% of 38
File 'src/shortener.cpp'
Lines executed:92.59% of 27
```

Clang has its own instrumentation (`-fprofile-instr-generate -fcoverage-mapping`, then `llvm-profdata` and `llvm-cov report`). Tools like `gcovr` and `lcov` make HTML reports. High coverage does not prove the tests check the right things; low coverage proves that some code is untested. Here, part of the uncovered code in `shortener.cpp` is the abort path: it runs in the death test's child process, which dies without writing coverage data.

## Debugging tips

- `--gtest_break_on_failure` raises a breakpoint at the failing assertion. Run it under the debugger: `gdb --args ./build/debug/unit_tests --gtest_filter=Url.* --gtest_break_on_failure`, then `bt` when it stops.
- `--gtest_catch_exceptions=0` lets an unexpected exception reach the debugger, instead of being reported as a failure.
- To debug what happens inside a death test, make it an ordinary test temporarily. The default ("fast") style forks a child, and gdb follows the parent by default: `set follow-fork-mode child` switches to the child.
- A flaky test: `--gtest_repeat=1000 --gtest_shuffle`, under ASan or TSan.

## Common pitfalls

- `EXPECT_*` before a dereference that needs the check: use `ASSERT_*`.
- Tests that depend on each other's side effects, or on execution order (shuffle to find them).
- `-Werror` applied to third-party code.
- Testing private implementation details through mocks, instead of observable behavior.
- `ASSERT_*` in a helper function returns only from the helper: wrap the call in `ASSERT_NO_FATAL_FAILURE(helper())`.
- Comparing floating point with `EXPECT_EQ`: use `EXPECT_DOUBLE_EQ` or `EXPECT_NEAR`.

## Further reading

- GoogleTest User's Guide and gMock for Dummies: <https://google.github.io/googletest/>
- Kent Beck, *Test-Driven Development: By Example*
- Catch2 and doctest: two popular, lighter alternatives with a similar model
