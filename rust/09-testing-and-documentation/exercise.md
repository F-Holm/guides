# 09 · Exercise: `semverlite`, semantic versions with every kind of test

## Dependencies

- Rust ≥ 1.85 with `cargo`, `clippy` and `rustfmt` (see [exercise 01](../01-cargo-basics/exercise.md#dependencies))
- `cargo-nextest`: `cargo install --locked cargo-nextest` (preinstalled in the dev container)
- The crate `proptest` (a dev-dependency, which Cargo downloads)
- `rust-gdb` for the debugging part (`sudo apt install gdb`)

## Goal

Implement semantic version numbers and Cargo-style version requirements. Then test them in every way this exercise teaches:

- unit tests of the private details, and integration tests of the public API and the binary;
- documentation examples that are tests;
- an ignored exhaustive test;
- property tests that find the cases you did not think of.

## Requirements

1. **`Version { major, minor, patch, pre: Vec<Identifier>, build }`**, with `enum Identifier { Numeric(u64), Alpha(String) }`:
   - `FromStr` follows [semver.org](https://semver.org): no leading zeros in numbers, non-empty identifiers made of `[0-9A-Za-z-]`, and a distinct error reason for each mistake;
   - `Display` round-trips;
   - `cmp_precedence` implements semver's section 11, ignoring build metadata;
   - `Ord` uses precedence, and then the build metadata as a tie-break, so that it agrees with `Eq`.
2. **`VersionReq`**: comma-separated comparators, which must all match.
   - Operators: `=`, `>`, `>=`, `<`, `<=`, `~` and `^`; a bare version means `^`.
   - Partial versions are allowed (`^1.2`, `<2`), and so are wildcards (`*`, `1.*`, `1.2.x`).
   - The pre-release rule: a pre-release version matches only if a comparator names the same `MAJOR.MINOR.PATCH` with a pre-release.
3. **`max_satisfying(&[Version], &VersionReq) -> Option<&Version>`**.
4. **`semcheck [--max] REQ [VERSION...]`**:
   - prints the matching versions, sorted, taken from the arguments or from stdin, one per line;
   - `--max` prints only the highest;
   - exit status: 0 when something matches, 1 when nothing does, 2 on errors.
5. **Tests**:
   - **unit tests** in each module: every parse error, semver.org's precedence list (with `windows(2)`), each operator, wildcards and pre-releases. Include one test that returns `Result`, one `#[should_panic(expected = ...)]` test, and one `#[ignore]`d test that checks that `Ord` is a total order over a few thousand versions;
   - **integration tests** of `semcheck`, with the helper in `tests/common/mod.rs`;
   - **property tests** with `proptest`:
     - the display/parse round trip;
     - `Ord` agrees with `Eq`, and is antisymmetric;
     - a release is above its pre-releases;
     - `^X.Y.Z` matches exactly what it should;
     - parsing never panics.

     Configure the failure persistence for a file in `tests/`.
6. **Documentation**:
   - `#![warn(missing_docs)]` with every public item documented;
   - a crate-level example that uses `?` with hidden lines;
   - at least one intra-doc link;
   - `RUSTDOCFLAGS="-D warnings" cargo doc` passes.

## Example

```console
$ printf '1.2.0\n1.10.0\n2.0.0\n1.11.0-beta.1\n0.9.0\n' | semcheck '^1.2'
1.2.0
1.10.0
$ semcheck --max '>=1.0.0-beta' 1.0.0-alpha 1.0.0-rc.1 0.5.0
1.0.0-rc.1
$ semcheck '>=1.*'
semcheck: invalid version ">=1.*": a wildcard with an operator
```

## How to test

```sh
cd solution
cargo test                            # unit, integration, property and doc tests
cargo nextest run && cargo test --doc
cargo nextest run --run-ignored only  # the slow exhaustive test
RUSTDOCFLAGS="-D warnings" cargo doc --open
```

Then plant a bug, such as making `Display` skip one-character build metadata. Run the property tests, and read the minimal failing input. Look at `tests/properties.proptest-regressions`, then remove the bug.

## Questions

1. Derive `PartialOrd` and `Ord` on `Version` instead of writing them. Which tests fail, and why is the derived order wrong for semver?
2. Why does `Ord` compare the build metadata at all, when semver says to ignore it? Which property test would fail without it, and what goes wrong in a `BTreeSet<Version>`?
3. The first version of the caret property used `prop_assume!` to skip pre-releases, and proptest gave up. Why, and what is the general lesson?
4. `cargo nextest run` reports fewer tests than `cargo test`. Which ones are missing?

## Stretch goals

- Compare with the real `semver` crate: a property test that parses random requirements with both crates and checks that they agree on random versions (a "differential" test).
- Measure test coverage with `cargo llvm-cov` (`cargo install cargo-llvm-cov`). Which lines do the unit tests miss and the property tests reach?
- `Version::bump(Part)`, with the semver rules for pre-releases, documented with `# Examples` and `# Panics` sections.
- A fuzz target with `cargo fuzz` (nightly) for `Version::from_str`.
