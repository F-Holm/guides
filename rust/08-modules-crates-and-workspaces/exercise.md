# 08 · Exercise: `kv`, a workspace with a library and a CLI

## Dependencies

- Rust ≥ 1.85 with `cargo`, `clippy` and `rustfmt` (see [exercise 01](../01-cargo-basics/exercise.md#dependencies))
- The crates `serde` and `serde_json`, which Cargo downloads

## Goal

Build a small key-value store as a **workspace** of two crates: a library, `kv-core`, with a deliberate module structure and an optional `json` feature, and a binary crate, `kv-cli`, that uses it. Share the version, edition, dependencies and lints at the workspace level, and check what a published crate would contain.

## Requirements

1. **The workspace**:
   - a root `Cargo.toml` with `members = ["crates/*"]`;
   - `[workspace.package]` holds the version, edition, rust-version, license and repository, and the members inherit them;
   - `[workspace.dependencies]` holds `kv-core` (path **and** version), `serde` and `serde_json`;
   - `[workspace.lints]` forbids `unsafe_code`, and warns on `missing_docs` and `clippy::unwrap_used`;
   - a `clippy.toml` allows `unwrap` in tests.
2. **`kv-core`'s modules**:
   - `lib.rs` declares the modules, and re-exports `Store` and `Error`, plus a `prelude`;
   - `store.rs` holds `Store` (private fields), with a private submodule `store/prefix.rs` whose `range` function is `pub(super)`. `with_prefix` uses a `BTreeMap` range, not a scan;
   - `codec.rs` is public: `encode_line` and `decode_line` for `key<TAB>value` lines, with `\\`, `\t` and `\n` escaped. The helper `escape` is `pub(crate)`;
   - `error.rs`: a `#[non_exhaustive]` `Error` with `Io`, `Decode { line, source }`, and `Json(...)` only with the `json` feature.
3. **`kv-core`'s behavior**:
   - `Store::load` treats a missing file as an empty store;
   - `Store::save` writes a temporary file, then renames it over the target;
   - the `json` feature enables the optional dependencies with `dep:`, and adds `to_json` and `from_json` in a module of their own, `json.rs`;
   - an example, `json_roundtrip`, with `required-features = ["json"]`.
4. **`kv-cli`**: a binary named `kv` (`[[bin]]`). Its own `json` feature, on by default, forwards to `kv-core/json`.
   - Commands: `kv FILE get KEY`, `set KEY VALUE`, `del KEY`, `list [PREFIX]`, `export` and `import` (JSON on stdin).
   - Without the feature, `export` and `import` print `built without the json feature`.
   - Errors show the error and its source: `kv: data.kv: line 2: expected key<TAB>value`.
5. **Tests**:
   - unit tests inside the modules (including the private `prefix` and `unescape`);
   - integration tests that use only the public API;
   - a CLI test.

   `cargo test --workspace` and `cargo test --workspace --no-default-features` both pass, and Clippy passes in both configurations.
6. `cargo package -p kv-core --list` lists the files that would be published, and nothing from `kv-cli`.

## Example

```console
$ kv data.kv set user:1 ada
$ kv data.kv set user:2 grace
$ kv data.kv set zone eu
$ kv data.kv list user:
user:1	ada
user:2	grace
$ kv data.kv export
{
  "user:1": "ada",
  "user:2": "grace",
  "zone": "eu"
}
$ cargo run -q -p kv-cli --no-default-features -- data.kv export
kv: built without the `json` feature
```

## How to test

```sh
cd solution
cargo test --workspace
cargo test --workspace --no-default-features
cargo clippy --workspace --all-targets --all-features -- -D warnings
cargo test -q -p kv-core --test files            # compare with --workspace: feature unification
cargo tree -e features -i kv-core
cargo package -p kv-core --list --allow-dirty
```

## Questions

1. Why does `cargo test -p kv-core` run one test fewer than `cargo test --workspace`? Which test, and which feature is responsible?
2. Make `escape` private (remove `pub(crate)`). Which module stops compiling? Then try to call `kv_core::codec::escape` from `kv-cli`, and read the error.
3. Add a variant to `Error`. Which code outside `kv-core` would break without `#[non_exhaustive]`?
4. Look at the `Cargo.toml` inside `target/package/kv-core-0.3.0.crate` (it is a `.tar.gz`). What happened to `version.workspace = true`?

## Stretch goals

- A third member, `kv-server`, which serves the store over TCP (exercise 14), reusing `codec` for the wire format.
- A `compression` feature that gzips the file with the `flate2` crate. Make sure every combination of `json` and `compression` builds (the `cargo-hack` tool automates this with `--feature-powerset`).
- Publish to a local registry, or check what is missing for crates.io with `cargo publish --dry-run`.
- Run `cargo-semver-checks` after renaming a public method, and read its report.
