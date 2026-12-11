# 10 · Error handling

## Goals

- Use exceptions correctly: what to throw, how to catch, `noexcept`, and what happens during unwinding.
- Give functions an **exception safety guarantee**: no-throw, strong or basic.
- Return errors as values with `std::optional` and `std::expected` (C++23), and chain them with the monadic operations.
- Choose between exceptions, `expected`, error codes and assertions.

## Four kinds of failure

| Situation | Example | Tool |
|-----------|---------|------|
| a bug: a broken precondition or invariant | index out of range, null where impossible | `assert`, contracts, terminate: do not "handle" bugs |
| an expected outcome, part of normal flow | a missing key, invalid user input, a parse error | `std::optional`, `std::expected` |
| an exceptional failure, far from where it can be handled | out of memory, a disk failure deep in a call tree, a constructor that cannot establish its invariant | exceptions |
| an operating system error | `open` failing with `ENOENT` | `std::error_code` / `std::system_error` |

## Exceptions

```cpp
double safe_sqrt(double x) {
    if (x < 0) throw std::domain_error("sqrt of a negative number");
    return std::sqrt(x);
}

try {
    use(safe_sqrt(v));
} catch (const std::domain_error &e) {   // the most specific handler first
    std::println(stderr, "{}", e.what());
} catch (const std::exception &e) {      // any standard exception
    std::println(stderr, "unexpected: {}", e.what());
    throw;                               // rethrow the same object (not `throw e;`, which slices)
}
```

- **Throw by value, catch by `const&`.** Catching by value copies the exception, and **slices** a derived exception down to the base class.
- Derive your exceptions from `std::exception`, usually from `std::runtime_error` or `std::logic_error`, so that a generic `catch (const std::exception&)` sees them. The solution's `ConfigError` derives from `std::runtime_error`, and carries the structured `Error` too.
- When an exception is thrown, the stack **unwinds**: every fully constructed local object is destroyed, in reverse order, up to the matching `catch`. That is why RAII (exercise 05) makes exceptions safe.
- If no handler matches, `std::terminate` is called, and the program aborts. Whether the stack is unwound first is implementation-defined.
- A function marked `noexcept` that lets an exception escape calls `std::terminate`. Destructors, move operations, `swap` and memory deallocation should be `noexcept`.
- Cost: on mainstream platforms, a `try` block costs nothing until something is thrown ("zero-cost" model); a throw is slow (microseconds). Do not use exceptions for ordinary control flow.

## Exception safety guarantees

Every function that can fail should promise one of these:

| Guarantee | Promise | Example |
|-----------|---------|---------|
| **no-throw** | never fails (`noexcept`) | destructors, `swap`, moves |
| **strong** | on failure, the state is as it was before the call ("commit or roll back") | `std::vector::push_back` (with `noexcept` moves), `apply_overrides` in the solution |
| **basic** | on failure, invariants hold and nothing leaks, but the state may have changed | most other operations |

The standard technique for the strong guarantee is to **do the work on a copy, then swap**:

```cpp
std::expected<void, Error> apply_overrides(Config &cfg, const std::vector<std::string> &overrides) {
    Config updated = cfg;                       // may throw: cfg untouched
    for (...) updated[key] = value;             // may fail: cfg untouched
    if (auto ok = to_settings(updated); !ok) return std::unexpected(ok.error());
    cfg.swap(updated);                          // noexcept: the commit point
    return {};
}
```

## `std::optional`: maybe a value

```cpp
std::optional<std::string_view> get(const Config &cfg, const std::string &key);

if (auto host = get(cfg, "server.host")) use(*host);
auto port = get(cfg, "server.port").value_or("80");
```

Use `std::optional` when the absence of a value needs no explanation: "not found" is the only failure. C++23 adds monadic operations: `opt.transform(f)`, `opt.and_then(f)`, `opt.or_else(f)`.

## `std::expected<T, E>`: a value or an error

```cpp
std::expected<int, Error> get_int(const Config &cfg, const std::string &key, int min, int max) {
    ...
    if (value < min || value > max)
        return std::unexpected(Error{ErrorKind::bad_value, 0, "..."});
    return value;
}

auto port = get_int(cfg, "server.port", 1, 65535);
if (!port) {
    std::println(stderr, "{}", port.error().describe());
    return 1;
}
use(*port);
```

