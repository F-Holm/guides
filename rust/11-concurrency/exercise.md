# 11 · Exercise: `wordfreq`, parallel word counting four ways

## Dependencies

- Rust ≥ 1.85 with `cargo`, `clippy` and `rustfmt` (see [exercise 01](../01-cargo-basics/exercise.md#dependencies))
- The crate `rayon` (Cargo downloads it)
- `rust-gdb` for the debugging part (`sudo apt install gdb`)
- Several CPU cores, to see a speed-up (`nproc`)

## Goal

Count word frequencies in a directory tree with several strategies, check that they all agree, and measure them. Each strategy shows one way to share work between threads:

| Mode | How |
|------|-----|
| `seq` | one thread: the baseline |
| `scoped` | `thread::scope`: one chunk of files per thread, borrowing the texts, each thread with its own map |
| `pool` | your own `ThreadPool`: one job per file, results through channels |
| `rayon` | `par_iter().map(..).reduce(..)` |
| `mutex` | the anti-pattern: every word goes into one `Mutex<HashMap>` |

## Requirements

1. **`ThreadPool`**, using only `std`:
   - `new(n)` starts `n` named workers (`pool-0`, …) that share one `mpsc::Receiver<Job>` behind `Arc<Mutex<..>>`;
   - `execute(f)` runs a closure;
   - `submit(f) -> Handle<T>` also returns a handle, and `Handle::join()` gives `Result<T, panic payload>`;
   - a panicking job does not kill its worker, and `panicked_jobs()` counts them;
   - `Drop` closes the channel, lets the queued jobs finish, and joins every worker.
2. **Counting:**
   - `words(text)` splits on anything that is not alphanumeric or `'`, trims the quotes and lowercases;
   - `count`, and `merge(a, b)`, which inserts the smaller map into the larger;
   - `count_all(texts, mode, threads, &Progress)`.
3. **`Progress`** holds `AtomicU64` counters of texts and bytes, updated by every mode from any thread.
4. **`wordfreq [--mode M] [--threads N] [--top N] PATH...`**:
   - reads every file under the paths, counts the words and prints the top N, with ties in alphabetical order;
   - prints to stderr the files, bytes, distinct words and the elapsed time of the counting alone;
   - the default is rayon, with `available_parallelism()` threads.
5. **Tests:**
   - the pool runs all jobs before shutting down, survives a panic, and returns results;
   - every mode gives the same counts as `seq`, for 1, 3, 8 and 500 threads, and for no texts at all;
   - CLI tests on a temporary directory whose name is unique to the test process.
6. **`examples/gen_corpus.rs DIR FILES WORDS`** writes a deterministic corpus with a Zipf-like word distribution, for benchmarking.

## Example

```console
$ cargo run --release --example gen_corpus -- /tmp/corpus 2000 5000
$ for m in seq scoped pool rayon mutex; do target/release/wordfreq --mode $m --top 0 /tmp/corpus; done
2000 files, 41233784 bytes, 4999 distinct words; Sequential with 12 thread(s): 709.2 ms
2000 files, 41233784 bytes, 4999 distinct words; Scoped with 12 thread(s): 116.3 ms
2000 files, 41233784 bytes, 4999 distinct words; Pool with 12 thread(s): 370.1 ms
2000 files, 41233784 bytes, 4999 distinct words; Rayon with 12 thread(s): 153.9 ms
2000 files, 41233784 bytes, 4999 distinct words; SharedMutex with 12 thread(s): 2042.8 ms
$ target/release/wordfreq --top 5 /tmp/corpus 2>/dev/null
  812875  w0
  475177  w1
  337015  w2
  261346  w3
  214575  w4
```

The times depend on your machine. What matters is how they compare.

## How to test

```sh
cd solution
cargo test
cargo test --release              # the pool test with 500 threads is faster
cargo nextest run --stress-count 20 pool   # repeat the pool tests, to catch flaky ones
```

## Debugging task

Write a small program in which two threads `transfer` money between two accounts in opposite directions, each locking `from` and then `to`, with a `sleep` between the two locks. Run it under `rust-gdb`, and stop it once it hangs (Ctrl-C, or `kill -INT <pid>` from another terminal). Then:

1. Use `info threads` and `thread apply all bt` to find which mutex each thread holds and which one it waits for.
2. Fix it by locking in a fixed order (by account id), and check that it no longer hangs.

## Questions

1. In the worker loop, what goes wrong if you write `while let Ok(job) = receiver.lock().unwrap().recv() { job() }`? Write a test that shows it. Hint: four workers, four jobs that each sleep 100 ms; how long does it take?
2. Why is `pool` so much slower than `scoped`, though both use 12 threads? Change it so that each job counts a chunk of files, and measure again.
3. `count_pool` copies the texts into an `Arc<[String]>`, and `count_scoped` doesn't need to. Why?
4. Why is `mutex` slower with 12 threads than `seq` with one? Try `--threads 1` and `--threads 2` in `mutex` mode.
5. `Progress` uses `Ordering::Relaxed`. Why is that enough here? Describe a use of an `AtomicBool` where it would not be.

## Stretch goals

- A `--progress` flag: a thread prints the atomics once a second (`\r` on stderr) until the work is done. Stop it with an `AtomicBool`, or by dropping a channel.
- Read the files in parallel as well: is reading or counting the bottleneck? Measure with a cold and a warm page cache.
- `ThreadPool::scope`, like `thread::scope` but on the pool's threads (hard: look at how rayon and crossbeam do it).
- Replace `HashMap` with `dashmap::DashMap` in the `mutex` mode. How close does a sharded lock get to `scoped`?
