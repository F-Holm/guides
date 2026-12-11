# 05 · Exercise: `ledger`, an expense table with pluggable output

## Dependencies

- Rust ≥ 1.85 with `cargo`, `clippy` and `rustfmt` (see [exercise 01](../01-cargo-basics/exercise.md#dependencies))
- `rust-gdb` and `nm` (binutils) for the debugging part (`sudo apt install gdb binutils`)

## Goal

Read a list of expenses and print them, or their totals per category, as a text, CSV or Markdown table. Practice each tool in the trait toolbox: standard traits on a newtype, your own trait with associated items, generic functions with bounds, and trait objects chosen at run time.

## Requirements

1. **`Money`**: a newtype over `i64` cents.
   - Derive `Debug`, `Clone`, `Copy`, `PartialEq`, `Eq`, `PartialOrd`, `Ord`, `Hash` and `Default`, and add `const ZERO`.
   - `FromStr` accepts `12.50`, `12.5`, `-3` and `0.05`, and rejects more than two decimals, exponents and overflow. Its error type implements `Error`.
   - `Display` prints two decimals, and honors width and alignment (`{:>8}`).
   - Implement `Add`, `Sub`, `Neg`, `AddAssign` and `Sum`.
2. **`trait Row`**:
   - `const HEADERS`;
   - `fn cells(&self) -> Vec<String>`;
   - a default `fn numeric(column: usize) -> bool` (which columns to right-align).

   Implement it for `Expense { date, category, amount: Money, note }` (also `FromStr`, from `date,category,amount[,note]`, where the note may contain commas) and for `Summary { category, count, total }`.
3. **`Table`**: headers, numeric flags and text rows, built by a generic `Table::from_rows<T: Row>(&[T])`.
4. **`trait Render`**: `fn render(&self, &Table) -> String`, for three unit structs:
   - `Csv`, which quotes fields with commas or quotes;
   - `Markdown`, with `---:` for numeric columns;
   - `Text`, with aligned columns and no trailing spaces.

   `renderer(name) -> Option<Box<dyn Render>>`. `impl Display for Table` uses `Text`.
5. **`total_by<T, K, V>(items, key, value) -> Vec<(K, V)>`**: sorted by key, with the bounds in a `where` clause, and no bound it does not need. Use it for `summarize`, and in a documentation example on another type.
6. **`ledger [--format text|csv|md] [--summary] [FILE]`**:
   - reads FILE or stdin, and skips blank lines and `#` comments;
   - errors are `ledger: <file>:<line>: <message>`, with exit status 1;
   - prints the count and the total on stderr (except with `--summary`).
7. **Tests**:
   - unit tests for `Money` (valid and invalid input, operators, formatting), parsing, the summary and each renderer;
   - CLI tests for each format and each error.

## Example

```console
$ cat expenses.csv
# date,category,amount,note
2026-01-03,food,12.50,Lunch
2026-01-04,rent,800
2026-01-05,food,7.25,Coffee, cake
$ ledger expenses.csv
date        category  amount  note
----------  --------  ------  ------------
2026-01-03  food       12.50  Lunch
2026-01-04  rent      800.00
2026-01-05  food        7.25  Coffee, cake
3 expense(s), total 819.75
$ ledger --summary --format md expenses.csv
| category | count | total |
| --- | ---: | ---: |
| food | 2 | 19.75 |
| rent | 1 | 800.00 |
```

## How to test

```sh
cd solution
cargo test
cargo clippy --all-targets -- -D warnings
nm -C target/debug/ledger | grep 'ledger::Table::from_rows$'     # one copy per Row type
```

## Questions

1. Try `Vec<Box<dyn Row>>`. Read the error, and list two ways to make it work: change the trait, or use an enum.
2. `renderer` returns `Box<dyn Render>`. Why can it not return `impl Render`?
3. `total_by` needs `V: Copy`. Which line needs it? Rewrite that line so that `V: AddAssign` is enough, and `Copy` is not needed.
4. Why does `Money` store cents in an `i64` rather than an amount in an `f64`? Find an amount that `f64` cannot add exactly.

## Stretch goals

- A `Json` renderer, written by hand, with correct string escaping.
- A `--by month` option: `total_by` with a key that is the first 7 characters of the date, without changing `total_by`.
- `impl<T: Row> Row for &T`, a blanket implementation, so a `Vec<&Expense>` (for example, a filtered view) can be rendered without cloning.
- Benchmark `Text.render` called directly and through `&dyn Render` (exercise 09 covers benchmarks). Is there a measurable difference?
