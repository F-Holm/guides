# 02 · Exercise: `textstat`, text statistics without copies

## Dependencies

- Rust ≥ 1.85 with `cargo`, `clippy` and `rustfmt` (see [exercise 01](../01-cargo-basics/exercise.md#dependencies))
- `rust-gdb` or `rust-lldb` for the debugging part (`sudo apt install gdb lldb`)

## Goal

Write a library and a command line tool that compute statistics on text, where almost every result **borrows** from the input instead of copying it. Then write down the borrow checker's errors as tests that must fail to compile.

## Requirements

1. In `src/lib.rs`:
   - `words(text: &str) -> Vec<&str>`: runs of letters, digits and apostrophes. Each word is a slice of `text`. Add a unit test that checks that a word's `as_ptr()` points into `text`;
   - `longest_line(text: &str) -> Option<&str>`: counted in characters, the first one wins a tie;
   - `frequencies<'a>(words: &[&'a str]) -> Vec<(&'a str, usize)>`: most frequent first, then alphabetical. Use a `HashMap<&str, usize>`, whose keys borrow from the input;
   - `truncate_chars(s: &str, max: usize) -> &str`: at most `max` **characters**, never splitting a UTF-8 character;
   - `capitalize_words(s: &mut String)`: changes the caller's string in place;
   - `unique_lines(lines: Vec<String>) -> Vec<String>`: takes ownership, and moves each kept line into the result, without copying it;
   - `struct Stats<'a> { lines, words, longest: Option<&'a str>, top: Vec<(&'a str, usize)> }` and `stats(text: &str, top: usize) -> Stats<'_>`.
2. `src/main.rs`: `textstat [FILE...]` reads the files (or stdin) into **one** `String`, lower-cases it once, and prints the line and word counts, the longest line (truncated to 60 characters, `{:?}`) and the 5 most frequent words. Errors: `textstat: <path>: <error>`, and exit status 1.
3. `src/borrow_errors.rs`: one `compile_fail` documentation test for each of E0382, E0499, E0502, E0505, E0515 and E0507, each with a sentence explaining it, and the fix. Check each snippet with `rustc` to make sure it fails with exactly that error.
4. `examples/drops.rs`: a type with a `Drop` that prints, showing:
   - the drop order of locals;
   - a move into a function;
   - a borrow;
   - an assignment over a value;
   - a `Vec`'s elements;
   - the end of `main`.
5. `tests/cli.rs`: stdin, several files, a missing file.
6. `cargo clippy --all-targets -- -D warnings` passes with **no** `.clone()` other than the one `unique_lines` needs.

## Example

```console
$ printf 'The cat.\nthe CAT and the dog\n' | cargo run -q
lines: 2
words: 7
longest line: "the cat and the dog"
     3 the
     2 cat
     1 and
     1 dog
$ cargo run -q -- /nonexistent
textstat: /nonexistent: No such file or directory (os error 2)
$ cargo run -q --example drops
1. locals drop in reverse order of declaration
  drop b
  drop a
...
```

## How to test

```sh
cd solution
cargo test                   # unit, integration and doc tests, including the compile_fail ones
cargo test --doc borrow_errors
cargo clippy --all-targets -- -D warnings
cargo run -q -- ../theory.md ../exercise.md
```

## Questions

1. In `main.rs`, move `let lower = text.to_lowercase();` into a block that ends before the `println!`s. What does the compiler say, and why is it right?
2. `frequencies` takes `&[&'a str]` and returns `Vec<(&'a str, usize)>`. Why does the result borrow from the **text**, and not from the slice of words? (Exercise 07 covers lifetimes in depth.)
3. Why does `unique_lines` need one `clone()`? Write a version that needs none, by sorting first (`sort` + `dedup`). What does it change in the output?
4. Change the E0499 snippet so that it compiles, with `split_at_mut`.

## Stretch goals

- `words` returning `impl Iterator<Item = &str>` instead of a `Vec`, so nothing is allocated.
- `normalize(word: &str) -> Cow<'_, str>`: borrows when the word is already lower case, and allocates only when it is not.
- A `--top N` option, and a `--min-length N` option.
- Read a large file (a book from Project Gutenberg), and compare `/usr/bin/time -v` peak memory with a version that stores an owned `String` per word.
