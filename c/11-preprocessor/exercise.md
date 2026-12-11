# 11 · Exercise: logging, error tables and generic printing

## Dependencies

- `make` or `cmake`, and `gcc` or `clang` (see the [C README](../README.md#install))

## Goal

Build a few reusable, macro-based utilities, the kind that appear in almost every C codebase.

## Requirements

1. **Logging** (`include/log.h`):
   - `LOG_DEBUG(...)`, `LOG_INFO(...)`, `LOG_WARN(...)` and `LOG_ERROR(...)` take a `printf`-style format and arguments (including none at all: `LOG_INFO("started")` must compile cleanly under `-Wpedantic`).
   - Each line has the form `[LEVEL] file.c:42 func(): message`.
   - The minimum level is chosen **at compile time** with `-DLOG_LEVEL=n` (0 = debug … 3 = error; default 1). Disabled levels must produce **no code**: their arguments are not evaluated. Prove it with a side effect, like `LOG_DEBUG("%d", counter++)`.
   - `-DLOG_COLOR` adds ANSI colors to the level names.
   - `LOG_ERRNO(msg)` logs at error level and appends `: <strerror(errno)>`.
2. **Error codes** (X-macro, `include/errors.def`): a list of `X(NAME, "message")` entries generates:
   - `enum app_error { APP_OK, APP_E_<NAME>, ..., APP_ERROR_COUNT }` (`APP_OK` comes first and is not in the list).
   - `const char *app_strerror(enum app_error e)`, implemented with a designated-initializer table indexed by the enum, plus a bounds check.
   - A `static_assert` that the table has exactly `APP_ERROR_COUNT` entries.
3. **Generic printing**: `print_any(x)` uses `_Generic` to print `int`, `long`, `double`, `bool`, `char *` and `const char *` values, each in its own format. `type_name(x)` returns the type's name as a string.
4. **Utility macros**: `ARRAY_LEN(a)`, `STR(x)`/`XSTR(x)`, and `VERSION_STRING` built from `VERSION_MAJOR`, `VERSION_MINOR` and `VERSION_PATCH` with stringizing (the result is `"1.4.2"`).
5. `main.c` exercises all of the above, and prints the build's `LOG_LEVEL`, compiler (GCC or Clang, with its version, from the predefined macros) and `__STDC_VERSION__`.
6. The Makefile accepts `LOG_LEVEL=n` and `COLOR=1`, and the CMakeLists.txt has the matching cache variables `LOG_LEVEL` and `LOG_COLOR`.

## Example

```
$ make LOG_LEVEL=0 && ./build/release/macrolab
[INFO]  main.c:12 main(): macrolab 1.4.2 (gcc 15.2.0, C 201710)
[DEBUG] main.c:13 main(): log level 0, counter = 0
counter = 1
...
$ make clean && make && ./build/release/macrolab 2>&1 | grep -E 'DEBUG|counter'
counter = 0                                                      # LOG_DEBUG compiled out
```

## How to test

```sh
gcc -E -P -Iinclude src/main.c | grep -A3 'enum app_error'     # the expanded X-macro
make clean && make LOG_LEVEL=0 && ./build/release/macrolab
make clean && make LOG_LEVEL=3 COLOR=1 && ./build/release/macrolab
cmake -S . -B build-cmake -DLOG_LEVEL=0 -DLOG_COLOR=ON && cmake --build build-cmake && ./build-cmake/macrolab
```

## Stretch goals

- Add `CHECK(expr)`: if `expr` is false, log the stringized expression with its file and line, then `abort()`.
- Make the X-macro also generate an `app_error_name()` function that returns `"E_NOT_FOUND"` and similar names.
- Write `MIN(a, b)` without double evaluation using GCC's statement expressions and `__typeof__`. Then explain why it is not portable.
