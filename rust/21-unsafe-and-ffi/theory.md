# 21 · Unsafe Rust and FFI

## Goals

- Know what `unsafe` allows, and what it does not change.
- Write a data structure on raw memory, with a safe interface and documented invariants.
- Call a C library: build it, generate bindings with `bindgen`, and wrap them.
- Export a Rust library to C, with a header from `cbindgen`.
- Find mistakes with Miri, AddressSanitizer, valgrind and gdb.

## What `unsafe` means

The compiler proves that safe code has no undefined behavior (UB). Some correct programs are beyond its reach, such as `Vec` itself, or a call to C. `unsafe { ... }` says: "I have checked this part". It permits five more operations:

1. dereferencing a raw pointer;
2. calling an `unsafe` function, which includes most foreign ones;
3. reading or writing a `static mut`, or an extern static;
4. reading a field of a union;
5. implementing an `unsafe` trait, such as `Send`.

It turns nothing off: types, borrows and lifetimes are checked as always. And UB stays forbidden. Some of what you must guarantee:

- pointers are aligned and valid when they are used;
- `&mut T` is the only way to reach its value while it exists, and what `&T` points to does not change;
- values are initialized and valid: a `bool` is 0 or 1, a `String` is UTF-8, an enum is one of its variants;
- no data races.

UB does not mean "crashes". The optimizer assumes that it cannot happen, so anything may follow, including a program that works until the next compiler release.

## Safe interfaces over unsafe code

The goal is that **no safe caller can cause UB**, whatever they do. Each unsafe block depends on invariants, which private fields protect:

```rust
/// 1. `ptr` points to an allocation for `cap` values of `T`.
/// 2. `head < cap` and `len <= cap`.
/// 3. The `len` slots starting at `head`, wrapping around, are initialized.
pub struct RingBuf<T> { ptr: NonNull<T>, cap: usize, head: usize, len: usize, _owns: PhantomData<T> }

pub fn push(&mut self, value: T) -> Result<(), T> {
    if self.len == self.cap { return Err(value); }
    let slot = self.slot(self.len);
    // SAFETY: the slot after the last one is inside the allocation and
    // uninitialized, so there is no old value to drop.
    unsafe { slot.write(value) };
    self.len += 1;
    Ok(())
}
```

Two conventions, which clippy checks with `undocumented_unsafe_blocks` and `missing_safety_doc`:

- `// SAFETY:` above each block says why the requirements hold **here**;
- `# Safety` in the documentation of an `unsafe fn` says what the **caller** must guarantee.

The whole module is the unit of trust, not only its unsafe blocks. A safe line such as `self.len += 2` would break the invariants just as well. Keep such modules small.

### Raw pointers

| | |
|---|---|
| `*const T`, `*mut T` | no lifetime, may be null or dangling |
| `NonNull<T>` | never null, so `Option<NonNull<T>>` is the size of a pointer |
| `p.add(n)` | moves `n` elements, inside the same allocation |
| `p.read()` | copies the value out; the memory must then count as uninitialized |
| `p.write(v)` | stores without dropping the old value |
| `*p = v` | stores, and **drops the old value**: UB if there was none |
| `&raw const x`, `&raw mut x` | a pointer, without creating a reference |

`Box::into_raw` and `Box::from_raw` turn ownership into a pointer and back. After `into_raw`, nobody frees the memory unless you call `from_raw`, once.

Types with raw pointers are not `Send` or `Sync`. If your type is safe to share, say it: `unsafe impl<T: Send> Send for RingBuf<T> {}`.

Zero-sized types need care: allocating zero bytes is UB, so use `NonNull::dangling()`.

## Calling C

### Building it

`build.rs` runs before the crate is compiled. The `cc` crate finds the compiler and links the result:

```rust
fn main() {
    cc::Build::new().file("csrc/csv.c").std("c17").compile("csv_demo");
    println!("cargo::rerun-if-changed=csrc");
}
```

For a library that is already installed, the `pkg-config` crate finds it, or print `cargo::rustc-link-lib=z`.

### Declaring it

```rust
unsafe extern "C" {
    pub fn csv_feed(p: *mut csv_parser, data: *const c_char, len: usize) -> csv_status;
}
```

