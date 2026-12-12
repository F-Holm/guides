# 05 · Loops

## Goals

- Repeat with `for`, `while` and `until`.
- Read a file line by line, without losing spaces, backslashes or the last line.
- Know why a variable changed in a pipe is lost.
- Go through files with any name.

## `for`

Over a list of words:

```sh
for name in Ana Luis "José María"; do
    echo "Hello, $name"
done
for file in *.txt; do wc -l "$file"; done         # a glob: safe with any name
for arg in "$@"; do ...; done                     # the arguments; `for arg; do` is the same
for i in {1..5}; do ...; done
for ((i = 0; i < n; i++)); do ...; done           # when the limit is a variable
```

If a glob matches nothing, the loop runs once, with the pattern itself:

```console
$ for f in *.zip; do echo "$f"; done
*.zip
```

Skip it with `[[ -e $f ]] || continue`, or use `shopt -s nullglob`, with which the pattern disappears.

**Do not write `for f in $(ls)`**. It splits names with spaces, and expands those with `*`. The glob already gives the list.

## `while` and `until`

```sh
while ((n > 0)); do ((n -= 1)); done         # while it succeeds
until ping -c1 server; do sleep 5; done      # until it succeeds
while true; do ...; done
```

`break` leaves the loop, and `continue` goes to the next round. `break 2` leaves two loops.

## Reading lines

```sh
while IFS= read -r line; do
    printf '%s\n' "$line"
done < file.txt
```

Each part has a reason:

| | Without it |
|---|---|
| `IFS=` | `read` removes the spaces at both ends |
| `-r` | the backslashes disappear |
| `"$line"` | splitting and globs (exercise 02) |
| `done < file.txt` | see "Pipes", below |

```console
$ printf 'one\n  two  x\nback\\slash\nlast' > l.txt
$ while read line; do echo "<$line>"; done < l.txt
<one>
<two  x>
<backslash>
```

The last line is missing too. The file does not end with a newline, so `read` stores `last`, but reports a failure, and the loop ends. To accept these files:

```sh
while IFS= read -r line || [[ -n $line ]]; do
```

### Fields

With several variables, `read` splits the line using `IFS`. The last one takes everything that remains, and `_` is for what you do not need:

```console
$ while IFS=: read -r user _ uid _; do ((uid == 0)) && echo "$user"; done < /etc/passwd
root
```

With `IFS=,` you can read very simple CSV files, but not those with quotes. Use a real parser for those.

### Pipes

```console
$ n=0
$ cat l.txt | while IFS= read -r line; do ((n += 1)); done
$ echo "$n"
0
```

Each part of a pipe runs in a **subshell**, a copy of the shell. The copy counted, and then disappeared with its `n`. Redirect with `< file`, or, if the lines come from a command, with a *process substitution* (exercise 09):

```sh
while IFS= read -r line; do ((n += 1)); done < <(grep -v '^#' l.txt)
```

### A command inside the loop that also reads

`ssh`, `ffmpeg` and others read their stdin, which here is the file. The first call swallows the rest, and the loop ends after one round. Give them another stdin: `ssh "$host" uptime < /dev/null`.

## Files in subfolders

`shopt -s globstar; for f in **/*.txt`, or `find`. Since a name can contain even a newline, `find` can separate them with a zero byte:

```sh
find . -name '*.txt' -print0 |
    while IFS= read -r -d '' file; do
        ...
    done
```

Often a loop is not needed: `find . -name '*.txt' -exec wc -l {} +`.

## Redirecting a loop

A loop is like a command. Its redirections apply to everything inside, and the file is opened only once:

```sh
for i in 1 2 3; do echo "$i"; done > numbers.txt
```

## Debugging tips

- `set -x` before the loop, and `set +x` after it.
- `declare -p line` inside the loop, to see invisible characters. Files from Windows have a `\r` at the end of each line: `line=${line%$'\r'}`.
- An infinite loop is interrupted with Ctrl-C.

## Common pitfalls

- A slow loop. For each line, Bash starts all the programs inside it. One `awk` for the whole file is hundreds of times faster (exercise 10).
- Writing in the file that is being read.
- `for line in $(cat file)` goes by words, and not by lines.
- Forgetting the `sleep` in a loop that waits for something.

## Further reading

- `help for`, `help while`, `help read`
- [mywiki.wooledge.org/BashFAQ/001](https://mywiki.wooledge.org/BashFAQ/001): how to read a file, and [024](https://mywiki.wooledge.org/BashFAQ/024): variables in a pipe
