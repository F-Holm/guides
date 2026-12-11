# Solution notes

The programs in `src/` are the fixed versions, each with a `FIX:` comment. The `sessions/` folder holds each investigation as a gdb script and an lldb script. `make sessions` (or `sessions/run.sh [gdb|lldb] [N]`) replays them in batch mode against the buggy programs in `../starter`: gdb runs the g++ build, and lldb runs the clang++ build. The transcripts go to `build/sessions/`, and the excerpts below come from them. Addresses, PIDs and thread IDs change from run to run. `make test` checks the fixes.

## 1. `orders`: an uncaught exception

**Symptom**:

```
terminate called after throwing an instance of 'std::invalid_argument'
  what():  stoi
Aborted (core dumped)
```

The message names the exception type and its `what()`, but not where it was thrown. Stop at the throw:

```
(gdb) catch throw
(gdb) run
Catchpoint 1 (exception thrown), 0x00007ffff7cc38ca in __cxa_throw () from /usr/lib/x86_64-linux-gnu/libstdc++.so.6
(gdb) bt
#0  0x00007ffff7cc38ca in __cxa_throw () from /usr/lib/x86_64-linux-gnu/libstdc++.so.6
#1  0x00007ffff7cb0018 in std::__throw_invalid_argument(char const*) () from /usr/lib/x86_64-linux-gnu/libstdc++.so.6
#2  0x000055555555810b in __gnu_cxx::__stoa<long, int, char, int> (..., __name=0x55555555b008 "stoi", __str=0x7fffffffd0c0 "x2", __idx=0x0) at /usr/include/c++/15/ext/string_conversions.h:87
#3  0x0000555555557b8f in std::__cxx11::stoi (__str="x2", __idx=0x0, __base=10) at /usr/include/c++/15/bits/basic_string.h:4453
#4  0x000055555555752f in (anonymous namespace)::parse_quantity (text="x2") at src/orders.cpp:15
#5  0x0000555555557587 in (anonymous namespace)::totals (in=...) at src/orders.cpp:22
#6  0x000055555555775f in main (argc=1, argv=0x7fffffffd678) at src/orders.cpp:37
(gdb) frame function '(anonymous namespace)::parse_quantity'
(gdb) up
(gdb) print item
$2 = "plum"
```

