# 03 · Syntax and data types

## Goals

- Use numbers, strings, lists, tuples, dicts and sets.
- Write comprehensions.
- Know which objects can change, and what a variable really is.
- Choose between `if` and `match`.

## Syntax, in a minute

```py
def classify(n):
    if n < 0:
        return "negative"
    elif n == 0:
        return "zero"
    return "big" if n > 100 else "small"


for i in range(3):  # 0, 1, 2
    print(i, classify(i))
while True:
    break
```

The blocks are what is indented, with 4 spaces. Variables have no declaration and no fixed type, but the values do: `"1" + 1` is an error. A variable created inside an `if` or a `for` also exists after it.

## Numbers

```console
>>> 7 / 2, 7 // 2, -7 // 2, -7 % 2, 2 ** 100
(3.5, 3, -4, 1, 1267650600228229401496703205376)
>>> 0.1 + 0.2, 0.1 + 0.2 == 0.3, round(2.5), round(3.5)
(0.30000000000000004, False, 2, 4)
```

`int` has no limit. `//` rounds **down**, also for negative numbers. `float` is binary, so 0.1 is not exact, and `round` chooses the even one when it is exactly in the middle. For money, use `Decimal`, created from a string:

```console
>>> Decimal("0.1") + Decimal("0.2")
Decimal('0.3')
```

## Strings

They are sequences of Unicode characters, and cannot change. `bytes` is another type:

```console
>>> s = "naïve café"
>>> len(s), len(s.encode()), s[0], s[-4:], s[::-1]
(10, 12, 'n', 'café', 'éfac evïan')
>>> s[0] = "N"
TypeError: 'str' object does not support item assignment
```

`s[start:end:step]` works with every sequence. The end is not included, and negative numbers count from the end.

```console
>>> " a, b ,c ".split(","), "-".join(["a", "b"]), "a-b-c".partition("-")
([' a', ' b ', 'c '], 'a-b', ('a', '-', 'b-c'))
>>> name, n = "pi", 3.14159
>>> f"{name:>6}|{n:.2f}|{1234567:,}|{255:#x}|{n=}"
'    pi|3.14|1,234,567|0xff|n=3.14159'
```

Others: `strip`, `replace`, `startswith`, `casefold` (better than `lower` for comparing), `isdecimal`.

## Lists and tuples

A list can change. A tuple cannot, and it is used for a few values that go together.

```console
>>> l = [3, 1, 2]
>>> l.sort(), l
(None, [1, 2, 3])
>>> sorted(["b", "A", "c"], key=str.lower)
['A', 'b', 'c']
>>> first, *rest = [1, 2, 3]
>>> first, rest
(1, [2, 3])
```

Methods that change the object return `None`. So `l = l.sort()` loses the list.

To sort by several things, the key is a tuple: `key=lambda p: (-p.points, p.name)`.

### Names, and not boxes

A variable is a name for an object. Assigning never copies:

```console
>>> a = [1, 2]
>>> b = a
>>> b.append(3)
>>> a, a is b
([1, 2, 3], True)
>>> grid = [[0] * 2] * 2
>>> grid[0][0] = 1
>>> grid
[[1, 0], [1, 0]]
```

`b = a[:]` or `list(a)` copy one level, and `copy.deepcopy(a)`, all. The grid must be `[[0] * 2 for _ in range(2)]`. `==` compares the contents, and `is` asks if they are the same object. Use `is` only with `None`.

## Dicts and sets

```console
>>> d = {"b": 1, "a": 2}
>>> d["c"] = 3
>>> list(d), d.get("z"), d.get("z", 0), "a" in d
(['b', 'a', 'c'], None, 0, True)
>>> d["z"]
KeyError: 'z'
>>> {3, 1, 3} | {2}, {1, 2} & {2, 3}, {1, 2} - {2}, {}
({1, 2, 3}, {2}, {1}, {})
```

A dict keeps the order of insertion. A set has no order, and `{}` is an empty **dict**: the empty set is `set()`. To look for something in them takes the same time with ten or with a million items.

The keys must be *hashable*: numbers, strings, tuples of them. Lists are not.

```py
for key, value in d.items():
    ...
groups.setdefault(key, []).append(value)
Counter("abracadabra").most_common(2)  # [('a', 5), ('b', 2)], from collections
```

## Comprehensions

```console
>>> [n * n for n in range(5) if n % 2]
[1, 9]
>>> {c: ord(c) for c in "ab"}
{'a': 97, 'b': 98}
```

They read from left to right: what, for each one, with which condition. If it does not fit in two lines, write a loop.

To go through several things at once, `enumerate(items, start=1)` and `zip(a, b, strict=True)`. Without `strict`, `zip` stops in silence at the end of the shortest one.

## True and false

These are false: `None`, `False`, `0`, and everything empty: `""`, `[]`, `{}`. `if items:` is the usual way to ask if there are any. `x or default` returns `x` if it is true. Careful: it also replaces a 0 that was valid. Comparisons can be chained, `0 <= x < 10`, and compare sequences item by item.

## `match`

It compares the **shape** of a value, and takes it apart:

```py
match command.split():
    case ["go", ("north" | "south") as where]:
        return f"going {where}"
    case ["take", *things] if things:
        return f"taking {len(things)}"
    case _:
        return "what?"
```

A name inside a `case` is not a comparison: it **receives** the value. `case NORTH:` always matches. To compare with a constant, it needs a dot: `case Direction.NORTH:`.

## Debugging tips

- `print(f"{x=}")` prints the name and the value. `repr(x)` shows spaces and `\n`.
- `type(x)`, `dir(x)` and `help(str.partition)` in the REPL.

## Common pitfalls

- `int(3.99)` is 3. `bool("False")` is `True`.
- Changing a list while you go through it. Create another one.
- `(1)` is a number. The tuple with one item is `(1,)`.
- Calling a variable `list`, `str` or `id`: you lose the built-in one.

## Further reading

- [docs.python.org/3/tutorial](https://docs.python.org/3/tutorial/), chapters 3 to 5
- [docs.python.org/3/library/stdtypes.html](https://docs.python.org/3/library/stdtypes.html)
