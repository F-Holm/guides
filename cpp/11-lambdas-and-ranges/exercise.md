# 11 · Exercise: a sales report with range pipelines

## Dependencies

- `g++` ≥ 14 or `clang++` ≥ 19 (C++23: deducing this, `views::chunk_by`, `views::enumerate`, `views::pairwise_transform`, `ranges::fold_left`, `ranges::to`), `make` or `cmake`

```sh
sudo apt install build-essential clang cmake ninja-build     # Debian/Ubuntu
sudo dnf install gcc-c++ clang cmake ninja-build             # Fedora
xcode-select --install && brew install cmake ninja           # macOS
```

## Goal

Turn a sales CSV into a report using range pipelines instead of hand-written loops, and practice the lambda techniques they rely on.

## Requirements

1. **`include/flow/functional.hpp`**:
   - `make_counter(start)`: a `mutable` lambda with an init capture; copies have independent state;
   - `compose(f, g, ...)`: a variadic generic lambda; `compose(f, g, h)(x) == f(g(h(x)))`;
   - `fib`: a recursive `constexpr` lambda using an explicit object parameter (`this auto const &self`), checked with `static_assert`;
   - `Memoized<Arg, Result>`: wraps a `std::function<Result(Memoized&, Arg)>` with a cache, so the function can recurse through the memo. `fib(90)` takes 91 evaluations.
2. **`include/flow/sales.hpp`**:
   - `parse_sale(line)` → `std::optional<Sale>` using `views::split` and `ranges::to`; there must be 5 fields, and the quantity and price must be non-negative numbers;
   - `parse_sales(csv)` skips the header and blank lines, and returns the sales and the count of malformed lines;
   - `totals_by(sales, key)` groups by any projection (a pointer to member or a lambda): sort, `views::chunk_by`, `ranges::fold_left`;
   - `running_totals` uses a `mutable` lambda in a `transform` view;
   - `changes(series)` uses `views::pairwise_transform`;
   - `top_products(sales, n)` returns `"1. name"` strings using `views::take` and `views::enumerate`.
3. **`sales [FILE]`** (stdin when FILE is missing) prints the counts, totals by region and by month (a lambda key that takes the `YYYY-MM` prefix), daily totals with the change from the previous day, the top 3 products, and the final running total.
4. Tests: `test_flow` checks every function (including capture-by-value vs by-reference behavior). `tests/cli.sh` compares the report with `tests/expected.txt`, and checks stdin, empty input and a missing file.

## Example

```
$ ./build/release/sales tests/sales.csv
7 sales, 2 malformed lines
by region:
  east          69.97
  north        143.99
  south         87.98
by month:
  2026-01      173.98
  2026-02      127.96
daily:
  2026-01-30       64.98
  2026-01-31      109.00      +44.02
  2026-02-01      107.97       -1.03
  2026-02-02       19.99      -87.98
top products: ["1. gadget", "2. gizmo", "3. widget"]
running total: 301.94
```

## How to test

```sh
make test && make MODE=asan CXX=clang++ test
```

Then try the traps from the theory, and read the errors:
- pass a `filter` view to a function taking `const auto &`;
- return a view over a local `std::vector` (ASan reports `stack-use-after-return` or `heap-use-after-free`);
- dereference `std::ranges::find(make_vector(), x)`.

## Stretch goals

- Read the CSV lazily, line by line, with `std::views::istream<std::string>`-style input (hint: `std::getline` in a generator, or C++23 `std::generator` where available).
- Add `--region NAME` and `--from DATE`, implemented as extra `views::filter` stages composed at run time.
- Replace `Memoized`'s `std::function` with a template parameter, and compare the generated code size.
- Use `views::zip(dates, values, deltas)` to print the daily section without indexes.
