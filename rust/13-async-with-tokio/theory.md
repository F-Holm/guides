# 13 · Async with tokio

## Goals

- Understand what a future is, and what `async`/`.await` compile to.
- Run futures on tokio: the runtime, tasks, `JoinSet`.
- Wait for several things at once with `join!` and `select!`, and understand cancellation.
- Use timers, timeouts and async channels; limit concurrency with a `Semaphore`.
- Test async code deterministically with paused time.
- Observe a running program with `tracing` and tokio-console.

## Why async

A thread blocked in `read()` costs a stack (8 MB reserved by default) and a kernel thread, whether it does anything or not. Async code instead **suspends** at each `.await` that would wait, and the runtime runs something else on the same thread. Thousands of connections can wait on a handful of threads.

Async helps when the program **waits** (network, timers, other processes). It does not make CPU-bound work faster: that is rayon's job (exercise 11).

## Futures are lazy

An `async fn` returns a **future**: a value describing work that has not started. Nothing happens until it is `.await`ed (or spawned):

```rust
async fn greet() { println!("hello"); }

greet();          // creates a future, never runs it
println!("done"); // prints only "done"
```

```
warning: unused implementer of `Future` that must be used
4 |     greet();          // creates a future, never runs it
  = note: futures do nothing unless you `.await` or poll them
```

The compiler turns each `async fn` into a state machine: an enum with one variant per `.await` point, holding the variables that live across it. The runtime calls `poll()` on the future. `poll()` returns `Poll::Ready(value)` or `Poll::Pending`; in the second case the future has registered a **waker**, to be woken when it can make progress (a socket became readable, a timer fired).

## The runtime and tasks

```rust
#[tokio::main]                 // builds a multi-threaded runtime and block_on(main)
async fn main() { ... }

#[tokio::main(flavor = "current_thread")]   // one thread: simpler, deterministic order
```

`tokio::spawn(future)` starts a **task**: a future that the runtime polls independently, on any worker thread. It returns a `JoinHandle`, which is itself a future of the task's result.

```rust
let handle = tokio::spawn(async move { probe(&Tcp, &addr, limit).await });
let status = handle.await?;        // Err(JoinError) if the task panicked or was aborted
```

Like `thread::spawn`, the future must be `Send + 'static`: it owns its data (`async move`, `Arc`), and everything it holds across an `.await` must be `Send`.

### `JoinSet`: many tasks, results as they finish

```rust
let mut tasks = JoinSet::new();
for (i, target) in targets.iter().enumerate() {
    let connector = Arc::clone(connector);
    let addr = target.addr.clone();
    tasks.spawn(async move { (i, probe(&*connector, &addr, limit).await) });
}
while let Some(joined) = tasks.join_next().await {
    let (i, status) = joined?;
    results[i] = Some(status);       // finish order is arbitrary: keep the index
}
```

Dropping a `JoinSet` **aborts** every task still in it.

## Concurrency inside one task: `join!` and `select!`

```rust
let (a, b) = tokio::join!(fetch(x), fetch(y));   // both at once: wait for both
let a = fetch(x).await; let b = fetch(y).await;  // one after the other
```

`select!` waits for the **first** of several futures, and **drops** the others:

```rust
tokio::select! {
    _ = ticker.tick() => {}                  // time for a round
    _ = shutdown.changed() => break,         // or shut down, whichever comes first
}
```

### Cancellation

Dropping a future cancels it: it is simply never polled again, and its local variables are dropped (destructors run, connections close). Cancellation happens **only at `.await` points**, which has two consequences:

- `timeout`, `select!`, `JoinHandle::abort()` and dropping a `JoinSet` all work by dropping futures.
- Code between two `.await`s runs to completion. State changed before an `.await` may be left half-done if the future is dropped there. A future is **cancel-safe** if dropping it at any `.await` loses nothing. `mpsc::Receiver::recv` is cancel-safe; reading a message in pieces into a local buffer is not. The tokio docs say which methods are.

The exercise's monitor races a whole round against the shutdown signal. When the signal wins, the round's `probe_all` future is dropped, its `JoinSet` with it, and every probe still connecting is aborted. A test checks this with a guard whose `Drop` counts unfinished attempts.

## Time

