# 09 · Exercise: ownership trees, caches and subscriptions

## Dependencies

- `g++` ≥ 14 or `clang++` ≥ 18, `make` or `cmake`

```sh
sudo apt install build-essential clang cmake ninja-build     # Debian/Ubuntu
sudo dnf install gcc-c++ clang cmake ninja-build             # Fedora
xcode-select --install && brew install cmake ninja           # macOS
```

## Goal

Use each kind of smart pointer where its ownership model fits, prove with counters and sanitizers that nothing leaks, and watch a reference cycle leak.

## Requirements

1. **`smart::Node`**, a tree of path components:
   - children are owned with `std::vector<std::unique_ptr<Node>>`, and the parent is observed with a plain `Node*`;
   - `child(name)` finds or creates a child; `find(name)` is a depth-first search; `detach(name)` returns a subtree as a `std::unique_ptr<Node>` (it becomes a root);
   - `path()` walks up the parents; `count()`;
   - a static live-node counter for the tests.
2. **`build_tree(paths)`** splits `a/b/c` paths (`std::views::split`), skips empty and `.` components, and shares common prefixes. **`render(root)`** draws the tree with `├──`/`└──`, children sorted by name.
3. **`pathtree [--find NAME]`** reads paths from stdin, and prints the tree and the node count, or the full path of the first node called NAME (exit 1 if there is none).
4. **`smart::Cache<K, V>`** hands out `std::shared_ptr<const V>`, but stores `std::weak_ptr<V>`. A value is loaded again only after every user has dropped it. It counts loads and hits; `purge()` removes expired entries.
5. **`smart::Signal<Args...>`**: `subscribe` returns a token (a `shared_ptr`), and the signal keeps only a `weak_ptr` to it. `emit` calls the live subscribers, drops the expired ones, and returns how many ran.
6. `LeakyPerson` (partners as `shared_ptr`) and `Person` (partners as `weak_ptr`), with a live counter; a `Job` that uses `enable_shared_from_this`.
7. **`FilePtr`** (`unique_ptr` with a stateless lambda deleter, the size of one pointer, checked with `static_assert`) with `open_file` throwing `std::system_error`; **`CPtr<T>`** for `malloc` memory.
8. **`smartdemo`** prints the use counts, the leaked cycle, the cache and the signal step by step.
9. Tests: `test_smart` (the live counters return to zero, detach moves without freeing, cache and signal behavior, the C handles) and `tests/cli.sh`. Both pass under ASan. `smartdemo` is run with `ASAN_OPTIONS=detect_leaks=0`, because it leaks on purpose.

## Example

```
$ ./build/release/pathtree < tests/paths.txt
/
├── README.md
├── include
│   └── app
│       └── config.hpp
├── src
│   ├── main.cpp
│   └── net
│       ├── socket.cpp
│       └── socket.hpp
└── tests
    └── test_net.cpp
11 nodes
$ ./build/release/pathtree --find socket.hpp < tests/paths.txt
/src/net/socket.hpp
$ git ls-files | ./build/release/pathtree         # any list of paths works
```

Part of `smartdemo`:

```
== reference cycle
shared_ptr partners, out of scope: 2 people alive (leaked)
weak_ptr partner of Romeo: Juliet
weak_ptr partners, out of scope: 2 people alive (the 2 leaked above)
== a cache of weak_ptr
same object: true, loads 1, hits 1
after all users dropped it: loads 2, hits 1
```

## How to test

```sh
make test && make MODE=asan CXX=clang++ test
make asan && DEBUGINFOD_URLS= ./build/asan/smartdemo    # LeakSanitizer reports the cycle
```

## Stretch goals

- Make `~Node` iterative, so that a chain of a million nodes does not overflow the stack. Test it.
- Make the cache thread-safe with a `std::mutex`. Why is `weak_ptr::lock()` alone not enough?
- Let `Signal` subscribers unsubscribe themselves while `emit` is running, and test it.
- Measure the cost of copying a `shared_ptr` (an atomic increment and decrement) vs passing it by `const&`, in a loop with 4 threads.
