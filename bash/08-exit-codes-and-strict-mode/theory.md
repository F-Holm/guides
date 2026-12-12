# 08 · Exit codes and strict mode

## Goals

- Use exit codes, and combine commands with `&&` and `||`.
- Make a script stop when something fails.
- Know exactly when `set -e` does **not** stop, and what to do about it.
- Change files so that a failure never leaves a mess.

## Exit codes

| Code | Meaning |
|------|---------|
| 0 | success |
| 1 | a general failure. For `grep` and `diff`, "no" |
| 2 | wrong use, by convention. For `grep` and `diff`, a real error |
| 126, 127 | found, but not executable; not found |
| 128 + N | killed by the signal N: 130 is Ctrl-C (2), 137 is `kill -9`, 143 is `kill` |

By default, Bash does not care about failures, and goes on:

```sh
cd /wrong/folder
rm -rf *            # runs in the folder where you were!
```

You can handle each one, `cd "$dir" || exit 1`. Or ask Bash to stop by itself.

## `set -euo pipefail`

```sh
#!/usr/bin/env bash
set -euo pipefail
```

| | |
|---|---|
| `-e` | the script ends if a command fails |
| `-u` | a variable that does not exist is an error |
| `-o pipefail` | a pipe fails if **any** of its commands fails. Otherwise, only the last one counts |

With `-u`, use `${x-}` or `${x:-default}` for what can be missing, `$1` included.

This is a safety net with holes. You need to know where they are.

### Where `-e` does not act

**1. In a condition.** A command in an `if`, a `while`, before `&&` or `||`, or after `!` can fail: that is how you ask. But this also turns off `-e` for **everything inside**, also in functions:

```console
$ cat s.sh
set -e
f() { false; echo "f goes on"; }
if f; then echo yes; fi
$ bash s.sh
f goes on
yes
```

**2. In `local x=$(...)`**, `export x=$(...)`, and in arguments such as `echo "$(...)"`. The exit code is that of `local` or of `echo`. Assign in a line of its own: `x=$(...)` does stop.

**3. Inside `$(...)`.** The subshell does not inherit `-e`:

```console
$ cat s.sh
set -e
x=$(false; echo a)
echo "$x goes on"
$ bash s.sh
a goes on
```

`shopt -s inherit_errexit` corrects this. Include it with the others.

**4. In process substitutions**, `< <(command)`: nobody looks at their exit code. If it matters, save the output in a variable or a file first.

### Where it acts, and you did not expect it

```sh
((n++))                                # if n was 0, the result is 0, "false": the script ends
grep -c TODO file                      # with no matches, it prints 0, and exits with 1
f() { [[ -f x ]] && echo there; }; f   # the last command of f fails, and so does f
seq 100000 | head -1                   # head leaves, and seq dies with SIGPIPE (141)
```

Solutions: `((n += 1))` or `n=$((n + 1))`; `grep ... || true`; a real `if` in the last line of a function; and avoiding `pipefail` with a consumer that leaves early.

`|| true` hides all failures, also a file that does not exist. This accepts only the 1 of `grep`:

```sh
todo=$(grep -c TODO "$file") || (($? == 1))
```

### So, is it worth it?

Yes, as a net. It stops on most unexpected failures, and above all, on wrong variables and on `cd`. But the failures that you **can** foresee need their own check, with a message that helps:

```sh
[[ -d $src ]] || { echo "$src: not a folder" >&2; exit 2; }
```

## Knowing what failed

`-e` is silent. A trap for `ERR` says where it was:

```sh
set -E                    # also inside functions
trap 'echo "line $LINENO: failed ($?): $BASH_COMMAND" >&2' ERR
```

`PIPESTATUS` has the exit code of each part of the last pipe:

```console
$ true | false | true; echo "${PIPESTATUS[@]}"
0 1 0
```

## All or nothing

Stopping halfway can be worse than going on, if half of the files are new and half are old. Prepare the result apart, and put it in place at the end, with a single operation:

```sh
generate > report.txt.new            # if it fails, report.txt is intact
mv report.txt.new report.txt         # instantaneous, in the same file system
```

`generate > report.txt` destroys the old file before `generate` starts.

## Debugging tips

- `echo $?` right after a command, before anything else.
- `bash -x script.sh`: the last line printed is the one that failed.
- The command works in the terminal, and not in the script: your terminal does not have `set -e`. Try `bash -euo pipefail -c '...'`.

## Common pitfalls

- `set -e` in the terminal, or in a file loaded with `source`: the first mistake closes the window.
- The options in the shebang, `#!/bin/bash -e`. They are lost with `bash script.sh`.
- `cmd || echo "failed"`, which turns the failure into a success. Add the `exit`.
- A function that works alone, and is called in an `if`, where `-e` does not protect it.

## Further reading

- `help set`; `man bash`, "SHELL BUILTIN COMMANDS", `set -e`
- [mywiki.wooledge.org/BashFAQ/105](https://mywiki.wooledge.org/BashFAQ/105): why `set -e` does not do what you expect
