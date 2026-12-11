# 01 · Cargo basics

## Goals

- Install and update the toolchain with `rustup`, and know what `rustc` and `cargo` each do.
- Create, check, build, run and test a project with Cargo.
- Read and write `Cargo.toml`: package metadata, targets, profiles.
- Understand `Cargo.lock`, the `target/` directory and build scripts.

## The toolchain

| Tool | Does |
|------|------|
| `rustup` | installs and updates toolchains (`stable`, `beta`, `nightly`, or a pinned version) and their components (`clippy`, `rustfmt`, `rust-src`) |
| `rustc` | the compiler: one crate in, one binary or library out |
| `cargo` | the build system and package manager: calls `rustc` for every crate, in order, with the right flags |

```sh
rustup update                        # newest stable
rustup toolchain install 1.85        # a specific version, next to the others
cargo +1.85 build                    # use it once
rustup override set 1.85             # use it in this directory from now on
```

`rustc` works on its own, for a single file:

```console
$ rustc hello.rs && ./hello
hello
```

Real projects have many files, dependencies, tests and build settings. Nobody runs `rustc` by hand for those: Cargo does.

## A new project

```console
$ cargo new demo
    Creating binary (application) `demo` package
$ cd demo && cargo run
   Compiling demo v0.1.0 (/home/you/demo)
    Finished `dev` profile [unoptimized + debuginfo] target(s) in 0.17s
     Running `target/debug/demo`
Hello, world!
```

`cargo new` creates `Cargo.toml`, `src/main.rs`, and a git repository with a `.gitignore`, unless the directory is already inside one. `cargo new --lib` creates a library (`src/lib.rs`) instead.

The commands you will use every day:

| Command | Does |
|---------|------|
| `cargo check` | type-checks without generating code. Much faster than a build: use it while editing |
| `cargo build` / `cargo build --release` | builds with the `dev` / `release` profile |
| `cargo run -- ARGS` | builds and runs. Arguments after `--` go to your program |
| `cargo test` | builds and runs unit, integration and documentation tests |
| `cargo doc --open` | generates the documentation of the crate and its dependencies |
| `cargo fmt`, `cargo clippy` | formats the code, and runs the linter |
| `cargo clean` | deletes `target/` |

## The project layout

Cargo finds the targets by convention, without configuration:

```
Cargo.toml
Cargo.lock
build.rs              optional: the build script
src/
  lib.rs              the library crate (a package has at most one)
  main.rs             the binary with the package's name
  bin/buildinfo.rs    more binaries: `cargo run --bin buildinfo`
examples/overflow.rs  `cargo run --example overflow`
tests/cli.rs          integration tests: each file is a separate crate
benches/              benchmarks
```

A **package** is a directory with a `Cargo.toml`. It contains **crates**: a library, binaries, examples, tests. The binaries use the library like any other user would, through its public API: `use convert::{Unit, convert};`. Put the logic in `lib.rs`, so tests, examples and other binaries can use it, and keep `main.rs` thin: arguments in, output and exit status out.

## `Cargo.toml`

```toml
[package]
name = "convert"
version = "0.1.0"             # semantic versioning: MAJOR.MINOR.PATCH
edition = "2024"              # the language edition: 2015, 2018, 2021, 2024
rust-version = "1.85"         # the oldest compiler that can build it
default-run = "convert"       # which binary `cargo run` runs, when there are several

[dependencies]                # crates.io packages; see exercise 08
```

An **edition** is a set of opt-in language changes, such as new keywords or new lint defaults. Each crate picks its own, and crates of different editions link together freely. So a new edition never splits the ecosystem. `cargo fix --edition` migrates code to the next one.

## Profiles

A profile is a set of compiler settings. `cargo build` uses `dev`, and `--release` uses `release`:

| Setting | `dev` | `release` |
|---------|-------|-----------|
| `opt-level` | 0 | 3 |
| `debug` (debug info) | full | none |
| `debug-assertions` (`debug_assert!`, `cfg!(debug_assertions)`) | on | off |
| `overflow-checks` | on | off |
| `incremental` | on | off |

You can change them, and define your own profiles:

