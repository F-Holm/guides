# 10 · Smart pointers

## Goals

- Use `Box<T>` for heap allocation, recursive types and trait objects.
- Share ownership with `Rc<T>`, and across threads with `Arc<T>`.
- Mutate through shared pointers with `Cell` and `RefCell` (interior mutability).
- Break reference cycles with `Weak<T>`.
- Know what each pointer costs, and which errors move from compile time to run time.

## Which pointer?

| Need | Use | Checked |
|------|-----|---------|
| One owner, value on the heap | `Box<T>` | compile time |
| Several owners, one thread | `Rc<T>` | reference count |
| Several owners, several threads | `Arc<T>` | atomic reference count |
| Change a `Copy` value through `&` | `Cell<T>` | nothing to check: no references to the inside |
| Change anything through `&`, one thread | `RefCell<T>` | **run time**: panics on a conflict |
| Change anything through `&`, several threads | `Mutex<T>`, `RwLock<T>` | run time: blocks (exercise 11) |
| Point without owning | `Weak<T>` (from `Rc` or `Arc`) | `upgrade()` returns `Option` |

The common combinations are `Rc<RefCell<T>>` (shared and mutable, one thread) and `Arc<Mutex<T>>` (the same, across threads).

## `Box<T>`

A `Box` owns a value on the heap. It is one pointer wide, and freeing it frees the value. Use it for three things:

```rust
// 1. Recursive types: an Expr cannot contain an Expr directly (infinite
//    size), but it can contain a pointer to one. Exercise 03 did this.
enum Expr { Num(f64), Neg(Box<Expr>), Add(Box<Expr>, Box<Expr>) }

// 2. Trait objects: values of different types behind one type.
type Command = Box<dyn Fn(&mut Fs, &[&str]) -> Result<String, String>>;
let mut commands: HashMap<&str, Command> = HashMap::new();
commands.insert("pwd", Box::new(|fs, _| Ok(fs.pwd())));      // each closure has its own type

// 3. Large values you want to move cheaply (moving a Box copies 8 bytes).
let big = Box::new([0u8; 1 << 20]);
```

`Box<dyn Trait>` is a **fat pointer**: a data pointer plus a vtable pointer (exercise 05).

## `Rc<T>`: shared ownership

`Rc::clone(&rc)` does not copy the value. It increments a counter and returns one more pointer to the **same** value. The value is freed when the last `Rc` is dropped:

```rust
let file = Rc::new(File::new("hello"));
let link = Rc::clone(&file);                  // a hard link: a second name, the same file
assert_eq!(Rc::strong_count(&file), 2);
assert!(Rc::ptr_eq(&file, &link));            // the same allocation
drop(file);                                   // the file still exists: `link` owns it
```

Write `Rc::clone(&x)` rather than `x.clone()`: it shows the reader that this is a cheap pointer copy, not a deep copy.

`Rc` gives only **shared** access (`&T`). With several owners, none of them may have `&mut T`. To change the value, you need interior mutability.

`Rc` is not thread-safe: its counter is a plain integer. The compiler refuses to send one to another thread:

```
error[E0277]: `Rc<i32>` cannot be sent between threads safely
4 |     let handle = std::thread::spawn(move || println!("{shared}"));
  |                  ------------------ -------^^^^^^^^^^^^^^^^^^^^^
  = help: within `{closure@rc2.rs:4:37: 4:44}`, the trait `Send` is not implemented for `Rc<i32>`
```

`Arc<T>` is the same API with an atomic counter. It is slightly slower, and it is `Send` and `Sync` when `T` is.

## Interior mutability: `Cell` and `RefCell`

Rust's rule is "many readers or one writer". `RefCell` checks that rule **at run time** instead of compile time:

```rust
pub struct File {
    content: RefCell<String>,     // can be changed through &File
    reads: Cell<u64>,             // a counter: get() and set(), no references
}

fn cat(f: &File) -> String {
    f.reads.set(f.reads.get() + 1);
    f.content.borrow().clone()     // borrow(): a Ref<String>, like &String
}
fn write(f: &File, text: &str) {
    *f.content.borrow_mut() = text.to_string();   // borrow_mut(): a RefMut, like &mut String
}
```

- `Cell<T>` never hands out references to its contents. It copies values in and out with `get`/`set`, or moves them with `replace`/`take`, so it needs no checks.
- `RefCell<T>` keeps a count of active borrows. Breaking the rule is a **panic**, not a compile error:

  ```rust
  let v = RefCell::new(vec![1, 2, 3]);
  let first = v.borrow();
  v.borrow_mut().push(4);       // a reader is still alive
  ```

  ```
  thread 'main' panicked at rc1.rs:5:7:
  RefCell already borrowed
  ```

  `try_borrow()` and `try_borrow_mut()` return a `Result` instead of panicking.
