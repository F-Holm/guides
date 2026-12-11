# 12 · Debugging

## Goals

- Read panic messages and backtraces (`RUST_BACKTRACE`).
- Print values quickly with `dbg!`.
- Debug Rust programs with `rust-gdb` and `rust-lldb`: breakpoints on panics and overflows, stepping, inspecting `Rc`, `RefCell`, `Vec` and maps, and threads.
- Debug a single test.
- Inspect a crash after the fact with a core dump.

## Safe Rust bugs look different

Safe Rust has no use-after-free, data races or buffer overflows. The bugs that remain are:

| Bug | How it shows |
|-----|--------------|
| `unwrap()`/`expect()` on bad input, an index out of range | a **panic**, with file and line |
| integer overflow | a panic in debug builds, **silent wrap-around** in release builds |
| `RefCell` borrowed twice | a panic: `RefCell already borrowed` |
| a deadlock, or a channel nobody closes | a **hang** |
| logic errors: off-by-one, wrong condition | wrong output, a failing test |
| an `Rc` cycle | a memory leak (exercise 10) |

## Panics and `RUST_BACKTRACE`

```
thread 'main' (172532) panicked at src/bin/orders.rs:8:50:
called `Result::unwrap()` on an `Err` value: ParseIntError { kind: InvalidDigit }
note: run with `RUST_BACKTRACE=1` environment variable to display a backtrace
```

`RUST_BACKTRACE=1` adds the call stack, trimmed to the interesting frames:

```console
$ RUST_BACKTRACE=1 target/debug/orders data/orders.txt
stack backtrace:
   0: __rustc::rust_begin_unwind
   1: core::panicking::panic_fmt
   2: core::result::unwrap_failed
   3: core::result::Result<T,E>::unwrap
   4: orders::parse_line
             at ./src/bin/orders.rs:8:50
   5: orders::load
             at ./src/bin/orders.rs:18:32
   6: orders::main
             at ./src/bin/orders.rs:27:26
```

`RUST_BACKTRACE=full` shows every frame with its address. Read from the top, and skip the frames in `core::` and `std::`: the first frame in your own code is where to look.

Backtraces show values in no frame. To see *which* input caused the panic, you need `dbg!`, a log, or a debugger.

## `dbg!`

`dbg!(expr)` prints the file, the line, the expression and its value (with `{:#?}`) to stderr, and **returns the value**, so it can wrap any expression:

```rust
for (i, &x) in values.iter().enumerate() {
    sum += x;
    dbg!(i, sum, i > window);
}
let avg = dbg!(sum / values.len() as f64) * 2.0;
```

```
[d.rs:7:9] i = 0
[d.rs:7:9] sum = 1.0
[d.rs:7:9] i > window = false
...
```

- `dbg!(x)` **moves** `x` (and returns it). Write `dbg!(&x)` to keep using `x`.
- Tests capture stderr: use `cargo test -- --nocapture` to see the output of tests that pass.
- Remove it before committing: clippy's `dbg_macro` lint (`-W clippy::dbg_macro`) finds the ones left behind.

## `rust-gdb` and `rust-lldb`

`rust-gdb` and `rust-lldb` start gdb and lldb with the **pretty-printers** for Rust types loaded, so that `Vec`, `String`, `Option`, `HashMap`, `Rc` and `RefCell` print readably. Debug builds (`cargo build`) have full debug information. For release builds, add `debug = true` to the profile (exercise 01).

```console
$ rust-gdb --args target/debug/orders data/orders.txt
$ rust-lldb -- target/debug/orders data/orders.txt
```

### Stopping on a panic

There is no exception to catch. Instead, break in the function every panic goes through:

| | gdb | lldb |
|-|-----|------|
| any panic | `break core::panicking::panic_fmt` | `breakpoint set -n core::panicking::panic_fmt` |
| subtraction overflow | `break core::panicking::panic_const::panic_const_sub_overflow` | `breakpoint set -n ...` (the same name) |
| other overflows | `..._add_overflow`, `..._mul_overflow`, `..._div_by_zero`, ... | |
| index out of range | `break core::panicking::panic_bounds_check` | |

