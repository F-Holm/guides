# 03 · Structs, enums and pattern matching

## Goals

- Model data with structs (fields that all exist together) and enums (one of several variants, each with its own data).
- Add behavior with `impl` blocks: methods (`&self`, `&mut self`, `self`) and associated functions.
- Take values apart with `match`, `if let`, `let ... else` and `while let`, and let the compiler check that every case is handled.
- Use `Option` instead of null, and derive common traits.

## Structs

```rust
#[derive(Debug, Clone, PartialEq)]
pub struct Spanned {
    pub token: Token,
    pub pos: usize,
}

let s = Spanned { token: Token::LParen, pos: 4 };
let Spanned { token, pos } = s;           // destructuring
```

Three kinds of structs: with named fields (above), tuple structs (`struct Meters(f64);`, useful to give a plain value a type of its own), and unit structs (`struct Marker;`). Fields are private to the module unless marked `pub`.

## Enums: one of several things

A Rust enum is a **tagged union**: a value is exactly one of the variants, and each variant can carry different data:

```rust
pub enum Token {
    Num(f64),                // a tuple variant
    Ident(String),
    Op(BinOp),
    LParen,                  // no data
    RParen,
    Equals,
}

pub enum Expr {
    Num(f64),
    Var(String),
    Neg(Box<Expr>),
    Binary { op: BinOp, lhs: Box<Expr>, rhs: Box<Expr> },   // a struct variant
    Call { func: Func, arg: Box<Expr> },
}
```

In C, this would be a `struct` with a tag and a `union`, and nothing would stop you from reading the wrong member. In C++, it would be a `std::variant`, or a class hierarchy. In Rust, the only way to get at a variant's data is to match on it, so you cannot read the wrong one.

A recursive enum needs **indirection**. An `Expr` cannot contain an `Expr` directly, because its size would be infinite. A `Box<Expr>` is a pointer to one on the heap, 8 bytes (exercise 10 covers `Box`).

## `Option` instead of null

Rust has no null. A value that may be missing is an `Option<T>`:

```rust
enum Option<T> { None, Some(T) }

fn from_name(name: &str) -> Option<Func> { ... }
```

The compiler will not let you use an `Option<Func>` as a `Func`: you have to handle `None` first. **Niche optimization** makes this free in the common cases: `Option<Box<T>>` and `Option<&T>` are the same size as the pointer, because `None` is stored as the null pointer, which a `Box` can never be:

```
Box<Expr>         8
Option<Box<Expr>> 8
Expr              32
Option<Expr>      32
u32               4
Option<u32>       8
```

## Methods and associated functions

```rust
impl Calculator {
    pub fn new() -> Self { ... }                                 // associated function: Calculator::new()
    pub fn eval(&self, expr: &Expr) -> Result<f64, Error> { ... }  // reads:   calc.eval(&e)
    pub fn run(&mut self, line: &str) -> Result<Outcome, Error> { ... }   // changes: calc.run("...")
}
impl BinOp {
    fn symbol(self) -> char { ... }      // takes self by value: fine for a small Copy type
}
```

`Self` is the type being implemented. Rust has no constructors: `new` is a convention, an ordinary function that returns `Self`. Enums have methods too. A type can have several `impl` blocks.

## `match`

`match` compares a value against patterns, top to bottom, and runs the first arm that matches. It must be **exhaustive**: forget a variant, and the program does not compile:

```
error[E0004]: non-exhaustive patterns: `&Shape::Triangle(_, _)` not covered
3 |     match s {
  |           ^ pattern `&Shape::Triangle(_, _)` not covered
```

When you add a variant to an enum, the compiler lists every `match` that has to handle it. Avoid a catch-all `_` arm for your own enums: it turns this check off.

What patterns can do:

```rust
match c {
    ' ' | '\t' => ...,                          // alternatives
    '0'..='9' | '.' => ...,                     // ranges
    c if c.is_alphabetic() => ...,              // a guard
    _ => ...,                                   // anything else
}

match expr {
    Expr::Binary { op, lhs, rhs } => ...,       // bind fields by name
    Expr::Call { func, .. } => ...,             // ignore the rest
    leaf @ (Expr::Num(_) | Expr::Var(_)) => leaf,   // bind the whole value with @
    _ => ...,
}

match (op, lhs, rhs) {                          // match several values at once, as a tuple
    (op, Num(a), Num(b)) if !(op == BinOp::Div && b == 0.0) => Num(apply(op, a, b)),
    (BinOp::Mul, Num(one), e) | (BinOp::Mul | BinOp::Div | BinOp::Pow, e, Num(one)) if one == 1.0 => e,
    (BinOp::Pow, _, Num(0.0)) => Num(1.0),      // a literal inside a pattern
    (op, lhs, rhs) => Expr::binary(op, lhs, rhs),
}
```

