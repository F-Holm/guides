# 14 · Exercise: four bugs and a slow script

## Dependencies

- `bash` ≥ 5, `shellcheck` and `bats`: `sudo apt install shellcheck bats` (Debian/Ubuntu), `sudo dnf install ShellCheck bats` (Fedora), `brew install bash shellcheck bats-core` (macOS)
- Optional: `bashdb`. The unit's dev container includes it.

## Goal

Correct a script with the help of the tools, and write two of your own.

## Requirements

1. **`invoice.sh`**. Copy [`starter/invoice.sh.txt`](starter/invoice.sh.txt) and [`starter/invoice.txt`](starter/invoice.txt). It has four bugs, and each one hides the next. The right result is:

   ```console
   $ ./invoice.sh invoice.txt
   2 pencil .............. 3.00
   08 eraser .............. 7.92
   1 big notebook ........ 12.05
   10 clip ................ 0.50
   Total: 23.47
   ```

   For each bug, write down the symptom, how you found it, and its cause, before you correct it. Use `bash -x` for the first, and `bashdb`, or a `DEBUG` trap, for the one about the number of lines.

2. **`slow.sh`**. [`starter/slow.sh`](starter/slow.sh) counts the files of each extension in a list. It is right, but for a thousand lines it needs several seconds. Make it at least ten times faster, with the same result.

3. **`trace.bash`**. After `source trace.bash`, a script that ends because of `set -e` explains where, on stderr:

   ```
   s.sh: failed (1): grep -q nosuch /etc/passwd
       at inner (s.sh:4)
       at outer (s.sh:6)
       at main (s.sh:9)
   ```

4. **`profile.sh SCRIPT [ARGUMENT]...`** runs a script as usual, with its output and its exit code. At the end, it prints on stderr the ten lines where most of the time went, with the milliseconds, the number of times, and the code:

   ```console
   $ ./profile.sh slow.sh list
   txt 200
       523 ms    400 x  line 7    if echo "$name" | grep -q '\.'; then
       506 ms    800 x  line 8    extension=$(echo "$name" | sed 's/.*\.//' | tr '[:upper:]' '[:lower:]')
       331 ms    400 x  line 6    name=$(basename "$line")
        90 ms    402 x  line 5    while IFS= read -r line; do
   ```

## How to check it

```console
$ DIR=~/scratch bats /path/to/guides/bash/14-debugging/solution/debugging.bats
debugging.bats
 ✓ invoice
 ✓ slow: the same result, ten times faster
 ✓ trace: the chain of calls
 ✓ trace: nothing to say if everything goes well
 ✓ profile: the slowest line is the first

5 tests, 0 failures
```

The references are in [`solution/`](solution). [`solution/invoice.sh`](solution/invoice.sh) explains the four bugs.

## Questions

1. Which of the four bugs does `shellcheck` find?
2. In `invoice.sh`, with the first bug, there is no error message and the exit code is 0. Which line would you add so that it is noticed?
3. Run your `profile.sh` on your new `slow.sh`. Which is now the slowest line?
4. Why does `trace.bash` need `set -E`?

## Stretch goals

- Let `profile.sh` add up by function, and not only by line.
- Configure VS Code to debug `invoice.sh`, with a breakpoint in `dots`.
