# 07 · Exercise: streams

## Dependencies

- Python ≥ 3.12, and `uv`: `curl -LsSf https://astral.sh/uv/install.sh | sh` (Linux), `brew install uv` (macOS)
- `pytest`: `uv add --dev pytest`

## Goal

Produce data on demand, by hand and with `yield`, and summarize a log that does not fit in memory.

## Requirements

In `streams.py`. All of them, except the first, are generators, and accept any iterable, also infinite ones:

1. `Countdown(3)` gives 3, 2, 1, and can be gone through many times, even in two nested loops. Write its iterator as a class, without `yield`. `reversed()` works too.
2. `primes()` produces all the primes. The 10 000th must not take more than a second.
3. `chunks(iterable, size)` produces tuples of `size` items, the last one perhaps shorter, and `windows(iterable, size)`, the groups in a row: `(1, 2)`, `(2, 3)`, `(3, 4)`. Do not use `batched` or `pairwise`.
4. `flatten(items)` takes out the items of lists and tuples, at any depth. A string is an item.
5. `merge(*iterables)` joins iterables that are already sorted. It reads only the next item of each one. Do not use `heapq.merge`, but the rest of `heapq`.
6. `average()` receives numbers with `send`, and answers with the average until now.

In `logs.py`:

7. A program that receives log files, or stdin, and counts the `ERROR` lines of each service, from the most to the least. Lines look like `2030-01-31T10:00:00 ERROR web no db`, and the ones that do not are skipped:

   ```console
   $ python logs.py 1.log 2.log
        2 web
        1 cache
        1 db
   ```

   It is a pipeline of generators: `read_lines(paths)`, `parse(lines)`, which produces a `NamedTuple` for each entry, and `only(level, entries)`. With 100 MB of log, it must work in a process limited to 100 MB of memory.

## How to check it

```console
$ cp -r /path/to/guides/python/07-iterators-and-generators/solution/tests .
$ uv run python -m pytest -q
...........                                                              [100%]
11 passed in 0.20s
```

The references are [`solution/streams.py`](solution/streams.py) and [`solution/logs.py`](solution/logs.py).

## Questions

1. Why does `Countdown` need two classes? What happens with the nested loops if it is its own iterator?
2. In `chunks`, what would happen without the `iter(iterable)`?
3. In `merge`, what is the number in the middle of each tuple of the heap for?
4. When is `sorted(errors)` at the end of the pipeline a bad idea, and when is there no other option?

## Stretch goals

- Read compressed logs too, `*.gz`, by changing only `read_lines`.
- Follow a file that grows, like `tail -f`, with a generator that never ends.
