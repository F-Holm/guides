# 11 · Concurrency

## Goals

- Start threads with `std::thread::spawn` and `std::thread::scope`, and collect their results.
- Pass messages with channels (`mpsc`).
- Share state with `Arc`, `Mutex`, `RwLock` and atomics.
- Understand `Send` and `Sync`: how the compiler rules out data races.
- Use rayon for data parallelism.
- Find deadlocks with the debugger.

## Threads

```rust
use std::thread;

let names = vec!["a".to_string(), "b".to_string()];
let handle = thread::spawn(move || names.len());     // `move`: the thread owns `names`
let n = handle.join().unwrap();                      // Err if the thread panicked
```

A spawned thread may outlive the function that started it, so its closure must be `'static`: it can own data, but not borrow it. Forgetting `move`:

```
error[E0373]: closure may outlive the current function, but it borrows `names`, which is owned by the current function
4 |     let handle = thread::spawn(|| println!("{}", names.len()));
  |                                ^^                ----- `names` is borrowed here
help: to force the closure to take ownership of `names` (and any other referenced variables), use the `move` keyword
```

### Scoped threads

`thread::scope` joins every thread it started before it returns, so those threads **may borrow** from the stack:

```rust
fn count_scoped(texts: &[String], threads: usize, progress: &Progress) -> Counts {
    let chunk = texts.len().div_ceil(threads).max(1);
    thread::scope(|s| {
        let handles: Vec<_> = texts
            .chunks(chunk)
            .map(|part| s.spawn(move || part.iter().map(|t| count(t)).fold(Counts::new(), merge)))
            .collect();
        handles.into_iter().map(|h| h.join().unwrap()).fold(Counts::new(), merge)
    })
}
```

The borrow checker still applies. Two threads mutating the same variable is refused:

```
error[E0499]: cannot borrow `total` as mutable more than once at a time
4 |         s.spawn(|| total += 1);
  |                 -- first mutable borrow occurs here
5 |         s.spawn(|| total += 1);
  |                 ^^ second mutable borrow occurs here
```

This is how Rust rules out **data races** at compile time: shared mutable state must go through a type that synchronizes it.

## `Send` and `Sync`

Two marker traits, implemented automatically when every field implements them:

- `T: Send` means a `T` can be **moved** to another thread. `Rc` is not `Send`: two threads could update its non-atomic counter at the same time (exercise 10).
- `T: Sync` means a `&T` can be **shared** between threads (`&T` is `Send`). `Cell` and `RefCell` are not `Sync`, because their unsynchronized mutation through `&` would race.

`thread::spawn` requires `F: Send + 'static`. Those bounds, and not any special compiler rule, are what refuse `Rc` and unsynchronized sharing.

## Channels

`mpsc::channel()` gives a `Sender` (which can be cloned: *multiple producers*) and a `Receiver` (*single consumer*):

```rust
let (tx, rx) = mpsc::channel();
for id in 0..3 {
    let tx = tx.clone();
    thread::spawn(move || tx.send(id * 10).unwrap());
}
drop(tx);                         // otherwise the loop below never ends
let total: i32 = rx.iter().sum(); // iter() ends when every Sender is dropped
```

`mpsc::sync_channel(n)` is **bounded**: `send` blocks when `n` messages are waiting. That is backpressure, so a fast producer cannot fill memory.

### A thread pool

The exercise builds one. Jobs are boxed closures sent through a channel, and the workers share the one receiver behind a mutex:

```rust
type Job = Box<dyn FnOnce() + Send + 'static>;

let receiver = Arc::new(Mutex::new(receiver));
// in each worker:
loop {
    let message = receiver.lock().unwrap().recv();  // the guard is dropped at the `;`
    let Ok(job) = message else { break };           // channel closed: shut down
    if panic::catch_unwind(AssertUnwindSafe(job)).is_err() { /* count it, keep going */ }
}
```

Write `let message = ...lock().unwrap().recv();` on its own line. With `while let Ok(job) = receiver.lock().unwrap().recv()`, the guard would live for the whole loop body, and the job would run with the lock held: one job at a time. Measured with four workers and four jobs that each sleep 100 ms, it took 400 ms instead of 100 ms (in edition 2024 too: that edition shortened the temporaries of `if let`, not of `while let`).

Shutdown happens in `Drop`: drop the `Sender`, and every worker's `recv()` fails once the queue is empty. Then `join` them all.

## Shared state

```rust
let counts = Arc::new(Mutex::new(HashMap::new()));
let c = Arc::clone(&counts);
thread::spawn(move || {
    *c.lock().unwrap().entry(word).or_default() += 1;   // unlocked when the guard drops
});
```

- `Mutex<T>` **contains** the data. The only way to reach it is through `lock()`, so you cannot forget to lock.
- **Poisoning**: if a thread panics while holding the lock, `lock()` returns `Err` afterwards, because the data may be half-updated. `.unwrap()` propagates the panic, and `into_inner()` on the error recovers the data anyway.
- `RwLock<T>` allows many readers or one writer. It helps when reads dominate and are long.
- **Atomics** (`AtomicU64`, `AtomicBool`, ...) work for single numbers without a lock: `fetch_add`, `load`, `store`, `compare_exchange`. The `Ordering` says what other memory the operation synchronizes:
  - `Relaxed` is enough for counters whose value alone matters;
  - use `Release` on the store and `Acquire` on the load to publish other data, for example "the buffer is ready";
  - `SeqCst` when in doubt.

