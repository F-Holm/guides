# 08 · Modules, crates and workspaces

## Goals

- Split a crate into modules and files, and control what is visible where.
- Design a public API with re-exports, and keep the internal layout free to change.
- Add dependencies, optional dependencies and features, and understand how features combine.
- Organize several crates as a workspace that shares settings, dependencies and lints.
- Know what publishing a crate involves.

## Packages, crates, modules

- A **package** is a directory with a `Cargo.toml`.
- A **crate** is one unit of compilation: the library (`src/lib.rs`) or a binary (`src/main.rs`). A package has at most one library, and any number of binaries.
- **Modules** organize the code inside a crate. They form a tree whose root is `lib.rs` or `main.rs`.

```rust
// src/lib.rs
mod error;          // loads src/error.rs
mod store;          // loads src/store.rs, which declares `mod prefix;` -> src/store/prefix.rs
pub mod codec;      // loads src/codec.rs, and makes it visible outside the crate

#[cfg(feature = "json")]
mod json;           // compiled only when the feature is enabled

mod tests { ... }   // a module can also be written inline
```

A module is a file only because a `mod` declaration names it: files that no `mod` points to are not compiled at all. The older layout `src/store/mod.rs` also works. Prefer `src/store.rs` next to a `src/store/` directory, so that editor tabs do not all say `mod.rs`.

Paths inside a crate start at `crate::` (the root), `super::` (the parent) or `self::`, or use a name brought in with `use`.

## Visibility

Everything is **private by default**: visible in the module where it is defined, and in that module's children.

| Written | Visible in |
|---------|-----------|
| (nothing) | this module and its children |
| `pub(super)` | the parent module too |
| `pub(crate)` | the whole crate, but not other crates |
| `pub` | everywhere this item can be reached |

```rust
pub(super) fn range(...)       // store/prefix.rs: only store.rs needs it
pub(crate) fn escape(...)      // codec.rs: used across the crate, not part of the API
pub(crate) entries: BTreeMap<String, String>,   // a Store field that json.rs needs
```

The compiler enforces this:

```
error[E0603]: function `escape` is private
 3 |     println!("{}", kv_core::codec::escape("x"));
   |                                    ^^^^^^ private function
note: the function `escape` is defined here
51 | pub(crate) fn escape(s: &str) -> String {
```

Struct **fields** have their own visibility. A struct with private fields can only be created through its functions (`Store::new()`), so it can keep its invariants. Its representation can also change without breaking users.

`#[non_exhaustive]` on a public enum forces users to add a `_` arm when they match on it. New variants can then be added without a breaking change.

## Designing the public API: re-exports

```rust
pub use error::Error;          // kv_core::Error
pub use store::Store;          // kv_core::Store, while the module `store` stays private

pub mod prelude {              // use kv_core::prelude::*;
    pub use crate::{Error, Store};
}
```

Users see a flat, stable set of names. You can split, merge or rename the internal modules freely, as long as the re-exports stay. Run `cargo doc --open` to see the API exactly as users see it.

An `impl` block can live in any module of the crate that defines the type. `json.rs` adds `Store::to_json` only when the feature is on.

## Dependencies

```toml
[dependencies]
serde_json = "1"                                   # crates.io: ">=1.0.0, <2.0.0"
kv-core = { path = "../kv-core", version = "0.3" } # a local crate (version: used when published)
rand = { git = "https://github.com/rust-random/rand", tag = "0.9.0" }

[dev-dependencies]                                 # only for tests, examples and benchmarks
[build-dependencies]                               # only for build.rs
```

`cargo add serde_json`, `cargo remove ...`, `cargo update` and `cargo tree` manage them. A version requirement like `"1.2"` means "1.2.0 or any later compatible version": Cargo follows semantic versioning, where only a new major version (or a new minor one, before 1.0) may break code.

## Features

Features are named, **additive** compile-time options:

```toml
[features]
default = []
json = ["dep:serde", "dep:serde_json"]      # enables two optional dependencies

[dependencies]
serde = { version = "1", optional = true }
serde_json = { version = "1", optional = true }
```

In the code, `#[cfg(feature = "json")]` includes an item, a module, a variant or a match arm only when the feature is on. `cfg!(feature = "json")` is the same test as a `bool` expression.

```sh
cargo build --features json
cargo build --no-default-features
cargo build --all-features
```

A crate that depends on another can turn its features on: `kv-cli`'s `json = ["kv-core/json"]` forwards its own feature.

