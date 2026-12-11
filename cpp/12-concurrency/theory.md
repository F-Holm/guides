# 12 · Concurrency

## Goals

- Start and stop threads with `std::jthread` and `std::stop_token`.
- Protect shared data with mutexes, wait for conditions with condition variables, and use atomics for simple counters.
- Return results and exceptions from other threads with `std::future`.
- Build a blocking queue and a thread pool, and find data races with ThreadSanitizer.

## Threads

```cpp
#include <thread>

std::jthread t([](int n) { work(n); }, 42);   // starts running immediately
// ~jthread: request_stop(), then join()
```

- `std::thread` must be `join()`ed (wait for it) or `detach()`ed before it is destroyed; otherwise `std::terminate` is called. Prefer **`std::jthread`** (C++20), which joins in its destructor: RAII for threads.
- Arguments are **copied** into the new thread. Pass `std::ref(x)` to pass a reference, and make sure `x` outlives the thread.
- An exception that escapes a thread's function calls `std::terminate`. Catch it inside, or use `std::async`/`std::packaged_task`, which carry it to a `std::future`.
- `std::thread::hardware_concurrency()` is a hint about the number of hardware threads; it may return 0.

### Cooperative cancellation

`std::jthread` owns a `std::stop_source`. If its function takes a `std::stop_token` first parameter, it receives one:

```cpp
std::jthread worker([](std::stop_token st) {
    while (!st.stop_requested()) poll_once();
});
worker.request_stop();   // or just let it go out of scope
```

Nothing is interrupted by force: the thread has to check. `std::condition_variable_any::wait(lock, token, pred)` also returns when a stop is requested, so a sleeping thread can be stopped.

## Data races

A **data race** happens when two threads access the same memory location at the same time, at least one writes, and nothing orders the accesses. It is **undefined behavior**: not just a lost update. The solution's `race` program increments three counters from 4 threads:

```
expected 4000000
plain    3979398       <- a data race: ++plain is read, add, write
atomic   4000000
mutex    4000000
```

## Mutexes

```cpp
std::mutex m;
std::map<std::string, int> shared;

void add(const std::string &k) {
    std::lock_guard lock(m);     // locks here, unlocks at scope exit (RAII), even on exceptions
    ++shared[k];
}
```

| Tool | Use |
|------|-----|
| `std::lock_guard` | lock for one scope |
| `std::unique_lock` | can unlock early, relock, be moved; required by condition variables |
| `std::scoped_lock(m1, m2)` | locks several mutexes without deadlock |
| `std::shared_mutex` + `std::shared_lock` | many readers, or one writer |

- Keep critical sections short, and never call unknown code (callbacks, virtual functions) while holding a lock.
- **Deadlock**: thread A holds `m1` and waits for `m2`, while B holds `m2` and waits for `m1`. Avoid it by always locking in the same order, or with `std::scoped_lock`.
- Mark a mutex `mutable` so that `const` member functions can lock it.

## Condition variables

To wait until something becomes true (a queue becomes non-empty), without spinning:

```cpp
std::unique_lock lock(mutex_);
not_empty_.wait(lock, [&] { return closed_ || !items_.empty(); });   // unlock, sleep, relock, recheck
// ... here the predicate is true and we hold the lock
```

- **Always wait with a predicate.** Wakeups can be spurious, and another thread may have consumed the item first.
- The modifying thread changes the state **under the mutex**, then calls `notify_one()` (one waiter) or `notify_all()` (all of them, for example on shutdown). Notifying after unlocking avoids waking a thread that immediately blocks on the mutex.

The solution's `BlockingQueue<T>` uses two condition variables (`not_full_` and `not_empty_`), and a `close()` that wakes everyone, so that consumers can drain the queue and exit.

## Atomics

```cpp
std::atomic<std::uint64_t> next{0};
std::uint64_t lo = next.fetch_add(chunk);   // one indivisible read-modify-write
```

- Atomic operations on one variable never race. Use them for counters, flags and indexes. For anything that involves several variables together, use a mutex.
- The default memory order, `seq_cst`, is the easiest to reason about. `memory_order_relaxed` is enough for a counter whose value is only read after the threads are joined (joining synchronizes).
- `std::atomic<T>::wait`/`notify_one` (C++20) let a thread sleep until an atomic changes.

