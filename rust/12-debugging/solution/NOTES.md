# Debugging notes

Every session below is a script in [`sessions/`](sessions/). `sessions/run.sh` replays them all in batch mode against `../starter`, and writes the transcripts to `target/sessions/`. The outputs quoted here come from those transcripts, shortened.

## 1. `orders`: a panic, and which input line caused it

**Symptom:**

```
thread 'main' panicked at src/bin/orders.rs:8:50:
called `Result::unwrap()` on an `Err` value: ParseIntError { kind: InvalidDigit }
```

The message gives the code line, but not the input line.

**gdb** (`1-orders.gdb`):

```
(gdb) break core::panicking::panic_fmt
(gdb) run
(gdb) bt
#3  orders::parse_line (line="    # pears from the market") at src/bin/orders.rs:8
#4  orders::load (text="# weekly orders\napple 3\n...") at src/bin/orders.rs:18
(gdb) frame function orders::load
(gdb) info locals
line = "    # pears from the market"
totals = BTreeMap(size=2) = {["apple"] = 3, ["pear"] = 1}
```

**lldb** (`1-orders.lldb`): `breakpoint set -n core::panicking::panic_fmt`, `run`, `bt`, `frame select 5`, then `frame variable --depth 0 line`. lldb shows the same `line`, but its Rust formatters print the `BTreeMap` as raw B-tree nodes.

**Root cause:** the comment is indented, so `line.starts_with('#')` is false. The line is split into `"#"` and `"pears"`, and `"pears".parse::<u32>()` fails. Two more problems are hiding behind this one: the blank line 6 would panic on the first `unwrap()` (no item), and `kiwi x2` on line 8 would panic like this one.

**Fix:** trim each line; skip blank lines and comments; make `parse_line` return a `Result` with a message. `load` collects the errors with their line numbers, and `main` reports them and exits with 1:

```
apple 7
pear 3
orders: line 8: bad quantity "x2"        (stderr, exit status 1)
```

## 2. `stock`: integer overflow, debug vs release

**Symptom:** the debug build panics with `attempt to subtract with overflow`. The release build prints `washers  4294967294`, does not flag washers for reorder, and exits 0.

**gdb** (`2-stock.gdb`): each overflow check calls its own function, so the breakpoint can be exact.

```
(gdb) break core::panicking::panic_const::panic_const_sub_overflow
(gdb) run
(gdb) bt
#1  stock::sell (item=0x5555555add80, quantity=10) at src/bin/stock.rs:9
(gdb) up
(gdb) print *item
$1 = stock::Item {name: "washers", stock: 8, reorder_at: 10}
```

**lldb** (`2-stock.lldb`): the same breakpoint with `breakpoint set -n`, then `up` and `frame variable --depth 1 *item quantity`.

**Root cause:** 10 washers are sold, but only 8 are in stock. `u32` cannot be negative: debug builds check for overflow and panic, while release builds wrap around to 2³² − 2 silently (`overflow-checks` is off in the release profile, exercise 01).

**Fix:** `checked_sub` returns `None` on overflow. The sale is refused with a message, and the program exits with 1:

```
bolts       10  reorder
nuts        35
washers      8  reorder
stock: cannot sell 10 washers: only 8 in stock     (stderr)
```

## 3. `graph`: "RefCell already borrowed"

**Symptom:** it prints `build 5`, then panics with `RefCell already borrowed` at `graph.rs:49`, the `borrow_mut()` in `finish_time`.

**gdb** (`3-graph.gdb`): the backtrace has three `finish_time` frames. Printing a task in full recurses forever (`Python Exception <class 'RecursionError'>`), because the tasks point to each other. `set print max-depth 3` stops that:

```
(gdb) set print max-depth 3
#5  graph::finish_time (task=...) at src/bin/graph.rs:49
$1 = Rc(strong=2, weak=0) = {value = RefCell(borrow_mut=1) = {value = graph::Task {name: "lint", ...
#13 graph::finish_time (task=...) at src/bin/graph.rs:53
$2 = Rc(strong=3, weak=0) = {value = RefCell(borrow_mut=1) = {value = graph::Task {name: "test", ...
#21 graph::finish_time (task=...) at src/bin/graph.rs:53
$3 = Rc(strong=2, weak=0) = {value = RefCell(borrow_mut=1) = {value = graph::Task {name: "lint", ...
```

Read from the outermost frame: `lint` (frame 21, still mutably borrowed) → `test` (frame 13) → `lint` again (frame 5), whose `borrow_mut()` fails.

**lldb** (`3-graph.lldb`): lldb lists inlined frames too, so the same frames are 6, 14 and 22. Use `frame variable --depth 3 *task`.

**Root cause:** the plan has a dependency cycle (`lint` depends on `test`, and `test` on `lint`). The `RefMut` held while recursing turned the cycle into a panic. Without that borrow, the cycle would recurse until the stack overflowed.

**Fix:**