**Features are unified.** When several crates in a build depend on `kv-core`, it is compiled **once**, with the union of all the features any of them asked for. In this workspace, `kv-core`'s own JSON test runs or not depending on what else is being built:

```console
$ cargo test -q -p kv-core --test files
test result: ok. 2 passed; ...
$ cargo test -q --workspace --test files       # kv-cli is built too, and it enables kv-core/json
test result: ok. 3 passed; ...
```

That is why features must be **additive**: enabling one must never remove or change an API. Code that compiles without a feature must still compile with it. Test the combinations that matter: `--no-default-features`, the defaults, and `--all-features`. `cargo tree` explains where a feature comes from:

```console
$ cargo tree -e features -i kv-core
kv-core v0.3.0 (.../crates/kv-core)
├── kv-core feature "default" (command-line)
│   └── kv-cli v0.3.0 (.../crates/kv-cli)
└── kv-core feature "json"
    └── kv-cli feature "json" (*)
```

## Workspaces

A workspace is a set of packages that are built together:

```toml
# Cargo.toml at the root
[workspace]
members = ["crates/*"]
resolver = "3"

[workspace.package]                  # inherited with `version.workspace = true`
version = "0.3.0"
edition = "2024"

[workspace.dependencies]             # one version for everyone: `serde.workspace = true`
serde = "1"

[workspace.lints.rust]               # inherited with `[lints] workspace = true`
unsafe_code = "forbid"
[workspace.lints.clippy]
unwrap_used = "warn"
```

All the members share **one `Cargo.lock`** and **one `target/`** directory, so each dependency is built once. Commands take `-p` to select a package, or `--workspace` for all of them:

```sh
cargo build -p kv-cli
cargo test --workspace
cargo run -p kv-core --example json_roundtrip --features json
```

`clippy.toml` at the root configures Clippy for every member. Here, `allow-unwrap-in-tests = true` keeps the workspace-wide `unwrap_used` lint out of the tests.

Split a project into several crates when parts have different dependencies (the library should not depend on the CLI's argument parser), when they are reused separately, or to compile in parallel and only rebuild what changed.

## Publishing

`cargo publish` uploads a crate to crates.io. A published version is permanent: it can be "yanked" (hidden from new resolutions), but never deleted or replaced. Before publishing:

- fill in `description`, `license`, `repository`, `keywords` and `categories`. Set `publish = false` on crates that must never be published, like `kv-cli`;
- check what would be uploaded:

  ```console
  $ cargo package -p kv-core --list
  Cargo.lock
  Cargo.toml
  Cargo.toml.orig
  examples/json_roundtrip.rs
  src/codec.rs
  ...
  ```

  The packaged `Cargo.toml` is rewritten: the `workspace = true` fields are replaced by their values. A path dependency must also have a `version`, which is what the published crate depends on;
- respect semantic versioning: removing or renaming anything public, adding a required trait method, or adding a field to a struct whose fields are all public (users may build it with a struct literal) is a **breaking** change. The `cargo-semver-checks` tool detects many of these.

## Debugging tips

- **"unresolved import"** (E0432) or **"is private"** (E0603): follow the path from `crate::` down. Every module on the way must be visible from where you are. The compiler's note shows where the item is defined, and its visibility.
- **A `cfg` item is missing**: `cargo build -v` shows the `--cfg 'feature="json"'` flags passed to `rustc`. rust-analyzer greys out code whose `cfg` is off.
- **Which version of a dependency, and why?** `cargo tree -i serde` shows who depends on it. `cargo tree -d` lists crates compiled in two versions, which bloats builds.
- **Different behavior in `cargo test -p x` and `cargo test --workspace`**: feature unification. Compare `cargo tree -e features` in both cases.
- `cargo metadata --format-version 1` prints the whole workspace as JSON, for scripts.

## Common pitfalls

- A file that no `mod` declaration names: it is silently not compiled.
- `pub` on everything. Every public item is a promise to keep it working. Start private, and use `pub(crate)` for internal sharing.
- Features that remove things (`no_std = []` that hides functions), or that conflict with each other. Unification will combine them.
- Testing only the default features.
- Path dependencies without a `version`, which cannot be published.
- Different versions of the same dependency in different members: use `[workspace.dependencies]`.

## Further reading

- *The Rust Programming Language*, chapters 7 (packages, crates and modules) and 14 (Cargo and crates.io)
- *The Cargo Book*: Features (including "Feature unification"), Workspaces, Publishing on crates.io, SemVer compatibility
- *The Rust Reference*: Visibility and privacy
- *Rust API Guidelines*