- `has_value()` (or `explicit operator bool`), `*e` / `e.value()`, `e.error()`, `e.value_or(x)`, `e.error_or(x)`.
- `value()` on an error throws `std::bad_expected_access<E>`; `*e` on an error is undefined behavior.
- `std::expected<void, E>` reports success or an error, with no value.
- The error type is part of the signature: the caller cannot forget that the function can fail, and the compiler warns on an ignored result if you add `[[nodiscard]]`.

### Monadic chaining

Instead of an `if (!x) return std::unexpected(x.error());` after each step:

| Operation | Runs `f` when | `f` returns | Result |
|-----------|---------------|-------------|--------|
| `e.and_then(f)` | it has a value | an `expected<U, E>` | the result of `f`, or the original error |
| `e.transform(f)` | it has a value | a plain `U` | `expected<U, E>` |
| `e.or_else(f)` | it has an error | an `expected<T, E2>` | recovers from, or replaces, the error |
| `e.transform_error(f)` | it has an error | a plain `E2` | `expected<T, E2>` |

```cpp
auto settings = conf::load(path).and_then(conf::to_settings);   // load, then validate
```

The solution's `to_settings` chains `get_int(port)`, `get_bool(tls)` and an optional `get_int(workers)`: the first failure skips the rest, and comes out at the end.

## Error codes

The operating system reports failures as `errno` numbers. The standard library wraps them in `std::error_code` (a number plus a category), or throws `std::system_error`:

```cpp
std::error_code ec;
auto size = std::filesystem::file_size(path, ec);      // the non-throwing overload
if (ec == std::errc::no_such_file_or_directory) ...    // portable comparison
std::println("{}", ec.message());                      // "No such file or directory"

throw std::system_error(errno, std::generic_category(), path);   // exercise 05
```

## Choosing

- Library code that callers will handle locally (parsers, validators, lookups): `std::expected`.
- Errors that must cross many layers, or that happen in constructors and operators: exceptions.
- Offering both is common: `std::filesystem` has a throwing and an `error_code` overload of each function. The solution has `load(...).and_then(to_settings)` and `load_settings_or_throw`.
- Bugs: `assert(...)` (disabled by `-DNDEBUG`, which CMake's Release mode adds), or a check that calls `std::abort`.

## Debugging tips

```sh
# gdb                                   # lldb
catch throw                             breakpoint set -E c++       # stop where any exception is thrown
catch throw std::domain_error           (no type filter: break on the throw site instead)
catch catch                             breakpoint set -E c++ -h true -w false   # stop where it is caught
bt                                      bt                          # the throw site's stack
```

- An exception that terminates the program (`terminate called after throwing an instance of 'conf::ConfigError'`) leaves a core dump, if enabled. `gdb ./prog core`, then `bt`, shows where it was thrown. With `ulimit -c unlimited`, and on systemd, `coredumpctl gdb`.
- C++23's `std::stacktrace::current()` captures the current stack as a value; print it, or store it in an exception. With GCC 15 and Clang, link with `-lstdc++exp`:

  ```
     0#  f() at st.cpp:3
     1# main at st.cpp:4
  ```

- `-fno-exceptions` (common in embedded and game code) turns every `throw` into a compile error: libraries that report errors with `expected` still work.

## Common pitfalls

- `catch (std::exception e)`: by value, it slices. `catch (...)` without rethrowing hides bugs.
- `throw e;` inside a handler: throws a sliced copy; use `throw;`.
- Throwing from a destructor, or from a `noexcept` function.
- Returning error codes that nobody checks: mark functions `[[nodiscard]]`.
- Using exceptions for expected outcomes: "not found" in a lookup should not throw.
- `*opt` or `*expected` without checking: undefined behavior if empty.

## Further reading

- cppreference: *Exceptions*, `std::expected`, `std::optional`, `std::error_code`, `std::stacktrace`
- C++ Core Guidelines, section *E: Error handling*
- Herb Sutter, *Zero-overhead deterministic exceptions* (P0709): the trade-offs, explained