```toml
[profile.release]
lto = true              # link-time optimization: across crates, smaller and faster
codegen-units = 1       # slower to build, better optimized
strip = true            # no symbols in the binary
panic = "abort"         # no unwinding: smaller, but no catch_unwind and no destructors on panic

[profile.release-debug] # cargo build --profile release-debug
inherits = "release"
debug = true
strip = false
overflow-checks = true
```

The sizes of `convert`, built with each profile:

```
4610872 target/debug/convert
2366200 target/release-debug/convert
 354408 target/release/convert
```

**Profiles change behavior, not only speed.** Integer overflow panics in `dev`, and silently wraps in `release`:

```console
$ cargo run -q --example overflow -- 200 100
thread 'main' (118426) panicked at examples/overflow.rs:12:32:
attempt to add with overflow
$ cargo run -q --release --example overflow -- 200 100
200 + 100 = 44
wrapping_add:   44
checked_add:    None
saturating_add: 255
```

When wrapping is what you want, say so: `wrapping_add`. When overflow is possible, handle it: `checked_add` or `saturating_add`. Run the tests in both profiles (`cargo test` and `cargo test --release`).

## `target/` and `Cargo.lock`

`target/<profile>/` holds the binaries (`target/debug/convert`), plus `deps/` (every compiled crate), `build/` (build script output) and `incremental/` (the incremental compilation cache). It is a cache: never commit it, and `cargo clean` deletes it.

`Cargo.lock` records the **exact** version of every dependency, including indirect ones, so that every build of a commit uses the same code. Commit it. Since Rust 1.74, `cargo new` no longer ignores it for libraries either, and the Cargo Book recommends committing it by default. `Cargo.toml` says which versions are **allowed** (`serde = "1.0"` means `>=1.0.0, <2.0.0`). `Cargo.lock` says which ones are **used**. `cargo update` moves the lock to the newest allowed versions.

## Build scripts

If a package has a `build.rs`, Cargo compiles and runs it before compiling the crate. Build scripts generate code, compile C code (exercise 21), or detect system libraries. They talk to Cargo by printing lines:

```rust
println!("cargo::rustc-env=CONVERT_TARGET={}", std::env::var("TARGET").unwrap());
println!("cargo::rerun-if-changed=build.rs");   // otherwise, it reruns when any file in the package changes
```

The crate then reads the value at compile time: `env!("CONVERT_TARGET")`. Cargo also sets variables for the crate itself, such as `CARGO_PKG_NAME`, `CARGO_PKG_VERSION` and `CARGO_MANIFEST_DIR`, and, for integration tests, `CARGO_BIN_EXE_<name>`, the path of each binary.

One quirk: the `PROFILE` variable that build scripts see is only ever `debug` or `release`. With `--profile release-debug`, it says `release`.

## Debugging tips

- **What does Cargo actually run?** `cargo build -v` prints each `rustc` command line, with its flags:

  ```
  Running `rustc --crate-name convert --edition=2024 src/main.rs ... --crate-type bin
           -C embed-bitcode=no -C debuginfo=2 ...`
  ```

- `cargo build --timings` writes an HTML report of how long each crate took to build.
- `rustc --print cfg` lists the `cfg` values for your target (`target_os`, `target_arch`, ...).
- `RUST_BACKTRACE=1 cargo run` prints a backtrace when the program panics.
- **A build script misbehaves?** What it printed is in `target/debug/build/<package>-<hash>/output` (there are several such directories: one compiles the script, another runs it), and `cargo build -vv` shows it as it runs.
- Debug builds are what debuggers need: `rust-gdb target/debug/convert` or `rust-lldb target/debug/convert` (exercise 12). For a bug that only shows up when optimized, use a profile like `release-debug`: optimized, with debug info.

## Common pitfalls

- Benchmarking or timing a debug build: it can be 10 to 100 times slower.
- Testing only the `dev` profile, and shipping `release`, where overflow wraps.
- Putting all the logic in `main.rs`, where integration tests and other binaries cannot use it.
- Committing `target/`, or not committing `Cargo.lock`.
- Forgetting `cargo::rerun-if-changed` in a build script, so it reruns on every change.

## Further reading

- *The Cargo Book*: Getting started, Manifest format, Profiles, Build scripts, Environment variables
- *The rustup book*: Toolchains, Overrides
- *The Rust Edition Guide*
- `cargo help <command>`