- Give each task a state (`New`, `Visiting`, `Done(t)`), and report reaching a `Visiting` task as a cycle, with its path: `graph: dependency cycle: lint -> test -> lint`.
- End the borrow before recursing, so that the code never depends on a `RefCell` to detect anything.
- `data/plan-ok.txt` fixes the data: build 5, lint 1, test 8, package 10, deploy 11.

The cycle also leaks: the `Rc`s in a cycle never reach zero (exercise 10). That is harmless here, because the process exits.

## 4. `relay`: a hang

**Symptom:** nothing is printed and the program never exits.

**gdb** (`4-relay.gdb`): run it, press Ctrl-C, then:

```
(gdb) info threads
* 1    Thread ... "relay"    __syscall_cancel_arch () ...
  2    Thread ... "producer" syscall () ...
  3    Thread ... "consumer" syscall () ...
(gdb) thread apply all bt
Thread 3 "consumer":
#4  std::sync::poison::mutex::Mutex<...>::lock (self=0x5555555d3d60)
#5  relay::main::{closure#1} () at src/bin/relay.rs:29
Thread 2 "producer":
#10 std::sync::mpmc::zero::Channel<T>::send (msg="message 1", ...)
#13 relay::main::{closure#0} () at src/bin/relay.rs:18
(gdb) thread 2
(gdb) frame function relay::main::{closure#0}
(gdb) info locals
log = std::sync::poison::mutex::MutexGuard<...> {lock: 0x5555555d3d60, ...}
i = 1
```

The producer is in `send` while it holds a `MutexGuard` on `0x5555555d3d60`, which is the mutex the consumer is waiting for. The main thread waits in `join`.

**lldb** (`4-relay.lldb`): Ctrl-C, then `thread list` (which shows the thread names) and `thread backtrace all`.

**Root cause:** a zero-capacity `sync_channel` makes `send` wait until the consumer calls `recv`. The producer holds the log's lock during `send`. The consumer received message 0 and wants the lock to log it, while the producer has already taken the lock again for message 1. Each thread waits for the other.

**Fix:** release the lock before `send`. `log.lock().unwrap().push(...)` as a single statement drops the guard at the `;`. Output: `10 log entries: 5 sent, 5 received`. The general rule: never block (on `send`, I/O or `join`) while holding a lock.

## 5. `stats`: wrong output, and a failing test

**Symptom:** `stats data/temps.txt` prints 3 averages instead of 5, and the first one, labeled `days 1-3: 16.50`, is really the average of days 3–5. `cargo test` fails:

```
assertion `left == right` failed
  left: [4.0]
 right: [2.0, 3.0, 4.0]
```

**gdb on the test** (`5-stats.gdb`): `cargo test --no-run` prints the path of the test binary. Run only the failing test, and stop in the third iteration:

```
(gdb) break lib.rs:13 if i == 2
(gdb) run tests::averages_each_window --exact
Thread 2 "tests::averages" hit Breakpoint 1, bugs::moving_average (values=&[f64](size=5) = {...}, window=3) at src/lib.rs:13
13	        if i > window {
(gdb) info locals
i = 2
sum = 6
out = Vec(size=0)
(gdb) next
9	        sum += x;
```

At `i = 2` the first window is complete (`sum = 6` = 1 + 2 + 3), but `next` goes back to the top of the loop: the `push` is skipped. Tests run in a thread named after the test (truncated to 15 characters by Linux).

**lldb** (`5-stats.lldb`): `breakpoint set --file lib.rs --line 13 --condition 'i == 2'`, then `frame variable i x sum out window` and `next`.

**Root cause:** an off-by-one error. The window `values[i+1-window ..= i]` is full from `i = window - 1` on, so the condition must be `i + 1 >= window`, not `i > window`.

**Fix:** that condition, plus an `assert!` that the window is not 0, and a test for inputs shorter than the window.

## 6. A core dump of `orders`

The `crash` profile (`panic = "abort"`) turns a panic into `SIGABRT`, which leaves a core file:

```sh
cargo build --profile crash
ulimit -c unlimited
target/crash/orders data/orders.txt          # Aborted (core dumped)
rust-gdb target/crash/orders core            # or core.<pid>: see /proc/sys/kernel/core_uses_pid
```

`bt` shows the abort machinery on top (`abort`, `panic_abort::__rust_start_panic`, `std::panicking::rust_panic`, `core::panicking::panic_fmt`), and the program's frames below it, intact:

```
#17 orders::parse_line (line="    # pears from the market") at src/bin/orders.rs:8
#18 orders::load (text="...") at src/bin/orders.rs:18
(gdb) frame function orders::load
(gdb) print line
$1 = "    # pears from the market"
```

With lldb, it is `rust-lldb -c core target/crash/orders`, `frame select 18`, then `frame variable --depth 0 line`.

With the default `panic = "unwind"`, a panic unwinds the stack and exits with status 101: there is no core file to inspect. `panic = "abort"` stops at the moment of the panic, with every frame still in place.