```rust
use tokio::time::{sleep, timeout, interval, Duration, Instant};

sleep(Duration::from_millis(100)).await;
match timeout(Duration::from_secs(1), TcpStream::connect(addr)).await {
    Ok(Ok(stream)) => ...,
    Ok(Err(io_error)) => ...,
    Err(_elapsed) => ...,             // the connect future was dropped
}
let mut ticker = interval(Duration::from_secs(5));
ticker.set_missed_tick_behavior(MissedTickBehavior::Delay);   // no burst after a slow round
loop { ticker.tick().await; ... }     // the first tick is immediate
```

Use `tokio::time::Instant` rather than `std::time::Instant` in code you want to test with paused time.

## Synchronization

| Tool | For |
|------|-----|
| `mpsc::channel(n)` | many producers, one consumer, bounded: `send().await` waits when full (backpressure) |
| `oneshot::channel()` | one value, once: a reply to a request |
| `broadcast::channel(n)` | every receiver gets every message (a chat room, exercise 22) |
| `watch::channel(v)` | the latest value only: configuration, a shutdown flag |
| `Semaphore::new(n)` | at most `n` at a time: hold a permit while working |
| `tokio::sync::Mutex` | a lock that may be held **across** an `.await` |

```rust
let permits = Arc::new(Semaphore::new(concurrency));
// in each task:
let _permit = permits.acquire_owned().await?;   // waits for a free slot; released on drop
```

### Never block the runtime

A task runs until its next `.await`. Blocking calls (`std::thread::sleep`, heavy computation, blocking file or network I/O, a `std::sync::Mutex` that is held for a long time) stop every other task on that worker thread:

```rust
#[tokio::main(flavor = "current_thread")]
async fn main() {
    // a ticker every 100 ms, and:
    tokio::spawn(async { std::thread::sleep(Duration::from_millis(300)); });
}
```

```
tick 0 at    0 ms
tick 1 at  300 ms      <- should be 100
tick 2 at  401 ms
tick 3 at  502 ms
```

Use `tokio::time::sleep`, `tokio::fs` and `tokio::net`. For CPU-heavy or unavoidably blocking work, use `tokio::task::spawn_blocking(|| ...)`, which runs it on a separate thread pool.

A `std::sync::MutexGuard` held across an `.await` makes the future non-`Send`, so the compiler stops it:

```
error: future cannot be sent between threads safely
  = help: within `{async block@src/bin/guard.rs:6:18: 6:28}`, the trait `Send` is not implemented for `std::sync::MutexGuard<'_, i32>`
note: future is not `Send` as this value is used across an await
7 |         let mut n = c.lock().unwrap();
  |             ----- has type `std::sync::MutexGuard<'_, i32>` which is not `Send`
8 |         tokio::time::sleep(std::time::Duration::from_millis(10)).await;
  |                                                                  ^^^^^ await occurs here, with `mut n` maybe used later
```

Either drop the guard before the `.await` (put the locking in a block), or use `tokio::sync::Mutex` if the lock really must span it. A `std::sync::Mutex` locked briefly, without an `.await` inside, is fine, and faster.

## Async functions in traits

Since Rust 1.75, traits can declare async methods. The exercise abstracts "connect to an address", so that tests can substitute a fake:

```rust
pub trait Connector: Send + Sync + 'static {
    fn connect(&self, addr: &str) -> impl Future<Output = io::Result<()>> + Send;
}

impl Connector for Tcp {
    async fn connect(&self, addr: &str) -> io::Result<()> {
        TcpStream::connect(addr).await.map(drop)
    }
}
```

Spelling the method as `fn ... -> impl Future + Send` rather than `async fn` lets the trait require the future to be `Send`, which `tokio::spawn` needs. Implementations can still write `async fn`. Such traits are not object-safe (no `dyn Connector`); use generics, or the `async-trait` crate for `dyn`.

## Testing async code

```rust
#[tokio::test]                          // a runtime per test
async fn up_and_down() { ... }

