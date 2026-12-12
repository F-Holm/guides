# Rust

A complete guide to Rust (edition 2024): the language, Cargo and the crates ecosystem, testing, debugging, async networking with tokio and axum, cryptography with RustCrypto, and TLS with rustls.

## Dependencies

| Tool | Used for |
|------|----------|
| `rustup` | installing and updating the toolchain |
| `cargo`, `rustc` | build system, package manager and compiler |
| `clippy`, `rustfmt` | linting and formatting |
| `gdb`, `lldb` (`rust-gdb`, `rust-lldb`) | debuggers with Rust pretty-printers |
| a C toolchain, `make`, `pkg-config` | linking, `aws-lc-rs` (19, 22), and the FFI exercise (21) |
| `valgrind` | leaks and invalid memory (10, 21) |
| `bindgen` (needs libclang), `cbindgen`, Miri (nightly) | the FFI exercise (21) |
| `cargo-nextest`, `cargo-audit`, `tokio-console` | faster tests, vulnerability checks, async debugging |
| `openssl` CLI, `curl`, `netcat`, `ss`, `xxd` | testing crypto output and servers |

Crates (tokio, axum, serde, clap, sha2, aes-gcm, ed25519-dalek, rustls, ...) are downloaded by Cargo; nothing to install by hand.

### Dev container (recommended)

This unit's [dev container](.devcontainer/devcontainer.json) has every tool above preinstalled, so your machine only needs Docker and VS Code (see [Dev containers](../README.md#dev-containers) in the root README):

1. Open `rust/rust.code-workspace` in VS Code (**File → Open Workspace from File**).
2. Run **Dev Containers: Reopen in Container** from the command palette. The first build takes a few minutes; later starts are quick.

Notes:

- The image is the official Rust dev container (Debian), plus gdb, lldb, valgrind, a nightly toolchain with Miri, `cargo-nextest`, `cargo-audit`, `tokio-console`, `bindgen` and `cbindgen`. Those five are compiled during the first build, which therefore takes several minutes.
- The workspace runs clippy on save, and has launch configurations for lldb (CodeLLDB, which builds the crate of the open file first) and gdb. rust-analyzer's **Debug** buttons above `main` and each test also work.

To install the tools on your own machine instead, follow the steps below.

### Install

**Debian / Ubuntu / WSL2**

```sh
sudo apt update
sudo apt install build-essential pkg-config gdb lldb valgrind libclang-dev openssl curl netcat-openbsd iproute2 xxd
curl --proto '=https' --tlsv1.2 -sSf https://sh.rustup.rs | sh
```

**Fedora**

```sh
sudo dnf install gcc make pkgconf-pkg-config gdb lldb valgrind clang-devel openssl curl nmap-ncat iproute vim-common
curl --proto '=https' --tlsv1.2 -sSf https://sh.rustup.rs | sh
```

**macOS** (Homebrew)

```sh
xcode-select --install          # linker and lldb
brew install rustup && rustup-init
```

**Components and tools** (all platforms)

```sh
rustup component add clippy rustfmt rust-src
cargo install cargo-nextest cargo-audit tokio-console bindgen-cli cbindgen
rustup toolchain install nightly --profile minimal -c miri -c rust-src    # next to stable, only for Miri
```

### Check your setup

```sh
rustc --version && cargo --version && cargo clippy --version
rust-gdb --version && rust-lldb --version
```

## Exercises

