# Solution notes

The programs in `src/` are the fixed versions, each with a `FIX:` comment. `make matrix` runs every tool against `../starter`, and checks that each finding listed in `tests/expected-starter.txt` appears. `make test` checks that the fixed programs behave as documented in every build mode, and that no tool reports anything. The report excerpts below come from the starter builds (addresses and PIDs change from run to run).

## The matrix

```
program  address    undefined  thread     libdebug   valgrind   warnings   clang-sa   clang-tidy cppcheck
greet    found      -          found      -          found      found      -          found      found
team     -          -          -          -          -          -          -          found      -
average  -          found      -          -          -          -          -          -          -
podium   found      -          -          found      -          -          -          -          -
ready    -          -          found      -          found      -          -          -          -
import   found      -          -          -          found      -          -          found      -
meter    -          -          -          -          found      found      found      found      found
```

`valgrind` is memcheck, except for `ready`, which is checked with helgrind. `warnings` means g++ `-O2` and clang++ with `-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wnon-virtual-dtor`.

## 1. `greet`: a dangling `std::string_view`

```
==57944==ERROR: AddressSanitizer: heap-use-after-free on address 0x77b8180e0040 ...
READ of size 21 at 0x77b8180e0040 thread T0
    #3 0x60f6e946b09c in main src/greet.cpp:18
freed by thread T0 here:
    #7 0x60f6e946ace9 in main src/greet.cpp:17
```

```
src/greet.cpp:17:29: warning: object backing the pointer will be destroyed at the end of the full-expression [-Wdangling-gsl]
greet.cpp:17:29: warning: std::basic_string_view outlives its value [bugprone-dangling-handle]
greet.cpp:18:31: error: Using object that is a temporary. [danglingTemporaryLifetime]     (cppcheck)
```

`full_name()` returns a `std::string` by value: a temporary, destroyed at the end of the statement on line 17. The view keeps pointing to its freed buffer. The name is 21 characters, too long for the small string optimization, so the characters really were on the heap. With a short name, they would live inside the (stack) temporary, and ASan would report `stack-use-after-scope` only with `detect_stack_use_after_return`; the bug would still be there.

**Surprise**: TSan, a race detector, reports it too (`WARNING: ThreadSanitizer: heap-use-after-free`). It intercepts `malloc`/`free` and watches freed memory. Only Clang warns at compile time (`-Wdangling-gsl`, on by default): GCC 15 has `-Wdangling-reference`, but it does not cover views.

**Fix**: keep the `std::string`. A `string_view` (like a `span` or an iterator) must never outlive what it refers to.

## 2. `team`: use after move

Output: `added  with 0 roles`. No sanitizer and no valgrind report: reading a moved-from `std::string` is **not** undefined behavior. The object is "valid but unspecified", in practice empty. Only clang-tidy knows the meaning of `std::move`:

```
team.cpp:21:34: warning: 'u' used after it was moved [bugprone-use-after-move]
```

**Fix**: read the element in the container (`team.back()`), or print before moving.

## 3. `average`: signed overflow

```
src/average.cpp:16:13: runtime error: signed integer overflow: 2000000000 + 2000000000 cannot be represented in type 'int'
```

Only UBSan finds it, because only the input values make it happen. Signed overflow is undefined behavior: the plain build happens to wrap around (`sum -294967295`), but the optimizer may assume it never happens. No static tool can know the input, and none warned.

**Fix**: a 64-bit sum (`std::int64_t`).

## 4. `podium`: reading past the end of a vector

```
==57954==ERROR: AddressSanitizer: heap-buffer-overflow on address 0x6f42dc6e0018 ...
READ of size 4 at 0x6f42dc6e0018 thread T0
    #0 0x566800136109 in main src/podium.cpp:18
0x6f42dc6e0018 is located 0 bytes after 8-byte region [0x6f42dc6e0010,0x6f42dc6e0018)
```

```
/usr/include/c++/15/debug/vector:523:
Error: attempt to subscript container with out-of-bounds index 2, but
container only holds 2 elements.
```

**Surprise**: the plain `-O0` build aborts by itself:

```
/usr/include/c++/15/bits/stl_vector.h:1263: ... operator[](size_type) ...: Assertion '__n < this->size()' failed.
```