**Nothing checks this against the C header.** A wrong type is UB at the call. So generate the declarations instead of writing them:

```sh
bindgen csrc/csv.h --rust-target 1.88 --rust-edition 2024 --default-enum-style newtype \
    --allowlist-item 'csv_.*' --output src/bindings.rs
```

Commit the result, so that your users need neither bindgen nor libclang. With the `newtype` style, a C enum becomes a struct with constants. The `rustified` style gives a real `enum`, and then a value that C added later is UB in Rust.

By convention, raw bindings go in a crate named `x-sys`, and the safe interface in another named `x`.

### Types across the border

| C | Rust |
|---|------|
| `int`, `char`, `size_t` | `c_int`, `c_char` (signed or not, by platform), `usize` |
| `const char *` (a string) | `CStr::from_ptr(p)` to read; `CString::new(s)?.as_ptr()` to pass |
| `const char *` + length | `slice::from_raw_parts(p, n)`; `s.as_ptr()`, `s.len()` |
| `struct` | `#[repr(C)] struct`: without it, Rust may reorder the fields |
| an opaque struct | `#[repr(C)] struct X { _unused: [u8; 0] }`, only behind pointers |
| a function pointer that may be NULL | `Option<unsafe extern "C" fn(...)>` |

`CString::new("x").unwrap().as_ptr()` in one expression is a classic mistake: the `CString` is dropped at the end of the statement, and the pointer dangles. Keep it in a variable.

### Wrapping it

The wrapper turns C's rules into Rust's:

- `csv_new` and `csv_free` become a constructor and `Drop`;
- status codes become `Result`;
- "only valid during the call" becomes a lifetime: the callback receives a `Row<'_>`, which cannot be kept.

### Callbacks

C takes a function and a `void *user`. For a Rust closure, pass a generic `extern "C" fn` that knows the closure's type, and a pointer to it:

```rust
unsafe extern "C" fn row<F: FnMut(Row<'_>) -> ControlFlow<()>>(user: *mut c_void, _row: usize) -> c_int {
    // SAFETY: `user` is the State<F> that we gave to csv_new.
    let state = unsafe { &mut *user.cast::<State<F>>() };
    ...
}
csv_new(b',' as c_char, Some(field::<F>), Some(row::<F>), state.cast())
```

**Panics must not unwind through C.** Out of an `extern "C"` function, a panic aborts the process. So catch it in the callback, return the code that makes C stop, and continue once C has returned:

```rust
match catch_unwind(AssertUnwindSafe(|| f(state))) {
    Ok(code) => code,
    Err(payload) => { state.panic = Some(payload); STOP }
}
// later, in the method that called C:
if let Some(payload) = state.panic.take() { resume_unwind(payload); }
```

## Exporting Rust to C

```rust
#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_push(stats: *mut Stats, values: *const f64, len: usize) -> RsStatus {
    let Some(stats) = (unsafe { stats.as_mut() }) else { return fail(RsStatus::Null, "stats is NULL") };
    ...
}
```

```toml
[lib]
crate-type = ["lib", "cdylib", "staticlib"]     # for Rust, .so, .a
```

`cbindgen` writes the header from the source, doc comments included. Conventions that make the interface pleasant and safe:

- **Opaque types**, with `new` and `free` functions. Whoever allocates, frees: C must not call `free` on memory from Rust.
- **Check every pointer for NULL.** Note that `slice::from_raw_parts(NULL, 0)` is UB, though in C it is a normal empty array.
- **Errors as return values**, with the message in a thread-local that `rs_last_error()` returns.
- **`catch_unwind`** around anything that can panic. The panic message still goes to standard error, through the panic hook.
- **A prefix** in every name, since C has no namespaces.

To link the static library, C also needs the system libraries that Rust uses. This command lists them: `cargo rustc -- --print native-static-libs`.

## Finding mistakes

Tests that pass prove little here. This program writes one byte past a C buffer, and its test passes:

```
test result: ok. 1 passed; 0 failed
```

### Miri

Miri interprets the program, and checks each operation against Rust's rules. It finds invalid pointers, uninitialized memory, leaks, data races, and violations of the aliasing rules, which no other tool sees.