Those last arms are the calculator's simplifier. Each arm states one algebraic rule, and the order of the arms is the order in which the rules are tried. When an alternative (`|`) matches but its guard fails, the next alternative is tried.

`match` is an expression: every arm produces a value of the same type, and the whole `match` evaluates to it.

### Matching references

Matching on a reference (`match expr` with `expr: &Expr`) binds the fields as references: `Expr::Var(name)` gives `name: &String`. This is called "default binding modes". Use `*` to copy a `Copy` field out (`*n`), and `.clone()` for the others.

## Shorter forms

```rust
if let Some(op) = BinOp::from_char(c) { ... }               // one pattern, ignore the rest

let Some(Spanned { token, pos }) = self.advance() else {
    return Err(Error::UnexpectedEnd);                        // let-else: the else must leave the function (or loop)
};

while let Some(&(pos, c)) = chars.peek() { ... }            // loop while the pattern matches

if let [Spanned { token: Token::Ident(kw), .. }, Spanned { token: Token::Ident(name), .. }, ..] = &tokens[..]
    && kw == "let"                                          // let chains: Rust 1.88, edition 2024
{ ... }

let is_end = matches!(error, Error::UnexpectedEnd);         // a pattern as a bool
```

The `let` chain also shows a **slice pattern**: `[first, second, ..]` matches a slice with at least two elements.

## Deriving traits

`#[derive(...)]` generates standard trait implementations from the fields:

| Derive | Gives |
|--------|-------|
| `Debug` | `{:?}` and `{:#?}` (pretty) formatting, for programmers |
| `Clone`, `Copy` | `.clone()`; `Copy` makes assignments copy instead of move (only if every field is `Copy`) |
| `PartialEq`, `Eq` | `==`; `Eq` promises that `x == x` always holds, which is not true of `f64` (NaN) |
| `PartialOrd`, `Ord`, `Hash`, `Default` | comparisons, use as `HashMap` keys, `T::default()` |

`Display` (`{}`, for users) is never derived: you decide how a value looks, as `impl fmt::Display for Expr` does.

## Debugging tips

- **`{:#?}`** prints any `Debug` value as an indented tree. That is what `calc`'s `:tree` command does:

  ```
  > :tree -x
  Neg(
      Var(
          "x",
      ),
  )
  ```

- **`dbg!(expr)`** prints the file, line, expression and value to stderr, and returns the value, so you can wrap it around any subexpression: `let v = dbg!(self.eval(lhs)?);`.
- **In the debugger**, `rust-gdb` prints enums with their variant. A `Box` prints as a pointer, and the next recursive call shows what it points to:

  ```console
  (gdb) break calc::Calculator::eval
  (gdb) run < input.txt                     (input: -x * 2)
  Breakpoint 1, calc::Calculator::eval (self=0x7fffffffcf38, expr=0x7fffffffcd10) at src/lib.rs:516
  (gdb) print *expr
  $1 = calc::Expr::Binary{op: calc::BinOp::Mul, lhs: 0x5555555e51f0, rhs: 0x5555555e7e90}
  (gdb) continue
  Breakpoint 1, calc::Calculator::eval (self=0x7fffffffcf38, expr=0x5555555e51f0) at src/lib.rs:516
  (gdb) print *expr
  $2 = calc::Expr::Neg(0x5555555e5220)
  (gdb) print self.vars
  $3 = HashMap(size=2) = {["pi"] = 3.1415926535897931, ["e"] = 2.7182818284590451}
  ```

  `bt` then shows one `eval` frame per level of the tree.

## Common pitfalls

- A `_` arm in a `match` on your own enum: new variants are then silently ignored.
- `if x == Some(3)`-style comparisons on types without `PartialEq`. Use `matches!(x, Some(3))`.
- A struct full of `Option` fields that are only valid in certain combinations. An enum with one variant per valid state makes the invalid combinations impossible to represent.
- Deriving `Copy` on a type that may later need to own a `String` or a `Vec`: removing it later breaks every caller.
- Comparing `f64` values with `==` in patterns and guards: `0.0` matches `-0.0` too, and nothing matches NaN.

## Further reading

- *The Rust Programming Language*, chapters 5 (structs), 6 (enums and pattern matching) and 19 (patterns)
- *The Rust Reference*: Patterns, Match expressions
- `rustc --explain E0004`
