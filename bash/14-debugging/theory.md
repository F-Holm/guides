# 14 · Debugging

## Goals

- Let `shellcheck` find the mistakes that it can.
- Read a trace of `set -x`, and improve it with `PS4`.
- Report where a script failed, and through which calls.
- Stop a script, and inspect it, with `bashdb`.
- Find out what makes a script slow.

## Before running: `bash -n` and `shellcheck`

`bash -n script.sh` only checks the syntax:

```console
$ echo 'if true; then' | bash -n
bash: line 2: syntax error: unexpected end of file from `if' command on line 1
```

`shellcheck script.sh` knows the mistakes that people make. Each one has a code, and a page that explains it: [shellcheck.net/wiki/SC2086](https://www.shellcheck.net/wiki/SC2086). If you are sure that a warning does not apply, turn it off only there, and say why:

```sh
# shellcheck disable=SC2086      # split on purpose: it is a list of options
run $options
```

Use it in your editor, in a Git hook, and in CI.

## `set -x`: what it really runs

With `bash -x script.sh`, or `set -x` and `set +x` around a part, Bash prints each command **after the expansions**, and before running it:

```console
$ bash -x average.sh
++ grep -v '#' data
+ values=$'4\n8'
+ average 4 8
+ local sum=0 n=0
+ for x in "$@"
+ sum=4
...
+ average
+ local sum=0 n=0
average.sh: line 8: sum / n: division by 0 (error token is "n")
```

Here you can see that the second call had no arguments. The quotes show where each argument starts and ends. Two `+` mean a subshell.

### `PS4`

It is what goes before each line. It can contain variables, in single quotes:

```console
$ PS4='+ ${BASH_SOURCE##*/}:$LINENO:${FUNCNAME[0]-main}: ' bash -x average.sh
++ average.sh:10:main: grep -v '#' data
+ average.sh:10:main: values=$'4\n8'
+ average.sh:11:main: average 4 8
+ average.sh:3:average: local sum=0 n=0
```

The trace goes to stderr. To separate it from the errors, give it another descriptor:

```sh
exec {BASH_XTRACEFD}> trace.log
set -x
```

Careful: the trace also shows passwords. Turn it off around them.

## Looking at variables

```sh
declare -p name list >&2            # exact values, with quotes
printf '%q\n' "$name" >&2
```

`trap ... DEBUG` runs something before **every** command. For example, to see when a variable changes:

```console
$ cat d.sh
trap 'echo "[$LINENO] $BASH_COMMAND (x=${x-})" >&2' DEBUG
x=1
x=$((x + 1))
echo $x
$ bash d.sh
[2] x=1 (x=)
[3] x=$((x + 1)) (x=1)
[4] echo $x (x=2)
2
```

## Where did it fail?

With `set -E` and a trap for `ERR` (exercise 08), `$LINENO` and `$BASH_COMMAND` say what failed. Three arrays describe the chain of calls:

| | |
|---|---|
| `FUNCNAME[i]` | the functions, from the current one to `main` |
| `BASH_SOURCE[i]` | the file of each one |
| `BASH_LINENO[i]` | the line **from which** `FUNCNAME[i]` was called |

`caller N` prints the same for the level N:

```console
$ cat c.sh
f() { g; }
g() { local i=0; while caller $i; do ((i += 1)); done; }
f
$ bash c.sh
1 f c.sh
3 main c.sh
```

## `bashdb`: a debugger

It has the commands of gdb. This script should print three lines, and prints one:

```sh
 1  #!/usr/bin/env bash
 2  stars() {
 3      for ((i = 0; i < $1; i++)); do
 4          printf '*'
 5      done
 6  }
 7  for ((i = 1; i <= 3; i++)); do
 8      stars 5
 9      echo " $i"
10  done
```

```console
$ bashdb -q count.sh
(/home/ana/count.sh:7):
7:	for ((i = 1; i <= 3; i++)); do
bashdb<0> break 8
Breakpoint 1 set in file /home/ana/count.sh, line 8.
bashdb<1> continue
Breakpoint 1 hit (1 times).
(/home/ana/count.sh:8):
8:	    stars 5
bashdb<2> print "i is $i"
i is 1
bashdb<3> next
*****(/home/ana/count.sh:9):
9:	    echo " $i"
bashdb<4> print "i is $i"
i is 5
```

`i` was 1 before calling `stars`, and 5 after. The function has no `local i`.

| | |
|---|---|
| `break 8`, `break stars`, `break 8 if ((i > 1))` | stop in a line, a function, with a condition |
| `continue`, `next`, `step`, `finish` | go on; next line; enter a function; leave it |
| `print "$x"`, `examine x` | an expression, a variable |
| `backtrace`, `up`, `down` | the chain of calls |
| `watch x` | stop when it changes (it must exist already) |
| `eval x=3` | change something |
| `list`, `info breakpoints`, `help`, `quit` | |

The dev container has `bashdb`. Elsewhere, its branch must match your version of Bash: [github.com/Trepan-Debuggers/bashdb](https://github.com/Trepan-Debuggers/bashdb). In VS Code, the **Bash Debug** extension includes it: put breakpoints in the margin, and press F5.

## Why is it slow?

Almost always, because it starts a process for each line of a file. `time` says how much, and `PS4` with the time says where:

```console
$ echo 'PS4="+\$EPOCHREALTIME "; set -x; sleep 0.1; true' | bash
+1797053601.347222 sleep 0.1
+1797053601.449139 true
```

`strace -f -c ./script.sh` counts the system calls, and `strace -f -e trace=execve` lists each program that starts.

## Debugging tips

- Divide: put an `exit` in the middle. Is everything right up to there?
- Reduce the data until the error fits in three lines.
- The script works for you, and not in `cron`: the `PATH`, the folder and the language are different. Try it with `env -i bash script.sh`.
- `cat -A script.sh` finds Windows line endings, and strange spaces.

## Common pitfalls

- Debugging with `echo "$x"`, when `x` has invisible characters. Use `declare -p`.
- `set -x` inside a function whose output is captured: the trace goes to stderr, so it is safe. An `echo` is not.
- Correcting the symptom. If `i` is wrong, look for who changed it.

## Further reading

- `man bash`, the variables `PS4`, `BASH_XTRACEFD`, `FUNCNAME`
- [bashdb.readthedocs.io](https://bashdb.readthedocs.io)
