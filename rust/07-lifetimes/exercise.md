# 07 · Exercise: `tmpl`, a template engine that never copies its template

## Dependencies

- Rust ≥ 1.88 with `cargo`, `clippy` and `rustfmt` (see [exercise 01](../01-cargo-basics/exercise.md#dependencies))
- No crates: only the standard library

## Goal

Write a small template engine. Parsing a template produces pieces that are **slices of the template text**, so no text is copied. Errors point into the template as well. Rendering allocates only the output. Along the way, use lifetimes on functions, structs, enums, errors and `impl` blocks, and `Cow` for values that usually need no change.

## Requirements

1. **The syntax**:
   - text;
   - `{{ name }}`, which inserts a value, HTML-escaped;
   - `{{ name | upper | trim }}`: filters, applied left to right. The filters are `upper`, `lower`, `trim` and `raw` (`raw` disables escaping);
   - `{{! comment }}`.
2. **`enum Piece<'a> { Text(&'a str), Var { name: &'a str, filters: Filters<'a> } }`** and **`struct Template<'a> { source: &'a str, pieces: Vec<Piece<'a>> }`**. A test checks that a variable name's pointer lies inside the source string.
3. **`enum Error<'a>`**:
   - `Unclosed { offset }` and `EmptyTag { offset }`, where `offset` is a byte offset;
   - `MissingVar(&'a str)` and `UnknownFilter(&'a str)`, which borrow from the template;
   - `Display` and `Error` implementations.
4. **`Template::parse(&'a str)`** reports unclosed tags, empty tags and unknown filters.
5. **Methods of `Template`**:
   - `pieces(&self)`, which borrows from `self`;
   - `variables(&self) -> Vec<&'a str>`, which borrows from the **source**. A test uses the names after the template has been dropped;
   - `render(&self, &HashMap<&str, &str>) -> Result<String, Error<'a>>`.
6. **`Cow`**:
   - `escape_html(&str) -> Cow<'_, str>` allocates only when something must be escaped;
   - `apply(value, filters) -> Cow<str>` stays borrowed for `trim` and when nothing changes.

   Tests check `Borrowed` versus `Owned`.
7. **Helpers**:
   - `split_once_trim` and `parse_vars(&[String])`, with **elided** lifetimes;
   - `longer<'a>(&'a str, &'a str) -> &'a str`, which needs them.
8. **`tmpl [--vars] TEMPLATE [key=value...]`**:
   - `TEMPLATE` is a file, or `-` for stdin;
   - `--vars` lists the variables in order of first use;
   - errors go to stderr. The exit status is 1 for template errors and 2 for usage errors.
9. `cargo clippy -- -D warnings` passes, including `needless_lifetimes`.

## Example

```console
$ printf 'Hello {{ name | upper }}, you owe {{ amount }}.\n' > bill.txt
$ tmpl bill.txt name=ada 'amount=<5>'
Hello ADA, you owe &lt;5&gt;.
$ tmpl --vars bill.txt
name
amount
$ tmpl bill.txt name=ada
tmpl: bill.txt: no value for `amount`
```

## How to test

```sh
cd solution
cargo test
cargo clippy --all-targets -- -D warnings
```

## Questions

1. Change `variables` to return `Vec<&str>` (elided). What does that mean, and which test stops compiling?
2. `render` returns `Result<String, Error<'a>>`. Why can the error not borrow from `vars`, and what would the signature need if it did?
3. Wrap `tmpl`'s main logic in a function that returns `anyhow::Result<()>`, and try `?` on a `Template::parse` error. Why does `anyhow` reject it, and what are the two fixes?
4. Which costs more: parsing a template once and rendering it 1 000 times, or parsing it every time? Measure both in `--release`.

## Stretch goals

- Sections: `{{#if name}}...{{/if}}` and `{{#each items}}...{{/each}}`, parsed into a tree of `Piece<'a>`, with a clear error for mismatched tags.
- Report errors with the line and column, and the template line with a caret (as in exercise 03).
- An owned version: `Template::into_owned(self) -> Template<'static>`, which copies every slice into a `Cow::Owned` (`Piece<'a>` then holds `Cow<'a, str>`).
- Load templates from a directory into a `HashMap<String, String>`, and parse them on demand. Who owns what?
