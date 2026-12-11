# 09 · Testing and documentation

## Goals

- Write unit tests, integration tests and documentation tests, and know what each one is for.
- Use the test attributes: `#[should_panic]`, `#[ignore]`, tests that return `Result`.
- Test properties over generated inputs with `proptest`.
- Run tests with `cargo test` and with `cargo nextest`.
- Write documentation with rustdoc: examples that are tests, intra-doc links, hidden lines.

## Three kinds of tests

| Kind | Where | Sees | For |
|------|-------|------|-----|
| Unit | `#[cfg(test)] mod tests` inside a module | private items too | the details of one module |
| Integration | `tests/*.rs`, each file a separate crate | the public API only | the crate as users see it, and the binaries |
| Doc | code blocks in `///` and `//!` comments | the public API | examples that must stay correct |

```rust
#[cfg(test)]                    // compiled only for `cargo test`
mod tests {
    use super::*;               // the parent module, private items included

    #[test]
    fn parses_every_part() {
        let ver = v("1.2.3-alpha.10.x-y+build.5");
        assert_eq!((ver.major, ver.minor, ver.patch), (1, 2, 3));
    }
}
```

`assert!`, `assert_eq!` and `assert_ne!` take an optional message with format arguments: `assert!(a < b, "{a} < {b}")`. Use one in loops over cases, so that the failure says which case failed.

Integration tests that share helpers put them in `tests/common/mod.rs`, and each test file declares `mod common;`. A `tests/common.rs` would be compiled and run as a test crate of its own.

Binaries are tested from integration tests through `env!("CARGO_BIN_EXE_<name>")`, the path Cargo gives to each binary of the package (exercise 01).

## Test attributes

```rust
#[test]
fn build_metadata_does_not_affect_precedence() -> Result<(), Error> {
    let a: Version = "1.0.0+a".parse()?;        // an Err fails the test, with the error
    ...
    Ok(())
}

#[test]
#[should_panic(expected = "bad test version \"1.0\"")]   // passes only if it panics with this text
fn helper_reports_bad_literals() { v("1.0"); }

#[test]
#[ignore = "slow: run with --ignored"]
fn ordering_is_a_total_order() { ... }
```

Ignored tests are listed, but not run. `cargo test -- --ignored` runs only them, and `--include-ignored` runs everything. Use it for tests that are slow, or that need a network or a database.

## Running tests

```sh
cargo test                          # everything: unit, integration, doc
cargo test caret                    # only tests whose name contains "caret"
cargo test --test cli               # one integration test file
cargo test --doc                    # only the documentation examples
cargo test -- --nocapture           # show println! output, even from passing tests
cargo test -- --test-threads=1      # one at a time (for tests that share a resource)
```

Arguments before `--` go to Cargo, and after it, to the test binary. Tests run **in parallel**, on several threads of one process. Tests that use the same file, port or environment variable must use unique names (here: the process id), or be serialized.

### `cargo nextest`

`cargo-nextest` is a faster test runner. It runs each test in its own process, in parallel, shows a timing for each, and summarizes at the end:

```console
$ cargo nextest run
        PASS [   0.009s] ( 9/18) semverlite::cli no_match_and_errors
        PASS [   0.030s] (16/18) semverlite::properties display_then_parse_round_trips
        ...
     Summary [   0.048s] 18 tests run: 18 passed, 1 skipped
$ cargo nextest run --run-ignored only
        PASS [   2.068s] (1/1) semverlite version::tests::ordering_is_a_total_order
```

One process per test isolates tests that change global state, and a test that crashes takes only itself down. It also retries flaky tests (`--retries 2`), and writes JUnit reports for CI. It does **not** run doc tests: run `cargo test --doc` as well.

## Property-based testing

Examples test the cases you thought of. A **property** is a statement that must hold for **every** input, and `proptest` checks it against hundreds of generated inputs:

```rust
proptest! {
    #[test]
    fn display_then_parse_round_trips(v in version()) {
        prop_assert_eq!(v.to_string().parse::<Version>().unwrap(), v);
    }

    #[test]
    fn ord_agrees_with_eq_and_is_antisymmetric(a in version(), b in version()) {
        prop_assert_eq!(a.cmp(&b) == std::cmp::Ordering::Equal, a == b);
        prop_assert_eq!(a.cmp(&b), b.cmp(&a).reverse());
    }

    #[test]
    fn parsing_never_panics(s in "\\PC{0,20}") {     // any 0 to 20 printable characters
        let _ = s.parse::<Version>();
    }
}
```

