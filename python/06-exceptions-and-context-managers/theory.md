# 06 · Exceptions and context managers

## Goals

- Catch only what you can solve.
- Define your own errors, without losing their cause.
- Report several errors at once.
- Write context managers, with a class and with a generator.

## `try`

```py
try:
    value = int(text)
except ValueError:
    print("not a number")
else:
    use(value)          # only if there was no error
finally:
    print("always")
```

Put in the `try` only the line that can fail, and the rest in the `else`. If not, you can catch errors that you did not expect.

`finally` always runs, also with a `return` in the `try`.

### Ask, or try?

In Python, trying is normal: `d[key]` with `except KeyError`. With files, it is also the only correct way: between `if path.exists()` and `open(path)`, another program can delete it.

### What to catch

- The most specific type: `except FileNotFoundError`, and not `except Exception`.
- Never `except:`. It also catches `KeyboardInterrupt` (Ctrl-C) and `SystemExit`, which are not children of `Exception` but of `BaseException`.
- If you can do nothing about it, let it pass. An error that is hidden costs much more than one that is seen.
- To clean up and go on failing, `raise` alone raises the same error again.

## Your own errors

```py
class SettingsError(Exception):
    """The base of all the errors of this module."""

class LineError(SettingsError):
    def __init__(self, number, reason):
        super().__init__(f"line {number}: {reason}")
        self.number = number
```

With a common base, who uses your module can catch everything with only one `except`. The attributes avoid having to read the data from the text.

`raise ... from error` keeps the cause:

```
ValueError: invalid literal for int() with base 10: 'x'

The above exception was the direct cause of the following exception:

Traceback (most recent call last):
  ...
RuntimeError: wrong port: x
```

`from None` hides it, if it would only confuse. `error.add_note("in the third file")` adds information, and the traceback shows it.

## Several errors at once

If a file has five mistakes, the user wants to see the five. An `ExceptionGroup` (3.11) contains others:

```
ExceptionGroup: 2 wrong lines (2 sub-exceptions)
+-+---------------- 1 ----------------
  | ValueError: line 1
  +---------------- 2 ----------------
  | ValueError: line 3
  +------------------------------------
```

`except*` takes those of a type, and lets the others go on. Several branches can run:

```py
try:
    raise ExceptionGroup("two", [ValueError(1), KeyError("k"), ValueError(2)])
except* ValueError as group:
    print(group.exceptions)         # (ValueError(1), ValueError(2))
except* KeyError as group:
    print(group.exceptions)         # (KeyError('k'),)
```

You will find them in `asyncio.TaskGroup` (exercise 14).

## `with`

It guarantees what has to be done at the end: close, release, undo.

```py
with open("data.txt") as file:
    text = file.read()
# here it is closed, also if there was an error
```

### With a class

```py
class Timer:
    def __enter__(self):
        self.start = time.perf_counter()
        return self                                 # what `as` receives

    def __exit__(self, type_, error, traceback):    # None three times, if all is well
        self.seconds = time.perf_counter() - self.start
```

If `__exit__` returns something true, the error **stops there**. By default it returns `None`, and the error goes on.

### With a generator

```console
>>> @contextlib.contextmanager
... def tag(name):
...     print(f"<{name}>")
...     try:
...         yield name.upper()
...     finally:
...         print(f"</{name}>")
>>> with tag("a") as x, tag("b"):
...     print(x)
<a>
<b>
A
</b>
</a>
```

What is before the `yield` is the entry, and what is after it, the exit. If the block fails, the error appears **in the `yield`**. Without the `try`, the exit would not run. With several, they are closed in the opposite order.

In the standard library: `contextlib.suppress(KeyError)`, `tempfile.TemporaryDirectory()`, `threading.Lock()`, `decimal.localcontext()`.

## Debugging tips

- `traceback.print_exc()` inside an `except` prints it all, and the program goes on. With `logging`, `logger.exception("text")`.
- `python -X dev` warns about files that were not closed.

## Common pitfalls

- `return` in a `finally`: it swallows the error.
- `assert` to check data from outside. With `python -O`, it disappears.
- The variable of `except ... as error` does not exist after the block. Copy it to another one.

## Further reading

- [docs.python.org/3/tutorial/errors.html](https://docs.python.org/3/tutorial/errors.html)
- [docs.python.org/3/library/contextlib.html](https://docs.python.org/3/library/contextlib.html)
