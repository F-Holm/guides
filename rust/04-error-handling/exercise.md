# 04 · Exercise: `settings`, configuration files with precise errors

## Dependencies

- Rust ≥ 1.85 with `cargo`, `clippy` and `rustfmt` (see [exercise 01](../01-cargo-basics/exercise.md#dependencies))
- The crates `thiserror` 2 and `anyhow` 1, which Cargo downloads (`cargo add thiserror anyhow`)

## Goal

Write a library that loads INI-like configuration files, and a command line tool that reads values from them. Every error must say what went wrong and where, and keep its cause, so the tool can print the whole chain.

## Requirements

1. **The format**:
   - `key = value` lines, `[section]` headers (keys become `section.key`), and `#` comments, except inside double quotes;
   - values may be quoted (`host = "0.0.0.0"`);
   - `include = other.ini` (before any section) loads another file, relative to the including file. Later values override earlier ones;
   - a key set twice **in the same file** is an error.
2. **`ConfigError`**, written with `thiserror`:
   - `Io { path, source: io::Error }`;
   - `Syntax { path, line, kind: SyntaxError }`, where `SyntaxError` is an enum (`NotAnEntry`, `UnterminatedSection`, `EmptyKey`, `DuplicateKey { key }`);
   - `Include { path, line, source: Box<ConfigError> }` for an error in an included file;
   - `IncludeCycle { chain }`, displayed as `include cycle: a.ini -> b.ini -> a.ini`.
3. **`GetError`**, written **by hand** (`Display`, `Error::source`): `Missing { key }` and `Invalid { key, value, source: Box<dyn Error + Send + Sync> }`.
4. **`Config`**:
   - `load(path)` and `parse(text, path)`;
   - `get_str(key) -> Option<&str>`;
   - `get::<T: FromStr>(key) -> Result<T, GetError>`, where the parse error becomes the `source`;
   - `get_or(key, default)`, which falls back only on `Missing`, never on `Invalid`;
   - `keys()`.
5. **`chain(&dyn Error) -> String`**: joins an error and its sources with `: `.
6. **`confget FILE [KEY [str|int|uint|float|bool]]`**:
   - uses `anyhow`, with `.with_context()` on loading, and `bail!` for usage errors;
   - prints all keys when no `KEY` is given;
   - errors: `confget: {e:#}` on stderr, exit status 1.
7. **Tests**:
   - every syntax error with its line;
   - includes, an error inside an include, and a cycle;
   - `downcast_ref` to the `io::Error` and to the `ParseIntError` behind an error;
   - CLI tests in a temporary directory that is removed even when a test fails (`Drop`).

## Example

```console
$ cat app.ini
include = common.ini
[server]
port = 8080
host = "0.0.0.0"
$ confget app.ini server.port uint
8080
$ confget app.ini server.host int
confget: `server.host` has an invalid value "0.0.0.0": invalid digit found in string
$ confget top.ini
confget: loading configuration from top.ini: top.ini:1: in included file: bad.ini:2: unterminated section header
$ confget c1.ini
confget: loading configuration from c1.ini: include cycle: c1.ini -> c2.ini -> c1.ini
```

## How to test

```sh
cd solution
cargo test
cargo clippy --all-targets -- -D warnings
cargo clippy -- -W clippy::unwrap_used          # where could the library panic?
```

## Questions

1. Replace the `map_err` in `load_into` with `#[from] std::io::Error` and a plain `?`. What does the missing-file message become?
2. Why does `get` require `T::Err: Error + Send + Sync + 'static`? Remove each bound in turn, and read the compiler's complaint. Which one does `downcast_ref` need?
3. When should `confget` exit with a panic (status 101) rather than an error (status 1)?
4. Change `main` to return `anyhow::Result<()>`. What does the output look like now, and why might a tool prefer `ExitCode`?

## Stretch goals

- Environment overrides: `APP_SERVER__PORT=9000` overrides `server.port`, with an error that names the variable when the value is invalid.
- A `validate` mode that reports **all** syntax errors in a file instead of stopping at the first one (`Vec<ConfigError>`).
- Report the column too, and print the line with a caret, as in exercise 03.
- Compare with a real format: parse the same data as TOML with the `toml` crate and `serde` (exercise 17), and compare the error messages.