Then use `bt`, and go `up` to your own frame:

```
(gdb) break core::panicking::panic_const::panic_const_sub_overflow
(gdb) run
(gdb) bt
#0  core::panicking::panic_const::panic_const_sub_overflow () at library/core/src/panicking.rs:175
#1  0x00005555555692af in stock::sell (item=0x5555555add80, quantity=10) at src/bin/stock.rs:9
#2  0x000055555556924d in stock::main () at src/bin/stock.rs:33
(gdb) up
(gdb) print *item
$1 = stock::Item {name: "washers", stock: 8, reorder_at: 10}
```

### Overflow: debug vs release

The same program, built twice:

```console
$ target/debug/stock
thread 'main' (172535) panicked at src/bin/stock.rs:9:5:
attempt to subtract with overflow
$ target/release/stock
bolts       10  reorder
nuts        35
washers  4294967294
```

The release build is "successful" and wrong. If you want wrap-around, say so: `wrapping_sub`. If overflow is an error, handle it: `checked_sub`, which returns `Option`. `saturating_sub` stops at 0.

### Commands

| Task | gdb | lldb |
|------|-----|------|
| break at a line, with a condition | `break lib.rs:13 if i == 2` | `breakpoint set --file lib.rs --line 13 --condition 'i == 2'` |
| break on a function | `break orders::load` | `breakpoint set -n orders::load` |
| run with arguments | `run ARGS` or `--args` at start | `run` or `-- prog ARGS` at start |
| step over / into / out | `next` / `step` / `finish` | `next` / `step` / `finish` |
| backtrace | `bt` | `bt` |
| select a frame | `frame N`, `up`, `frame function NAME` | `frame select N`, `up` |
| locals | `info locals` | `frame variable` |
| print | `print x`, `print *rc` | `frame variable x`, `frame variable *rc` |
| limit nesting | `set print max-depth 3` | `frame variable --depth 3 x` |
| threads | `info threads`, `thread apply all bt` | `thread list`, `thread backtrace all` |

lldb lists inlined calls as frames of their own, so its frame numbers are not gdb's.

### What the pretty-printers show

```
(gdb) print *task
$1 = Rc(strong=2, weak=0) = {value = RefCell(borrow_mut=1) = {value = graph::Task {name: "lint", cost: 1, deps: Vec(size=1) = {...}, ...}}}
(gdb) info locals
totals = BTreeMap(size=2) = {["apple"] = 3, ["pear"] = 1}
```

- `RefCell(borrow_mut=1)` means a `RefMut` is alive right now; `borrow=N` means N `Ref`s are. This is what you need to explain a "RefCell already borrowed" panic.
- Structures with cycles (an `Rc` graph) make the printer recurse forever (`RecursionError`). Use `set print max-depth`.
- gdb's printers are more complete than lldb's. lldb prints a `BTreeMap` as raw nodes, and expands every `&str` into characters unless you pass `--depth 0`.
- `print/r x` in gdb bypasses the printers and shows the raw fields (exercise 06).

### The standard library's sources

Frames in `core` and `std` show `library/core/src/panicking.rs: No such file or directory`. Install the sources, and tell gdb where they are:

```console
$ rustup component add rust-src
(gdb) directory ~/.rustup/toolchains/stable-x86_64-unknown-linux-gnu/lib/rustlib/src/rust
(gdb) set substitute-path /rustc/<commit-hash> ~/.rustup/toolchains/stable-x86_64-unknown-linux-gnu/lib/rustlib/src/rust
```

`rustc -vV` prints the commit hash.

## Debugging a test

`cargo test` builds each test target into a binary. `cargo test --no-run` prints where they are:

```console
$ cargo test --no-run
  Executable unittests src/lib.rs (target/debug/deps/bugs-f5331397563f86a0)
$ rust-gdb --args target/debug/deps/bugs-f5331397563f86a0 tests::averages_each_window --exact
(gdb) break lib.rs:13 if i == 2
(gdb) run
Thread 2 "tests::averages" hit Breakpoint 1, bugs::moving_average (values=&[f64](size=5) = {...}, window=3) at src/lib.rs:13
```

- Pass the full test path and `--exact`, or several tests may run, and hit the breakpoint, in parallel.
- Each test runs in a thread named after it (Linux truncates the name to 15 characters).
- In VS Code, rust-analyzer shows a "Debug" link above each `#[test]` (with the CodeLLDB extension).

## Hangs

A program that hangs is waiting for something. Stop it and look at every thread:

```
(gdb) run
^C
Thread 1 "relay" received signal SIGINT, Interrupt.
(gdb) info threads
  2    Thread ... "producer" syscall () ...
  3    Thread ... "consumer" syscall () ...
(gdb) thread apply all bt
Thread 3 "consumer":
#4  std::sync::poison::mutex::Mutex<...>::lock (self=0x5555555d3d60)
#5  relay::main::{closure#1} () at src/bin/relay.rs:29
Thread 2 "producer":
#10 std::sync::mpmc::zero::Channel<T>::send (msg="message 1", ...)
#13 relay::main::{closure#0} () at src/bin/relay.rs:18
```

Look for each thread's frame in your own code, and what it waits in: `Mutex::lock`, `send`, `recv`, `join`. In the producer's frame, `info locals` shows a `MutexGuard` on `0x5555555d3d60`: the same mutex the consumer waits for.

To attach to a program that is already running, use `rust-gdb -p PID` or `rust-lldb -p PID`. On Ubuntu this needs root, or `/proc/sys/kernel/yama/ptrace_scope` set to 0.

## Core dumps

A panic normally unwinds the stack and exits (status 101), so nothing is left to inspect. With `panic = "abort"`, the process gets `SIGABRT` at the moment of the panic, and the kernel can write a core file:

```toml
[profile.crash]
inherits = "dev"
panic = "abort"
```

```console
$ ulimit -c unlimited
$ target/crash/orders data/orders.txt
Aborted (core dumped)
$ rust-gdb target/crash/orders core      # the name depends on /proc/sys/kernel/core_pattern
(gdb) bt
#14 core::panicking::panic_fmt () at library/core/src/panicking.rs:80
#17 orders::parse_line (line="    # pears from the market") at src/bin/orders.rs:8
#18 orders::load (text="...") at src/bin/orders.rs:18
```

On systems with systemd-coredump, cores go to `coredumpctl list`, and `coredumpctl debug` opens one.

## Other tools

- **Logging**: the `log` and `tracing` crates, with levels set by `RUST_LOG=debug`. These help with problems a debugger cannot stop, such as timing issues and production servers. Exercise 13 uses `tracing` and tokio-console for async code.
- **Miri** (`cargo +nightly miri test`) interprets the program and detects undefined behaviour in `unsafe` code (exercise 21).
- **Sanitizers** (nightly): `RUSTFLAGS=-Zsanitizer=address` or `thread`.
- **`cargo expand`** shows code after macro expansion.

## Common pitfalls

- Debugging a release build without `debug = true`: no line numbers, and inlined functions that vanish.
- `next` stepping into iterator adapters, closures and `Deref` impls. Use `finish` to get out, or set a breakpoint on the next line of your code.
- Trusting that release builds behave like debug builds: overflow checks, `debug_assert!` and timing all differ.
- Forgetting `--exact` and `--test-threads=1` when debugging tests.
- `dbg!` left in committed code.

## Further reading

- *The rustc book*: Instrumentation and debugging
- *GDB manual*: Debugging Rust
- *LLDB tutorial* (lldb.llvm.org)
- The C++ guide's debugging exercise ([cpp/15](../../cpp/15-debugging-with-gdb-and-lldb/theory.md)), for gdb and lldb in more depth