### Contention: a measurement

Counting words in 2000 files (41 MB) on 12 threads, in release mode:

```
Sequential with 12 thread(s): 709.2 ms
Scoped with 12 thread(s): 116.3 ms
Pool with 12 thread(s): 370.1 ms
Rayon with 12 thread(s): 153.9 ms
SharedMutex with 12 thread(s): 2042.8 ms
```

- `SharedMutex` locks one shared map for every word. It is **three times slower than one thread**: the threads spend their time waiting for the lock, and moving its cache line between cores.
- `Scoped` gives each thread its own map, and merges once at the end. Share **results**, not state.
- `Pool` runs one job per file, but the main thread then merges 2000 maps one after another. That sequential part limits the speed-up (Amdahl's law).

## Rayon

Rayon turns iterator chains into parallel ones, with a work-stealing pool:

```rust
use rayon::prelude::*;

let counts = texts
    .par_iter()                         // instead of .iter()
    .map(|t| count(t))
    .reduce(Counts::new, merge);        // a parallel tree of merges

let total: u64 = numbers.par_iter().sum();
items.par_sort_unstable();
```

- `reduce` needs an identity (`Counts::new`) and an associative operation. Rayon splits the work recursively and merges in parallel, so it avoids the pool's single-threaded merge.
- The global pool has one thread per core. For a specific size, use `ThreadPoolBuilder::new().num_threads(n).build()?.install(|| ...)`.
- Rayon is for **CPU-bound** work. For work that waits (network, timers), use async (exercise 13).

Scaling, measured with rayon:

```
Rayon with 1 thread(s): 663.7 ms
Rayon with 2 thread(s): 335.6 ms
Rayon with 4 thread(s): 194.2 ms
Rayon with 8 thread(s): 141.4 ms
Rayon with 12 thread(s): 137.5 ms
```

Gains flatten past 8 threads: memory bandwidth, the merges and hyper-threading set the limit.

## Deadlocks

Rust prevents data races, **not deadlocks**. Two threads that take two locks in opposite orders can wait for each other forever:

```rust
fn transfer(from: &Account, to: &Account, amount: i64) {
    let mut a = from.balance.lock().unwrap();
    let mut b = to.balance.lock().unwrap();     // thread 1: x then y; thread 2: y then x
    ...
}
```

The fix is to always lock in one global order, for example by account id. Other rules:

- hold locks briefly;
- never call unknown code (callbacks, `send` on a bounded channel) while holding a lock;
- prefer channels to sharing.

## Debugging tips

- **A hung program**: stop it in the debugger and look at every thread. Under `rust-gdb`, press Ctrl-C (here a `kill -INT <pid>` from another terminal did it), then:

  ```
  (gdb) info threads
  * 1    Thread 0x7ffff7f797c0 (LWP 166120) "deadlock" syscall () at ...
    2    Thread 0x7ffff7bff6c0 (LWP 166123) "deadlock" syscall () at ...
  (gdb) thread apply all bt
  Thread 2 (...):
  #4  std::sync::poison::mutex::Mutex<i64>::lock<i64> (self=0x5555555b9230) at ...
  #5  0x0000555555572df1 in deadlock::transfer (from=0x5555555b9200, to=0x5555555b9230, amount=10) at deadlock.rs:10
  Thread 1 (...):
  #4  std::sync::poison::mutex::Mutex<i64>::lock<i64> (self=0x5555555b9200) at ...
  #5  0x0000555555572df1 in deadlock::transfer (from=0x5555555b9230, to=0x5555555b9200, amount=20) at deadlock.rs:10
  ```

  Each thread waits in `lock` on the mutex that the other thread's `from` holds (`...9230` and `...9200`): a cycle. In lldb, use `thread list` and `bt all`.
- **Name your threads** with `thread::Builder::new().name(...)`. The names appear in `info threads`, in panic messages (`thread 'pool-3' panicked`), and in `top -H`.
- `gdb -p PID` attaches to a running program, if `/proc/sys/kernel/yama/ptrace_scope` allows it (0, or run gdb as root).
- `set scheduler-locking step` in gdb keeps the other threads stopped while you step through one.
- **Races in `unsafe` code**: ThreadSanitizer (nightly, `RUSTFLAGS=-Zsanitizer=thread`) and Miri (`cargo +nightly miri test`) detect them. Safe code cannot race.
- **Flaky tests**: run them many times (`cargo nextest run --stress-count 100`, or a shell loop), and add sleeps to make a bad interleaving likely, as the deadlock example does.

## Common pitfalls

- `while let Ok(x) = m.lock().unwrap().recv()` and similar: a guard that lives longer than intended.
- `Arc<Mutex<T>>` everywhere, when giving each thread its own data and merging would avoid all the locking.
- Forgetting to drop the original `Sender`, so that the receiving loop never ends.
- Spawning a thread per item instead of using a pool or rayon.
- `Relaxed` atomics used to publish other data (a flag that says "the data is ready").
- Blocking the threads of an async runtime with CPU work or a `std::sync::Mutex` held across `.await` (exercise 13).

## Further reading

- *The Rust Programming Language*, chapter 16: Fearless concurrency
- *Rust Atomics and Locks*, by Mara Bos (free online)
- *The Rustonomicon*: Send and Sync
- rayon documentation and its FAQ
