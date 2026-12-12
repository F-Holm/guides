# 13 · Exercise: two command lines

## Dependencies

- `bash` ≥ 5, `tar`, `gzip`
- `bats`: `sudo apt install bats` (Debian/Ubuntu), `sudo dnf install bats` (Fedora), `brew install bash bats-core` (macOS)

## Goal

Write a command with long options, parsed by hand, and another with subcommands and `getopts`.

## Requirements

1. **`pack.sh [OPTION]... FILE...`** creates a `.tar.gz`:

   ```
     -o, --output FILE     the archive (default: archive.tar.gz)
     -l, --level N         compression, from 1 to 9 (default: 6)
     -x, --exclude PATTERN leave out what matches; it can be repeated
     -n, --dry-run         print the command, and do not run it
     -v, --verbose         say what it does; twice, more
     -h, --help            this help
   ```

   - it accepts `-o FILE`, `-oFILE`, `--output FILE`, `--output=FILE`, and short options together, `-vn`;
   - options can come after files, and `--` ends them;
   - wrong uses print a message that starts with `pack.sh: ` on stderr, and the code is 2: unknown options, values that are missing, wrong or left over (`--verbose=yes`), and no files;
   - without `-v`, it prints nothing. What `-v` says goes to stderr;
   - the command of `--dry-run` can be pasted in a terminal, also when there are spaces:

   ```console
   $ ./pack.sh -nvl9 --exclude='*.log' d "my file"
   'tar' '--create' '--file' 'archive.tar.gz' '--use-compress-program' 'gzip -9' '--exclude' '*.log' '--' 'd' 'my file'
   $ ./pack.sh --color d
   pack.sh: unknown option: --color
   Try 'pack.sh --help'.
   ```

2. **`notes.sh COMMAND`** keeps notes in the file `$NOTES_FILE`, or in `~/.notes`:

   ```console
   $ ./notes.sh add buy milk
   $ ./notes.sh add -t work "call   Ana"
   $ ./notes.sh list
     1 buy milk
     2 call   Ana [work]
   $ ./notes.sh list -rn 1
     2 call   Ana [work]
   $ ./notes.sh rm 1
   ```

   `list` has `-t TAG` (only that tag), `-n N` (at most `N`) and `-r` (the newest first). The numbers are those of the complete list. Wrong uses print a message and the help on stderr, with the code 2. A note that does not exist is not a wrong use: the code is 1.

## How to check it

```console
$ DIR=~/scratch bats /path/to/guides/bash/13-argument-parsing/solution/arguments.bats
arguments.bats
 ✓ pack: the defaults
 ✓ pack: all the ways of writing an option
 ✓ pack: options after the files, repeated ones, and values with =
 ✓ pack: short options together
 ✓ pack: --dry-run does nothing, and prints a command that can be pasted
 ✓ pack: -- ends the options
 ✓ pack: help goes to stdout
 ✓ pack: wrong uses have the code 2, a message on stderr, and no archive
 ✓ notes: add, list and rm
 ✓ notes: list -n and -r
 ✓ notes: no notes yet
 ✓ notes: wrong uses

12 tests, 0 failures
```

The references are [`solution/pack.sh`](solution/pack.sh) and [`solution/notes.sh`](solution/notes.sh).

## Questions

1. What does `pack.sh -l9o x.tgz d` mean? Who takes the `9o`? What does `tar` do in the same case?
2. Why does the help go to stdout when it is asked for, and to stderr when there is a mistake?
3. `notes.sh add -t work -- -t is an option`: what does `--` do here?
4. Remove `local OPTIND` from `notes.sh`. When would it matter?

## Stretch goals

- Complete the options with Tab: `complete -W "--output --level --exclude" pack.sh`, and then a function with `complete -F`.
- Write `notes.sh edit N`, which opens `$EDITOR`.
- Use `getopt` in `pack.sh`. How many lines do you save?