`version()` is a **strategy**: a description of how to generate random values, built from ranges, regular expressions and `prop_map`.

Good properties to look for:

- **round trips**: parse(display(x)) == x;
- **invariants**: `Ord` agrees with `Eq`, and sorting gives an ordered list;
- **a simpler model**: a fast algorithm agrees with a slow, obvious one;
- **no panics** on any input.

When a property fails, proptest **shrinks** the input to a minimal failing case. With a planted bug, where `Display` dropped build metadata of length 1:

```
Test failed: assertion failed: `(left == right)`
  left: `Version { major: 0, minor: 0, patch: 0, pre: [], build: "" }`,
 right: `Version { major: 0, minor: 0, patch: 0, pre: [], build: "-" }`
minimal failing input: v = Version { ... build: "-" }
```

The failing case is saved to `tests/properties.proptest-regressions` and tried first on every later run. Commit that file.

Generate the inputs a property needs, rather than generating anything and discarding most of it with `prop_assume!`. When the release-only property filtered random versions, proptest gave up with "Too many global rejects". A strategy that generates releases fixed it.

## Documentation

`///` documents the item that follows, and `//!` documents the enclosing module or crate. Both are Markdown:

````rust
/// Compares by semver precedence: build metadata is ignored, and a
/// pre-release is lower than the release it precedes.
///
/// ```
/// # use semverlite::Version;
/// let a: Version = "1.0.0+linux".parse().unwrap();
/// assert_eq!(a.cmp_precedence(&"1.0.0+mac".parse().unwrap()), std::cmp::Ordering::Equal);
/// ```
pub fn cmp_precedence(&self, other: &Version) -> Ordering
````

- Every code block is compiled and run as a test by `cargo test`. Documentation examples therefore cannot go out of date without a test failing.
- Lines starting with `# ` are compiled but **hidden** in the rendered page. Use them for `use` lines and for a `fn main() -> Result<...>` wrapper that lets the example use `?`.
- Code block attributes: `ignore` (not compiled), `no_run` (compiled, not run: examples that open network connections), `should_panic`, `compile_fail` (exercise 02), and `text` for anything that is not Rust.
- **Intra-doc links**: `` [`VersionReq::matches`] `` links to that item, and `cargo doc` fails with `-D warnings` if the target does not exist.
- `#![warn(missing_docs)]` reports every public item without documentation.
- `#![doc = include_str!("../README.md")]` uses the README as the crate's front page, so its examples are tested too.

`cargo doc --open` builds the documentation and opens it in a browser. `--document-private-items` includes the internals, which is useful for maintainers.

The conventional sections in a doc comment are `# Examples`, `# Errors` (when it returns an `Err`), `# Panics` and `# Safety` (for `unsafe` functions).

## Debugging tips

- **Run one test in the debugger.** `cargo test --no-run` builds the test binaries and prints their paths:

  ```console
  $ cargo test --no-run
    Executable unittests src/lib.rs (target/debug/deps/semverlite-<hash>)
    Executable tests/cli.rs (target/debug/deps/cli-<hash>)
  $ rust-gdb target/debug/deps/semverlite-<hash>
  (gdb) break semverlite::req::Comparator::matches_range
  (gdb) run req::tests::caret --exact
  (gdb) print *self
  $1 = semverlite::req::Comparator {op: semverlite::req::Op::Caret, major: core::option::Option<u64>::Some(1), ...}
  ```

  `--exact` runs only the test with exactly that name.
- **A test passes alone but fails with the others**: shared state, such as a file, a port, the current directory or an environment variable. Try `--test-threads=1`, or `cargo nextest`, which isolates each test in its own process.
- **See the output** of a passing test with `-- --nocapture`. Output from failing tests is always shown.
- **A proptest failure** prints the minimal input. Copy it into an ordinary `#[test]` to debug it step by step.

## Common pitfalls

- Tests that only check that no panic happened, with no `assert`.
- `assert!(a == b)` instead of `assert_eq!(a, b)`, which shows both values when it fails.
- Integration tests that write to fixed paths (`/tmp/test.txt`) and collide when run in parallel.
- Forgetting the doc tests when running `cargo nextest` in CI.
- Examples that `unwrap()` on visible lines, teaching users to do the same: hide a `fn main() -> Result` instead.
- Property tests that reject most of their inputs.

## Further reading

- *The Rust Programming Language*, chapter 11: Writing automated tests
- *The rustdoc book*: Documentation tests, Linking to items by name
- *The Cargo Book*: `cargo test`, Tests
- *The nextest book* (nexte.st)
- *Proptest book* (proptest-rs.github.io)
