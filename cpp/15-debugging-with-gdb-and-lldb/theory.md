# 15 · Debugging C++ with gdb and lldb

## Goals

- Debug C++ programs with both toolchains: g++ with gdb, and clang++ with lldb.
- Inspect standard library types through pretty-printers, and objects through their dynamic type.
- Break on exceptions, overloaded and templated functions, and functions in namespaces.
- Attach to a hung process, and analyze a core dump.

[C exercise 24](../../c/24-debugging-with-gdb-and-lldb/theory.md) covers the basics: breakpoints, stepping, watchpoints, attaching, forks, core files, and optimized code. This exercise adds what is specific to C++.

## Build for debugging

```sh
make                 # the starter's default: -O0 -g3, in build/debug/
make clang           # clang++, in build/clang-debug/
```

- `-g` adds debug information (DWARF); `-O0` keeps every variable and line where the source puts them. `-Og` (GCC) is a reasonable compromise. With `-O2 -g`, expect `<optimized out>` and jumps between lines.
- **Pair each debugger with its compiler**: gdb understands GCC's DWARF best, and lldb understands Clang's. lldb 21 reading a GCC 15 binary prints errors such as `DW_TAG_member '_M_local_buf' refers to type 0x... which extends beyond the bounds of 0x...` for some `std::string` members. Mixing usually works, but when values look wrong, try the matching pair.
- Inline functions that the program never calls, and templates it never instantiates, are not in the binary, so the debugger cannot call them. `print it->user` fails with `Could not find operator*`, unless the program used that operator.
- If a debugger hangs at start-up, it is downloading symbols through debuginfod: `export DEBUGINFOD_URLS=`.

## Names in C++

C++ names are **mangled** in the binary: `(anonymous namespace)::Ledger::deposit(std::string const&, int)` becomes `_ZN12_GLOBAL__N_16Ledger7depositERKNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEEi`. Debuggers demangle them; so does `c++filt` (or `nm -C`, `objdump -C`).

| Want | gdb | lldb |
|------|-----|------|
| break on a function in a namespace | `break 'ns::Class::method'` | `breakpoint set -n method` (matches any scope) |
| break on one overload | `break 'f(int)'` | `breakpoint set -n 'f(int)'` |
| break on one template instantiation | `break '(anonymous namespace)::mean<int>'` | `breakpoint set -n 'mean<int>'` |
| break on every match of a regex | `rbreak ^shop::Ledger::` | `breakpoint set -r '^shop::Ledger::'` |
| list matching functions | `info functions mean` | `image lookup -r -n mean` |
| break on a source line | `break stats.cpp:14` | `breakpoint set -f stats.cpp -l 14` |

A breakpoint on a **source line** inside a template stops in every instantiation (gdb reports `(3 locations)`). A function name with template arguments stops in one.

Quote names that contain spaces, parentheses or `<>` in gdb. Tab completion works inside the quotes.

Regular expressions are matched against demangled names, so an unanchored `Ledger::` also matches `std::__new_allocator<(anonymous namespace)::Ledger::Entry>::allocate`. Anchor them, and replace the parentheses of `(anonymous namespace)` with `.`: `rbreak ^.anonymous namespace.::Ledger::` sets the 6 breakpoints you want in `ledger`.

## Exceptions

```
(gdb) catch throw                         (lldb) breakpoint set -E c++
(gdb) catch throw std::invalid_argument   (lldb has no type filter: stop at every throw)
(gdb) catch catch                         (lldb) breakpoint set -E c++ -h true -w false
(gdb) catch rethrow
```

Stopping at the **throw** shows the stack that led to it. By the time the program reports `terminate called after throwing an instance of ...`, a caught-and-rethrown exception has already unwound its original stack. When nothing catches the exception, libstdc++ calls `std::terminate` without unwinding, so the throw site is still in a core dump (session 6).

## Standard library types: pretty-printers

Without help, a `std::vector` is three pointers, and a `std::map` is a red-black tree. Both debuggers ship formatters for libstdc++ (and lldb for libc++):

```
(gdb) print sessions
$1 = std::vector of length 6, capacity 6 = {{user = "ana", expires_at = 50}, {user = "bo", expires_at = 90}, ...}
(gdb) print it                      # a vector iterator: the element it points to
$2 = {user = "ana", expires_at = 50}
(gdb) print/r sessions              # raw: the real members
(lldb) frame variable sessions
(std::vector<Session> &) sessions = 0x00007fffffffd430 size=6: {
  [0] = (user = "ana", expires_at = 50)
  ...
```

