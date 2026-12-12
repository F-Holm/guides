# 20 · Command-line programs with clap

## Goals

- Describe a command line with types, and let clap derive the parser, the help and the errors.
- Use subcommands, shared options, environment variables, enumerations and your own types in arguments.
- Behave like a good Unix program: exit codes, standard streams, pipes, colors.
- Report errors with `anyhow`.
- Test the program from outside, including its documentation.

## A parser from a struct

```rust
use clap::Parser;

/// Query JSON Lines files                  <- the first line of the help
#[derive(Debug, Parser)]
#[command(version)]                      // --version, from Cargo.toml
struct Cli {
    /// Files to read                       <- the argument's help
    files: Vec<PathBuf>,                 // positional, zero or more
    /// Stop after this many matches
    #[arg(short = 'n', long)]
    limit: Option<u64>,                  // -n 5, --limit 5, --limit=5
    #[arg(short, long)]
    quiet: bool,                         // a flag
}

fn main() {
    let cli = Cli::parse();              // on --help, --version or an error: prints, and exits
}
```

The type says how many values are needed:

| Type | Meaning |
|------|---------|
| `T` | required |
| `Option<T>` | optional |
| `Vec<T>` | zero or more |
| `bool` | a flag, with no value |
| `u8` with `#[arg(action = ArgAction::Count)]` | `-v`, `-vv`, `-vvv` |

Useful attributes of `#[arg(...)]`:

| Attribute | Effect |
|-----------|--------|
| `short`, `long`, `long = "where"` | the names; without them, the argument is positional |
| `default_value_t = 4`, `default_value = "x"` | a value when it is missing |
| `env = "JL_COLOR"` | take it from the environment (feature `env`) |
| `value_name = "FILE"` | the placeholder in the help |
| `value_delimiter = ','` | `-f a,b` is two values |
| `conflicts_with = "strict"`, `requires = "x"` | relations between arguments |
| `global = true` | also accepted after the subcommand |
| `value_parser = value_parser!(u64).range(1..)` | validation |

The order of precedence is: argument, environment variable, default.

## Subcommands and shared options

```rust
#[derive(Subcommand)]
enum Command {
    /// Print the lines that match every filter
    Grep(Grep),                          // a struct that derives Args
    /// Print a shell's completion script
    Completions { shell: clap_complete::Shell },
}

#[derive(Args)]
struct Count {
    #[arg(short, long)]
    by: String,
    #[command(flatten)]                  // the same group of options in several subcommands
    selection: Selection,
}
```

`main` is then a `match` on the enum, and the compiler checks that no subcommand is forgotten.

## Your own types in arguments

Any type with `FromStr` works, if its error can be displayed. The parser's job is done once, at the edge, and the rest of the program receives a `Filter`, not a string that it must interpret again:

```rust
impl FromStr for Filter {
    type Err = String;
    fn from_str(s: &str) -> Result<Filter, String> { ... }
}
#[arg(short = 'w', long = "where")]
filters: Vec<Filter>,
```

```console
$ jl grep -w level app.jsonl
error: invalid value 'level' for '--where <FILTER>': expected KEY=VALUE, or one of != < <= > >=
```

For a closed set of values, derive `ValueEnum`. The help and the errors then list them:

```
error: invalid value 'xml' for '--output <OUTPUT>'
  [possible values: json, logfmt, tsv]
```

## Behaving well

### Exit codes

Scripts depend on them. By convention 0 is success, and clap exits with 2 for usage errors. Tools that search follow `grep`: 0 if something matched, 1 if nothing did, 2 for errors. Return an `ExitCode` from `main`:

```rust
fn main() -> ExitCode {
    let cli = Cli::parse();
    match run(&cli) {
        Ok(code) => code,
        Err(e) => { eprintln!("jl: {e:#}"); ExitCode::from(2) }
    }
}
```

Avoid `std::process::exit` in the middle of the program: it runs no destructors, so a `BufWriter` loses what it holds.

### Streams

