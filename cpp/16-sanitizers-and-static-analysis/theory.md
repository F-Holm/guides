# 16 · Sanitizers and static analysis for C++

## Goals

- Know which tool finds which kind of C++ bug: sanitizers, the standard library's own checks, valgrind, compiler warnings, the Clang static analyzer, clang-tidy and cppcheck.
- Build and run each of them with make and CMake.
- Understand why undefined behavior can look different with every compiler and optimization level.

[C exercise 25](../../c/25-sanitizers-and-static-analysis/theory.md) explains the sanitizers and analyzers themselves. This exercise is about what changes in C++: lifetimes hidden behind classes, the standard library's checks, moved-from objects, and the C++ checks of clang-tidy.

## Two families of tools

| | Dynamic tools | Static tools |
|--|---------------|--------------|
| How | instrument the program, and watch it run | read the source; nothing runs |
| Find | bugs on the paths your inputs exercise | bugs on paths that may never run in your tests |
| False positives | almost none | some; they need configuration |
| Cost | 2–50× slower runs; a special build | slower compilation |
| Examples | ASan, UBSan, TSan, MSan, valgrind, libstdc++ assertions | warnings, clang `--analyze`, clang-tidy, cppcheck |

Neither replaces the other. In this exercise's starter, one bug is found **only** by a dynamic tool (signed overflow: it depends on the input), and one **only** by a static tool (use after move: it is not undefined behavior).

## Sanitizers

```sh
g++ -std=c++23 -g -O1 -fno-omit-frame-pointer -fsanitize=address prog.cpp      # ASan + LeakSanitizer
g++ -std=c++23 -g -O1 -fsanitize=undefined -fno-sanitize-recover=all prog.cpp  # UBSan, stop at the first error
g++ -std=c++23 -g -O1 -fsanitize=thread prog.cpp                               # TSan (not with ASan)
cmake -B build-asan -DSANITIZER=address && cmake --build build-asan             # the exercise's CMake option
```

| Sanitizer | C++ bugs it finds |
|-----------|-------------------|
| **ASan** | use after free through dangling views, references and iterators (`heap-use-after-free`, `stack-use-after-scope`); out-of-bounds container access when it leaves the allocation; double delete; `new[]`/`delete` mismatch; leaks (LSan), such as an owning raw pointer lost to an exception |
| **UBSan** | signed overflow; invalid shifts; null dereference; misaligned access; `-fsanitize=vptr` (GCC and Clang) detects calls through an object of the wrong dynamic type |
| **TSan** | data races, including on `std::string` and containers; lock-order inversions; also use after free |
| **MSan** (Clang) | uses of uninitialized memory. In C++ it needs **every** library, libc++ included, built with MSan, or it reports false positives |

The C++ specifics:
- Sanitizer reports include demangled C++ names and the full template-heavy stack. Look for the first frame in **your** code.
- **Container overflow**: reading `v[v.size()]` is inside the allocation when `capacity() > size()`, so plain ASan cannot see it. libstdc++ can mark the unused capacity for ASan with `-D_GLIBCXX_SANITIZE_VECTOR` (libc++ does it automatically): then ASan reports `container-overflow`.
- Set `DEBUGINFOD_URLS=` if a report hangs before printing: the symbolizer is downloading debug symbols.

## The standard library's own checks

| Mode | Enable with | Checks | Cost |
|------|-------------|--------|------|
| libstdc++ assertions | `-D_GLIBCXX_ASSERTIONS` | `operator[]`, `front()`/`back()` on empty containers, `std::optional::operator*` on an empty optional, some preconditions | small: usable in production; Fedora and Ubuntu build their packages with it |
| libstdc++ debug mode | `-D_GLIBCXX_DEBUG` | the above, plus invalidated iterators, comparing iterators of different containers, unsorted input to `binary_search`, invalid comparators | large; it changes the ABI, so everything must be built with it |
| libc++ hardening | `-D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_FAST` (or `_EXTENSIVE`, `_DEBUG`) | similar levels | from none to large |

**Since GCC 15, libstdc++ enables `_GLIBCXX_ASSERTIONS` by default in unoptimized builds** (`-O0` without `-D_GLIBCXX_NO_ASSERTIONS`), with g++ and clang++ alike. So an out-of-bounds `operator[]` aborts at `-O0`, and silently reads garbage at `-O2`:

```
/usr/include/c++/15/bits/stl_vector.h:1263: ... operator[](size_type) ...: Assertion '__n < this->size()' failed.
```

Debug mode explains much more:

```
Error: attempt to subscript container with out-of-bounds index 2, but
container only holds 2 elements.
```

## valgrind

valgrind runs an **unmodified** binary on a virtual CPU: no rebuild, but 20–50× slower.

- **memcheck** (the default) finds invalid reads and writes, uses of uninitialized values (`Conditional jump or move depends on uninitialised value(s)`; add `--track-origins=yes` to see where they came from), and leaks (`--leak-check=full`). It does not need the whole program rebuilt, so it is the practical tool for uninitialized memory in C++, where MSan is hard to set up.
- **helgrind** and **DRD** find data races, but only understand pthread primitives. C++ atomics, and `std::atomic::wait` in particular, give false positives. TSan understands them.
- Do not combine valgrind with a sanitizer build.

## Compiler warnings

The cheapest static analysis. Some warnings that matter in C++:

