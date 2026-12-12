# 01 · Exercise: tidy up the downloads

## Dependencies

- `bash` ≥ 5 and GNU coreutils: included in Linux. On macOS, `brew install bash coreutils`.
- `bats`, to check the result: `sudo apt install bats` (Debian/Ubuntu), `sudo dnf install bats` (Fedora), `brew install bats-core` (macOS)

## Goal

Organize a folder full of files with a dozen commands, using globs.

## Setup

```console
$ /path/to/guides/bash/01-shell-basics/starter/make-mess.sh downloads
Created downloads.
$ ls -A downloads
```

First do the work by hand, in the terminal, looking at the result of each command. Then put the commands in a script, `tidy.sh`, which receives the folder as its argument: `./tidy.sh downloads`. Delete the folder and create it again each time that you want to repeat.

## Requirements

1. Create the folders `photos`, `documents`, `archive`, and, in `projects`, the folders `alpha` and `beta`, each with a `src` and a `docs`. One command is enough.
2. Move the pictures (`.jpg`, `.JPG`, `.png`) to `photos`.
3. Move the reports from 2021 to 2023 to `archive`, and the others to `documents`.
4. Delete the two files with strange names, `-v.txt` and `what?.txt`, but not `what1.txt`.
5. Delete all the `.log` files, also in the subfolders.
6. Delete the hidden folder `.cache`.
7. The owner, and nobody else, can execute `run.sh`. Only the owner can read or change `private.txt`.
8. Write the list of what is at the top, with a `/` after the folders, to a file `listing.txt` in the same folder. The list must not include `listing.txt`.

Do not write the name of any picture or report.

## How to check it

The tests run your script on a new folder. Say where it is with `DIR`:

```console
$ DIR=~/scratch bats /path/to/guides/bash/01-shell-basics/solution/tidy.bats
tidy.bats
 ✓ the four pictures are in photos
 ✓ the reports are in their folders
 ✓ the strange files are gone, and what1.txt is not
 ✓ no .log is left, at any depth
 ✓ the cache is gone
 ✓ the projects have their folders
 ✓ the permissions
 ✓ listing.txt does not list itself

8 tests, 0 failures
```

Without `DIR`, they check [`solution/tidy.sh`](solution/tidy.sh).

## Questions

1. Run `rm -v.txt` and read the error. And what does `rm what?.txt` do, without quotes?
2. `echo *` and `ls` show the same names. Which program reads the folder in each case?
3. What does `mv *.jpg photos` do if there is no `.jpg`? And `mv *.jpg` with exactly two files, if you forget the folder?
4. Why does `ls > listing.txt` include `listing.txt`?

## Stretch goals

- Do step 5 with `find` and `-delete`.
- Order the photos by year, with `date -r FILE +%Y`. You will need the loops of exercise 05.
- Run `vimtutor`, or learn five more shortcuts of `less`.
