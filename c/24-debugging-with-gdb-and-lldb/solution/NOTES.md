# Solution notes

The programs in `src/` are the fixed versions. The `sessions/` folder holds each investigation as a gdb script and an lldb script; `make sessions` (or `sessions/run.sh [gdb|lldb] [N]`) replays them in batch mode against the buggy programs in `../starter`, and writes the transcripts to `build/sessions/`. The excerpts below come from those transcripts (addresses and thread IDs change from run to run). `make test` checks the fixes.

## 1. `inventory`: NULL dereference

**Symptom**: `./inventory banana kiwi` → `Segmentation fault`. (Run it through a pipe, as in `| cat`, and even `banana: 12` is lost: stdout was still in the buffer when the process died.)

```
(gdb) run
Program received signal SIGSEGV, Segmentation fault.
__strcmp_avx2 () at ../sysdeps/x86_64/multiarch/strcmp-avx2.S:283
(gdb) bt
#0  __strcmp_avx2 () at ../sysdeps/x86_64/multiarch/strcmp-avx2.S:283
#1  0x00005555555552ce in find (head=0x555555559090, name=0x7fffffffda69 "kiwi") at src/inventory.c:28
#2  0x000055555555537f in main (argc=3, argv=0x7fffffffd698) at src/inventory.c:41
(gdb) frame 1
28	    while (strcmp(it->name, name) != 0) {
(gdb) print it
$1 = (struct item *) 0x0
```

```
(lldb) run
* thread #1, name = 'inventory', stop reason = signal SIGSEGV: address not mapped to object (fault address=0x0)
(lldb) frame select 1
-> 28  	    while (strcmp(it->name, name) != 0) {
(lldb) frame variable
(item *) head = 0x0000555555559090
(const char *) name = 0x00007fffffffdaa8 "kiwi"
(item *) it = NULL
```

**Cause**: `find` assumes the name is always in the list. For `kiwi` it walks past the last node, and `it` becomes `NULL`. `it->name` is then address 0 (plus the offset of `name`, which is 0), and `strcmp` reads it. lldb even says `fault address=0x0`.

**Fix**: loop `while (it != NULL)`, return `NULL` when the name is not found, and handle `NULL` in `main` (a message on stderr, and exit status 1).

## 2. `scores`: an off-by-one write corrupts a neighbor

**Symptom**: `94 scores, average -347933352.36`. The count is impossible, and the average is garbage (it reads 94 ints from a 5-element array).

```
(gdb) break parse
(gdb) run
(gdb) watch -l s->count if s->count > 5
(gdb) continue
Hardware watchpoint 2: -location s->count
Old value = 5
New value = 93
parse (s=0x7fffffffd570, text=0x555555556017 " 93") at src/scores.c:18
18	        s->count++;
(gdb) print s->scores
$1 = {90, 85, 77, 64, 88}
(gdb) print &s->scores[5] == &s->count
$3 = 1
```

```
(lldb) watchpoint set variable s->count
(lldb) watchpoint modify --condition "s->count > 5"
(lldb) continue
Watchpoint 1 hit:
old value: 0
new value: 93
-> 18  	        s->count++;
(lldb) frame variable *s
(stats) *s = {
  scores = ([0] = 90, [1] = 85, [2] = 77, [3] = 64, [4] = 88)
  count = 93
}
(lldb) expression &s->scores[5] == &s->count
(bool) $7 = true
```

**Cause**: the watchpoint stops *after* the write, so the culprit is the statement before line 18: `s->scores[s->count] = value` on line 17, with `count == 5`. The loop condition `s->count <= MAX_SCORES` allows a sixth iteration. `scores[5]` is one past the end of the array, and in this struct that address is `count`, so the sixth score (93) overwrites the counter, which `count++` then turns into 94.

Why the sanitizers matter: this is undefined behavior that **does not crash**. AddressSanitizer cannot see the bad write, which stays inside the struct; it only reports a `stack-buffer-overflow` later, when `average()` reads 94 elements, past the end of the whole struct. UBSan (`-fsanitize=undefined`, which includes `bounds`) points at the exact write: `scores.c:17: runtime error: index 5 out of bounds for type 'int [5]'`.

