# 09 · Exercise: plumbing

## Dependencies

- `bash` ≥ 5, GNU coreutils and diffutils
- `bats`: `sudo apt install bats` (Debian/Ubuntu), `sudo dnf install bats` (Fedora), `brew install bash coreutils diffutils bats-core` (macOS)

## Goal

Write three scripts in which the difficulty is where each thing goes.

## Requirements

1. **`logged.sh LOG COMMAND...`** runs a command as if your script was not there: its stdout goes to stdout, its stderr to stderr, it can read stdin, and the exit code is the same. It also writes every line to `LOG`, with a label:

   ```console
   $ ./logged.sh log sh -c 'echo fine; echo problem >&2; exit 3' 2> /dev/null
   fine
   $ echo $?
   3
   $ sort log
   [err] problem
   [out] fine
   ```

   When `logged.sh` ends, the log is complete. If it cannot be written, the command does not run, and the code is 2. Do not use temporary files.

2. **`dirdiff.sh A B`** compares the files of two folders and their subfolders, sorted by name. Use `comm` and process substitution, with no temporary files. The code is 0 if they are equal, 1 if not, and 2 for wrong arguments:

   ```console
   $ ./dirdiff.sh a b
   + new folder/x
   - only a
   ! sub/changed
   ```

3. **`new-script.sh NAME DESCRIPTION`** creates an executable script, from a here document:

   ```console
   $ ./new-script.sh hello.sh 'says "hello" for $5'
   $ cat hello.sh
   #!/usr/bin/env bash
   # hello.sh: says "hello" for $5
   # Created by ana on 2026-12-12
   set -euo pipefail

   main() {
       echo "$0: $# arguments"
   }
   main "$@"
   ```

   It never overwrites a file that exists. Let the shell guarantee it, instead of checking first.

## How to check it

```console
$ DIR=~/scratch bats /path/to/guides/bash/09-redirection-and-pipes/solution/redirection.bats
redirection.bats
 ✓ logged: each output goes to its place, and the log has both
 ✓ logged: the exit code is that of the command
 ✓ logged: arguments with spaces, and stdin
 ✓ logged: when it ends, the log is complete
 ✓ logged: a log that cannot be written
 ✓ dirdiff
 ✓ dirdiff leaves no temporary files
 ✓ new-script: a script that works
 ✓ new-script never overwrites

9 tests, 0 failures
```

The references are in [`solution/`](solution).

## Questions

1. In `logged.sh`, draw where descriptors 1, 2 and 3 go at each point of the last line.
2. In the log, can a line of stderr appear before one of stdout that was written earlier? Why?
3. `./logged.sh log ls --color=auto` has no colours, and `ls --color=auto` does. How does `ls` know?
4. Write the same `logged.sh` with `> >(copy out) 2> >(copy err >&2)`. Which test fails sometimes, and why?

## Stretch goals

- Add the time to each line of the log.
- Let `dirdiff.sh` also compare the permissions.
