# 06 · Exercise: measure moves, then write a vector

## Dependencies

- `g++` ≥ 14 or `clang++` ≥ 18, `make` or `cmake`

```sh
sudo apt install build-essential clang cmake ninja-build     # Debian/Ubuntu
sudo dnf install gcc-c++ clang cmake ninja-build             # Fedora
xcode-select --install && brew install cmake ninja           # macOS
```

## Goal

Make copies and moves visible with an instrumented type, measure what common code really does, then implement a minimal `std::vector` that moves when it can, copies when it must, and never leaves a half-done state.

## Requirements

1. **`movelab::BasicTracked<bool NoexceptMove>`** (header-only) wraps a `std::string`, and counts copies, moves, destructions and live objects in a global `movelab::counters`.
   - Its move operations are `noexcept(NoexceptMove)`; `Tracked` and `ThrowingMoveTracked` are the two aliases.
   - A `copy_budget` makes a copy throw `std::runtime_error` after N copies, to test exception safety.
2. **`movelab`** prints the copies and moves of each scenario:
   - returning a temporary and returning a named local;
   - passing by `const&` and by value (an lvalue, `std::move(x)`, a temporary);
   - `std::move` of a `const` object;
   - `std::vector::push_back` (lvalue, moved lvalue, temporary) vs `emplace_back`;
   - growing a `std::vector` and a `Vec` to 8 elements, with both `Tracked` types.
3. **`movelab::Vec<T>`** (header-only):
   - raw storage (`::operator new` with alignment), `std::construct_at`, `std::destroy_n`;
   - `push_back(const T&)`, `push_back(T&&)`, `emplace_back(Args&&...)` with `std::forward`, `reserve`, `pop_back`, `operator[]`, `at`, `size`, `capacity`, `begin`/`end`;
   - geometric growth (×2), relocating elements with `std::move_if_noexcept`;
   - the strong exception guarantee for `emplace_back` and `reserve`;
   - `v.push_back(v[0])` works when a reallocation is needed;
   - copy constructor (delegating to the default one, so a throwing copy leaks nothing), a `noexcept` move constructor, copy-and-swap assignment.
4. **`test_vec`** checks:
   - `Vec` makes the same number of copies and moves as `std::vector` when growing, for several sizes and both element types;
   - each `push_back` overload, and `emplace_back`;
   - self-referencing pushes;
   - a failed reallocation leaves size, capacity and contents unchanged;
   - nothing leaks (`counters.live == 0`), also under ASan.

## Example

```
$ ./build/release/movelab
return a temporary (guaranteed elision)              copies   0  moves   0
return a named local (NRVO)                          copies   0  moves   0
pass by const&                                       copies   0  moves   0
pass an lvalue by value                              copies   1  moves   0
pass std::move(x) by value                           copies   0  moves   1
pass a temporary by value                            copies   0  moves   0
std::move of a const object                          copies   1  moves   0
vector::push_back(lvalue)                            copies   1  moves   0
vector::push_back(std::move(lvalue))                 copies   0  moves   1
vector::push_back(temporary)                         copies   0  moves   1
vector::emplace_back(args)                           copies   0  moves   0
std::vector grows to 8, noexcept move                copies   0  moves   7
std::vector grows to 8, move may throw               copies   7  moves   0
Vec grows to 8, noexcept move                        copies   0  moves   7
Vec grows to 8, move may throw                       copies   7  moves   0
moved-from std::string: size 0 (valid, unspecified; empty in practice)
```

## How to test

```sh
make test && make MODE=asan CXX=clang++ test
make debug && ./build/debug/movelab      # elision happens even without optimization
```

## Stretch goals

- Add `insert(iterator, value)` and `erase(iterator)` with the right guarantees (basic, not strong, for `insert` in the middle).
- Give `Vec` an allocator template parameter, and use `std::allocator_traits`.
- Write `return std::move(t);` in `make_named` and compare the counts and the `-Wpessimizing-move` warning.
- Find a case where NRVO does not apply (two named locals returned on different paths) and measure it.
