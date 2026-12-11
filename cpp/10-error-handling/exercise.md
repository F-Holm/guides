# 10 · Exercise: a configuration validator

## Dependencies

- `g++` ≥ 14 or `clang++` ≥ 19 (C++23 `std::expected` with monadic operations), `make` or `cmake`

```sh
sudo apt install build-essential clang cmake ninja-build     # Debian/Ubuntu
sudo dnf install gcc-c++ clang cmake ninja-build             # Fedora
xcode-select --install && brew install cmake ninja           # macOS
```

## Goal

Parse and validate INI-style server configuration files, reporting every failure as a value with a precise message. Offer an exception-based API next to it, and give the override function the strong exception guarantee.

## Requirements

1. **`conf::parse(text)`** → `std::expected<Config, Error>`, where `Config` maps `section.key` to a value:
   - blank lines, `#` and `;` comments, `[section]` headers, and `key = value` with surrounding spaces trimmed (also `\r`);
   - keys and section names use `[a-z0-9_-]`;
   - the first problem wins: a syntax error or a duplicate key, with its line number.
2. **`Error`**: a kind (`io`, `syntax`, `duplicate_key`, `missing_key`, `bad_value`), a line number (0 when not tied to a line), and a message. `describe()` gives `line 3: syntax error: expected 'key = value'`, or `missing key: server.host`.
3. **`load(path)`** reads a file, reporting an `io` error with `strerror(errno)`.
4. Typed getters:
   - `get` → `std::optional<std::string_view>`;
   - `get_int(key, min, max)` → `std::expected<int, Error>`, which distinguishes missing, not an integer (`std::from_chars`, whole string) and out of range;
   - `get_bool(key, fallback)` accepts true/yes/on and false/no/off.
5. **`to_settings(cfg)`** builds `Settings {host, port, tls, workers}`:
   - `server.host` is required and non-empty;
   - `server.port` is required, in 1–65535;
   - `server.tls` is optional (default false);
   - `server.workers` is optional, in 1–256 (default 1).

   Write it as a chain of `transform`/`and_then`.
6. **`load_settings_or_throw(path)`** throws `ConfigError` (derived from `std::runtime_error`, carrying the `Error`).
7. **`apply_overrides(cfg, {"key=value", ...})`** → `std::expected<void, Error>`, with the strong guarantee: if any override is malformed or makes the settings invalid, `cfg` is unchanged.
8. **`confcheck [-o key=value]... FILE...`** prints `FILE: ok: host:port tls=... workers=...` or `FILE: <error>` on stderr, for each file. The exit status is the worst seen: 0 valid, 1 invalid, 2 unreadable (or usage).
9. Tests: unit tests for every error path, the exception API and the strong guarantee; `tests/cli.sh` checks the output and the status for each sample file in `tests/configs/`.

## Example

```
$ cd tests/configs
$ ../../build/release/confcheck good.conf syntax.conf range.conf nope.conf
good.conf: ok: example.org:8443 tls=true workers=8
syntax.conf: line 3: syntax error: expected 'key = value'
range.conf: bad value: server.port: 70000 is not in [1, 65535]
nope.conf: I/O error: nope.conf: No such file or directory
$ echo $?
2
$ ../../build/release/confcheck -o server.port=9000 -o server.tls=on minimal.conf
minimal.conf: ok: localhost:9000 tls=true workers=1
```

## How to test

```sh
make test && make MODE=asan CXX=clang++ test
make debug && gdb -ex 'catch throw' -ex run --args ./build/debug/test_conf    # see each throw site
```

## Stretch goals

- Collect **all** errors instead of stopping at the first: `std::expected<Config, std::vector<Error>>`.
- Add a `std::stacktrace` to `ConfigError`, captured where it is thrown, and print it in `confcheck --debug` (link with `-lstdc++exp`).
- Write `get<T>(cfg, key)` as a template for `int`, `bool`, `double` and `std::string`, using `if constexpr`.
- Compile the library with `-fno-exceptions` (without `load_settings_or_throw`). What else has to change?
