# 07 · Lifetimes

## Goals

- Understand what a lifetime is: the region of code where a reference is valid.
- Read and write lifetime annotations on functions, structs, enums and `impl` blocks.
- Know the elision rules, so you write annotations only where they are needed.
- Design types that borrow instead of copying, and know when to own instead. Use `Cow` to do both.

## What a lifetime is

Every reference has a lifetime: the part of the program during which the value it points to is guaranteed to stay alive and unchanged. The borrow checker (exercise 02) checks that no reference is used outside its lifetime. Most of the time it works this out alone. Annotations are needed only where the compiler cannot tell **which** value a reference borrows from.

**Lifetimes exist only at compile time.** They generate no code, and they never make a value live longer. They describe relationships, and the compiler checks them.

## Lifetimes in functions

```rust
fn longer(a: &str, b: &str) -> &str { ... }
```
```
error[E0106]: missing lifetime specifier
1 | fn longer(a: &str, b: &str) -> &str {
  |              ----     ----     ^ expected named lifetime parameter
  = help: this function's return type contains a borrowed value, but the signature does not say whether it is borrowed from `a` or `b`
```

The caller needs to know how long the result stays valid, and that depends on which argument it came from. A lifetime parameter states the relationship:

```rust
pub fn longer<'a>(a: &'a str, b: &'a str) -> &'a str { ... }
```

Read it as: "for some region `'a` during which both `a` and `b` are valid, the result is valid during `'a` too". In practice, the result is valid as long as the **shorter-lived** of the two arguments.

The annotation describes the code. If the body returned a reference to a local `String`, no annotation would make it compile (E0515, exercise 02).

### Elision: when you can leave them out

The compiler fills in lifetimes in function signatures with three rules:

1. Each reference parameter gets its own lifetime.
2. If there is exactly **one** input lifetime, every output reference gets it.
3. If one of the inputs is `&self` or `&mut self`, outputs get `self`'s lifetime.

So these need no annotations:

```rust
pub fn split_once_trim(s: &str, sep: char) -> (&str, &str)          // rule 2: both halves borrow from s
pub fn parse_vars(args: &[String]) -> Result<HashMap<&str, &str>, &str>   // rule 2 again
pub fn pieces(&self) -> &[Piece<'a>]                                  // rule 3: borrows from self
```

Clippy's `needless_lifetimes` lint flags annotations that elision would produce anyway. Only when elision gives the **wrong** answer, or no answer (`longer`), do you write them.

## Structs that hold references

A struct that holds a reference must name its lifetime. The struct then cannot outlive what it borrows:

```rust
pub enum Piece<'a> {
    Text(&'a str),
    Var { name: &'a str, filters: Filters<'a> },
}

pub struct Template<'a> {
    source: &'a str,
    pieces: Vec<Piece<'a>>,
}

impl<'a> Template<'a> {
    pub fn parse(source: &'a str) -> Result<Template<'a>, Error<'a>> { ... }
}
```

A `Template` is a list of slices of its source: parsing copies no text. The price is that the source must stay alive:

```rust
let template;
{
    let source = String::from("Hi {{ name }}");
    template = tmpl::Template::parse(&source).unwrap();
}
println!("{:?}", template.variables());
```
```
error[E0597]: `source` does not live long enough
4 |         let source = String::from("Hi {{ name }}");
  |             ------ binding `source` declared here
5 |         template = tmpl::Template::parse(&source).unwrap();
  |                                          ^^^^^^^ borrowed value does not live long enough
6 |     }
  |     - `source` dropped here while still borrowed
7 |     println!("{:?}", template.variables());
  |                      -------- borrow later used here
```

In `tmpl`'s `main`, `source` is declared first, so it outlives the template, the errors and the output, which all borrow from it.

### Borrowing from the source, not from `self`

Compare two methods of `Template<'a>`:

```rust
pub fn pieces(&self) -> &[Piece<'a>]          // borrows from self: valid while the Template is
pub fn variables(&self) -> Vec<&'a str>       // borrows from the source: valid after the Template is gone
```

