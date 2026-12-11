# 07 · Exercise: a generic ring buffer and constrained algorithms

## Dependencies

- `g++` ≥ 14 or `clang++` ≥ 18 (C++23: `<print>`, `std::format`), `make` or `cmake`

```sh
sudo apt install build-essential clang cmake ninja-build     # Debian/Ubuntu
sudo dnf install gcc-c++ clang cmake ninja-build             # Fedora
xcode-select --install && brew install cmake ninja           # macOS
```

## Goal

Write a header-only template library: a fixed-capacity ring buffer usable at compile time, and numeric algorithms constrained with concepts. Then build a moving-average tool on it, and test it twice: with `static_assert` (at compile time) and with run-time checks.

## Requirements

1. **`tmpl::RingBuffer<T, std::size_t N>`** in `include/tmpl/ring_buffer.hpp`:
   - `requires(N > 0)`;
   - storage is a `std::array<T, N>` (no heap allocation);
   - when full, `push` overwrites the oldest element; `pop` removes the oldest one and throws `std::out_of_range` when the buffer is empty;
   - `operator[]` (0 = oldest), `front`, `back`, `size`, `empty`, `full`, `static capacity()`;
   - a forward iterator (checked with `static_assert(std::forward_iterator<...>)`), so range-for and `std::ranges` algorithms work;
   - a variadic constructor and a **deduction guide**: `RingBuffer rb{10, 20, 30}` is a `RingBuffer<int, 3>`;
   - everything `constexpr`.
2. **`include/tmpl/algorithms.hpp`**:
   - concepts `Number` (integers except `bool`, and floating point) and `NumberRange` (an input range of `Number`s);
   - `mean(const NumberRange auto&)` → `std::optional<double>` (empty for an empty range);
   - `min_max(const R&)` → `std::optional<std::pair<V, V>>`;
   - variadic `sum(Ts...)` with a fold expression, returning `std::common_type_t<Ts...>`, and rejecting zero arguments and non-numbers;
   - variadic `join(sep, values...)` that formats any mix of formattable values;
   - `describe(value)` with an `if constexpr` chain (bool, integer, floating point, range, other).
3. **`movavg [-w 3|5|10]`** reads numbers from stdin, and prints each value with the mean, minimum and maximum of the last W values. The window is a template argument: dispatch the run-time choice to `run<3>()`, `run<5>()` or `run<10>()`. Bad input: `movavg: not a number: <word>`, exit 1.
4. **`test_templates`**:
   - compile-time checks: a `consteval` scenario, CTAD, `mean`/`min_max`/`sum` results and types, and which types each concept and function accepts **and rejects**;
   - run-time checks: `std::string` elements, `std::list`, a `std::views::iota` view, `join`, `describe`, `pop` on an empty buffer.
5. `tests/cli.sh` checks `movavg`'s output for windows 3 and 10, a bad number, and an unsupported window.

## Example

```
$ printf '3 1 4 1 5 9 2 6\n' | ./build/release/movavg -w 3
     3.000  avg(1)      3.000  min      3.000  max      3.000
     1.000  avg(2)      2.000  min      1.000  max      3.000
     4.000  avg(3)      2.667  min      1.000  max      4.000
     1.000  avg(3)      2.000  min      1.000  max      4.000
     5.000  avg(3)      3.333  min      1.000  max      5.000
     9.000  avg(3)      5.000  min      1.000  max      9.000
     2.000  avg(3)      5.333  min      2.000  max      9.000
     6.000  avg(3)      5.667  min      2.000  max      9.000
```

## How to test

```sh
make test && make MODE=asan CXX=clang++ test
cmake -S . -B build-cmake -G Ninja && cmake --build build-cmake && ctest --test-dir build-cmake
```

Then break things on purpose, and read the errors with both compilers:
- call `tmpl::mean` on a `std::vector<std::string>`;
- declare `RingBuffer<int, 0>`;
- call `pop()` inside `ring_buffer_wraps()` once too often;
- remove the `NumberRange` constraint, and compare the errors.

## Stretch goals

- Add `push_overwriting` vs `try_push` (returns `false` when full) and choose between them with a policy template parameter.
- Make `RingBuffer` a `std::ranges::random_access_range`, and check it with `static_assert`.
- Write `median` for any `std::ranges::random_access_range` of numbers, sorting a copy.
- Support any window size with `std::vector` storage, and compare the generated code size (`size build/release/movavg`) with the three-instantiation version.
