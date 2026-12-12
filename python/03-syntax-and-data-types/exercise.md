# 03 · Exercise: seven functions and a cart

## Dependencies

- Python ≥ 3.12, and `uv`: `curl -LsSf https://astral.sh/uv/install.sh | sh` (Linux), `brew install uv` (macOS)
- `pytest`: `uv add --dev pytest`

## Goal

Get used to the basic types with small functions, and join some of them in a program.

## Requirements

In `basics.py`:

1. `roman(number)`: from 1 to 3999. `1994` is `"MCMXCIV"`.
2. `top_words(text, count)`: the most frequent words, as a list of pairs `(word, times)`. Capitals do not matter. Ties go in alphabetical order. A word has only letters, of any alphabet, and perhaps apostrophes inside: `dog's`.
3. `split_bill(total, people)`: splits an amount, which is a string, into a list of `Decimal` with two decimals. The sum is **exactly** the total, and they differ by one cent at most: `split_bill("10.00", 3)` is 3.34, 3.33 and 3.33.
4. `invert(mapping)`: from `{"b": 1, "a": 1, "c": 2}` to `{1: ["a", "b"], 2: ["c"]}`, with the lists sorted.
5. `transpose(rows)`: swaps rows and columns. If the rows have different lengths, it raises `ValueError`.
6. `without_duplicates(items)`: keeps the first of each, in the same order. The items can be lists. For a million items, it must not take minutes.
7. `table(rows)`: the rows as aligned text, with two spaces between the columns, numbers to the right and the rest to the left. There are no spaces at the end of the lines.

In `cart.py`:

8. `execute(cart, line)` runs one command, with `match`. It changes `cart`, and returns the text that has to be printed, or `""`. The program reads the commands from stdin:

   ```console
   $ python cart.py
   add 3 pen 0.10
   add notebook 2.50
   add 2 pen 0.10
   show
   1  notebook  2.50
   5  pen       0.50
      total     3.00
   rm paper
   there is no paper
   add pen x
   wrong price: x
   fly away
   wrong command: fly
   ```

   `add [UNITS] NAME PRICE` adds to what there was, and the last price stays. `remove` and `rm` are the same. An empty line does nothing.

## How to check it

```console
$ cp -r /path/to/guides/python/03-syntax-and-data-types/solution/tests .
$ uv run python -m pytest -q
..........................                                               [100%]
26 passed in 0.12s
```

The references are [`solution/basics.py`](solution/basics.py) and [`solution/cart.py`](solution/cart.py).

## Questions

1. Do `split_bill` with `float`, and `round`. With which amounts does it fail?
2. In `top_words`, why is `casefold` better than `lower`? Try with `"Straße STRASSE"`.
3. `cart["pen"] = (5, price)` uses a tuple. What would change with a list?
4. What does `without_duplicates([1, True, 1.0])` return? Why?

## Stretch goals

- Write `from_roman(text)`, and check that it is the inverse of `roman` for all the numbers.
- Add an `undo` to the cart. What do you have to keep?
