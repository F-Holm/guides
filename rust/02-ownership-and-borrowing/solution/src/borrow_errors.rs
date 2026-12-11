//! The borrow checker's most common errors, as tests: each block below must
//! **fail** to compile (`compile_fail`), and `cargo test` checks that it does.
//!
//! Stable rustdoc does not check the error code after `compile_fail`: any
//! error passes. So each example is kept minimal, with exactly one error.
//! (The codes were checked with `rustc`.)
//!
//! # E0382: use after move
//!
//! A `String` has one owner. Assigning it moves it, and the old name is dead.
//!
//! ```compile_fail,E0382
//! let a = String::from("hi");
//! let b = a;
//! println!("{a} {b}");
//! ```
//!
//! Fix: borrow (`let b = &a;`), or copy explicitly (`let b = a.clone();`).
//!
//! # E0499: two mutable borrows
//!
//! ```compile_fail,E0499
//! let mut v = vec![1, 2, 3];
//! let first = &mut v[0];
//! let second = &mut v[1];
//! *first += *second;
//! ```
//!
//! Fix: `v.split_at_mut(1)` gives two non-overlapping `&mut` slices.
//!
//! # E0502: a shared borrow while a mutable one is alive
//!
//! `push` may reallocate the vector, which would leave `first` dangling.
//!
//! ```compile_fail,E0502
//! let mut v = vec![1, 2, 3];
//! let first = &v[0];
//! v.push(4);
//! println!("{first}");
//! ```
//!
//! Fix: finish using `first` before the `push`, or copy the value (`let first = v[0];`).
//!
//! # E0505: moving out while borrowed
//!
//! ```compile_fail,E0505
//! let text = String::from("a b c");
//! let ws = textstat::words(&text);
//! drop(text);
//! println!("{ws:?}");
//! ```
//!
//! # E0515: returning a reference to a local
//!
//! The local `String` dies at the end of the function; a reference to it
//! would dangle.
//!
//! ```compile_fail,E0515
//! fn greeting(name: &str) -> &str {
//!     let s = format!("hello, {name}");
//!     &s
//! }
//! ```
//!
//! Fix: return the owned `String`.
//!
//! # E0507: moving out of a borrow
//!
//! ```compile_fail,E0507
//! fn first(v: &Vec<String>) -> String {
//!     v[0]
//! }
//! ```
//!
//! Fix: `v[0].clone()`, or return `&str` (`&v[0]`).