`variables` says `'a` explicitly, so its results outlive the `Template`:

```rust
let names = {
    let t = Template::parse(source).unwrap();
    t.variables()
};                     // t is dropped here, but names borrow from `source`, which is still alive
```

Choose the longest lifetime that is true: it gives callers the most freedom.

The same choice appears with `impl Trait` return types. `use<'a>` says which lifetimes the hidden type captures (Rust 1.82):

```rust
pub fn iter(&self) -> impl Iterator<Item = &'a str> + use<'a> { ... }   // does not borrow self
```

### Errors that borrow

`Error::MissingVar(&'a str)` points to the variable's name inside the template: reporting an error allocates nothing. It also means the error cannot outlive the template's source. When an error must travel far, to another thread or up through `anyhow`, give it owned data (`String`) instead.

## `'static`

`'static` is the lifetime of the whole program. String literals are `&'static str`: they are stored in the binary.

There are two common uses:

- `&'static str` for a fixed message, like `ParseError::reason` in exercise 06;
- the **bound** `T: 'static`, which `thread::spawn` and `Box<dyn Error>` require. It means "`T` contains no borrowed references that could expire". Owned types like `String` and `Vec<u8>` meet it. It does **not** mean that the value lives forever.

`T: 'a` in general means "every reference inside `T` lives at least as long as `'a`".

## `Cow`: borrow when you can, own when you must

`Cow<'a, str>` ("clone on write") is either `Borrowed(&'a str)` or `Owned(String)`. Functions that **usually** return their input unchanged return a `Cow`, and allocate only in the other cases:

```rust
pub fn escape_html(s: &str) -> Cow<'_, str> {
    if !s.contains(['&', '<', '>', '"', '\'']) {
        return Cow::Borrowed(s);            // the common case: no allocation
    }
    let mut out = String::with_capacity(s.len() + 16);
    ...
    Cow::Owned(out)
}
```

A `Cow<str>` dereferences to `&str`, so callers use it like a string. `.into_owned()` gives a `String` when one is needed.

## Borrow or own?

| Borrow (`&'a str` in the struct) | Own (`String` in the struct) |
|---|---|
| no copies, no allocations | simple: no lifetime parameters |
| the source must outlive the struct | can be stored, returned, sent to threads |
| parsers, views, iterators, short-lived results | long-lived state, data from I/O, errors that travel |

Start by owning. Switch to borrowing where profiling shows that the copies matter, or where the borrowing type is naturally short-lived, like a parser's output.

## Debugging tips

- **Read the three labels** of a lifetime error: where the value is declared, where it is dropped while still borrowed, and where the borrow is used later. The fix is one of three: move the drop later, move the use earlier, or own the data.
- **"lifetime may not live long enough"** in a function that compiles fine without annotations usually means the signature promises too much. For example, it returns `&'a str` when the result really borrows from `&self`.
- **Name the lifetimes in a signature** temporarily (`fn f<'x, 'y>(a: &'x A, b: &'y B) -> &'x C`) to see which relationship the compiler rejects.
- In the debugger, a `&str` field prints as its text. Lifetimes leave no trace in the binary.

## Common pitfalls

- Adding lifetime parameters everywhere at the first borrow error, when the struct should simply own its data.
- `&'a self` on a method of `Struct<'a>`: it ties the borrow of `self` to the whole lifetime of the borrowed data, and usually makes the struct unusable after the first call.
- Reading `T: 'static` as "lives forever".
- Returning `&'static str` from a function that formats a message: format into a `String`, or return an enum.
- Keeping a borrowed parse result past the buffer it came from, such as a line reused by `read_line`.

## Further reading

- *The Rust Programming Language*, chapter 10.3: Validating references with lifetimes
- *The Rust Reference*: Lifetime elision
- *The Rustonomicon*: Lifetimes, and Subtyping and variance (advanced)
- `std::borrow::Cow`
- `rustc --explain E0106` and `rustc --explain E0597`
