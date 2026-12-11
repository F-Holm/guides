# 06 · Exercise: `logstat`, statistics over access logs

## Dependencies

- Rust ≥ 1.85 with `cargo`, `clippy` and `rustfmt` (see [exercise 01](../01-cargo-basics/exercise.md#dependencies))
- No crates: only the standard library

## Goal

Read web server access logs in the Common Log Format, and print statistics about them. Use the collection that fits each statistic, express the processing as iterator chains, and write an iterator of your own for the parser.

```text
203.0.113.9 - - [10/Oct/2026:13:55:36 +0000] "GET /index.html HTTP/1.1" 200 2326
```

## Requirements

1. **`parse_line(&str) -> Result<Entry, &'static str>`**, where `Entry { ip, time, method, path, status, bytes }`:
   - `time` is in seconds since the epoch, in UTC, with the line's time zone applied. Convert the date without a crate (`days_from_civil`);
   - a size of `-` means 0;
   - each kind of malformed line has its own reason.
2. **`entries(text)`** returns your own iterator type, `Entries`. It yields `Result<Entry, ParseError>` for each non-empty line, and `ParseError` contains the line number. Show in tests that it works with `collect::<Result<Vec<_>, _>>()` (stops at the first error) and with `partition`.
3. **`count(items) -> HashMap<T, usize>`**: generic, and built with the entry API.
4. **`top_k(&counts, k)`**: a `BinaryHeap` of at most `k` elements, with `Reverse`. Results come largest first, and ties are broken by key.
5. **`percentile(sorted, p)`**: the nearest-rank method.
6. **`busiest_window(times, seconds)`**: a `VecDeque` sliding window. It returns the start of the window and its number of requests.
7. **`report(entries, top) -> Report`**:
   - the number of requests, the number of unique clients (`HashSet`) and the bytes sent;
   - counts per status class and per method, in `BTreeMap`s so that the output is stable;
   - the top paths, and the top 404 paths;
   - the p50 and p99 response sizes;
   - the busiest minute.
8. **`logstat [--top N] [FILE...]`**: reads the files (or stdin). Bad lines are reported as `logstat: <file>: line N: <reason>` and skipped, and the exit status is then 1. Usage errors exit with status 2.
9. **Tests**: unit tests for each function (including a date round trip, 2000-02-29 and a negative timestamp), and CLI tests with a sample log in `tests/data/`.

## Example

```console
$ logstat --top 2 tests/data/access.log
requests:       11
unique clients: 3
bytes sent:     11210
status:         2xx 5, 3xx 1, 4xx 4, 5xx 1
methods:        GET 8, HEAD 1, POST 2
response size:  p50 153, p99 5120
busiest minute: 8 requests from 2026-10-10 13:55:36
top paths:
       3  /
       2  /api/items
top 404s:
       2  /wp-login.php
       1  /.env
```

## How to test

```sh
cd solution
cargo test
cargo clippy --all-targets -- -D warnings
cargo run -q -- tests/data/access.log
```

## Questions

1. Replace the `BTreeMap` for methods with a `HashMap`, and run `logstat` several times. What changes, and why does Rust do this on purpose?
2. In `top_k`, why is the key wrapped in a second `Reverse`? What would the ties look like without it?
3. `report` iterates over the entries many times. Rewrite it as a single `for` loop. Is it faster? Measure with a log of a million lines (write a generator), with `--release`.
4. Which closures in `lib.rs` are `FnMut` rather than `Fn`? How can you tell?

## Stretch goals

- Requests per hour as a text histogram (`█` bars scaled to the largest hour).
- `--since` and `--until` (`YYYY-MM-DD HH:MM:SS`), with `take_while` and `skip_while` on a time-sorted log.
- Stream instead of loading everything: read with `BufRead::lines()`, and keep only the counters. What does that make impossible to compute exactly? (Hint: percentiles.)
- Detect scanners: clients with more than N 404s within one minute, using one `VecDeque` per client in a `HashMap`.
