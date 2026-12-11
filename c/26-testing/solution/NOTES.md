# Solution notes

```sh
make test                  # 16 unit tests + 13 CLI checks
make MODE=asan test        # the same under ASan/UBSan
make coverage              # gcov summary (+ lcov HTML in build/coverage/html)
make mutate                # tests/mutants.txt, one mutant at a time
cmake --workflow --preset dev   # CMake: Debug + sanitizers, build, 18 CTest tests
```

## What the quality tools found while writing this solution

**Mutation testing** (`tests/mutate.sh`) first reported:

```
SURVIVED return cmp_ull(an, bn); -> return 0;
8 of 9 mutants caught
```

That line breaks ties between alphanumeric prerelease identifiers when one is a prefix of the other (`rc` vs `rc1`). It *ran* during the tests (coverage was already high), but no test *checked* its result: the spec example only compares identifiers that differ earlier. The test `compare_alphanumeric_prefix_is_smaller` was added, and three more mutants after it. All 12 are caught now.

**Coverage** (`make coverage`) first reported 98.65% of lines, with two lines never executed:

```
#####:   93:            n = (size_t)(text + core_len - p);
#####:  143:    return "unknown error";
```

- Line 93 was **dead code**: `strcspn(p, ".-+")` already stops at the first `-` or `+`, which is where the version core ends, so the clamp could never apply. It was deleted.
- Line 143 is a deliberate fallback for invalid enum values; `strerror_covers_every_code` now also checks `semver_strerror(42)`.

Result: 100% of lines; 98.3% of branches taken. The remaining branches are the `text == NULL` check and similar defensive conditions, which the tests do exercise in one direction only.

## Design choices in `minitest.h`

- `CHECK` continues after a failure, so one run shows every broken check in a test; `REQUIRE` stops the test when continuing makes no sense (for example, a failed parse).
- The runner selects tests by exact name, so CTest can run each test in its own process. `--list` makes the binary self-describing.
- Output is TAP, and only the exit status matters to `make`, CTest and CI.
- `#undef NDEBUG` at the top of the test file: CMake's Release configuration defines `NDEBUG`, which would otherwise disable the library's internal `assert`.