Since GCC 15, libstdc++ defines `_GLIBCXX_ASSERTIONS` for **unoptimized** builds (`c++config.h`: `# elif ! defined(__OPTIMIZE__) && ! defined(_GLIBCXX_NO_ASSERTIONS)`), with g++ and with clang++. That is also why valgrind shows nothing: the assertion aborts before the invalid read. At `-O2` the program silently prints `3. 0`. ASan sees the read only because the vector's capacity is exactly 2; with spare capacity, the element after `size()` is allocated memory, and plain ASan would not see it. libstdc++'s checks, which compare against `size()`, catch it either way.

**Fix**: print `min(3, size())` places.

## 5. `ready`: a data race on a flag

```
WARNING: ThreadSanitizer: data race (pid=57962)
  Write of size 1 at 0x5555555591d1 by thread T1:
    #0 operator() src/ready.cpp:17
  Previous read of size 1 at 0x5555555591d1 by main thread:
    #0 main src/ready.cpp:19
```

The behavior depends on the compiler and the optimization level:

| Build | Result |
|-------|--------|
| g++ or clang++ `-O0` | prints `prepared by the worker` |
| g++ `-O1` | **hangs forever**: `ready` is read once, before the loop |
| g++ `-O2`, clang++ `-O1`/`-O2` | prints an **empty line**: the empty loop is removed |

A data race is undefined behavior, so each result is "correct". The `-O2` result follows from another rule: a loop without side effects may be assumed to terminate, so the compiler deletes it, and `main` prints `data` without waiting. That is also why `ready` cost the matrix 20 seconds in each of the `address`, `undefined` and `libdebug` builds, which use `-O1`: the program hung until `timeout` killed it.

**Fix**: a `std::mutex`, the flag, and a `std::condition_variable`. `std::atomic<bool>` with `wait()`/`notify_one()` is also correct, and TSan accepts it. But helgrind only understands pthread primitives: with the atomic version, it reported `Possible data race during read of size 8` on `data`, a false positive. The mutex version is clean under every tool.

## 6. `import`: a leak on the exception path

```
==57972==ERROR: LeakSanitizer: detected memory leaks
Direct leak of 40 byte(s) in 1 object(s) allocated from:
    #1 0x5f219a4f7315 in parse src/import.cpp:15
    #2 0x5f219a4f7315 in main src/import.cpp:32
SUMMARY: AddressSanitizer: 40 byte(s) leaked in 1 allocation(s).
```

`parse` allocates with `new`, then `std::stoi` throws for `nuts:abc`: the pointer is lost before anyone can `delete` it. clang-tidy does not see the leak itself, but flags its cause: `initializing non-owner 'Record *' with a newly created 'gsl::owner<>' [cppcoreguidelines-owning-memory]`.

**Fix**: return the `Record` by value. No `new`, nothing to leak.

## 7. `meter`: an uninitialized member

```
==57978== Conditional jump or move depends on uninitialised value(s)
==57978==    by 0x4001331: main (meter.cpp:34)
==57978== Use of uninitialised value of size 8
```

```
meter.cpp:16:9: warning: 'm.{anonymous}::Meter::count_' may be used uninitialized [-Wmaybe-uninitialized]     (g++ -O2)
meter.cpp:9:5: warning: constructor does not initialize these fields: count_ [cppcoreguidelines-pro-type-member-init]
meter.cpp:16:9: warning: The expression uses uninitialized memory [clang-analyzer-core.uninitialized.Assign]
meter.cpp:9:5: warning: Member variable 'Meter::count_' is not initialized in the constructor. [uninitMemberVar]     (cppcheck)
```

The constructor initializes `sum_` but forgets `count_`. ASan and UBSan do not track initialization. MemorySanitizer does, but it needs every library, including the C++ standard library, built with MSan, so it is not in the matrix. valgrind reports where the garbage **is used** (the conversion inside `operator<<`, called from line 34), not where it came from; `--track-origins=yes` adds the origin. Every static tool found this one. GCC's warning needs `-O2`: it relies on the optimizer's data flow.

**Fix**: default member initializers (`int count_ = 0;`).
