# 06 · Exercise: a library

## Dependencies

- `bash` ≥ 5
- `bats`: `sudo apt install bats` (Debian/Ubuntu), `sudo dnf install bats` (Fedora), `brew install bash bats-core` (macOS)

## Goal

Write a small library with the functions that every script ends up needing, and a program that uses it.

## Requirements

1. **`lib.bash`**. Loading it prints nothing, changes no options, and can be done twice. It works in scripts that use `set -eu`.

   | Function | |
   |----------|--|
   | `log LEVEL TEXT...` | prints `HH:MM:SS LEVEL text` to stderr. The levels are `debug`, `info` and `error`. The variable `LOG_LEVEL` (`info` by default) says which is the least important one that is shown |
   | `die TEXT...` | reports an error, and ends the script with the code 1 |
   | `require COMMAND...` | ends the script if some program is missing, and lists **all** that are |
   | `trim TEXT` | prints it without the spaces, tabs and newlines at both ends |
   | `join SEPARATOR TEXT...` | `join ", " a b c` prints `a, b, c` |
   | `contains TEXT OPTION...` | succeeds if the text is equal to one of the options |
   | `split_path PATH D N` | stores the folder in the variable called `D`, and the name in `N`, without a subshell |

   Except `require`, they do not use external programs, and they leave no variables behind.

2. **`greet.sh [-s] NAME...`** uses the library, and works from any folder:

   ```console
   $ ./greet.sh Ana "  José  María "
   Hello, Ana
   Hello, José  María
   $ ./greet.sh -s Ana
   HELLO, ANA!
   $ LOG_LEVEL=debug ./greet.sh Ana ""
   05:31:07 DEBUG 2 names, shout=no
   Hello, Ana
   05:31:07 ERROR an empty name
   ```

   `-h` and `--help` print how to use it. Without names, or with an empty one, it fails. When it is loaded with `source`, it does not run, and the function `greeting NAME` can be called.

## How to check it

```console
$ DIR=~/scratch bats /path/to/guides/bash/06-functions/solution/functions.bats
functions.bats
 ✓ loading the library prints nothing, also twice, and with set -eu
 ✓ log: to stderr, with the time and the level
 ✓ log: LOG_LEVEL
 ✓ die ends the script
 ✓ require
 ✓ trim
 ✓ join
 ✓ contains
 ✓ split_path stores its results in variables
 ✓ the functions do not leave variables behind
 ✓ greet
 ✓ greet: errors
 ✓ greet works from another folder, and can be loaded without running

13 tests, 0 failures
```

The references are [`solution/lib.bash`](solution/lib.bash) and [`solution/greet.sh`](solution/greet.sh).

## Questions

1. In `greet.sh`, `text=$(greeting "$name") || die ...` is in a different line from `local text`. What happens if you join them?
2. `die` inside `$( )` does not end the script. Try it: `x=$(die "stop"); echo "still here"`. What should the caller do?
3. Call `split_path /a/b _dir _name`. What happens, and why do the references have a `_`?
4. Remove the `local` from `option` in `contains`. Which test fails?

## Stretch goals

- Let `log` use colours, only if stderr is a terminal: `[[ -t 2 ]]`.
- Write `confirm TEXT`, which asks, and succeeds if the answer is `y` or `yes`. What should it do if stdin is not a terminal?
- Write `retry` as a function, from the script of exercise 05.
