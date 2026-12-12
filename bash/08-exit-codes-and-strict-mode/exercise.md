# 08 · Exercise: publish everything, or nothing

## Dependencies

- `bash` ≥ 5
- `bats`: `sudo apt install bats` (Debian/Ubuntu), `sudo dnf install bats` (Fedora), `brew install bash bats-core` (macOS)

## Goal

Predict what strict mode does, and correct a script that says that everything went well when it did not.

## Requirements

1. **The quiz**. [`starter/quiz.txt`](starter/quiz.txt) has ten small programs. For each one, predict whether it prints `end`, **without running it**. Write the answers in `quiz-answers.txt`, one per line: `1 yes`.

2. **`publish.sh SOURCE DEST`**. Copy [`starter/publish.sh.txt`](starter/publish.sh.txt) and correct it. It converts each page `SOURCE/*.txt` into `DEST/*.html`, with the command in the variable `CONVERT`, which can have options, and puts `<p>` before each line.

   - if a page cannot be converted, the script fails, says why on stderr, and `DEST` **stays exactly as it was**. Nor does it print `Published`;
   - that some page has a `TODO` is normal, and that none has, too;
   - with other arguments than an existing folder and a destination that is not empty, the code is 2, and nothing is touched. If there are no pages, the code is 1;
   - the paths can be relative or absolute, and have spaces;
   - when it ends well, `DEST` only contains the new pages, and there are no temporary folders left.

   ```console
   $ ./publish.sh src site
   Published 2 pages, with 1 TODO
   $ CONVERT=nosuch ./publish.sh src site
   ./publish.sh: line 32: nosuch: command not found
   publish.sh: line 32: failed (127): sed 's/^/<p>/' > "$new/$name.html"
   ```

Before starting, list the ways in which the original can fail without anybody noticing. There are at least six.

## How to check it

```console
$ DIR=~/scratch bats /path/to/guides/bash/08-exit-codes-and-strict-mode/solution/strict.bats
strict.bats
 ✓ the quiz
 ✓ publishing
 ✓ publishing for the first time, with no TODO
 ✓ absolute paths, from another folder
 ✓ a page that cannot be converted
 ✓ a converter that cannot be executed
 ✓ a converter with options
 ✓ there are no pages
 ✓ wrong arguments never delete anything

9 tests, 0 failures
```

The references are [`solution/publish.sh`](solution/publish.sh) and [`solution/quiz-answers.txt`](solution/quiz-answers.txt).

## Questions

1. What does the original do if you call it as `./publish.sh src ""`? And as `./publish.sh wrong site`? (Think, and do not try.)
2. For each `no` of the quiz, write a version that prints `end`.
3. In the reference, between the two last `mv` there is an instant without `DEST`. Who could notice? How does a symbolic link solve it?
4. Why is the `ERR` trap not enough to leave `DEST` intact?

## Stretch goals

- Delete the temporary folder also when the script fails. (Exercise 12 has the tool.)
- Make `DEST` a symbolic link to `DEST-<date>`, and write `rollback.sh`, which goes back to the previous version.
