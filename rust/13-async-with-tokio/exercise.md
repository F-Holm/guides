# 13 · Exercise: `pingmon`, an async TCP health monitor

## Dependencies

- Rust ≥ 1.85 with `cargo`, `clippy` and `rustfmt` (see [exercise 01](../01-cargo-basics/exercise.md#dependencies))
- The crates `tokio`, `tracing`, `tracing-subscriber`, and optionally `console-subscriber` (Cargo downloads them)
- `tokio-console`: `cargo install --locked tokio-console` (preinstalled in the dev container)
- Something to probe: any local server works, for example `python3 -m http.server 8088`

## Goal

Write a monitor that checks, on a schedule, whether TCP services accept connections. It probes them concurrently, with a timeout and a concurrency limit, reports each change between up and down, and stops cleanly on Ctrl-C with a summary. Then test it **without a network and without waiting**: with a fake connector and tokio's paused clock.

## Requirements

1. **`trait Connector`** with `fn connect(&self, addr: &str) -> impl Future<Output = io::Result<()>> + Send`. Implement it in `Tcp`, which uses `tokio::net::TcpStream`.
2. **`probe(connector, addr, limit) -> Status`**:
   - `Up { latency }` or `Down { reason }`, measured with `tokio::time::Instant`;
   - a timeout gives `Down { reason: "timed out after N ms" }`, and drops the attempt.
3. **`probe_all(&Arc<C>, &[Target], concurrency, limit) -> Vec<Status>`**:
   - one task per target in a `JoinSet`, at most `concurrency` connecting at once (`Semaphore`);
   - results in the order of the targets.
4. **`run(connector, targets, Config, mpsc::Sender<Event>, watch::Receiver<bool>) -> Summary`**:
   - rounds on a `tokio::time::interval`, with `MissedTickBehavior::Delay`;
   - sends `Event::Changed` the first time a target is seen and whenever it flips between up and down, and `Event::Round` after each round;
   - stops after `Config::rounds`, or when the shutdown flag changes. A shutdown **during** a round cancels it (`select!`): no probe keeps running;
   - returns per-target counts and latencies, and whether it was interrupted.
5. **The binary**: `pingmon [--interval SECS] [--timeout MS] [--concurrency N] [--rounds N] [NAME=]HOST:PORT...`
   - a task turns `tokio::signal::ctrl_c()` into the shutdown flag;
   - a printer task prints events from a bounded channel;
   - at the end it prints the summary, with exit status 0 only if every probe succeeded;
   - logging with `tracing` (`RUST_LOG`), with ANSI colours only on a terminal;
   - a `console` feature that starts `console_subscriber` instead, with `--cfg tokio_unstable` set in `.cargo/config.toml`.
6. **Tests with paused time** (`#[tokio::test(start_paused = true)]`, a fake `Connector` with configurable delays and results):
   - a timeout ends at exactly the limit, and the attempt is dropped (count it in a `Drop` guard);
   - concurrency is never exceeded, the results keep their order, and the total virtual time is what the schedule predicts;
   - the monitor reports only changes while a target goes down and comes back (change the fake from another task at a given virtual time);
   - a shutdown in the middle of a round cancels every probe.
7. **Tests with real sockets**:
   - a listener on `127.0.0.1:0` is up, and a closed port is "Connection refused";
   - the binary, run for 2 rounds, prints the expected lines.

## Example

```console
$ python3 -m http.server 8088 &
$ RUST_LOG=pingmon=info cargo run -q -- --interval 1 --timeout 300 web=127.0.0.1:8088 db=127.0.0.1:5433 dns=10.255.255.1:53
web  up (0.2 ms)
db   down (Connection refused (os error 111))
dns  down (timed out after 300 ms)
2026-12-11T23:55:10.321939Z  INFO pingmon: round done number=1 up=1 down=2
...                                                      (stop the web server)
web  down (Connection refused (os error 111))
^C2026-12-11T23:55:15.134285Z  INFO run{targets=3}: pingmon::monitor: round cancelled by shutdown number=6
interrupted
5 round(s)
web  up 4/5, avg 0.2 ms
db   up 0/5
dns  up 0/5
```

With tokio-console:

```sh
cargo run --features console -- --interval 1 --timeout 300 web=127.0.0.1:8088 dns=10.255.255.1:53
tokio-console          # in another terminal
```

## How to test

```sh
cd solution
cargo test                 # the paused-time tests run in milliseconds
cargo clippy --all-targets --all-features -- -D warnings
```

## Questions

1. In `probe_all`, why does each task get its own `Arc` and `String` instead of borrowing `connector` and `target.addr`? What would change with `JoinSet::spawn_local`, or with `futures::future::join_all` and no tasks at all?
2. The concurrency test expects 2300 ms of virtual time for delays of 1000, 900, …, 500 ms with 2 permits. Work out the schedule. What would it be if the semaphore were not fair?
3. Replace `tokio::time::Instant` with `std::time::Instant` in `probe`. Which tests fail, and why?
4. In the fake connector, the behavior is copied out of the `std::sync::Mutex` before the `sleep(...).await`. What does the compiler say if you keep the guard across the `.await`? Why is a `std::sync::Mutex` still the right choice here?
5. With `MissedTickBehavior::Burst` (the default), what happens after a round that takes 3 intervals? Write a paused-time test that shows the difference.
6. In tokio-console, which tasks are listed, and which piece of the program is missing from the list? Why?

## Stretch goals

- Retries with exponential backoff before declaring a target down, tested with paused time.
- Reload the target list from a file on `SIGHUP` (`tokio::signal::unix`), sending it to the monitor through a `watch` channel.
- Probe HTTP as well: a `Connector` that sends `HEAD / HTTP/1.1` and checks the status line.
- Expose the current statuses on a tiny TCP port, one line per target, served by another task (a preview of exercise 15).
