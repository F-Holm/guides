# 07 · Iterators and generators

## Goals

- Know what `for` really does.
- Write generators, finite and infinite.
- Process files of any size with a pipeline.
- Know what `itertools` already has.

## What `for` does

It calls `iter()` to get an **iterator**, and `next()` until `StopIteration`:

```console
>>> it = iter([1, 2])
>>> next(it), next(it)
(1, 2)
>>> next(it)
StopIteration
```

- An **iterable** can give an iterator: a list, a dict, a string, a file. It has `__iter__`.
- An **iterator** gives the items, and remembers where it is. It has `__next__`, and an `__iter__` that returns itself.

A list can be gone through many times, because each `for` asks for a new iterator. An iterator, only once.

## Generators

A function with `yield` is a generator. Calling it runs nothing. It advances up to the next `yield` each time that somebody asks:

```console
>>> def gen():
...     print("start")
...     yield 1
...     print("between")
...     yield 2
>>> g = gen()
>>> next(g)
start
1
>>> next(g)
between
2
```

Its variables stay alive between one and the next. So the position of the iterator does not need a class: it is the line of the code.

It can have no end. Who uses it decides when to stop:

```py
def evens():
    n = 0
    while True:
        yield n
        n += 2
```

`yield from other` produces all the items of another iterable. It is very useful in recursive functions.

In a class, an `__iter__` with `yield` is the shortest way to make it iterable.

### Generator expressions

As a comprehension, with parentheses. They keep only the current item:

```console
>>> sys.getsizeof([0] * 1000000), sys.getsizeof(n for n in range(1000000))
(8000056, 192)
>>> g2 = (n * n for n in range(3))
>>> list(g2), list(g2)
([0, 1, 4], [])
```

The second time there is nothing left. It is the commonest mistake. `sum(n * n for n in data)` does not need other parentheses.

## Pipelines

Each step receives an iterable, and produces another one:

```py
lines = read_lines(paths)
entries = parse(lines)
errors = (entry for entry in entries if entry.level == "ERROR")
counts = Counter(entry.service for entry in errors)
```

The first three lines read nothing. `Counter` asks for an item, and the request travels back to the file. There is only one line in memory at a time, so the file can be larger than the memory. And if you only want the first ten, the rest is never read.

## `itertools`

```console
>>> list(chain([1], [2, 3])), list(takewhile(lambda n: n < 3, count())), list(pairwise("abc"))
([1, 2, 3], [0, 1, 2], [('a', 'b'), ('b', 'c')])
>>> [(k, len(list(v))) for k, v in groupby("aabccc")]
[('a', 2), ('b', 1), ('c', 3)]
>>> list(batched("abcde", 2)), list(accumulate([1, 2, 3]))
([('a', 'b'), ('c', 'd'), ('e',)], [1, 3, 6])
```

Also `islice` (a slice of any iterable), `product`, `permutations` and `combinations`. `groupby` only joins items that are **together**: sort them first.

## `send`

`yield` is also an expression. `generator.send(x)` continues it, and the `yield` is worth `x`. First it must reach the first `yield`, with `next()`:

```console
>>> def echo():
...     while True: x = yield; print("got", x)
>>> e = echo(); next(e); e.send("hi")
got hi
```

It is not used much, but it is the idea from which `async` was born (exercise 14).

## Debugging tips

- To look at a generator in the middle of a pipeline: `entries = list(entries); print(entries[:5])`. Remove it afterwards.
- An error appears when somebody **asks** for the item, and not where the generator was created. Read the whole traceback.

## Common pitfalls

- `if generator:` is always true. It does not know if it will have items.
- A generator that opens a file, and that nobody finishes. The file stays open until the generator is deleted.
- `next(it)` inside a generator, without catching `StopIteration`: it becomes a `RuntimeError`.

## Further reading

- [docs.python.org/3/howto/functional.html](https://docs.python.org/3/howto/functional.html)
- [docs.python.org/3/library/itertools.html](https://docs.python.org/3/library/itertools.html), with its "recipes"
