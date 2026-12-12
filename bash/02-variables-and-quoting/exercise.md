# 02 · Exercise: fix the quotes

## Dependencies

- `bash` ≥ 5
- `shellcheck` and `bats`: `sudo apt install shellcheck bats` (Debian/Ubuntu), `sudo dnf install ShellCheck bats` (Fedora), `brew install bash shellcheck bats-core` (macOS)

## Goal

Correct a script that somebody wrote, and tested only with easy names.

## Setup

Copy [`starter/label.sh.txt`](starter/label.sh.txt) to your scratch folder as `label.sh`, and make it executable. Do not run it as root: one of its mistakes makes it write in `/`.

## Requirements

`label.sh DEST TITLE FILE...` has to:

1. create the folder `DEST`, if it does not exist;
2. copy each file there with the title and a `_` before its name: `summer_a.txt`;
3. write `DEST/index.txt`, with the title in the first line, and then the names of the files in `DEST`. The index does not list itself;
4. print these two lines:

   ```console
   $ ./label.sh "my  out" "two   words" in/a.txt
   two   words: 1 files
   It's done. The price is $5 for each.
   ```

Any character can appear in the names, the folder and the title: spaces, `*`, `?`, quotes.

First find the mistakes by reading. Write down what each one does, and with which values. There are more than ten. Then run `shellcheck label.sh`, and compare.

## How to check it

```console
$ DIR=~/scratch bats /path/to/guides/bash/02-variables-and-quoting/solution/label.bats
label.bats
 ✓ a simple case
 ✓ the last line of the output
 ✓ a name with a space
 ✓ a name that looks like a pattern
 ✓ a folder and a title with several spaces
 ✓ a title with a star
 ✓ the index has the title and the files, and not itself

7 tests, 0 failures
```

The reference is [`solution/label.sh`](solution/label.sh).

## Questions

1. Which mistakes does shellcheck not find?
2. What does `$title_$name` contain, and why?
3. The script has `echo It's done...` near the end. Where does Bash report the error, and why there?
4. What changes if you replace `"$@"` with `"$*"`?
5. Write a command that creates a file called `it's "new" $5 *.txt`, and another that deletes it.

## Stretch goals

- Let the script refuse to overwrite files that exist in `DEST`.
- Test it with a name that contains a newline: `$'two\nlines.txt'`. Which part is wrong, and does it have a solution?
