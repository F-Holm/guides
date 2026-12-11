# 05 · Traits and generics

## Goals

- Define traits, implement them, and give them default methods, associated types and associated constants.
- Write generic functions and types, with trait bounds and `where` clauses.
- Choose between static dispatch (generics, `impl Trait`) and dynamic dispatch (`dyn Trait`).
- Give your own types standard behavior: `Display`, `FromStr`, operators, `Sum`, derives.

## Traits

A trait is a set of methods that a type promises to provide, like an interface:

```rust
pub trait Render {
    fn render(&self, table: &Table) -> String;
}

pub struct Csv;

impl Render for Csv {
    fn render(&self, table: &Table) -> String { ... }
}
```

A trait can also contain:

```rust
pub trait Row {
    const HEADERS: &'static [&'static str];      // an associated constant: one value per type
    fn cells(&self) -> Vec<String>;               // required
    fn numeric(column: usize) -> bool {           // provided: a default that types may override
        let _ = column;
        false
    }
}

pub trait Iterator {
    type Item;                                    // an associated type: chosen once by each implementation
    fn next(&mut self) -> Option<Self::Item>;
}
```

Use an **associated type** when each implementing type has exactly one natural choice (an iterator yields one kind of item). Use a **generic parameter** (`trait From<T>`) when a type may implement the trait several times, once per `T`.

**The orphan rule**: you can implement a trait for a type only if the trait or the type is defined in your crate. You cannot implement `Display` for `Vec<i64>`. Wrap it in a **newtype** instead (`struct Money(i64);`), which also stops a `Money` from being mixed up with a plain count of things.

## Generics

```rust
impl Table {
    pub fn from_rows<T: Row>(items: &[T]) -> Table {
        Table {
            headers: T::HEADERS.iter().map(|h| h.to_string()).collect(),
            ...
        }
    }
}
```

`T: Row` is a **bound**: inside the function, a `T` can be used only as a `Row` allows. Unlike C++ templates, a generic function is type-checked once, against its bounds, and not against each type it is used with. Error messages point at the bound that is missing, not deep inside the template.

Longer bounds read better in a `where` clause:

```rust
pub fn total_by<T, K, V>(items: &[T], key: impl Fn(&T) -> K, value: impl Fn(&T) -> V) -> Vec<(K, V)>
where
    K: Ord,
    V: Add<Output = V> + Default + Copy,
```

Ask only for what the function needs. `total_by` works with keys of any type that can be ordered and values of any type that can be added: `Money`, `usize`, `f64`. One function serves `summarize` and the documentation example with letters and word lengths.

**Monomorphization**: the compiler generates a separate copy of a generic function for each set of types it is used with, and optimizes each one. `nm` shows the two copies of `Table::from_rows`, one for `Expense` and one for `Summary`:

```console
$ nm -C target/debug/ledger | grep 'ledger::Table::from_rows$'
... ledger::Table::from_rows
... ledger::Table::from_rows
```

Generics are as fast as hand-written code for each type, at the cost of compile time and binary size.

## `impl Trait`

```rust
fn total_by(..., key: impl Fn(&T) -> K) ...            // argument position: shorthand for a generic parameter
fn keys(&self) -> impl Iterator<Item = &str> { ... }   // return position: "some type that implements Iterator"
```

In return position, `impl Trait` hides a concrete type that the function chooses. The caller only knows the trait. It is how functions return closures and iterator chains, whose types cannot be written out. The function must return **one** type: `if x { Csv } else { Markdown }` does not compile with `-> impl Render`.

## Trait objects: `dyn Trait`

When the type is only known at run time, such as the output format chosen on the command line, use a **trait object**:

```rust
pub fn renderer(format: &str) -> Option<Box<dyn Render>> {
    match format {
        "csv" => Some(Box::new(Csv)),
        "md" | "markdown" => Some(Box::new(Markdown)),
        "text" => Some(Box::new(Text)),
        _ => None,
    }
}
```

A `&dyn Render` or `Box<dyn Render>` is a **fat pointer**: a pointer to the data, plus a pointer to a **vtable**, a table of the concrete type's methods. Calls go through the vtable (dynamic dispatch), much like C++ virtual functions. But the vtable lives in the pointer, not in the object, so any type can become a trait object without changing its layout.

```
&Csv             8
&dyn Render      16
Box<dyn Render>  16
Csv              0
```

**Dyn compatibility** (formerly "object safety"): only some traits can be used as `dyn`. A vtable needs every method to take `self` in some form, and no generic methods. `Row` has an associated constant and a function without `self`, so:

```
error[E0038]: the trait `Row` is not dyn compatible
21 |     const HEADERS: &'static [&'static str];
   |           ^^^^^^^ the trait is not dyn compatible because it contains associated const `HEADERS`
28 |     fn numeric(column: usize) -> bool {
   |        ^^^^^^^ the trait is not dyn compatible because associated function `numeric` has no `self` parameter
   = help: the following types implement `Row`:
             ledger::Expense
             ledger::Summary
           consider defining an enum where each variant holds one of these types,
```

### Which one?

| | Generics / `impl Trait` | `dyn Trait` | An enum |
|---|---|---|---|
| Types known | at compile time | at run time | a closed set, at compile time |
| Calls | direct, can be inlined | through the vtable | a `match` |
| Mixed types in one `Vec` | no | yes (`Vec<Box<dyn T>>`) | yes |
| New types added by | anyone | anyone | only the enum's crate |

## Standard traits worth implementing

| Trait | Gives | In `Money` |
|-------|-------|-----------|
| `Display` | `{}`, `.to_string()` | `12.50`, honoring `{:>8}` with `f.pad` |
| `FromStr` | `"12.50".parse::<Money>()` | with its own error type |
| `Add`, `Sub`, `Neg`, `AddAssign` | `+`, `-`, unary `-`, `+=` | operator overloading |
| `Sum` | `iter.sum::<Money>()` | |
| `From<T>` | `Money::from(x)`, and `x.into()` for free | |
| derives | `Debug`, `Clone`, `Copy`, `PartialEq`, `Eq`, `PartialOrd`, `Ord`, `Hash`, `Default` | compares, sorts and hashes by cents |

**Blanket implementations** implement a trait for every type that meets a bound. The standard library has `impl<T: Display> ToString for T`, which is why `Money` has `.to_string()` without writing it.

## Debugging tips

- **Which implementation runs?** In a debugger, a trait object shows its two pointers. The vtable starts with the drop function, the size and the alignment, then the methods. `info symbol` names the method:

  ```console
  (gdb) print options.render
  $1 = alloc::boxed::Box<dyn ledger::Render, alloc::alloc::Global> {pointer: 0x1, vtable: 0x5555555e73f8}
  (gdb) x/4gx options.render.vtable
  0x5555555e73f8:	0x0000000000000000	0x0000000000000000
  0x5555555e7408:	0x0000000000000001	0x000055555558f5b0
  (gdb) info symbol 0x000055555558f5b0
  <ledger::Markdown as ledger::Render>::render in section .text of .../target/debug/ledger
  ```

  `Markdown` has no fields: its size is 0, so the data pointer is a dummy (`0x1`), and it needs no drop function (the null first entry).
- **Breakpoints on generic code**: `rbreak` takes a regular expression and sets one breakpoint per monomorphized copy. The stop shows which types this copy was made for:

  ```console
  (gdb) rbreak ^ledger::total_by<
  Breakpoint 1 at 0x4252b: file src/lib.rs, line 170.
  Breakpoint 2 at 0x422cb: file src/lib.rs, line 170.
  (gdb) run --summary expenses.csv
  Breakpoint 1, ledger::total_by<ledger::Expense, alloc::string::String, ledger::money::Money, ledger::summarize::{closure_env#0}, ...>
  ```
- **"the trait bound `X: Y` is not satisfied"**: read the `required by a bound in ...` note. It names the generic function and the bound that `X` does not meet.
- `cargo doc --open` lists, for each type, every trait it implements, including blanket and auto-trait implementations.

## Common pitfalls

- `Box<dyn Trait>` by default, where a generic would do. Or generics everywhere, where one `dyn` would avoid a dozen copies of large code.
- Bounds on the struct definition (`struct Table<T: Row>`), when only some methods need them: put them on the `impl` blocks.
- `f64` for money: `0.1 + 0.2 != 0.3`. Use integer cents, or a decimal type.
- A `Display` that ignores width and alignment: use `f.pad(...)` for text, or forward to the inner value's `Display`.
- Implementing `PartialOrd` by hand inconsistently with `PartialEq`: derive both, or neither.

## Further reading

- *The Rust Programming Language*, chapters 10 (generics and traits), 18 (trait objects) and 20 (advanced traits)
- *The Rust Reference*: Traits, Dyn compatibility
- `std::ops`, `std::fmt`, `std::str::FromStr`, `std::iter::Sum`
- *Rust API Guidelines*: Interoperability (which traits your types should implement)
