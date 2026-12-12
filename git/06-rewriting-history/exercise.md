# 06 · Exercise: make the history presentable

## Dependencies

- `git` ≥ 2.40: `sudo apt install git` (Debian/Ubuntu), `sudo dnf install git` (Fedora), `brew install git` (macOS)
- An editor that Git can open: `git config --global core.editor nano`, or `"code --wait"`, for example

## Goal

Turn a branch with the traces of two days of work into five clean commits, and undo a published mistake without rewriting it.

## Setup

```console
$ /path/to/guides/git/06-rewriting-history/starter/setup.sh wordcount
Created wordcount.
$ cd wordcount
$ git log --graph --oneline --all
* 3c16af8 Print in colors
* a227cb7 Handle empty files
| * e9e4541 Tests and docs
| * 97ac16b debug, delete me
| * 41a38a1 fix
| * 2ba252a Add the printer
| * 7455425 Add the paser
|/  
* 7f45e07 Describe the project
* 5aed83e Add a license
* 9de51c6 Start the project
```

The tag `published` marks what is already on the server: **those commits must not change**. Look at each commit of `parser` with `git show`, and at `git status`, before starting.

## Requirements

1. On `parser`, reorganize the commits after `published`. The result, from oldest to newest:

   | Message | Contents |
   |---------|----------|
   | `Add the parser` | the parser, with the correction of the commit `fix` |
   | `Add the printer` | the printer, with the line that is still not committed |
   | `Add the tests` | only `tests.txt` |
   | `Document the usage` | only `usage.txt` |
   | `Handle empty files` | copied from the branch `empty-files`, without the other commit of that branch |

   `debug.txt` must not appear in any commit. Each commit changes exactly one file.

2. On `main`, the commit `Add a license` was a mistake, and it is published. Undo it.

Try to do the first part, without the last row, in a single interactive rebase.

## How to check it

```console
$ cd ..
$ /path/to/guides/git/06-rewriting-history/starter/check.sh wordcount
ok    the commits of parser
ok    parser starts at published
ok    'Add the parser' changes only parser.txt
ok    'Add the printer' changes only printer.txt
ok    'Add the tests' changes only tests.txt
ok    'Document the usage' changes only usage.txt
ok    'Handle empty files' changes only empty.txt
ok    the parser is right from its first commit
ok    the printer has both lines
ok    main adds one commit to published
ok    main has no LICENSE
ok    the branch empty-files did not change
ok    nothing is pending
All correct.
```

[`solution/solve.sh`](solution/solve.sh) does it without an editor. The list of commands that it gives to the rebase is the one that you would write.

## Questions

1. Which commits of `parser` have a new hash? And if you only drop `debug, delete me`, and leave the rest as it was?
2. After the rebase, is the old version of the branch still in the repository? Find it, and compare it with `git range-diff`.
3. What would happen in `main` if you used `git rebase -i` to drop `Add a license`, and then ran `git push`?
4. `git reset --soft published` and a new commit also leave a clean history. When would that be enough?

## Stretch goals

- Repeat the exercise with `git commit --fixup` and `--autosquash` for both corrections.
- Use `git rebase -x 'test ! -e debug.txt' published` on the original branch. Where does it stop?
- Revert the revert. How many commits does `main` have now, and is there a `LICENSE`?