| Warning | Finds |
|---------|-------|
| `-Wdangling-gsl` (Clang, on by default) | a `std::string_view`, `std::span` or similar initialized from a temporary |
| `-Wdangling-reference` (GCC, in `-Wall`) | a reference bound to a temporary returned from a function |
| `-Wmaybe-uninitialized` (GCC, needs `-O1` or more) | possibly uninitialized variables and members |
| `-Wnon-virtual-dtor`, `-Wdelete-non-virtual-dtor` | deleting a derived object through a base pointer without a virtual destructor |
| `-Wpessimizing-move`, `-Wredundant-move` | a `std::move` that prevents copy elision, or does nothing |
| `-Wshadow`, `-Wconversion` | shadowed names, narrowing conversions |
| `-Wself-assign-overloaded` (Clang) | `a = a` with a user-defined operator |

Some GCC warnings come from the optimizer's data-flow analysis. `-fsyntax-only` and `-O0` disable them, so build with `-O2` to see them all.

## The Clang static analyzer

`clang++ --analyze file.cpp` (or `scan-build make`) simulates every path through each function, and reports null dereferences, uses of uninitialized values, leaks of `new` without `delete`, and C++-specific problems (use of a moved-from object, with the `cplusplus.Move` checker). It runs inside clang-tidy as the `clang-analyzer-*` checks.

## clang-tidy

clang-tidy is a linter built on Clang. It knows what the standard library means: it knows that `std::move` empties its argument, which types are views, and who owns a `new`.

```sh
clang-tidy src/team.cpp -- -std=c++23              # flags after -- are compile flags
clang-tidy -p build src/team.cpp                   # or read them from build/compile_commands.json
run-clang-tidy -p build                            # every file, in parallel
cmake -B build -DTIDY=ON                           # the exercise's option: CMAKE_CXX_CLANG_TIDY
clang-tidy --fix ...                               # apply the suggested fixes (review the diff!)
```

The checks are chosen in a `.clang-tidy` file, found by searching up from each source file:

```yaml
Checks: >
  -*,
  bugprone-*,
  cppcoreguidelines-*,
  -cppcoreguidelines-avoid-magic-numbers,
  performance-*,
  ...
```

Some checks that find real C++ bugs:

| Check | Finds |
|-------|-------|
| `bugprone-use-after-move` | reading an object after `std::move`: no sanitizer can find it |
| `bugprone-dangling-handle` | a `string_view` (or another handle) outliving its value |
| `cppcoreguidelines-pro-type-member-init` | constructors that leave members uninitialized |
| `cppcoreguidelines-owning-memory` | raw `new`/`delete` not marked as owning |
| `bugprone-unchecked-optional-access` | `*opt` without checking `has_value()` |
| `performance-unnecessary-copy-initialization`, `performance-move-const-arg` | hidden copies, `std::move` that does nothing |
| `modernize-*` | old idioms with a better modern replacement |

Some checks are mostly style (`misc-const-correctness`, `readability-*`). The exercise disables the noisiest ones, so that each warning points at a bug. Tune the configuration to your project, and fix or explicitly suppress (`// NOLINT(check-name)`) what remains.

## cppcheck

cppcheck uses its own parser and is fast. It does not need compile flags, so it works on code that does not even build. It found the dangling view (`danglingTemporaryLifetime`) and the uninitialized member (`uninitMemberVar`) in the starter. Its `style` category is noisy; start with `--enable=warning,performance,portability`.

## Undefined behavior depends on the build

A program with undefined behavior has **no** required behavior, so the same source can do different things with each compiler and optimization level. The starter's `ready` waits in an empty loop for a plain `bool` set by another thread:

| Build | Result |
|-------|--------|
| `-O0` | works |
| g++ `-O1` | hangs: the flag is read once, before the loop |
| g++ `-O2`, clang++ `-O1`/`-O2` | prints an empty line: a loop with no side effects may be assumed to terminate, so it is deleted |

"It works on my machine" and "it works in debug mode" prove nothing. Run the sanitizers, in the optimized configuration as well.

## In practice

- **CI**: build and run the tests under ASan+UBSan and under TSan (separate jobs), with clang-tidy on the changed files. Make warnings errors in CI (`-Werror`), on your own targets only (exercise 14).
- **Development**: an `asan` build mode, `_GLIBCXX_ASSERTIONS` in debug builds (now the default with GCC 15 at `-O0`), and clang-tidy in the editor through clangd.
- **Production**: `-D_GLIBCXX_ASSERTIONS` (or libc++ hardening) costs little, and turns many memory bugs into clean aborts.

## Common pitfalls

- Concluding "no bugs" from a clean sanitizer run: sanitizers only see the paths your inputs execute.
- Combining ASan with TSan, or valgrind with any sanitizer.
- Turning on every clang-tidy check: thousands of style warnings bury the real ones.
- Ignoring a static warning because "the tests pass".
- Mixing `_GLIBCXX_DEBUG` and normal builds in one program (an ABI mismatch).

## Further reading

- Clang documentation: *AddressSanitizer*, *ThreadSanitizer*, *UndefinedBehaviorSanitizer*, *MemorySanitizer*
- libstdc++ manual: *Debug Mode*, *Assertions*; libc++: *Hardening Modes*
- clang-tidy: the list of checks at <https://clang.llvm.org/extra/clang-tidy/checks/list.html>
- John Regehr, *A Guide to Undefined Behavior in C and C++*