#[tokio::test(start_paused = true)]     // needs tokio's "test-util" feature
async fn timeout_gives_up_at_the_limit() {
    let start = Instant::now();
    let status = probe(&fake, "slow:1", Duration::from_secs(1)).await;   // the fake sleeps 5 s
    assert_eq!(status, Status::Down { reason: "timed out after 1000 ms".into() });
    assert_eq!(start.elapsed(), Duration::from_secs(1));                  // exactly
}
```

With the clock **paused**, whenever every task is waiting on a timer, tokio advances the clock straight to the next timer. Tests of timeouts, intervals and retries then run in microseconds, with exact, repeatable timings. The exercise checks, for example, that six probes with concurrency 2 finish at exactly 2300 ms of virtual time.

## Observing: `tracing` and tokio-console

`tracing` records **events** (like log lines) and **spans** (periods of time with fields, such as one request or one round), and works across `.await`s:

```rust
#[instrument(skip_all, fields(targets = targets.len()))]
pub async fn run(...) -> Summary {
    debug!(number, "round starts");
```

```console
$ RUST_LOG=pingmon=info pingmon --interval 1 --timeout 300 web=127.0.0.1:8088 db=127.0.0.1:5433 dns=10.255.255.1:53
web  up (0.2 ms)
db   down (Connection refused (os error 111))
dns  down (timed out after 300 ms)
2026-12-11T23:55:10.321939Z  INFO pingmon: round done number=1 up=1 down=2
...
web  down (Connection refused (os error 111))
2026-12-11T23:55:15.134285Z  INFO run{targets=3}: pingmon::monitor: round cancelled by shutdown number=6
interrupted
5 round(s)
web  up 4/5, avg 0.2 ms
```

**tokio-console** is a `top` for tasks. Build with `--cfg tokio_unstable` and the `console-subscriber` crate (the exercise's `console` feature), and run `tokio-console` in another terminal:

```
connection: http://127.0.0.1:6669/ (CONNECTED)
╭Tasks (18) ▶ Running (2) ⏸ Idle (2)───────────────────────────────────────────
│Warn  ID  State  Name  Total▿ Busy   Sched  Idle   Polls Kind   Location
│       14 ⏸                8s   60µs    0ns     8s 1     task   src/main.rs:66:5
│       17 ⏸                8s  378µs  707µs     8s 11    task   src/main.rs:76:19
│       26 ⏹             302ms  498µs   68µs  302ms 3     task   src/probe.rs:106:15
│       25 ⏹             759µs  576µs    4µs  178µs 2     task   src/probe.rs:106:15
│       38 ▶             533µs  352µs    0ns  181µs 1     task   src/probe.rs:106:15
```

How to read it:

- Task 14 is the Ctrl-C watcher, idle for 8 s after one poll.
- Task 17 is the printer, woken 11 times.
- The probes to the unroutable address last 302 ms (the timeout); the others last under 1 ms.
- **Busy** is time spent in `poll`. A task with a large Busy time is blocking its thread. The Warn column flags suspicious tasks, such as tasks that wake themselves, or that lost their waker and can never run again.
- **Sched** is time spent waiting to be polled after being woken. A large value means the workers are overloaded.
- `size.bytes=624` (in the Fields column) is the size of the task's future, its state machine.

## Debugging tips

- **A program that hangs**: in tokio-console, look for a task that is idle when it should not be, and check what it awaits. Usual causes:
  - a `Sender` that nobody dropped, so `recv()` never returns `None`;
  - a `select!` branch that can never complete;
  - a deadlock on `tokio::sync::Mutex`.
- **Everything is slow**: something is blocking the runtime. Look for high Busy times in the console, then for `std::thread::sleep`, blocking I/O and long CPU loops.
- **Backtraces**: a panic inside a task shows the task's own frames, then the runtime's. In gdb, `info threads` shows the `tokio-runtime-worker` threads. A task waiting on an `.await` has no stack: it is a state machine stored on the heap. To see where it waits, use tokio-console and `tracing` spans.
- `RUST_LOG=tokio=trace` shows the runtime's own events (very verbose).
- `#[tokio::main(flavor = "current_thread")]` makes ordering deterministic while you investigate.

## Common pitfalls

- Forgetting `.await` (the warning above), or awaiting things one after another when `join!` or tasks would run them concurrently.
- Blocking calls inside async code.
- Spawning tasks and never joining them: errors and panics vanish. Keep the `JoinHandle`s, or use a `JoinSet`.
- Unbounded channels between a fast producer and a slow consumer: memory grows without limit.
- Losing data in `select!` with a branch future that is not cancel-safe.
- `std::time::Instant` in code tested with paused time.

## Further reading

- *Tokio tutorial* (tokio.rs/tokio/tutorial)
- *Asynchronous Programming in Rust* (rust-lang.github.io/async-book)
- tokio documentation: `tokio::select!` (cancellation safety), `tokio::time::pause`
- tokio-console's README