| # | Exercise | Topics |
|---|----------|--------|
| 01 | [Cargo basics](01-cargo-basics/theory.md) | `rustup` toolchains, `cargo new/check/build/run/test`, package layout, `Cargo.toml`, editions, profiles and overflow, `Cargo.lock`, build scripts |
| 02 | [Ownership and borrowing](02-ownership-and-borrowing/theory.md) | moves, `Copy` and `clone`, drops, `&` and `&mut` and their rule, slices and UTF-8, borrowing results from inputs, `compile_fail` tests of borrow errors |
| 03 | [Structs, enums and pattern matching](03-structs-enums-and-pattern-matching/theory.md) | structs, enums with data, recursive enums and `Box`, `Option` and niches, methods, exhaustive `match`, guards, `@`, slice patterns, let-else, let chains, derives |
| 04 | [Error handling](04-error-handling/theory.md) | panics vs `Result`, `?` and `From`, combinators, error enums by hand and with `thiserror`, `source()` chains, `anyhow` context, `downcast_ref`, stopping at a panic in gdb |
| 05 | [Traits and generics](05-traits-and-generics/theory.md) | traits with defaults, associated types and constants, the orphan rule and newtypes, bounds and `where`, monomorphization, `impl Trait`, `dyn Trait` and vtables, dyn compatibility, operator overloading |
| 06 | [Collections and iterators](06-collections-and-iterators/theory.md) | `Vec` growth, `HashMap` and the entry API, random iteration order, `BTreeMap`, `BinaryHeap` top-k, `VecDeque` windows, lazy adapters, `collect` into `Result`, closures and `Fn*`, a custom iterator |
| 07 | [Lifetimes](07-lifetimes/theory.md) | annotations and what they mean, elision rules, structs and enums that borrow, borrowing from the source vs from `self`, `use<'a>`, errors with lifetimes, `'static` and `T: 'a`, `Cow` |
| 08 | [Modules, crates and workspaces](08-modules-crates-and-workspaces/theory.md) | module files, `pub(crate)`/`pub(super)`, re-exports and preludes, `#[non_exhaustive]`, optional dependencies and `dep:` features, feature unification, workspace inheritance and lints, `cargo package`, semver |
| 09 | [Testing and documentation](09-testing-and-documentation/theory.md) | unit, integration and doc tests, `should_panic`, `ignore`, `Result` tests, `tests/common`, `cargo nextest`, property tests and shrinking with `proptest`, rustdoc examples, hidden lines, intra-doc links |
| 10 | [Smart pointers](10-smart-pointers/theory.md) | `Box` for recursive types and `dyn`, `Rc`, `Weak` parents, `Cell` and `RefCell` borrow panics, cycles and leaks, `Arc` and `Send` |
| 11 | [Concurrency](11-concurrency/theory.md) | `spawn` and `scope`, `move`, `Send`/`Sync`, channels and a thread pool, `Mutex` poisoning, atomics, contention measured, rayon, deadlocks in gdb |
| 12 | [Debugging](12-debugging/theory.md) | panics and `RUST_BACKTRACE`, `dbg!`, rust-gdb and rust-lldb on panics, overflow, `RefCell`, deadlocks and tests, core dumps with `panic = "abort"` |
| 13 | [Async with tokio](13-async-with-tokio/theory.md) | futures and the runtime, tasks and `JoinSet`, `select!` and cancellation, timeouts, `Semaphore`, channels, async traits, paused-time tests, `tracing`, tokio-console |
| 14 | [TCP with the standard library](14-tcp-with-std/theory.md) | `TcpListener`/`TcpStream`, framing with length prefixes, `read_exact` and buffering, timeouts, half-close and resets, thread per connection, graceful shutdown, `nc`/`ss` |
| 15 | [tokio server](15-tokio-server/theory.md) | a pub/sub broker: a task per connection, `Framed`/`LinesCodec`, `select!` per connection, `broadcast` fan-out and lagging, slow consumers, limits, `CancellationToken`/`TaskTracker` shutdown, load testing |
| 16 | [HTTP with axum](16-http-with-axum/theory.md) | a URL shortener: routing, extractors, JSON with serde, `IntoResponse` errors and custom extractors, `from_fn` middleware, tower-http layers (trace, request id, timeout, body limit), `oneshot` tests |
| 17 | [Serialization with serde](17-serialization-with-serde/theory.md) | a configuration converter: derives and attributes, enum representations, `with` modules, a hand-written `Visitor`, a `Serializer` for environment variables, borrowing, JSON/TOML/postcard |
| 18 | [Cryptography with RustCrypto](18-cryptography-with-rustcrypto/theory.md) | file encryption and signing: `sha2`, `hmac`, constant-time comparison, `aes-gcm` in chunks (STREAM), `argon2`, `ed25519-dalek` with PEM keys, `zeroize`, checks against OpenSSL |
| 19 | [TLS with rustls](19-tls-with-rustls/theory.md) | private notes over mutual TLS: a development CA with `rcgen`, `tokio-rustls` server and client, client certificates as identities, ALPN, `close_notify`, reading handshake errors |
| 20 | [CLIs with clap](20-clis-with-clap/theory.md) | a JSON Lines query tool: derive, subcommands, `FromStr` and `ValueEnum` arguments, exit codes, pipes and colors, `anyhow`, completions, `assert_cmd` and `trycmd` tests |
| 21 | [unsafe and FFI](21-unsafe-and-ffi/theory.md) | raw pointers and invariants, a C library with `cc` and `bindgen`, safe wrappers, callbacks and panics, a Rust library for C with `cbindgen`, Miri, AddressSanitizer, gdb across languages |
| 22 | [Capstone](22-capstone-tls-chat/theory.md) | a multi-room chat over mutual TLS: a hub without I/O, one task as its owner, limited queues and slow clients, graceful shutdown, tests at four levels, load testing |
