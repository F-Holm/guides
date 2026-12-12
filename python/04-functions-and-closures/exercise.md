# 04 · Exercise: a toolbox of functions

## Dependencies

- Python ≥ 3.12, and `uv`: `curl -LsSf https://astral.sh/uv/install.sh | sh` (Linux), `brew install uv` (macOS)
- `pytest`: `uv add --dev pytest`

## Goal

Write, in `toolbox.py`, some functions that create functions. Versions of almost all of them exist in real libraries.

## Requirements

1. `compose(*functions)` returns a function that applies them from left to right. `compose(str.strip, str.upper, len)("  abc ")` is 3. Without functions, it returns the value as it is.

2. `make_counter(start=0, *, step=1)` returns a function that returns the next number each time. Two counters are independent.

3. `@memoize`, without using `functools.cache`:
   - the same call runs the function only once. `power(3)`, `power(3, 2)` and `power(base=3, exponent=2)` are the same if 2 is the default value. `inspect.signature` helps;
   - an error is not remembered. A result `None` is;
   - the name and the documentation of the function are kept, and `.cache` gives access to what is stored.

4. `@retry(times=3, *, on=Exception, wait=0.0, sleep=time.sleep)`: if the function fails with an error of the type `on`, or of one of them if it is a tuple, it tries again, up to `times` in total. It waits `wait` seconds, and twice as long each time. In the end, the last error goes out. Other errors go out at once. It can also be used as `@retry`, without parentheses.

5. `make_commands()` returns two functions, `command` and `run`:

   ```py
   command, run = make_commands()

   @command
   def greet(name, greeting="Hello"):
       """Say hello."""
       return f"{greeting}, {name}"
   ```

   | | |
   |---|---|
   | `run("greet Ana")` | `Hello, Ana` |
   | `run("greet")` | `greet: missing a required argument: 'name'` |
   | `run("sing")` | `unknown command: sing` |
   | `run("help")` | a line for each one: `greet(name, greeting='Hello'): Say hello.` |

   A function called `add_all` is the command `add-all`. `greet` can still be called as a normal function.

## How to check it

```console
$ cp -r /path/to/guides/python/04-functions-and-closures/solution/tests .
$ uv run python -m pytest -q
.............                                                            [100%]
13 passed in 0.12s
```

The reference is [`solution/toolbox.py`](solution/toolbox.py).

## Questions

1. Why does `retry` receive `sleep` as an argument? How would you test it otherwise?
2. With `memoize`, a program that runs for days uses more and more memory. What does `functools.lru_cache` do about it?
3. Decorate a function with `@memoize` and `@retry`. Does the order matter?
4. `run` checks the arguments with `bind` before calling. Why not simply catch the `TypeError` of the call?

## Stretch goals

- `run` passes only strings. Convert them with the annotations: in `def add(a: int, b: int)`, `inspect.signature` has them.
- Write `@timed`, which keeps how many times a function was called, and how long it took in total.
