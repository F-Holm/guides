# 24 · Debugging with gdb and lldb

## Goals

- Build programs for debugging, with either toolchain: **GCC + gdb** or **LLVM (clang) + lldb**.
- Use breakpoints (conditional ones too), stepping, backtraces, and variable inspection.
- Find memory corruption with **watchpoints**.
- Investigate crashes after the fact with **core dumps**, and hangs by **attaching** to a running process.
- Debug **threads** and **child processes**, and understand what optimization does to debugging.
- Script debuggers in **batch mode**.

Every command below was run against this exercise's programs, with gdb 17 and lldb 21, on Linux.

## Building for debugging

```sh
gcc   -std=c17 -O0 -g3 -o prog prog.c         # GCC toolchain  → debug with gdb
clang -std=c17 -O0 -g  -o prog prog.c         # LLVM toolchain → debug with lldb
```

| Flag | Effect |
|------|--------|
| `-g` | DWARF debug information: types, variable locations, and line tables. It does not change the generated code. |
| `-g3` | also includes macro definitions, so gdb can `print MAX_SCORES` |
| `-O0` | no optimization: every variable lives in memory, and every line runs in order. The best for debugging. |
| `-Og` | light optimizations that keep debugging reasonable (GCC) |
| `-O2 -g` | what you ship: debuggable, but variables are "optimized out" and functions are inlined (see below) |
| `-fno-omit-frame-pointer` | more reliable backtraces from profilers and sanitizers |

In this repo's builds: `make debug` (or `make MODE=debug`) and `cmake -DCMAKE_BUILD_TYPE=Debug`. `RelWithDebInfo` is `-O2 -g`.

The two toolchains interoperate: gdb debugs clang binaries, and lldb debugs gcc binaries, because both read DWARF. Use whichever debugger you have. lldb is the default on macOS, where gdb needs code signing. gdb is the classic on Linux.

## Starting a session

```sh
gdb --args ./inventory banana kiwi        # gdb: --args separates the program's arguments
lldb -- ./inventory banana kiwi           # lldb: -- does the same
```

| | gdb | lldb |
|---|-----|------|
| run | `run` (`r`); `run ARGS < input.txt` | `run` (`r`); `process launch -i input.txt -- ARGS` |
| continue | `continue` (`c`) | `continue` (`c`) |
| quit | `quit` (`q`) | `quit` (`q`) |
| help | `help CMD`, `apropos WORD` | `help CMD`, `apropos WORD` |
| source view | `gdb -tui`, or `layout src` (Ctrl-X A toggles) | `gui` |

Both support command abbreviations, Tab completion, and Enter repeating the last command. lldb also accepts many gdb spellings (`b`, `bt`, `p`, `n`, `s`, `finish`).

## A crash: backtrace, frames, variables

```
$ gdb -q --args ./build/debug/inventory banana kiwi
(gdb) run
Program received signal SIGSEGV, Segmentation fault.
__strcmp_avx2 () at ../sysdeps/x86_64/multiarch/strcmp-avx2.S:283
(gdb) bt
#0  __strcmp_avx2 () at ../sysdeps/x86_64/multiarch/strcmp-avx2.S:283
#1  0x00005555555552ce in find (head=0x555555559090, name=0x7fffffffda69 "kiwi") at src/inventory.c:28
#2  0x000055555555537f in main (argc=3, argv=0x7fffffffd698) at src/inventory.c:41
(gdb) frame 1
#1  find (...) at src/inventory.c:28
28	    while (strcmp(it->name, name) != 0) {
(gdb) print it
$1 = (struct item *) 0x0
```

The crash is in frame #0, inside libc's `strcmp`. **The bug is rarely in libc**: go up to the first frame of your own code (`frame 1`, or `up`) and look at what you passed in. lldb: `bt`, `frame select 1` (or `up`), `frame variable` (`v`).

## Inspecting data