**Fix**: stop at `MAX_SCORES` (`==`/`<` instead of `<=`), and warn about the scores that are ignored.

## 3. `primes`: the loop stops one step too early

**Symptom**: `29 primes below 100` instead of 25: four too many.

```
(gdb) break primes.c:12 if n == 9
(gdb) run
Breakpoint 1, is_prime (n=9) at src/primes.c:12
(gdb) print d
$1 = 2
(gdb) print n % d
$2 = 1
(gdb) next
11	    for (int d = 2; d * d < n; d++) {
(gdb) next
16	    return true;
(gdb) print 3 * 3 < n
$3 = 0
(gdb) finish
Value returned is $4 = true
```

lldb: `breakpoint set --file primes.c --line 12 --condition "n == 9"`, `frame variable d`, `next` twice, `expression 3 * 3 < n` → `(bool) $1 = false`, and `finish` → `Return value: (bool) $2 = true`.

**Cause**: the divisor loop runs only while `d * d < n`, so it never tries `d == sqrt(n)`. The squares of primes, 4, 9, 25 and 49, are reported as prime: that is exactly the 4 extra.

**Fix**: `d * d <= n`. (Below 10,000 the fixed program finds 1,229, which is the known value.)

## 4. `bank`: deadlock (lock-order inversion)

**Symptom**: prints its PID, then hangs forever at 0% CPU, which suggests blocked rather than busy.

```
$ ../starter/build/debug/bank &
bank: pid 51949
$ gdb -q -p 51949
(gdb) info threads
  Id   Target Id                                Frame
* 1    Thread 0x77de703f5740 (LWP 51949) "bank" __syscall_cancel_arch () ...
  2    Thread 0x77de6f7fe6c0 (LWP 51954) "bank" futex_wait (futex_word=0x7ffdc986c290, ...) ...
  3    Thread 0x77de6ffff6c0 (LWP 51953) "bank" futex_wait (futex_word=0x7ffdc986c2c0, ...) ...
(gdb) thread apply all bt
Thread 3 ...
#3  ___pthread_mutex_lock (mutex=0x7ffdc986c2c0) at ./nptl/pthread_mutex_lock.c:87
#4  0x000061c265239357 in do_transfer (arg=0x7ffdc986c250) at src/bank.c:31
...
Thread 1 ...
#5  __pthread_clockjoin_ex (...) at ./nptl/pthread_join_common.c:66
#6  main () at src/bank.c:56
(gdb) thread 2
(gdb) frame function do_transfer
31	    pthread_mutex_lock(&t->to->lock);
(gdb) print t->from->lock.__data.__owner
$2 = 51954                                   ← thread 2 itself holds "from"
(gdb) print t->to->lock.__data.__owner
$3 = 51953                                   ← "to" is held by thread 3
(gdb) thread 3
(gdb) frame function do_transfer
(gdb) print t->from->lock.__data.__owner
$5 = 51953                                   ← thread 3 holds its "from" (= thread 2's "to")
(gdb) print t->to->lock.__data.__owner
$6 = 51954                                   ← and waits for thread 2's lock
(gdb) detach
```