```
(lldb) breakpoint set -E c++
(lldb) run
* thread #1, name = 'orders', stop reason = breakpoint 1.1
(lldb) frame select 4
frame #4: 0x000055555555670e orders`(anonymous namespace)::parse_quantity(text="x2") at orders.cpp:15:12
(lldb) up
(lldb) frame variable item quantity
(std::string) item = "plum"
(std::string) quantity = "x2"
```

**Cause**: the line `plum x2` has a bad quantity. `std::stoi` throws `std::invalid_argument`, and nothing catches it, so `std::terminate` aborts the program.

**Fix**: bad input is expected, so it is not exceptional. `parse_quantity` uses `std::from_chars` and returns `std::optional<int>`; `totals` reports `orders: line 4: bad quantity 'x2'`, skips the line, and `main` exits with status 1.

## 2. `sessions`: erasing inside a loop

**Symptom**: `bo until 90` and `ed until 40` are printed, but both expired at `now = 100`.

```
(gdb) break sessions.cpp:16
(gdb) run
16	            sessions.erase(it);
(gdb) print sessions
$1 = std::vector of length 6, capacity 6 = {{user = "ana", expires_at = 50}, {user = "bo", expires_at = 90}, {user = "cy", expires_at = 120}, {user = "di", expires_at = 30}, {user = "ed", expires_at = 40}, {user = "flo", expires_at = 200}}
(gdb) print it
$2 = {user = "ana", expires_at = 50}
(gdb) next
14	    for (auto it = sessions.begin(); it != sessions.end(); ++it) {
(gdb) print it
$3 = {user = "bo", expires_at = 90}
(gdb) next
15	        if (it->expires_at <= now) {
(gdb) print it
$4 = {user = "cy", expires_at = 120}
```

gdb's libstdc++ pretty-printer shows the element an iterator points to. lldb has no formatter for this iterator, so read the pointer inside it:

```
(lldb) frame variable *it._M_current
(Session) *it._M_current = (user = "ana", expires_at = 50)
(lldb) next
(lldb) frame variable *it._M_current
(Session) *it._M_current = (user = "bo", expires_at = 90)
(lldb) next
(lldb) frame variable *it._M_current
(Session) *it._M_current = (user = "cy", expires_at = 120)
```

**Cause**: `erase(it)` shifts the following elements left, so `bo` moves into the slot `it` points to, and the loop's `++it` then steps over it without checking it. Formally, `erase` **invalidates** `it`, and using it at all is undefined behavior. With `-D_GLIBCXX_DEBUG`, libstdc++ aborts with an "attempt to increment a singular iterator" error. Had the last element expired, `++it` would have stepped past `end()`.

**Fix**: `std::erase_if(sessions, [now](const Session &s) { return s.expires_at <= now; });`. (A hand-written loop must use the iterator returned by `erase`: `it = sessions.erase(it);`, and increment only otherwise.)

## 3. `shapes`: slicing

**Symptom**: every shape is `shape`, with area `0.00`.

```
(gdb) break shapes.cpp:42
(gdb) run
(gdb) print s
$1 = (const (anonymous namespace)::Shape &) @0x55555556f360: {_vptr.Shape = 0x55555555bcb8 <vtable for (anonymous namespace)::Shape+16>}
(gdb) set print object on
(gdb) ptype s
type = /* real type = const (anonymous namespace)::Shape & */
(gdb) print shapes
$2 = std::vector of length 3, capacity 4 = {{_vptr.Shape = 0x55555555bcb8 <vtable for (anonymous namespace)::Shape+16>}, {_vptr.Shape = ... <vtable for (anonymous namespace)::Shape+16>}, {_vptr.Shape = ... <vtable for (anonymous namespace)::Shape+16>}}
(gdb) print sizeof(Shape)
$3 = 8
(gdb) print sizeof(Circle)
$4 = 16
```

```
(lldb) frame variable --dynamic-type run-target s
(Shape &) s = 0x000055555556e360 {}
(lldb) image lookup --address "*(void **)&s"
      Summary: shapes`vtable for (anonymous namespace)::Shape + 16
(lldb) expression s.name()
(std::string) $1 = "shape"
```

The first 8 bytes of a polymorphic object are its vtable pointer. Every element points to **`Shape`'s** vtable: even with `set print object on` (which shows the dynamic type), the real type is `Shape`. A `Circle` is 16 bytes, but each element is only 8: the `Circle` part was cut off.

**Cause**: `std::vector<Shape>` stores `Shape` objects. `push_back(Circle(1.0))` copy-constructs a `Shape` from the `Shape` part of the temporary circle (**slicing**), so the radius and the `Circle` vtable are lost.

**Fix**: `std::vector<std::unique_ptr<Shape>>` and `std::make_unique<Circle>(1.0)`. To catch this at compile time, make `Shape` non-copyable (or abstract, with `= 0` functions): `push_back(Circle(...))` then fails to compile.

## 4. `ledger`: a thread waiting for itself

**Symptom**: `audit: balance` is printed without a number, then the program hangs. Attach to it (the program allows it with `prctl(PR_SET_PTRACER, PR_SET_PTRACER_ANY)`, because Yama's `ptrace_scope = 1` only lets parents trace):

```
$ ../starter/build/debug/ledger & gdb -q -p $!
(gdb) info threads
  Id   Target Id                                  Frame
* 1    Thread 0x775cfdd9d780 (LWP 32971) "ledger" futex_wait (...) at ../sysdeps/nptl/futex-internal.h:126
(gdb) bt
#3  ___pthread_mutex_lock (mutex=0x7fffe2f0ba00) at ./nptl/pthread_mutex_lock.c:87
#5  std::mutex::lock (this=0x7fffe2f0ba00) at /usr/include/c++/15/bits/std_mutex.h:115
#6  0x0000649071f4bc88 in std::lock_guard<std::mutex>::lock_guard (this=0x7fffe2f0b8b0, __m=...) at /usr/include/c++/15/bits/std_mutex.h:252
#7  0x0000649071f4a52f in (anonymous namespace)::Ledger::balance (this=0x7fffe2f0ba00) at src/ledger.cpp:25
#8  0x0000649071f4a60f in (anonymous namespace)::Ledger::audit (this=0x7fffe2f0ba00) at src/ledger.cpp:40
#9  0x0000649071f4a47a in (anonymous namespace)::Ledger::deposit (this=0x7fffe2f0ba00, who="ana", amount=25) at src/ledger.cpp:20
#10 0x0000649071f4a793 in main () at src/ledger.cpp:58
(gdb) frame function '(anonymous namespace)::Ledger::deposit'
(gdb) print this->mutex_
$3 = {<std::__mutex_base> = {_M_mutex = {__data = {__lock = 2, __count = 0, __owner = 32971, __nusers = 1, ...}}}}
(gdb) detach
```

```
(lldb) thread list
* thread #1: tid = 32992, ... libc.so.6`futex_wait(...), name = 'ledger', stop reason = signal SIGSTOP
(lldb) frame select 9
(lldb) frame variable this->mutex_._M_mutex.__data.__owner
(int) this->mutex_._M_mutex.__data.__owner = 32992
(lldb) detach
```

There is one thread. It is blocked locking `mutex_`, and the mutex's `__owner` is **its own** thread ID: `deposit` (frame 9) locked it, called `audit`, which called `balance`, which locks it again.

**Cause**: `std::mutex` is not recursive. Locking it twice from the same thread is undefined behavior; glibc's implementation simply waits forever.

**Fix**: a private `balance_locked()` that assumes the caller holds the lock. The public `balance()` locks and calls it, and so does `audit()` (already under the lock). Avoid `std::recursive_mutex` as a quick fix: it hides unclear locking structure.

## 5. `stats`: one instantiation is wrong

**Symptom**: `mean age 33`, `mean size 1500`; the right values are 33.5 and 1500.5. The `double` mean is correct.

```
(gdb) info functions mean
File src/stats.cpp:
9:	static double (anonymous namespace)::mean<double>(std::vector<double, std::allocator<double> > const&);
9:	static int (anonymous namespace)::mean<int>(std::vector<int, std::allocator<int> > const&);
9:	static long (anonymous namespace)::mean<long>(std::vector<long, std::allocator<long> > const&);
(gdb) break '(anonymous namespace)::mean<int>'
(gdb) run
(gdb) advance 14
14	    return sum / static_cast<T>(values.size());
(gdb) print sum
$1 = 134
(gdb) print sum / 4
$3 = 33
(gdb) print sum / 4.0
$4 = 33.5
(gdb) finish
Value returned is $5 = 33
```

```
(lldb) image lookup -r -n mean
3 matches found in .../stats:
        Summary: stats`double (anonymous namespace)::mean<double>(std::vector<double, std::allocator<double>> const&) at stats.cpp:9
        Summary: stats`long (anonymous namespace)::mean<long>(std::vector<long, std::allocator<long>> const&) at stats.cpp:9
        Summary: stats`int (anonymous namespace)::mean<int>(std::vector<int, std::allocator<int>> const&) at stats.cpp:9
(lldb) breakpoint set --name "mean<int>"
(lldb) run
(lldb) thread until 14
(lldb) frame variable sum
(int) sum = 134
(lldb) expression sum / 4.0
(double) $0 = 33.5
(lldb) finish
Return value: (int) $1 = 33
```

**Cause**: the function returns `T`, and divides `T` by `T`: for `int` and `long`, that is integer division, which truncates. A breakpoint on the template's source line would stop in all three instantiations; naming `mean<int>` stops only in the broken one.

**Fix**: compute and return `double` for every `T`.

## 6. Post-mortem: the core of `orders`

```
$ ulimit -c unlimited; ../starter/build/debug/orders
$ gdb -q ../starter/build/debug/orders core
Program terminated with signal SIGABRT, Aborted.
(gdb) bt
#4  0x00007102c2c288ec in __GI_abort () at ./stdlib/abort.c:77
#7  0x00007102c30abc6c in std::terminate() () from /usr/lib/x86_64-linux-gnu/libstdc++.so.6
#8  0x00007102c30c3901 in __cxa_throw () from /usr/lib/x86_64-linux-gnu/libstdc++.so.6
#9  0x00007102c30b0018 in std::__throw_invalid_argument(char const*) () from /usr/lib/x86_64-linux-gnu/libstdc++.so.6
#12 0x000055b92b4e752f in (anonymous namespace)::parse_quantity (text="x2") at src/orders.cpp:15
#13 0x000055b92b4e7587 in (anonymous namespace)::totals (in=...) at src/orders.cpp:22
#14 0x000055b92b4e775f in main (argc=1, argv=0x7ffcb9397098) at src/orders.cpp:37
```

```
(lldb) bt
* thread #1, name = 'orders', stop reason = SIGABRT: sent by tkill system call (sender pid=33142, uid=1000)
(lldb) frame select 12
(lldb) frame variable text
(const std::string &) text = 0x00007ffe681e9cd8 "x2"
```

The throw site is still on the stack in the core: when no handler matches, libstdc++ calls `std::terminate` **without unwinding** (the standard leaves this to the implementation), so `__cxa_throw` and everything below it remain. Had the exception been caught and rethrown somewhere higher up, the core would only show the rethrow.