| | gdb | lldb |
|---|-----|------|
| a variable or expression | `print x`, `p s->count * 2` | `frame variable x` (`v x`), or `p s->count * 2` (any expression) |
| in hex / binary | `p/x n`, `p/t n` | `p/x n`, `v -f binary n` |
| a struct through a pointer | `p *s` | `v *s` |
| an array through a pointer | `p *arr@10` | `parray 10 arr` |
| locals / arguments | `info locals`, `info args` | `frame variable` |
| a type's definition | `ptype struct item` | `type lookup item` |
| raw memory | `x/16xb ptr`, `x/4dw ptr`, `x/s str` | `memory read -c 16 ptr` (`x`), `x -f s str` |
| a macro (needs `-g3`) | `p MAX_SCORES`, `info macro MAX_SCORES` | not supported |
| show at every stop | `display expr` | `display expr` (a stop hook) |
| call a function | `call strlen(name)` | `p strlen(name)` |

`p` can also **change** state: `p count = 0`, `set var x = 5`, `expression x = 5`. That is useful for testing a hypothesis without recompiling.

## Breakpoints and stepping

| | gdb | lldb |
|---|-----|------|
| at a function | `break parse` | `b parse`, or `breakpoint set -n parse` |
| at a line | `break primes.c:12` | `b primes.c:12`, or `breakpoint set -f primes.c -l 12` |
| conditional | `break primes.c:12 if n == 9` | `breakpoint set -f primes.c -l 12 -c 'n == 9'` |
| add a condition later | `condition 1 n == 9` | `breakpoint modify -c 'n == 9' 1` |
| one-shot | `tbreak main` | `breakpoint set --one-shot true -n main` |
| skip the first N hits | `ignore 1 100` | `breakpoint modify -i 100 1` |
| list / disable / delete | `info break`, `disable 1`, `delete 1` | `breakpoint list`, `breakpoint disable 1`, `breakpoint delete 1` |
| commands on hit | `commands 1` … `end` | `breakpoint command add 1` |
| next line (step over calls) | `next` (`n`) | `next` (`n`) |
| step into a call | `step` (`s`) | `step` (`s`) |
| run until the function returns | `finish` (prints the return value) | `finish` (prints `Return value:`) |
| run to a line | `until 30`, `advance 30` | `thread until 30` |
| one machine instruction | `stepi`, `nexti` | `si`, `ni` |

**Conditional breakpoints** are the tool for "it only goes wrong for some inputs". `primes` counts 9 as prime, so stop only when `n == 9`:

```
(gdb) break primes.c:12 if n == 9
(gdb) run
Breakpoint 1, is_prime (n=9) at src/primes.c:12
(gdb) print d
$1 = 2
(gdb) next
(gdb) next
16	    return true;             ← after only one iteration: d = 3 was never tried
(gdb) print 3 * 3 < n
$3 = 0                         ← the loop condition excludes d * d == n
```

## Watchpoints: who changed this variable?

A watchpoint stops the program when a memory location **changes**. The CPU checks it for free (x86 has 4 hardware debug registers), so the program runs at full speed:

```
(gdb) break parse
(gdb) run
(gdb) watch -l s->count if s->count > 5
(gdb) continue
Hardware watchpoint 2: -location s->count
Old value = 5
New value = 93
parse (...) at src/scores.c:18
18	        s->count++;
```

`count` became 93, which is the sixth *score*. The program stops **after** the write, on the next statement, so the guilty line is the one before: line 17, `s->scores[s->count] = value` with `count == 5`, writing one element past the end of `scores[5]`, which is exactly where `count` lives. (`p &s->scores[5] == &s->count` → `1`.)

- `watch -l` (`-location`) watches the *address*. Without it, gdb watches the *expression*, and deletes the watchpoint when the variables in it go out of scope.
- `rwatch` stops on reads, `awatch` on reads and writes.
- lldb: `watchpoint set variable s->count` (or `watchpoint set expression -s 4 -- &s->count` for a raw address; without `-s` it watches 8 bytes), and `watchpoint modify -c 's->count > 5'`.

## Core dumps: debugging a crash after the fact

A core dump is a snapshot of a crashed process's memory. You can debug the crash later, or on another machine:

```sh
ulimit -c unlimited                   # the default limit is often 0: no core files
cat /proc/sys/kernel/core_pattern     # where cores go
./build/debug/inventory banana kiwi   # Segmentation fault (core dumped)
gdb ./build/debug/inventory core      # then: bt, frame 1, print it
lldb -c core ./build/debug/inventory  # the same in lldb
```

