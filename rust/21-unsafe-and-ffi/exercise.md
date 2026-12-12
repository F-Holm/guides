# 21 · Exercise: a queue, a C parser, and a library for C

## Dependencies

- Rust ≥ 1.88 with `cargo`, `clippy` and `rustfmt` (see [exercise 01](../01-cargo-basics/exercise.md#dependencies))
- A C compiler and `make`: `sudo apt install build-essential`
- `bindgen` (which needs libclang) and `cbindgen`, to generate the bindings and the header:

  ```sh
  sudo apt install libclang-dev
  cargo install bindgen-cli cbindgen
  ```

- Miri, in a nightly toolchain next to the stable one: `rustup toolchain install nightly -c miri -c rust-src`
- The crate `cc`, at build time (Cargo downloads it)
- Optional: `valgrind` and `gdb`

The solution commits the generated files, so only the C compiler is needed to build it.

## Goal

Work on both sides of the language's border, in a workspace with four crates:

| Crate | |
|-------|--|
| `ringbuf` | a bounded queue on raw memory |
| `csv-sys` | a small C parser (given), and its raw bindings |
| `csv` | a safe interface to it |
| `running-stats` | a Rust library that C programs can use |

Copy `csrc/csv.h` and `csrc/csv.c` from [`solution/csv-sys/csrc`](solution/csv-sys/csrc), and read the header: it is the contract.

## Requirements

Every unsafe block has a `// SAFETY:` comment. Turn on `unsafe_op_in_unsafe_fn`, `clippy::undocumented_unsafe_blocks` and `clippy::missing_safety_doc` for the workspace.

1. **`RingBuf<T>`**, with `alloc` and `NonNull<T>`, without `Vec` or `VecDeque`:
   - `new(capacity)`, `push` (gives the value back if full), `pop`, `get`, `get_mut`, `iter`, `clear`, `len`, `capacity`;
   - each value is dropped exactly once;
   - it supports zero-sized types and any alignment, and it is `Send` and `Sync` when `T` is;
   - its invariants are written at the top of the module.
2. **`csv-sys`**: a `build.rs` with `cc`, and bindings from `bindgen` in a committed file, with a script that generates them again.
3. **`csv`**:
   - `Reader::new(separator, on_row)`, `feed(&[u8])`, `finish()`, with an `FnMut(Row<'_>) -> ControlFlow<()>` callback;
   - `parse(text, separator) -> Result<Vec<Vec<String>>, Error>`;
   - a panic in the callback reaches the caller of `feed`, and nothing leaks;
   - the interface has no `unsafe` functions.
4. **`running-stats`**: mean, variance and range with Welford's algorithm, and a C interface:
   - an opaque `RsStats`, `rs_new`, `rs_free`, `rs_push`, `rs_summary`, `rs_describe`, `rs_string_free`, `rs_last_error`;
   - NULL pointers and panics become statuses;
   - the header comes from `cbindgen`;
   - a C program uses it, and a `Makefile` links it statically and dynamically.
5. **Tests**:
   - `RingBuf` against `VecDeque` with a long sequence of random operations, and with `Rc` to count drops. All of it passes under Miri;
   - the parser with its input cut at every possible place, with `Break`, and with a panic;
   - the C interface called from Rust (under Miri too), and from a C program that the test compiles.

## Example

```console
$ cargo +nightly miri test -p ringbuf -p running-stats
test behaves_like_vecdeque ... ok
test drops_each_value_once ... ok
...
$ cd running-stats/c && make run
./main-static

thread '<unnamed>' panicked at running-stats/src/lib.rs:21:9:
not a finite number: NaN
empty: no values
count=8 mean=5 variance=4.5714 range=2..9
invalid: not a finite number: NaN
null: stats is NULL
n=8 mean=5.000 sd=2.138
```

The panic message goes to standard error, which is not buffered, so it appears first.

## Questions

1. In `push`, replace `slot.write(value)` with `*slot = value`. What happens with `cargo test`, and what does Miri say? Why do the tests with integers never fail?
2. `get` compares `i < self.len`. Change it to `i <= self.len`. In a debug build something catches it when the queue is full. What, and is it still there in release?
3. In `csv.c`, let `push` write one byte too many (compare with `>` instead of `==`, except for the first allocation). Which tests fail? Run them with AddressSanitizer.
4. Remove the `catch_unwind` from `with_state`. What does the panic test print now?
5. Why does `Reader` store a `*mut State<F>` and not a `Box<State<F>>`, if it owns the state?
6. Add a field in the middle of `RsSummary`, build only the Rust library, and run the old `main-shared`. What does it print? How do C libraries avoid this?

## Stretch goals

- `RingBuf::into_iter`, `extend`, and a `Drain` that leaves the queue consistent even if it is leaked with `mem::forget`.
- Call `rs_*` from Python with `ctypes`, without compiling anything else.
- Let the panic hook send the messages to a callback that the C program registers.
- Fuzz `csv::parse` with `cargo fuzz`, with AddressSanitizer on.
