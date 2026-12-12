# 11 · Exercise: many at the same time

## Dependencies

- `bash` ≥ 5.1
- `flock`, from util-linux: included in Linux. On macOS, `brew install flock`
- `bats`: `sudo apt install bats` (Debian/Ubuntu), `sudo dnf install bats` (Fedora), `brew install bash bats-core` (macOS)

## Goal

Write a pool of processes, a time limit and a counter that can be shared.

## Requirements

1. **`pool.sh N COMMAND [ARGUMENT]...`** reads items from stdin, one per line, and runs the command once for each, with the item as the last argument:

   ```console
   $ printf '%s\n' 3 1 2 | ./pool.sh 3 sh -c 'sleep "0.$1"; echo "done $1"' _
   done 3
   done 1
   done 2
   ```

   - there are never more than `N` running. When one ends, another starts at once, without waiting for the rest;
   - the output of each is printed in a block, in the order of the **items**, as soon as it is its turn. The same for stderr;
   - at the end, it lists the failures on stderr, `pool.sh: failed (5): ITEM`, and the exit code is 1 if there was any;
   - an item is a single argument, with any characters. The commands do not read stdin;
   - no temporary files are left.

2. **`limit.sh SECONDS COMMAND...`**, without using `timeout`:
   - if the command ends in time, its exit code is the result, immediately;
   - if not, it sends TERM. One second later, if it is still alive, it sends KILL. The code is 124;
   - the command receives stdin, and no process is left over in any case.

3. **`counter.sh FILE`** adds one to the number in the file, and prints the new one. If 60 run at the same time, they print the numbers from 1 to 60, without repetitions.

## How to check it

```console
$ DIR=~/scratch bats /path/to/guides/bash/11-processes-and-job-control/solution/processes.bats
processes.bats
 ✓ pool: the results are in order, although the processes are not
 ✓ pool: the items are one argument, whatever they contain
 ✓ pool: at most N at the same time, and N when possible
 ✓ pool: a slow one does not stop the others
 ✓ pool: failures
 ✓ pool: no items, and wrong uses
 ✓ limit: a fast command
 ✓ limit: a slow command
 ✓ limit: one that ignores TERM
 ✓ counter: many at the same time

10 tests, 0 failures
```

The references are in [`solution/`](solution).

## Questions

1. Remove the `flock` from `counter.sh`, and run the test. Which numbers appear twice, and why?
2. In `pool.sh`, what would happen without `< /dev/null` with a command such as `ssh` or `cat`?
3. Why does `limit.sh` use `exec sleep`? Remove the `exec`, and look at `ps` after a fast command.
4. How much faster is `pool.sh 12` than `pool.sh 1` with `sleep 0.2`? And with a command that only computes, such as `sha256sum` on large files?

## Stretch goals

- Let `pool.sh` stop at the first failure, with an option `-x`, and kill those that are running.
- Show the progress on stderr, `12/60`, in the same line (`\r`), only if it is a terminal.
