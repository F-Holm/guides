# 02 · Ownership and borrowing

## Goals

- Know who owns each value, and when it is dropped.
- Move, copy and clone values, and know which one happens.
- Borrow with `&` and `&mut`, and follow the borrowing rules the compiler enforces.
- Use slices (`&str`, `&[T]`) to work on parts of data without copying.
- Read the borrow checker's errors, and fix them.

## Ownership

Every value has exactly one **owner**: a variable, a field, an element of a collection. When the owner goes out of scope, the value is **dropped**: its destructor runs, and its memory is freed. It is the same idea as C++'s RAII, but the compiler enforces it, so there is no double free, no use after free and no leak by mistake.

```rust
{
    let s = String::from("hello");   // s owns a heap buffer
    // ... use s ...
}                                    // s goes out of scope: the buffer is freed
```

## Moves

Assigning a `String`, passing it to a function or returning it **moves** it. The bytes of the `String` (pointer, capacity, length) are copied, but the heap buffer is not, and the old name can no longer be used:

```rust
let a = String::from("hi");
let b = a;              // move: b owns the buffer now
println!("{a}");        // error[E0382]: borrow of moved value: `a`
```

The compiler explains:

```
error[E0382]: borrow of moved value: `a`
2 |     let a = String::from("hi");
  |         - move occurs because `a` has type `String`, which does not implement the `Copy` trait
3 |     let b = a;
  |             - value moved here
4 |     println!("{a} {b}");
  |                ^ value borrowed here after move
help: consider cloning the value if the performance cost is acceptable
```

Unlike C++'s `std::move`, a moved-from variable is not left in a "valid but unspecified" state. It is gone, and the compiler rejects any later use. Only one destructor runs, for the new owner.

- **`Copy` types** are copied instead of moved: integers, floats, `bool`, `char`, shared references, and tuples and arrays of them. Copying them is cheap and safe, because they own no resources.
- **`clone()`** makes an explicit deep copy: `let b = a.clone();`. It is visible in the code, so expensive copies never happen by accident.

Functions show ownership in their signatures:

```rust
fn consume(s: String)        // takes ownership: the caller's String is moved, and dropped at the end of consume
fn inspect(s: &str)          // borrows: the caller keeps it
fn edit(s: &mut String)      // borrows mutably: may change it, the caller keeps it
fn make() -> String          // gives ownership to the caller
```

The example `examples/drops.rs` prints each drop:

```
2. moving into a function transfers ownership
  consume(c) runs
  drop c
   (back in main)
4. assigning over a value drops the old one
  drop e1
   (e is now e2)
6. end of main: d and e drop, in reverse order
  drop e2
  drop d
```

## Borrowing

A **reference** borrows a value without taking ownership. There are two kinds, and one rule:

| | Shared `&T` | Mutable `&mut T` |
|---|---|---|
| How many at a time | any number | exactly one |
| Can change the value | no (with exceptions, exercise 10) | yes |
| Together with the other kind | no | no |

**At any time, a value has either any number of `&` references or one `&mut`.** This rule rules out data races, and also iterator invalidation:

```rust
let mut v = vec![1, 2, 3];
let first = &v[0];
v.push(4);              // may reallocate: first would dangle
println!("{first}");
```
```
error[E0502]: cannot borrow `v` as mutable because it is also borrowed as immutable
3 |     let first = &v[0];
  |                  - immutable borrow occurs here
4 |     v.push(4);
  |     ^^^^^^^^^ mutable borrow occurs here
5 |     println!("{first}");
  |                ----- immutable borrow later used here
```

The same code compiles in C++ and has undefined behavior.

A borrow lasts until its **last use**, not until the end of the scope ("non-lexical lifetimes"). Moving the `println!` above the `push` fixes the error.

The second rule: **a reference never outlives the value it points to.** A function cannot return a reference to its own local variable (E0515), and you cannot drop or move a value while something borrows it (E0505).

## Slices

A **slice** is a borrowed view of a contiguous part of something else: a pointer and a length.

```rust
let s = String::from("hello world");
let hello: &str = &s[0..5];      // a view into s's buffer: no copy
let v = vec![10, 20, 30, 40];
let middle: &[i32] = &v[1..3];   // [20, 30]
```

