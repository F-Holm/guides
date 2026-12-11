# 05 · Exercise: RAII wrappers for POSIX resources

## Dependencies

- `g++` ≥ 14 or `clang++` ≥ 18, `make` or `cmake`, a POSIX system (Linux or macOS)
- Optional: `strace` (Linux) to watch the system calls

```sh
sudo apt install build-essential clang cmake ninja-build strace   # Debian/Ubuntu
sudo dnf install gcc-c++ clang cmake ninja-build strace           # Fedora
xcode-select --install && brew install cmake ninja                # macOS
```

## Goal

Write small classes that each own one operating-system resource, so that nothing can leak or be released twice, whatever path the code takes. Then use them to build a `wc` clone that reads files through memory mappings.

## Requirements

1. **`raii::UniqueFd`**, move-only:
   - owns a descriptor (-1 when empty) and closes it in its destructor;
   - `get()`, `explicit operator bool`, `[[nodiscard]] release()`, `reset(int = -1)`;
   - `static UniqueFd open(path, flags, mode = 0644)` adds `O_CLOEXEC`, and throws `std::system_error` (errno, with the path as the message) on failure.
2. **`raii::MappedFile`**, move-only:
   - maps a whole regular file read-only, and unmaps it in its destructor;
   - an empty file has no mapping, but a valid, empty `view()`;
   - it uses a `UniqueFd` internally, so that a failure after `open` (`fstat`, not a regular file, `mmap`) leaks nothing;
   - the descriptor is closed once the mapping exists.
3. **`raii::TempDir`**, move-only: creates a private (0700) directory with `mkdtemp`, and removes it recursively in its destructor, without throwing. Move assignment removes the directory it owned before.
4. **`raii::ScopeExit<F>`**: runs a callable at scope exit, including during stack unwinding, unless `dismiss()`ed. It cannot be copied, and it is `[[nodiscard]]`.
5. **`raii::Buffer`**: a growable byte buffer over a raw `new char[]`, following the rule of five:
   - deep copy;
   - a stealing, `noexcept` move;
   - copy-and-swap assignment;
   - a `noexcept` friend `swap`;
   - geometric growth.

   A static `live_allocations()` counter lets the tests check for leaks.
6. **`wcmap FILE...`**: lines, words and bytes per file (and a `total` line for several files), using `MappedFile`. Errors are reported as `wcmap: <what>` with exit status 1, and processing continues with the next file.
7. **`test_raii`** proves the lifetimes:
   - it counts the open descriptors in `/dev/fd` before and after each scenario, including failed constructors;
   - it checks moved-from states, self-assignment, `ScopeExit` during an exception, and that `Buffer::live_allocations()` returns to 0;
   - it runs cleanly under ASan.
8. `tests/cli.sh` compares `wcmap`'s numbers with `wc` (in the C locale) on several files, including an empty one, and checks the error messages.

## Example

```
$ ./build/release/wcmap /etc/passwd /etc/hosts /nope
wcmap: /nope: No such file or directory
     27      39    1380 /etc/passwd
     12      53     409 /etc/hosts
     39      92    1789 total
$ ./build/release/wcmap /tmp
wcmap: /tmp: not a regular file: Invalid argument
```

## How to test

```sh
make test && make MODE=asan CXX=clang++ test
cmake -S . -B build-cmake -G Ninja -DSANITIZE=ON && cmake --build build-cmake && ctest --test-dir build-cmake
strace -e trace=openat,close,mmap,munmap ./build/release/wcmap /etc/passwd   # one open, one close, one munmap
```

## Stretch goals

- Make `UniqueFd` copyable by adding a copy constructor that calls `dup()`. Is that a good idea? What does `std::fstream` do?
- Replace `Buffer`'s raw array with `std::vector<char>`, delete the five special members, and check the tests still pass (the rule of zero).
- Add `UniqueFd::close()` that reports `close(2)` errors by throwing, for callers that need them.
- Write `raii::UniqueHandle<Traits>`, a template that `UniqueFd` and a `FILE*` wrapper both become instances of.
