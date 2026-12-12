# 04 · Exercise: is it valid?

## Dependencies

- `bash` ≥ 5
- `bats`: `sudo apt install bats` (Debian/Ubuntu), `sudo dnf install bats` (Fedora), `brew install bash bats-core` (macOS)

## Goal

Write two scripts that answer questions: one about values, and another about files.

## Requirements

1. **`valid.sh KIND VALUE`** prints nothing, and answers with its exit code: 0 if the value is valid, and 1 if it is not.

   | Kind | Valid |
   |------|-------|
   | `number` | an integer, maybe negative |
   | `port` | from 1 to 65535. Zeros at the start are accepted |
   | `date` | `YYYY-MM-DD`, and the day exists. Leap years are those divisible by 4, except by 100, unless also by 400 |
   | `ipv4` | four numbers from 0 to 255, without zeros at the start, separated by dots |

   With another kind, or another number of arguments, it prints a message to stderr, and the code is 2.

   Any text can arrive as the value. It must never be executed.

2. **`describe.sh PATH...`** prints a line for each path:

   ```console
   $ ./describe.sh empty photo.jpg run.sh good bad /nowhere
   empty: empty folder
   photo.jpg: picture
   run.sh: script, executable
   good: link to notes
   bad: broken link to nowhere
   /nowhere: does not exist
   ```

   The kinds are `folder`, `empty folder`, `link to X`, `broken link to X`, `picture` (jpg, jpeg, png), `archive` (tar, tar.*, tgz, zip), `script` (sh), `file`, and `something special` for devices and others. `, empty` and `, executable` are added to files, when they are. A folder with only hidden files is not empty. The exit code is 1 if some path does not exist.

## How to check it

```console
$ DIR=~/scratch bats /path/to/guides/bash/04-conditionals-and-tests/solution/conditionals.bats
conditionals.bats
 ✓ numbers
 ✓ ports
 ✓ a port is never executed
 ✓ dates
 ✓ IPv4 addresses
 ✓ wrong uses of valid.sh have the code 2, and a message
 ✓ describe
 ✓ describe: a path that does not exist

8 tests, 0 failures
```

The references are [`solution/valid.sh`](solution/valid.sh) and [`solution/describe.sh`](solution/describe.sh).

## Questions

1. `[[ $value =~ [0-9]+ ]]` accepts `4a`. Why?
2. In `describe.sh`, why is the order of the tests important?
3. What happens in August, if the date's month goes into `(( ))` without `10#`?
4. `date -d "$value"` also says whether a date is valid. What does it accept that your script does not? Try `tomorrow`, and `2026-02-30`.

## Stretch goals

- Add the kind `email`, and read why a perfect regular expression for it is a bad idea.
- Let `describe.sh` recognize a script by its first line, and not by its name.
