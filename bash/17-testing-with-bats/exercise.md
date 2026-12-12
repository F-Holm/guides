# 17 · Exercise: find all the bugs

## Dependencies

- `bash` ≥ 5, GNU coreutils
- `bats` ≥ 1.5: `sudo apt install bats` (Debian/Ubuntu), `sudo dnf install bats` (Fedora), `brew install bash coreutils bats-core` (macOS)

## Goal

This time the script is already written, and it is correct. You write the tests. Your tests will be tested with 25 versions of the script, each with a bug.

## Setup

Copy the [`starter/`](starter) folder. It has:

- `disk-alert.sh`, which reports full disks. Its first comment says exactly what it does;
- `mutate.sh`, which runs your tests with the correct script, and then with each bug;
- `mutants.txt`, the list of bugs. Do not read it yet.

## Requirements

1. Write `disk-alert.bats`. It runs the script in the variable `$SCRIPT`, which `mutate.sh` gives. Without it, use the one in `starter/`:

   ```sh
   SCRIPT=${SCRIPT:-$BATS_TEST_DIRNAME/disk-alert.sh}
   ```

2. The tests use no network, do not depend on your disks or on today's date, write nothing outside `$BATS_TEST_TMPDIR`, and never wait. You need fakes for `df`, `curl`, `date`, `sleep` and `hostname`.

3. Put what creates the fakes in `mocks.bash`, with a function such as `mock NAME [CODE]`, which also takes note of the calls.

4. Start from the description, and not from the code. When you think that you have finished, run `mutate.sh`.

## How to check it

```console
$ bats disk-alert.bats
disk-alert.bats
 ✓ nothing is full: no messages
 ✓ one message for each full disk, in any order
 ✓ -l changes the limit
 ✓ the messages go to the URL, and HTTP errors are failures
 ✓ each disk, only once a day
 ✓ the next day, again
 ✓ a temporary failure: it tries again, and waits
 ✓ a permanent failure: three times, the code 1, and the rest continues
 ✓ what could not be sent is sent the next time
 ✓ wrong uses

10 tests, 0 failures
$ ./mutate.sh disk-alert.bats
found      the limit itself is not reported
found      the default limit is another
found      -l is ignored
found      it stops at the first full disk
...
found      a wrong use has the code 1
25 of 25 bugs found
```

`mutate.sh` says which bugs your tests did not find. For each one, write the test that was missing, and not only a check that makes that line change.

The references are [`solution/disk-alert.bats`](solution/disk-alert.bats) and [`solution/mocks.bash`](solution/mocks.bash).

## Questions

1. Which bugs did you miss at first? Do they have something in common?
2. Look for a bug that the reference tests do not find, and add it to `mutants.txt`.
3. The tests never run the real `df`. What could go wrong in a real computer with all the tests passing?
4. How long do your tests take? How long would they take without the fake `sleep`?

## Stretch goals

- Run the tests in GitHub Actions, on Linux and macOS.
- Write the same tests with `bats-assert`, and compare the messages when one fails.
- Use `mutate.sh` with another script of this guide. Write its list of mutants.
