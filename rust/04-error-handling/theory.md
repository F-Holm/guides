# 04 · Error handling

## Goals

- Tell bugs (panics) apart from expected failures (`Result`).
- Propagate errors with `?`, and convert between error types.
- Design error types for a library: enums, `Display`, `source()`, with and without `thiserror`.
- Report errors in an application with `anyhow`: context, and the whole chain of causes.

## Two kinds of failure

| | Panic | `Result<T, E>` |
|---|---|---|
| For | bugs: a broken invariant, an index out of bounds, an `unwrap()` that "cannot" fail | expected failures: a missing file, bad input, a network error |
| What happens | unwinds the thread (or aborts the process), prints a message, exit status 101 | an ordinary value the caller must handle |
| Visible in the signature | no | yes |

```rust
let n: i32 = "42".parse().unwrap();                    // fine when the input is a literal
let port: u16 = text.parse().expect("port must be a number");
```
```
thread 'main' (130286) panicked at pan.rs:2:18:
port must be a number: ParseIntError { kind: InvalidDigit }
```

`unwrap()` and `expect()` turn an `Err` (or a `None`) into a panic. They belong in tests, in examples, and where a failure really is a bug. Prefer `expect`: its message says what was assumed. For input from users, files or the network, return a `Result`.

## `Result` and `?`

```rust
enum Result<T, E> { Ok(T), Err(E) }

fn load_into(&mut self, path: &Path) -> Result<(), ConfigError> {
    let text = std::fs::read_to_string(path).map_err(|source| ConfigError::Io {
        path: path.to_path_buf(),
        source,
    })?;
    self.parse_into(&text, path)
}
```

`expr?` means: if `expr` is `Err(e)`, return `Err(From::from(e))` from the current function; otherwise, unwrap the `Ok` value. It also works on `Option` in functions that return `Option`. The `From::from` call converts the error to the function's error type, if a `From` implementation exists.

The combinators let you work on a result without a `match`:

| Method | Does |
|--------|------|
| `map_err(f)` | changes the error: add context, or convert it |
| `ok_or(e)`, `ok_or_else(f)` | `Option` → `Result` |
| `.ok()` | `Result` → `Option`, dropping the error |
| `unwrap_or(d)`, `unwrap_or_default()`, `unwrap_or_else(f)` | a fallback value |
| `and_then(f)` | chains another fallible step |

`main` can return `Result<(), E>` where `E: Debug`. An `Err` prints `Error: {e:?}` and exits with status 1. For control over the message and the exit status, return `std::process::ExitCode`, as `confget` does.

## Designing error types for a library

A library's errors are part of its API. Callers need to:

1. **Show them**: `Display`, one level, without the cause (the convention is lower case, with no final period);
2. **Act on them**: an enum, so they can `match` on the variant (`GetError::Missing` → use a default);
3. **Find the cause**: `source()`, which returns the underlying error, still with its type.

Written by hand:

```rust
#[derive(Debug)]
pub enum GetError {
    Missing { key: String },
    Invalid { key: String, value: String, source: Box<dyn Error + Send + Sync> },
}

impl fmt::Display for GetError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            GetError::Missing { key } => write!(f, "`{key}` is not set"),
            GetError::Invalid { key, value, .. } => write!(f, "`{key}` has an invalid value {value:?}"),
        }
    }
}

impl Error for GetError {
    fn source(&self) -> Option<&(dyn Error + 'static)> {
        match self {
            GetError::Missing { .. } => None,
            GetError::Invalid { source, .. } => Some(source.as_ref()),
        }
    }
}
```

**`thiserror`** generates the same code from attributes:

```rust
#[derive(Debug, thiserror::Error)]
pub enum ConfigError {
    #[error("cannot read {}", path.display())]
    Io { path: PathBuf, #[source] source: std::io::Error },

    #[error("{}:{line}: {kind}", path.display())]
    Syntax { path: PathBuf, line: usize, kind: SyntaxError },

    #[error("{}:{line}: in included file", path.display())]
    Include { path: PathBuf, line: usize, #[source] source: Box<ConfigError> },
}
```

