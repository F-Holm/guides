# 03 · Exercise: text and numbers, without programs

## Dependencies

- `bash` ≥ 5
- `bats`: `sudo apt install bats` (Debian/Ubuntu), `sudo dnf install bats` (Fedora), `brew install bash bats-core` (macOS)

## Goal

Write three scripts that use only Bash: no `basename`, `sed`, `awk`, `tr` or `bc`.

You will need a loop, `for x in "$@"; do ...; done`, and `if`. The next two exercises explain them.

## Requirements

1. **`rename.sh FILE...`** prints a new name for each picture. It renames nothing:

   ```console
   $ ./rename.sh IMG_1.JPG "a b/x.y.Png" /y.jpeg
   IMG_1.JPG -> photo-001.jpg
   a b/x.y.Png -> a b/photo-002.png
   /y.jpeg -> /photo-003.jpg
   ```

   - the folder stays, the extension becomes lower case, and `jpeg` becomes `jpg`;
   - the environment variable `PREFIX` replaces `photo`, if it is not empty;
   - a name without an extension (`dir.d/README`, `.hidden`) is reported to stderr, and does not use a number.

2. **`duration.sh SECONDS`**:

   ```console
   $ ./duration.sh 3723
   1h 02m 03s
   $ ./duration.sh 60
   1m 00s
   $ ./duration.sh 0090
   1m 30s
   ```

3. **`size.sh BYTES`**, with one decimal, rounded down:

   ```console
   $ ./size.sh 1023
   1023 B
   $ ./size.sh 1536
   1.5 KiB
   $ ./size.sh 5368709120
   5.0 GiB
   ```

   The units are B, KiB, MiB, GiB and TiB.

Without an argument, the last two print how to use them, and fail.

## How to check it

```console
$ DIR=~/scratch bats /path/to/guides/bash/03-expansions/solution/expansions.bats
expansions.bats
 ✓ rename: folders, numbers and extensions
 ✓ rename: PREFIX
 ✓ rename: names without an extension do not use a number
 ✓ the scripts do not need any program
 ✓ duration
 ✓ duration: zeros at the start do not mean octal
 ✓ size
 ✓ without an argument, they explain how to use them

8 tests, 0 failures
```

The references are in [`solution/`](solution).

## Questions

1. What would `rename.sh` do with `dir.d/README` if you looked for the extension in the complete path?
2. Run `x='a[$(date >&2)]'; echo $((x))`. What happened? Why is it dangerous in a script that receives numbers from others, and how would you check them first?
3. How large can the number of bytes be before `size.sh` gives a wrong answer? Why?
4. Compare the time of 1000 calls to `$(basename "$p")` with 1000 of `${p##*/}`, using `time`.

## Stretch goals

- Round to the nearest tenth, instead of down.
- Write `slug.sh`: `"My Trip (2024)!"` becomes `my-trip-2024`. Try `${x//[^a-z0-9]/-}`, and then `shopt -s extglob`.