- **Results go to standard output, and everything else to standard error**, so that `jl ... > file` and `jl ... | sort` receive only data.
- With no files, or with `-`, read standard input.
- Standard output flushes at every newline, even when it goes to a file. Wrap it in a `BufWriter`. Printing 300,000 lines took 0.16 s instead of 0.51 s. Call `flush()?` at the end, because dropping a `BufWriter` ignores errors.

### Broken pipes

`jl grep big.jsonl | head -1` closes the pipe while the program is writing. Rust ignores the signal that would end a C program there, so the write returns an error of kind `BrokenPipe`, and `println!` **panics** on it. Use `writeln!(out, ...)?`, and treat that error as success.

### Colors

Use them only on a terminal. `anstream` decides, and also obeys the conventional `NO_COLOR` and `CLICOLOR_FORCE` variables. The program always writes the codes, and the stream removes them if they are not wanted:

```rust
let out = AutoStream::new(io::stdout().lock(), choice);
writeln!(out, "{KEY}{value}{KEY:#}")?;       // a style from anstyle, and its reset
```

## Errors with `anyhow`

In a library, callers need an error type that they can match on (exercise 04). In a program, most errors only end up as a message. `anyhow::Error` holds any of them, and `context` says what the program was trying to do:

```rust
let file = File::open(path).with_context(|| format!("cannot open {}", path.display()))?;
if strict { bail!("{place}: {problem}"); }
```

```
jl: cannot open no-such-file: No such file or directory (os error 2)
```

`{e}` prints only the outermost message, `{e:#}` the whole chain on one line, and `{e:?}` the chain with a backtrace if `RUST_BACKTRACE=1`. `e.downcast_ref::<io::Error>()` recovers the original.

## Completions

`clap_complete` writes the script from the same definition:

```sh
jl completions bash > ~/.local/share/bash-completion/completions/jl
```

`clap_mangen` does the same for manual pages.

## Testing

- **The definition**: `Cli::command().debug_assert()` finds repeated flags and impossible defaults. Without this test, they panic only when someone uses that subcommand, and only in debug builds.
- **The parser**: `Cli::try_parse_from(["jl", "grep", "-n", "0"])` returns the error instead of exiting, and `kind()` classifies it.
- **The program**, with `assert_cmd`:

  ```rust
  Command::cargo_bin("jl")?.args(["grep", "-w", "level=fatal", LOG]).assert().code(1).stdout("");
  ```

  Remove environment variables that could change the result.
- **The examples in the documentation**, with `trycmd`. It runs each `console` block of a Markdown file, and compares the output and the exit code:

  ````md
  ```console
  $ jl gerp
  ? 2
  error: unrecognized subcommand 'gerp'
  ...
  ```
  ````

  After an intended change, `TRYCMD=overwrite cargo test` rewrites the files. Review the result with `git diff`. A snapshot of `--help` also shows every change to the interface in code review.

Keep `main` small. Functions that receive `&mut impl Write` can be tested without a process.

## Debugging tips

- `dbg!(&cli)` right after `parse()`: deriving `Debug` on the arguments shows what clap understood.
- With `cargo run`, the program's arguments go after `--`: `cargo run -- grep --help`.
- Check the shell's part: `printf '<%s>\n' -w ms>10` shows that `>10` was a redirection. Quote filters that have `<`, `>` or `!`.
- `echo $?` right after the command, or `echo "${PIPESTATUS[@]}"` for a pipeline.

## Common pitfalls

- Progress messages or warnings on standard output.
- Exiting with 0 after an error.
- An optional positional argument before a required one, or two `Vec` positionals: clap cannot tell them apart.
- `-w key value` with two values where `key=value` is clearer.
- Renaming an option without keeping the old name as an `alias`: scripts depend on it.
- Secrets as arguments, which `ps` shows to everybody. Use standard input, a file, or the environment.

## Further reading

- docs.rs: `clap`, in particular `_derive::_tutorial` and `_derive` (the reference)
- *Command Line Applications in Rust*, rust-cli.github.io/book
- *Command Line Interface Guidelines*, clig.dev
- docs.rs: `assert_cmd`, `trycmd`, `anyhow`