```sh
rustup toolchain install nightly -c miri -c rust-src
cargo +nightly miri test -p ringbuf
```

With `*slot = value` in place of `slot.write(value)`:

```
test wraps_around ... error: Undefined Behavior: reading memory at alloc41585[0x8..0x10], but memory is uninitialized at [0x8..0x10], and this operation requires initialized memory
   = note: stack backtrace:
           ...
           <std::vec::Vec<u8> as std::ops::Drop>::drop
```

It dropped a `String` that never existed. Miri is slow (11 seconds for tests that take milliseconds) and it cannot run C code. Mark the tests that need C with `#[cfg_attr(miri, ignore)]`.

### AddressSanitizer

It covers Rust and C at once, if both are compiled with it:

```sh
CFLAGS="-fsanitize=address -g" RUSTFLAGS=-Zsanitizer=address \
    cargo +nightly test -p csv --target x86_64-unknown-linux-gnu
```

The overflow above, with a stack that crosses the languages:

```
==47368==ERROR: AddressSanitizer: heap-buffer-overflow on address 0x793b418e3060
WRITE of size 1 at 0x793b418e3060 thread T1
    #0 in push csv-sys/csrc/csv.c:50:22
    #1 in step csv-sys/csrc/csv.c:103:12
    #2 in csv_feed csv-sys/csrc/csv.c:109:21
    #3 in <csv::Reader<csv::parse::{closure#0}>>::feed csv/src/lib.rs:182:31
```

`valgrind target/debug/deps/csv-HASH` needs neither nightly nor recompiling. It is slower, and it misses errors on the stack. The test harness itself shows 48 bytes as "possibly lost": ignore them.

## Debugging tips

gdb and lldb step from Rust into C and back. Set the breakpoint on the C function:

```console
$ rust-gdb target/debug/deps/csv-HASH
(gdb) break end_row
(gdb) run --test-threads=1 quotes
Thread 2 "quotes_separato" hit Breakpoint 1, end_row (p=0x7ffff0000cf0) at csrc/csv.c:65
(gdb) backtrace 5
#0  end_row (p=0x7ffff0000cf0) at csrc/csv.c:65
#1  step (p=0x7ffff0000cf0, c=10 '\n') at csrc/csv.c:96
#2  csv_feed (p=0x7ffff0000cf0, ...) at csrc/csv.c:109
#3  csv::Reader<csv::parse::{closure_env#0}>::feed<...> (...) at csv/src/lib.rs:182
#4  csv::parse (text="a;\"x;...", separator=59) at csv/src/lib.rs:224
(gdb) print *p
$1 = {separator = 59 ';', on_field = 0x5555555dbed0 <csv::field<csv::parse::{closure_env#0}>>, ...
(gdb) print p->buf
$2 = 0x7ffff0000d50 "x;\"y\""
```

`cc` adds `-g` in debug builds, because Cargo asks for it. For the symbols of a library: `nm -D --defined-only librunning_stats.so | grep rs_`.

- **"undefined reference"** when linking: a missing `no_mangle`, a library that is not linked, or the wrong order. With `-l`, libraries go **after** the objects that use them.
- **Garbage in a struct**: a missing `repr(C)`, or an old header. Generate both sides again.

## Common pitfalls

- `unsafe` to silence the borrow checker. If safe code cannot express it, the design usually needs to change.
- `&mut` to memory that C also uses. Keep a raw pointer, and create the reference only while C is not running.
- `mem::transmute` between types that are not `repr(C)` or `repr(transparent)`.
- `static mut`: use an atomic, a `Mutex` or a `OnceLock`.
- Mixing allocators: `free` on memory from Rust, or `Box::from_raw` on memory from `malloc`.
- Assuming that a C library is thread-safe. Implement `Send` and `Sync` for its wrapper only if its documentation says so.

## Further reading

- *The Rustonomicon*, doc.rust-lang.org/nomicon
- *The Rust Reference*: "Behavior considered undefined"
- *The bindgen User Guide*; cbindgen's `docs.md`
- *Learning Rust With Entirely Too Many Linked Lists*, rust-unofficial.github.io/too-many-lists
- github.com/rust-lang/miri
