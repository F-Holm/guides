# 12 · Exercise: a thread pool and parallel prime counting

## Dependencies

- `g++` ≥ 14 or `clang++` ≥ 19 (C++23 `std::move_only_function`), `make` or `cmake`
- ThreadSanitizer comes with GCC and Clang on Linux and macOS (x86-64 and arm64)
- `gdb` or `lldb` for the debugging part

```sh
sudo apt install build-essential clang cmake ninja-build gdb lldb   # Debian/Ubuntu
sudo dnf install gcc-c++ clang cmake ninja-build gdb lldb           # Fedora
xcode-select --install && brew install cmake ninja                  # macOS
```

## Goal

Write the building blocks of concurrent programs: a bounded blocking queue and a thread pool, both stoppable and exception-safe. Then use them, and plain `std::jthread`s, to count primes in parallel, and compare how each strategy distributes the work. Run everything under ThreadSanitizer.

## Requirements

1. **`conc::BlockingQueue<T>(capacity)`**:
   - `push` blocks while full; `pop` blocks while empty and returns `std::optional<T>`;
   - `close()` wakes every waiter: after it, `push` returns `false`, and `pop` drains the remaining items, then returns `std::nullopt`;
   - one mutex, two condition variables, predicates on every wait.
2. **`conc::ThreadPool(n)`**:
   - `n` `std::jthread` workers;
   - `submit(f, args...)` returns `std::future<R>`; a task's exception reaches the caller through `get()`; move-only callables work;
   - `submit` after shutdown throws;
   - the destructor runs the tasks already queued, then joins the workers.
3. **Prime counting** below N:
   - `count_primes_serial`;
   - `count_primes_static` (one contiguous slice per thread, a separate result slot each);
   - `count_primes_dynamic` (chunks taken from an `std::atomic` cursor with `fetch_add`, one atomic add of the total per thread);
   - `count_primes_pool` (one future per chunk).
4. **`primes [N] [THREADS]`** prints each strategy's count and time, and exits 1 if they disagree.
5. **`race`** increments a plain `int`, a `std::atomic<int>` and a mutex-protected `int` from 4 threads, and prints the three totals.
6. **`test_conc`**:
   - known prime counts for every strategy and several thread counts (including more threads than numbers);
   - the pool returns values and exceptions, accepts move-only tasks, drains on destruction, and really runs 4 tasks at once (prove it with a `std::latch`);
   - the queue with 3 producers and 4 consumers loses and duplicates nothing; a blocked `push` is released by `close()`;
   - a `std::jthread` loop stops when the thread is destroyed.

   It passes under ASan **and** TSan, with both compilers.

## Example

```
$ ./build/release/primes 5000000 8
primes below 5000000 with 8 threads
serial                        348513      567.6 ms
static slices (jthread)       348513      129.7 ms
dynamic chunks (atomic)       348513      117.2 ms
thread pool + futures         348513      129.9 ms
$ ./build/release/race
expected 4000000
plain    3979398
atomic   4000000
mutex    4000000
```

Your times and the `plain` total will differ.

## How to test

```sh
make test
make MODE=asan CXX=clang++ test
make MODE=tsan test                   # ThreadSanitizer: must stay silent
make MODE=tsan && ./build/tsan/race   # ...and must report the race here (exit status 66)
```

Debug a hang: in `ThreadPool::work`, replace `cv_.wait(lock, stop, pred)` with a wait **without** the stop token. Run the tests; when they hang, attach with `gdb -p $(pgrep test_conc)`, and run `thread apply all bt`.

## Stretch goals

- Add `ThreadPool::wait_idle()`, which blocks until the queue is empty and no task is running.
- Give each worker its own deque, and let idle workers steal tasks from the back of the others' (work stealing).
- Use `std::execution::par` with `std::transform_reduce` for the prime count. With libstdc++ it needs TBB (`libtbb-dev`, link with `-ltbb`). Compare.
- Put the per-thread counts of `count_primes_static` in adjacent `std::uint64_t`s that are incremented once per prime, instead of written once at the end. Measure the slowdown from false sharing, then fix it with `alignas(std::hardware_destructive_interference_size)`.