- gdb loads the libstdc++ printers automatically (Python scripts installed with GCC). `info pretty-printer` lists them. If they are missing, `print v` shows `_M_impl` members: install the GCC debug-support package for your distribution.
- `print v[2]` calls `operator[]`, which only works if the program used it. Without that, read the raw storage: gdb `print *v._M_impl._M_start@3`, and lldb `parray 3 v._M_impl._M_start`; or use `frame variable v[2]` in lldb, which the formatter handles.
- An iterator's raw pointer is `it._M_current` (libstdc++).
- `set print pretty on` puts one member per line in gdb.

## Polymorphism and object layout

```
(gdb) set print object on         # print objects with their dynamic (most derived) type
(gdb) print *shape_ptr
(gdb) ptype s                     # the type, its members and virtual functions
(gdb) info vtbl s                 # the virtual table entries
(gdb) print sizeof(Circle)
(lldb) frame variable --dynamic-type run-target s
(lldb) image lookup --address "*(void **)&s"    # what the vtable pointer points to
```

The first word of an object with virtual functions is a pointer into its class's vtable. Seeing `<vtable for Shape+16>` where you expected a `Circle` means the object really **is** a `Shape`, for example because it was sliced (session 3).

## Stepping through C++

`step` enters every function, including `std::string` constructors, `operator[]` and `std::move`. Skip them:

```
(gdb) skip -rfu ^std::              # never step into functions whose name starts with std::
(gdb) skip file /usr/include/c++/15/bits/basic_string.h
(lldb) settings show target.process.thread.step-avoid-regexp
target.process.thread.step-avoid-regexp (regex) = ^std::      # lldb's default
```

`finish` returns to the caller and prints the returned value (`Value returned is $5 = 33`, `Return value: (int) $1 = 33`). `advance LINE` (gdb) and `thread until LINE` (lldb) run to a line in the current frame.

## Threads and attaching

The commands are the same as in C: `info threads`, `thread apply all bt` / `thread list`, `bt all`. For a mutex, glibc's internals show who holds it: `print m` on a `std::mutex` prints `__owner = <LWP>`. Compare it with the thread IDs. If it is the waiting thread's own ID, the thread is waiting for itself (session 4).

Linux's Yama module usually sets `/proc/sys/kernel/yama/ptrace_scope` to 1: a process can only be traced by its parent. To attach to a running program, use `sudo`, set the sysctl to 0 for the session, or have the program call `prctl(PR_SET_PTRACER, PR_SET_PTRACER_ANY)`, as the exercise's `ledger` does.

## Core dumps

```sh
ulimit -c unlimited                   # in this shell
cat /proc/sys/kernel/core_pattern     # where cores go: a file name, or |systemd-coredump...
./build/debug/orders                  # Aborted (core dumped)
gdb ./build/debug/orders core         # or: coredumpctl gdb
lldb -c core ./build/clang-debug/orders
```

## gdb ↔ lldb for C++

| Task | gdb | lldb |
|------|-----|------|
| stop on throw | `catch throw` | `breakpoint set -E c++` |
| print with the dynamic type | `set print object on` | `frame variable --dynamic-type run-target` |
| show a type | `ptype x`, `whatis x` | `image lookup -t Type`, `frame variable --show-types x` |
| raw view (no pretty-printer) | `print/r x` | `frame variable --raw x` |
| call a member function | `print s.name()` | `expression s.name()` |
| demangle | `set print asm-demangle on` | (always demangled) |
| skip the standard library | `skip -rfu ^std::` | (default `step-avoid-regexp`) |
| attach | `gdb -p PID` | `lldb -p PID` |
| run a script | `gdb -batch -x file.gdb` | `lldb -b -s file.lldb` |

## Common pitfalls

- Debugging an optimized build and trusting `<optimized out>` or the line order.
- Expecting `print v[i]` or `print it->x` to work when the program never called those operators.
- A breakpoint on a template's source line when only one instantiation is wrong, or a breakpoint on a function name that matches dozens of overloads.
- Reading `terminate called after throwing...` and looking for the bug in `main`: stop at the throw instead.
- Forgetting `detach`: quitting gdb after attaching kills the process unless you detach.

## Further reading

- GDB manual: *C++ Expressions*, *Debugging C Plus Plus*, *Skipping Over Functions and Files*
- LLDB documentation: *GDB to LLDB command map*, *Variable Formatting*
- The libstdc++ pretty-printers: `/usr/share/gcc/python/libstdcxx/` (the path varies by distribution)