- `&str` is a string slice. String literals are `&'static str`: slices of text stored in the binary. Prefer `&str` parameters to `&String`: they accept both, because `&String` converts to `&str` automatically.
- `str` indices are **byte** offsets, and must fall on UTF-8 character boundaries. `&"héllo"[0..2]` panics, because `é` takes two bytes. Use `char_indices()` to find character boundaries.
- Returning slices of the input is how Rust avoids copies: `words(&text)` returns a `Vec<&str>` pointing into `text`. The borrow checker then guarantees that `text` lives at least as long as the words:

  ```rust
  let text = String::from("a b c");
  let ws = textstat::words(&text);
  drop(text);              // error[E0505]: cannot move out of `text` because it is borrowed
  println!("{ws:?}");
  ```

`String` versus `&str`, and `Vec<T>` versus `&[T]`: own the data when you need to keep it or change its size, and borrow it when you only need to look at it.

## Patterns that come up

- **Two `&mut` into the same collection**: `v.split_at_mut(i)` gives two non-overlapping mutable slices. `v.swap(i, j)` swaps elements.
- **Moving out of a borrowed collection** (`let s = v[0];` with `v: &Vec<String>`, E0507): clone it (`v[0].clone()`), borrow it (`&v[0]`), or take it with `std::mem::take(&mut v[0])`, which leaves an empty `String` behind.
- **Replacing a value you hold by `&mut`**: `*s = new_value;` drops the old one. `std::mem::replace(s, new)` gives the old one back to you.
- **Clone to get past the borrow checker?** Sometimes it is the right answer. If a clone is in a loop over large data, look first for a borrow that works.

## Testing what must not compile

A `compile_fail` documentation test passes when the code **fails** to compile. This is how `src/borrow_errors.rs` documents each error:

````rust
//! ```compile_fail,E0499
//! let mut v = vec![1, 2, 3];
//! let first = &mut v[0];
//! let second = &mut v[1];
//! *first += *second;
//! ```
````

Stable rustdoc **does not check** the error code after `compile_fail`: a typo in the snippet, or any other error, also makes the test pass. Keep each snippet minimal, and check it once by compiling it with `rustc`.

## Debugging tips

- **Read the whole error.** The borrow checker labels each borrow, where it starts, and its later use. The `help:` lines often contain the fix. `rustc --explain E0502` prints a longer explanation with examples.
- **In the debugger**, `rust-gdb` and `rust-lldb` print `String`, `&str`, `Vec`, `Option` and structs readably:

  ```console
  $ rust-gdb target/debug/textstat
  (gdb) break main.rs:30
  (gdb) run input.txt
  (gdb) info locals
  stats = textstat::Stats {lines: 2, words: 7, longest: core::option::Option<&str>::Some("the cat and the dog"), top: Vec(size=4) = {("the", 3), ("cat", 2), ("and", 1), ("dog", 1)}}
  lower = "the cat.\nthe cat and the dog\n"
  text = "The cat.\nthe CAT and the dog\n"
  ```

  `print/r lower` bypasses the pretty-printer, and shows what a `String` really is: a pointer, a capacity and a length (`{pointer: 0x5555555d0220}, cap: ... (29), ..., len: 29`).
- **Watch drops** with a type that prints in its `Drop` implementation, like `Noisy` in `examples/drops.rs`, or with a breakpoint on its `drop` function.

## Common pitfalls

- `&String` or `&Vec<T>` parameters, where `&str` or `&[T]` would accept more callers.
- `.clone()` everywhere to silence the borrow checker, without asking which value should own what.
- Slicing a `&str` at a byte offset that is not a character boundary.
- Keeping a reference across a call that changes the collection (`push`, `insert`, `clear`).
- Assuming that a moved-from variable can be reused, as in C++. In Rust it is gone, unless you assign a new value to it.

## Further reading

- *The Rust Programming Language*, chapter 4: Understanding Ownership
- *The Rustonomicon*: Ownership and lifetimes (once you are curious how it works underneath)
- `rustc --explain E0382` (also E0499, E0502, E0505, E0507, E0515)
- *Rust By Example*: Scoping rules
