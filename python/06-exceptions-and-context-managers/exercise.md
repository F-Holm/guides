# 06 · Exercise: fail well

## Dependencies

- Python ≥ 3.12, and `uv`: `curl -LsSf https://astral.sh/uv/install.sh | sh` (Linux), `brew install uv` (macOS)
- `pytest`: `uv add --dev pytest`

## Goal

Write a reader of settings with useful errors, and four context managers.

## Requirements

In `settings.py`:

1. `load(path)` reads lines `name = value`, and returns a dict. Empty lines and those that start with `#` are skipped. The names are `port` (`int`), `host` (`str`), `debug` (`yes` or `no`) and `timeout` (`float`). A value can contain `=`.
2. If there are wrong lines, it raises **one** `ExceptionGroup` with a `LineError` for each one. The text is `line 3: unknown name: color`, `.number` has the 3, and `__cause__`, the original `ValueError`.
3. If the file cannot be read, it raises a `SettingsError`, whose cause is the `OSError`. `LineError` is also a `SettingsError`.

In `managers.py`:

4. `atomic_write(path)` gives a file to write to. When the block ends well, it replaces `path`, at once, and keeps its permissions. If it fails, **also with Ctrl-C**, `path` does not change, and no other file is left.
5. `Timer()` leaves in `.seconds` the duration of the block, also if it fails.
6. `ignore(*types)` stops those errors, and the ones that inherit from them, and keeps in `.error` the one that it stopped, or `None`.
7. `transaction(data)` undoes all the changes of a dict or a list if the block fails, at any depth. The error goes on. The object is the same one, and not a copy. They can be nested.

## How to check it

```console
$ cp -r /path/to/guides/python/06-exceptions-and-context-managers/solution/tests .
$ uv run python -m pytest -q
.............                                                            [100%]
13 passed in 0.09s
```

The references are [`solution/settings.py`](solution/settings.py) and [`solution/managers.py`](solution/managers.py).

## Questions

1. `atomic_write` catches `BaseException`. Why is it right here, and almost never elsewhere?
2. Why is the temporary file in the folder of `path`, and not in `/tmp`?
3. Which of the four could be written with only `contextlib.suppress`, or with `try`/`finally`?
4. `transaction` copies everything at the start. What would you do with a dict of a gigabyte?

## Stretch goals

- Let `Timer` also work as a decorator, with `contextlib.ContextDecorator`.
- Let `load` suggest the right name: `unknown name: prot. Did you mean port?` (`difflib.get_close_matches`).