- Keep borrows **short**. Copy out what you need and let the `Ref` drop, especially before calling code that might borrow the same cell:

  ```rust
  // Not: match dir.borrow().entries.get(name) { ... dir.borrow_mut() ... }  -> panic
  let next = dir.borrow().entries.get(name).cloned();    // the Ref is dropped at the `;`
  match next { ... }
  ```

## `Rc<RefCell<T>>`: a shared, mutable tree

In the exercise, a directory is shared by its parent's entry table and, sometimes, by the shell's current directory:

```rust
pub type DirRef = Rc<RefCell<Dir>>;

pub struct Dir {
    name: String,
    parent: Weak<RefCell<Dir>>,          // NOT an Rc: see below
    entries: BTreeMap<String, Node>,
}

pub struct Fs { root: DirRef, cwd: DirRef }   // cwd is a second Rc to some directory
```

## Cycles leak; `Weak` breaks them

A reference count never reaches zero if the values point to each other:

```rust
let a = Rc::new(Node { name: "a", next: RefCell::new(None) });
let b = Rc::new(Node { name: "b", next: RefCell::new(Some(Rc::clone(&a))) });
*a.next.borrow_mut() = Some(Rc::clone(&b));      // a -> b -> a
```

```
a: strong 2, b: strong 2
drop c
end of main                         <- no "drop a", no "drop b"
==162028==    definitely lost: 48 bytes in 1 blocks
==162028==    indirectly lost: 48 bytes in 1 blocks
```

Leaks are **safe** in Rust (`std::mem::forget` is not `unsafe`), so the compiler does not prevent them. The fix is to make one direction of the cycle a `Weak`:

- `Rc::downgrade(&rc)` gives a `Weak`, which does not keep the value alive;
- `weak.upgrade()` returns `Some(Rc)` if the value still exists, or `None`.

A tree owns its children with `Rc`, and each child points to its parent with `Weak`:

```rust
child.borrow_mut().parent = Rc::downgrade(&parent);
...
let parent = dir.borrow().parent.upgrade();      // Option<DirRef>
```

The exercise's test counts live directories, and proves that dropping the file system frees all of them.

A cycle can also be created by the data itself: moving a directory into its own subdirectory would detach it from the tree, in a loop that owns itself. `mv` checks for this with `Rc::ptr_eq` while walking up the parents.

## Costs

- `Box<T>`: one allocation, one pointer.
- `Rc<T>`: one allocation holding the value and two counters (strong and weak), and one pointer. Cloning or dropping one changes a counter.
- `Arc<T>`: the same, with atomic counter operations.
- `RefCell<T>`: one extra word (the borrow flag), and a check on every `borrow()`.
- `Cell<T>`: no extra cost.

## Debugging tips

- **rust-gdb shows the counts.** Its pretty-printers show `Rc` and `RefCell` with their state:

  ```
  (gdb) break lib.rs:221
  (gdb) print f
  $1 = Rc(strong=3, weak=0) = {value = vfs::File {content: RefCell(borrow=0) = {value = "hello", borrow = 0}, reads: Cell = {value = 1}}, strong = 3, weak = 0}
  (gdb) print *f.ptr.pointer
  $2 = alloc::rc::RcInner<vfs::File> {strong: Cell = {value = 3}, weak: Cell = {value = 1}, ...}
  ```

  `strong=3` counts the two hard links plus the local `f`. The raw allocation has `weak: 1`: all strong pointers together hold one implicit weak reference. The pretty-printer subtracts it.
- **"already borrowed" panics**: break on `core::panicking::panic_fmt` (exercise 05) and run `backtrace`. Look for the frame that still holds a `Ref` or a `RefMut`, which is often a `match` or `if let` on `x.borrow()`, whose temporary lives to the end of the statement.
- **Leaks**: `valgrind --leak-check=full`, or count the values in `Drop`, as the exercise does with `live_dirs()`. `Rc::strong_count` in a `dbg!` shows who is still holding on.

## Common pitfalls

- `Rc<T>` where a `&T` would do. Reach for shared ownership only when no single owner outlives the others.
- `RefCell` used to silence the borrow checker, when restructuring the code would let it prove the program correct at compile time.
- A `Ref` that lives longer than intended (`let x = cell.borrow();` at the top of a function), and a later `borrow_mut()` that panics.
- Parent pointers as `Rc`, and a tree that is never freed.
- `x.clone()` on an `Rc<Vec<T>>` that was supposed to copy the vector. Use `(*x).clone()` or `Rc::unwrap_or_clone`.

## Further reading

- *The Rust Programming Language*, chapter 15: Smart pointers
- *Rust standard library*: `std::rc`, `std::cell`, `std::sync::Arc`
- *Learning Rust With Entirely Too Many Linked Lists*, by Alexis Beingessner