lldb: `lldb -p PID`, then `thread list`, `bt all`, `thread select 2`, `frame select 4`, `frame variable t->from t->to t->from->lock.__data.__owner t->to->lock.__data.__owner`, and `process detach`. (lldb also prints a harmless DWARF error about glibc's `pthread_mutex_t`.)

**Cause**: a wait cycle. Thread A locks alice and waits for bob; thread B locks bob and waits for alice. Each `do_transfer` locks `from` and then `to`, and the two transfers go in opposite directions. The `pause_ms(100)` only makes the bad interleaving certain: without it, the program would hang only occasionally, which is worse.

**Fix**: a global lock order. Each account has an `id`, and every thread locks the lower id first, whichever direction the money goes. A cycle is then impossible. (Other options: `pthread_mutex_trylock` with back-off, or a single lock.)

About `prctl(PR_SET_PTRACER, PR_SET_PTRACER_ANY)` in the starter: with Yama `ptrace_scope = 1`, only an ancestor process may `ptrace` (debug) another one. Your shell started `bank`, not gdb, so `gdb -p` would fail with `ptrace: Operation not permitted`. The call lets any process of the same user attach to `bank`. The fixed version does not need it.

## 5. `spawner`: the crash is in the child

**Symptom**: `worker died with signal 11` (SIGSEGV). Under the debugger, the parent runs normally, because the crash happens in the forked child.

```
(gdb) set follow-fork-mode child
(gdb) run
[Attaching after Thread 0x7ffff7fa7740 (LWP 51110) fork to child process 51113]
Thread 2.1 "spawner" received signal SIGSEGV, Segmentation fault.
__strlen_avx2 () at ../sysdeps/x86_64/multiarch/strlen-avx2.S:76
(gdb) bt
#0  __strlen_avx2 () at ../sysdeps/x86_64/multiarch/strlen-avx2.S:76
#1  0x0000555555555294 in worker () at src/spawner.c:13
#2  0x0000555555555312 in main () at src/spawner.c:25
(gdb) frame function worker
13	    printf("worker %s (%zu chars) handled 3 jobs\n", name, strlen(name));
(gdb) print name
$1 = 0x0
```

lldb: `settings set target.process.follow-fork-mode child`, then `run`, `bt 3`, `frame select 1`, `frame variable name` → `(const char *) name = 0x0000000000000000`.

**Cause**: `getenv("WORKER_NAME")` returns `NULL` when the variable is not set, and `strlen(NULL)` crashes. (`printf("%s", NULL)` happens to print `(null)` with glibc, but that is not guaranteed either.)

**Fix**: fall back to a default name when the variable is missing or empty.

## 6. Core dump

```
$ ulimit -c unlimited
$ cat /proc/sys/kernel/core_pattern
core
$ ../starter/build/debug/inventory banana kiwi
Segmentation fault (core dumped)
$ gdb -q ../starter/build/debug/inventory core.52302
Core was generated by `.../starter/build/debug/inventory banana kiwi'.
Program terminated with signal SIGSEGV, Segmentation fault.
#0  __strcmp_avx2 () at ../sysdeps/x86_64/multiarch/strcmp-avx2.S:283
(gdb) bt
#1  0x0000631e9ce822ce in find (head=0x631ed591d090, name=0x7ffd0e1f9a4d "kiwi") at src/inventory.c:28
(gdb) frame 1
(gdb) print it
$1 = (struct item *) 0x0
```

lldb: `lldb -c core.52302 ../starter/build/debug/inventory`, then `bt`, `frame select 1`, `frame variable it` → `(item *) it = NULL`. It is the same diagnosis without re-running the program. (Here `core_uses_pid` is 1, so the file is called `core.<pid>`.)

## 7. Optimized build

```
(gdb) break is_prime
Breakpoint 1, is_prime (n=<optimized out>) at src/primes.c:11
(gdb) info locals
d = 2
(gdb) print n
$1 = <optimized out>
(gdb) bt
#0  is_prime (n=<optimized out>) at src/primes.c:11
#1  main (argc=<optimized out>, argv=<optimized out>) at src/primes.c:23
```

lldb shows `n = <no location, value may have been optimized out>`, and `main(argc=<unavailable>, ...)`, with the same address as frame #0.

`is_prime` was **inlined** into `main`: there is no call, so frame #1 has no return address of its own (gdb omits it, and lldb repeats frame #0's). `n` lives in a register that is reused once the comparison is done, so the debug information has no location for it at this point. `d` is a constant 2 at this point, so it is still known.

## 8. Batch mode

See `sessions/*.gdb`, `sessions/*.lldb` and `sessions/run.sh`. The pieces that matter:

```sh
gdb  -q -batch -nx -x sessions/3-primes.gdb --args ../starter/build/debug/primes
lldb -b -x -s sessions/3-primes.lldb -- ../starter/build/debug/primes
```

`-nx` (gdb) and `-x` (lldb) skip the user's init files, so the output does not depend on anyone's `~/.gdbinit`. `DEBUGINFOD_URLS=` avoids network delays. lldb keeps running the commands of an `-s` script after the program crashes, so post-mortem commands can follow `run` in the same file.