`#[from]` on a field also generates `impl From<io::Error> for ConfigError`, so `?` converts automatically. It is convenient, but the error then carries no context. A bare `io::Error` says "No such file or directory", not which file. Here `map_err` adds the path.

Do **not** put the source's message in your own `Display` (`"cannot read {path}: {source}"`) **and** return it from `source()`. Code that prints the whole chain would then show it twice.

`Box<dyn Error + Send + Sync>` holds an error of any type. `get::<T>` uses it for `T::Err`, which differs for every `T`. `Send + Sync` let the error cross threads (exercise 11).

## Errors in applications: `anyhow`

An application rarely matches on error variants: it reports them and exits. `anyhow::Error` holds any error, and adds context as it travels up:

```rust
use anyhow::{Context, Result, bail};

let config = Config::load(file).with_context(|| format!("loading configuration from {file}"))?;
bail!("unknown type `{other}`");                     // return Err(anyhow!(...))
```

`{:#}` prints the whole chain on one line, and `{:?}` (what `main` uses when it returns an `Err`) prints one cause per line:

```
confget: loading configuration from top.ini: top.ini:1: in included file: bad.ini:2: unterminated section header
```
```
Error: loading configuration from top.ini

Caused by:
    0: top.ini:1: in included file
    1: bad.ini:2: unterminated section header
```

The rule of thumb: **libraries** return specific error types (`thiserror`), so that callers can match on them. **Applications** use `anyhow`, and add context at each level where it is known.

## Errors keep their type

`source()` and `anyhow::Error` keep the original type, and `downcast_ref` recovers it:

```rust
let e = Config::load("/nonexistent/app.ini").unwrap_err();
let io = e.source().unwrap().downcast_ref::<std::io::Error>().unwrap();
assert_eq!(io.kind(), std::io::ErrorKind::NotFound);
```

## Debugging tips

- **`RUST_BACKTRACE=1`** prints a backtrace on panic. `RUST_BACKTRACE=full` adds addresses. `anyhow` also captures a backtrace when the variable is set, and `{:?}` prints it.
- **Stop at the panic in the debugger**, before the stack unwinds:

  ```console
  (gdb) break core::panicking::panic_fmt
  (gdb) run
  Breakpoint 1, core::panicking::panic_fmt () at library/core/src/panicking.rs:72
  (gdb) bt
  #0  core::panicking::panic_fmt () at library/core/src/panicking.rs:72
  #1  core::result::unwrap_failed () at library/core/src/result.rs:1867
  #2  core::result::Result<u16, core::num::error::ParseIntError>::expect<...> (self=..., msg="port must be ...")
  #3  pan::port (text="80a") at pan.rs:2
  #4  pan::main () at pan.rs:5
  ```

  `up 3` then shows the local variables of the frame that called `expect`. In lldb: `breakpoint set -n core::panicking::panic_fmt`.
- **Which error is it?** `{:?}` on an error shows its variant and fields: `Syntax { path: "bad.ini", line: 2, kind: UnterminatedSection }`. `{}` shows only the message.
- `cargo clippy -- -W clippy::unwrap_used` lists every `unwrap()`, to review before a release.

## Common pitfalls

- `unwrap()` on user input, files or the network.
- `Box<dyn Error>` (or `anyhow`) as a library's error type: callers can no longer match on the cause.
- `#[from]` everywhere, so that every `io::Error` arrives without saying which file.
- A `Display` that includes the source's text, and so prints it twice in a chain.
- `get_or`-style fallbacks that also swallow **invalid** values. A typo in a configuration file should be reported, not replaced by a default.
- Ignoring a `Result` with `let _ = ...` without a comment saying why.

## Further reading

- *The Rust Programming Language*, chapter 9: Error handling
- `std::error::Error`, `std::result::Result` (the method list)
- The `thiserror` and `anyhow` documentation (docs.rs)
- *Error Handling in Rust* (Andrew Gallant's blog post), an in-depth tour
