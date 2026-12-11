# 12 · Exercise: five Rust bugs, two debuggers

## Dependencies

- Rust ≥ 1.85 with `cargo` (see [exercise 01](../01-cargo-basics/exercise.md#dependencies)), plus the standard library's sources: `rustup component add rust-src`
- `gdb` and/or `lldb` (`rust-gdb` and `rust-lldb` come with rustup)

```sh
sudo apt install gdb lldb        # Debian/Ubuntu
sudo dnf install gdb lldb        # Fedora
xcode-select --install           # macOS: lldb (gdb is not supported on Apple silicon)
```

If a debugger hangs at `run` or takes minutes to start, it is downloading symbols through debuginfod: run `export DEBUGINFOD_URLS=` first. In batch mode (`lldb -b`), give it `< /dev/null`, or lldb waits for input from the terminal.

## Goal

The [`starter/`](starter/) package has five small programs, each with a bug that is typical of **safe** Rust: a panic on bad input, an overflow, a `RefCell` borrowed twice, a deadlock, and an off-by-one error. Find each bug **with a debugger, not by reading the code first**: with `rust-gdb` and with `rust-lldb`. Then fix it.

```sh
cd starter
cargo build                     # target/debug/{orders,stock,graph,relay,stats}
cargo build --release           # for task 2
cargo build --profile crash     # panic = "abort", for task 6
```

## Tasks

For each program, write down in `NOTES.md`: the symptom, the debugger commands you used (gdb **and** lldb), what they showed, the root cause, and the fix.

1. **`orders data/orders.txt`** panics with `ParseIntError`. The message says which code line failed. With `RUST_BACKTRACE=1`, find the call chain. Then stop at the panic in the debugger: which **input** line was being parsed, and what had been totaled so far? Which two other lines would also have panicked?
2. **`stock`** panics in the debug build, and prints a strange number in the release build. Set a breakpoint on the overflow check itself (not on every panic), and print the item being sold. Explain the release output.
3. **`graph data/plan.txt`** panics with `RefCell already borrowed`. Use the backtrace and the `finish_time` frames to reconstruct the chain of tasks that led to the panic. Printing a task in full never ends: why, and how do you stop it?
4. **`relay`** hangs. Stop it and look at every thread: which thread waits for what, and which thread holds the lock? Print the guard. Explain the deadlock.
5. **`stats data/temps.txt`** prints fewer averages than expected, and `cargo test` fails. Debug the **failing test** itself: find its binary, run only that test, and stop with a conditional breakpoint in the iteration where the first average should be pushed. Then try `dbg!` instead.
6. **Core dump**: make `target/crash/orders` leave a core file (`ulimit -c unlimited`; check `/proc/sys/kernel/core_pattern` and `core_uses_pid`). With both debuggers, and **without** re-running the program, find the input line. Why does the default `panic = "unwind"` leave no core?
7. **Batch mode**: turn your sessions into script files (`.gdb`, `.lldb`) that run without interaction: `rust-gdb -batch -x FILE`, `rust-lldb -b -s FILE`. Task 4 needs an interrupt: send `SIGINT` to the program from outside.
8. Fix all five bugs in your own copy, and add tests that prove each fix.

## Expected results

| Program | Before | After the fix |
|---------|--------|---------------|
| `orders` | panics: `ParseIntError` | `apple 7`, `pear 3`, and `orders: line 8: bad quantity "x2"` on stderr; exit status 1 |
| `stock` | debug: panics; release: `washers  4294967294` | `washers 8 reorder`, and `stock: cannot sell 10 washers: only 8 in stock`; exit status 1 |
| `graph` | `build 5`, then panics: `RefCell already borrowed` | `graph: dependency cycle: lint -> test -> lint`; exit status 1. With the cycle removed: build 5, lint 1, test 8, package 10, deploy 11 |
| `relay` | hangs | `10 log entries: 5 sent, 5 received` |
| `stats` | 3 averages, mislabeled; 2 tests fail | 5 averages, `days 1-3: 13.17` to `days 5-7: 16.83`; tests pass |

The [solution](solution/) has the fixed programs, [`NOTES.md`](solution/NOTES.md), and every session as a script. `solution/sessions/run.sh` replays them against the starter and saves the transcripts in `solution/target/sessions/`. `cargo test` in `solution/` checks the fixes.

## Stretch goals

- Debug `stock` in a **release** build with `debug = true` and `overflow-checks = false`: try to break on line 9. What happened to `sell`?
- Rewrite `relay` with a buffered channel (`sync_channel(1)`). Does it still hang? Always? Run it 100 times in a loop.
- In VS Code with CodeLLDB, set the same conditional breakpoint in `moving_average` and debug the test from the "Debug" link that rust-analyzer shows above it.
- Find a bug with `git bisect run` and a test (see the git guide), instead of a debugger.