## Futures and tasks

```cpp
auto f = std::async(std::launch::async, [] { return compute(); });   // runs in a new thread
int r = f.get();                                                      // waits; rethrows the task's exception

std::packaged_task<int()> task(compute);    // a callable that stores its result in a shared state
std::future<int> fut = task.get_future();
std::jthread t(std::move(task));
```

A `std::future` is the receiving end of a one-shot channel: `get()` blocks until the value (or the exception) is there, and can be called once. A `std::future` from `std::async` blocks in its destructor until the task finishes.

## A thread pool

Creating a thread per task is expensive (tens of microseconds, plus a stack each). A pool starts N workers once, and feeds them tasks through a queue:

```cpp
ThreadPool pool(8);
std::future<std::uint64_t> part = pool.submit(count_range, lo, hi);
total += part.get();
```

The solution's pool:
- stores tasks as `std::move_only_function<void()>` (C++23), because `std::packaged_task` is move-only;
- waits with `condition_variable_any::wait(lock, stop_token, pred)`;
- in its destructor, requests stop, **drains the remaining tasks**, and joins. `std::vector<std::jthread>` is the last member, so its threads are joined before the mutex and the queue they use are destroyed.

## Work distribution

The solution's `primes` counts primes below N in four ways. The times below come from one run, on 12 hardware threads:

```
primes below 5000000 with 8 threads
serial                        348513      567.6 ms
static slices (jthread)       348513      129.7 ms
dynamic chunks (atomic)       348513      117.2 ms
thread pool + futures         348513      129.9 ms
```

Testing a large number takes longer than a small one, so equal **static** slices finish at different times. **Dynamic** chunks taken from an atomic cursor balance the load. Each thread also accumulates a private count, and adds it to the shared total **once**, to avoid contention (and false sharing, when several threads write to the same cache line).

Other synchronization tools: `std::latch` (a one-shot countdown; the tests use it to prove that 4 tasks run at the same time), `std::barrier` (a reusable one, for phases), `std::counting_semaphore`.

## Debugging tips

- **ThreadSanitizer**: build with `make MODE=tsan` (`-fsanitize=thread`; it cannot be combined with ASan). It reports both conflicting accesses, with their stacks, and where the memory came from:

  ```
  WARNING: ThreadSanitizer: data race (pid=19835)
      #0 main::$_0::operator()() const src/race.cpp:23:21
    Previous write of size 4 at 0x7fffffffd5c0 by thread T1:
      #0 main::$_0::operator()() const src/race.cpp:23:21
    Location is stack of main thread.
  SUMMARY: ThreadSanitizer: data race src/race.cpp:23:21 in main::$_0::operator()() const
  ```

  TSan also reports lock-order inversions (potential deadlocks), even when the deadlock does not happen in that run. The program exits with status 66 when TSan found something.
- gdb: `info threads`, `thread 3`, `thread apply all bt` (the first thing to run on a hung program), `set scheduler-locking step` (only the current thread runs while you step). lldb: `thread list`, `thread select 3`, `bt all`.
- A deadlock: attach with `gdb -p <pid>` (or `lldb -p <pid>`), and run `thread apply all bt`: look for threads blocked in `__lll_lock_wait` / `pthread_mutex_lock`, and see which mutex each holds.
- Races depend on timing: a test that passes 100 times proves little. Run it in a loop, under TSan, and on a loaded machine.

## Common pitfalls

- Forgetting to join a `std::thread` (terminate), or detaching threads that use local variables.
- Capturing locals by reference in a thread that outlives them.
- Waiting on a condition variable without a predicate, or changing the state without holding the mutex.
- Holding a lock while calling out to unknown code, or while doing slow I/O.
- Thinking `volatile` makes anything thread-safe (it does not; use `std::atomic`).
- Measuring with too few cores, or on a tiny input where starting threads dominates.

## Further reading

- Anthony Williams, *C++ Concurrency in Action*, 2nd edition
- cppreference: *Concurrency support library*, `std::jthread`, `std::stop_token`, `std::condition_variable_any`
- Herb Sutter, *atomic<> Weapons* (talk): the memory model
