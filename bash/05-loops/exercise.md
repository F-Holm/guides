# 05 · Exercise: expenses, and a stubborn script

## Dependencies

- `bash` ≥ 5
- `bats`: `sudo apt install bats` (Debian/Ubuntu), `sudo dnf install bats` (Fedora), `brew install bash bats-core` (macOS)

## Goal

Process a file written by a person, with all its irregularities, and repeat a command until it works.

## Requirements

1. **`expenses.sh [FILE...]`** adds up files like [`starter/expenses.txt`](starter/expenses.txt):

   ```console
   $ ./expenses.sh expenses.txt
   expenses.sh: expenses.txt:8: bad amount: a
   Expenses: 6
   Total: 375.54
   Largest: 340.00 (rent, first half, 2026-01-04)
   ```

   - each line has a date, an amount and a description, separated by any number of spaces or tabs;
   - blank lines, and those that start with `#`, are ignored;
   - an amount is an integer, or has exactly two decimals, and can be negative. A line with another thing is reported on stderr, with the file and the number of the line, and does not count;
   - the last line may not end with a newline;
   - the results are for all the files together. A file that cannot be read is reported, and the others are processed;
   - without files, it reads stdin;
   - `Largest` is only printed if there is some positive amount;
   - the exit code is 0 only if there were no problems.

   Use only Bash, without `awk` or `bc`.

2. **`retry.sh TIMES COMMAND...`** runs the command until it succeeds, `TIMES` times at most. It waits 1 second after the first failure, 2 after the second, 4 after the third... The environment variable `DELAY` changes the first wait. After the last failure, it does not wait, and ends with the exit code of the command. Its own messages go to stderr.

   ```console
   $ DELAY=0 ./retry.sh 2 ls nosuch
   ls: cannot access 'nosuch': No such file or directory
   retry.sh: attempt 1 failed (2), waiting 0 s
   ls: cannot access 'nosuch': No such file or directory
   retry.sh: gave up after 2 attempts
   ```

## How to check it

```console
$ DIR=~/scratch bats /path/to/guides/bash/05-loops/solution/loops.bats
loops.bats
 ✓ expenses: the example
 ✓ expenses: two files, and stdin
 ✓ expenses: the description is printed as it is
 ✓ expenses: negative totals, and nothing at all
 ✓ expenses: a file that is missing does not stop the others
 ✓ retry: it stops after the first success
 ✓ retry: it gives up, with the exit code of the command
 ✓ retry: the waits are 1, 2 and 4
 ✓ retry: wrong uses

9 tests, 0 failures
```

The references are [`solution/expenses.sh`](solution/expenses.sh) and [`solution/retry.sh`](solution/retry.sh).

## Questions

1. The description of one line has a `*`, and another a `\`. What protects them in your script?
2. Change the loop to `cat "$file" | while read ...`. What does the script print now?
3. Why should the amounts be in cents? Compare with `awk 'BEGIN {print 0.1 + 0.2 == 0.3}'`.
4. What does `./retry.sh 3 cd /tmp` do? And `./retry.sh 3 "ls /nosuch"`, with quotes?
5. Create a file with 50 000 lines, and measure your script with `time`. Compare it with an `awk` that only adds the second column.

## Stretch goals

- Add a subtotal for each month. (Easier after exercise 07.)
- Add some randomness to the waits of `retry.sh`, with `$RANDOM`. Why do real programs do it?