- If `core_pattern` is `core` (or `core.%p`), the file is written to the current directory.
- `|/usr/lib/systemd/systemd-coredump ...` → `coredumpctl list`, `coredumpctl gdb` (or `coredumpctl debug --debugger=lldb`).
- `|/usr/share/apport/apport ...` (Ubuntu) → cores end up in `/var/lib/apport/coredump/`, or the crash report in `/var/crash/`.
- **Take a core without killing the process**: `gcore PID`, `generate-core-file` inside gdb, or `process save-core core.out` inside lldb. This is useful for hangs on production machines.

A core is only useful together with **the same binary** (with its debug information) that produced it. Keep the debug symbols of the builds you ship (`objcopy --only-keep-debug`, or the distribution's `-dbgsym` packages).

## Attaching to a running process: hangs

```sh
./build/debug/bank &          # bank: pid 4242 ... and it hangs
gdb -p 4242                   # or: lldb -p 4242
```

```
(gdb) info threads
  1    Thread ... "bank" __syscall_cancel_arch () ...           ← main, in pthread_join
  2    Thread ... "bank" futex_wait (...)                       ← blocked on a mutex
  3    Thread ... "bank" futex_wait (...)                       ← blocked on a mutex
(gdb) thread apply all bt        # lldb: bt all
(gdb) thread 2
(gdb) frame function do_transfer
31	    pthread_mutex_lock(&t->to->lock);
(gdb) print t->to->lock.__data.__owner
$3 = 51953                       ← the LWP (thread id) of thread 3, which waits for us
```

Two threads, each holding one lock and waiting for the other's lock: a **deadlock**. (`__data.__owner` is a glibc implementation detail, but a very practical one.) When you are done, `detach` lets the process continue, and `quit` asks before killing it.

**Permission**: Ubuntu and most distributions set `/proc/sys/kernel/yama/ptrace_scope` to 1, so a process can only be debugged by its parent. To attach to an unrelated process, use `sudo gdb -p PID`, or temporarily `echo 0 | sudo tee /proc/sys/kernel/yama/ptrace_scope`, or have the program opt in with `prctl(PR_SET_PTRACER, PR_SET_PTRACER_ANY)` (what `bank.c` does). Containers usually need `--cap-add=SYS_PTRACE`.

## Threads

| | gdb | lldb |
|---|-----|------|
| list | `info threads` | `thread list` |
| switch | `thread 2` | `thread select 2` |
| backtrace of every thread | `thread apply all bt` | `bt all` |
| only step the current thread | `set scheduler-locking step` | `thread step-over --run-mode this-thread` |
| break in one thread only | `break foo thread 2` | `breakpoint set -n foo -x 2` (thread index) |

Data races do not show up reliably under a debugger, which changes the timing. Use ThreadSanitizer (exercise 25) and helgrind (exercise 16) for those.

## Child processes: `fork`

By default, both debuggers stay with the **parent**, and the child runs unobserved. Here, `spawner`'s worker crashes and the parent only reports `worker died with signal 11`:

```
(gdb) set follow-fork-mode child        # lldb: settings set target.process.follow-fork-mode child
(gdb) run
Thread 2.1 "spawner" received signal SIGSEGV, Segmentation fault.
(gdb) bt
#0  __strlen_avx2 () ...
#1  worker () at src/spawner.c:13
(gdb) frame function worker
(gdb) print name
$1 = 0x0                                ← getenv() returned NULL
```

`set detach-on-fork off` keeps **both** processes under gdb (`info inferiors`, `inferior 2`). After `exec`, gdb loads the new program (`set follow-exec-mode`).

## Optimized code

The same `primes`, built with `-O2 -g`:

```
(gdb) break is_prime
Breakpoint 1, is_prime (n=<optimized out>) at src/primes.c:11
(gdb) print n
$1 = <optimized out>
(gdb) bt
#0  is_prime (n=<optimized out>) at src/primes.c:11
#1  main (argc=<optimized out>, argv=<optimized out>) at src/primes.c:23
```

- **`<optimized out>`**: the value lives only in a register, which has since been reused, or it was folded away. lldb says `<unavailable>` or `<no location, value may have been optimized out>`.
- **Inlining**: frame #1 has no address, because `is_prime` was inlined into `main`; there is no real call. Breakpoints on inlined functions still work.
- Stepping jumps around, because the compiler reordered and merged lines.

To debug a problem that only appears in optimized builds: use `-Og`, mark a function `__attribute__((optimize("O0")))` or `noinline` temporarily, step by instruction (`layout asm`, `stepi`, `info registers`), or use the sanitizers. Bugs that only appear with optimization are very often **undefined behavior** (exercise 25).

## Batch mode and scripts

Debuggers are scriptable, which makes sessions reproducible (this exercise's `solution/sessions/run.sh` replays every session in this document):

```sh
gdb -q -batch -ex run -ex bt --args ./prog a b          # commands on the command line
gdb -q -batch -x session.gdb --args ./prog a b          # commands from a file
lldb -b -o run -o bt -- ./prog a b
lldb -b -s session.lldb -- ./prog a b                   # -s: commands from a file
lldb -b -o run -k bt -- ./prog                          # -k: only if the program crashes
```

- In a CI job, `gdb -batch -ex run -ex bt --args ./test` turns a crashing test into a backtrace in the log.
- Startup files: `~/.gdbinit` and `~/.lldbinit` (for example `set print pretty on`, `set history save on`). gdb only loads a *project's* `.gdbinit` if you allow it with `add-auto-load-safe-path`.
- Both have Python APIs for pretty-printers and custom commands.

## The quickest fixes before reaching for a debugger

- Read the warnings: `-Wall -Wextra` would have flagged many bugs.
- Run with sanitizers (`make asan`): they report the exact line of most memory bugs (exercise 25).
- `printf` debugging works, but **stdout is buffered when it is not a terminal**: if the program crashes, the last lines are lost. (Run `./inventory banana kiwi | cat`: even `banana: 12` disappears.) Print debug output to `stderr`, which is unbuffered, or call `fflush`.

## Debugging tips

- **The debugger hangs at `run`, or is very slow to start**: it is downloading debug symbols for system libraries through *debuginfod* (`DEBUGINFOD_URLS` is set by default on Ubuntu and Fedora). Without network access, or behind a proxy, that can block for minutes. `export DEBUGINFOD_URLS=` disables it; in gdb, `set debuginfod enabled off`.
- `warning: ... No such file or directory` for libc sources is harmless: you do not have glibc's source code. `apt install glibc-source` (or `libc6-dbg`) if you need to step into it.
- lldb sometimes prints DWARF errors about glibc types (`DW_TAG_member '__size' refers to type ...`). They are harmless, and the values are still shown.
- `break parse` set a breakpoint with **2 locations**: libc has an internal function called `parse` too. Qualify it: `break scores.c:parse` in gdb, `breakpoint set -n parse -s scores` (`-s` = shared library or executable) in lldb.
- `Breakpoint 1 at ...: file x.c, line N` on a different line than expected: the compiler maps the function's entry to its first statement (or its opening brace).

## Common pitfalls

- Debugging a release build and trusting `<optimized out>` values or the stepping order.
- Rebuilding without restarting the debugger: gdb reloads the binary on `run`, but breakpoints may move.
- Assuming the line shown on a watchpoint hit did the write: it is the next statement.
- Forgetting that the debugger changes timing (races disappear) and the environment (different stack addresses, a different terminal setup).
- Leaving `ulimit -c` at 0, and then wishing you had a core file.

## Further reading

- *Debugging with GDB*: <https://sourceware.org/gdb/current/onlinedocs/gdb/>
- The LLDB tutorial and the GDB to LLDB command map: <https://lldb.llvm.org/use/tutorial.html>, <https://lldb.llvm.org/use/map.html>
- `man 5 core`, `man 1 coredumpctl`, `man 2 ptrace` (the system call underneath both debuggers)
- *The Art of Debugging with GDB, DDD, and Eclipse* (Matloff, Salzman)
