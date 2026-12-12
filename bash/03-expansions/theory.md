# 03 · Expansions

## Goals

- Change text without external programs, with parameter expansion.
- Give default values to variables.
- Compute with integers, and know the limits.
- Know the order in which Bash expands a line.

## The order

Before running a command, Bash does this with the line, from left to right:

1. braces: `{a,b}`, `{1..5}`;
2. tilde: `~`, `~ana`;
3. parameters `${x}`, commands `$(...)` and arithmetic `$((...))`;
4. word splitting, only of the results of step 3 that are not in quotes;
5. globs: `*`, `?`, `[...]`;
6. the quotes are removed.

The order explains some surprises. Braces come before variables, so a variable cannot be a limit:

```console
$ n=3; echo {1..$n}
{1..3}
```

## Parameter expansion

### Cutting

| | Removes |
|---|---|
| `${x#PATTERN}` | from the start, the shortest match |
| `${x##PATTERN}` | from the start, the longest |
| `${x%PATTERN}` | from the end, the shortest |
| `${x%%PATTERN}` | from the end, the longest |

To remember them: on a keyboard, `#` is to the left of `$`, and `%` is to its right.

```console
$ path=/home/ana/photo.tar.gz
$ echo "${path##*/}"         # the name, as basename does
photo.tar.gz
$ echo "${path%/*}"          # the folder, as dirname does
/home/ana
$ echo "${path%.*}"          # without the last extension
/home/ana/photo.tar
$ echo "${path%%.*}"         # without any
/home/ana/photo
```

The patterns are globs, and not regular expressions.

### Replacing, cutting by position, upper and lower case

```console
$ f=photo.JPG
$ echo "${f/o/0} ${f//o/0}"                # the first, all
ph0to.JPG ph0t0.JPG
$ echo "${#f} ${f:0:5} ${f: -3}"           # length; from 0, five characters; the last three
9 photo JPG
$ echo "${f,,} ${f^^}"
photo.jpg PHOTO.JPG
```

`${f/#a/b}` only replaces at the start, and `${f/%a/b}` at the end. There is a space in `${f: -3}`, because `:-` has another meaning.

### Default values

| | If the variable is empty, or does not exist |
|---|---|
| `${x:-text}` | use the text |
| `${x:=text}` | use it, and also assign it |
| `${x:?text}` | print the text as an error, and end the script |
| `${x:+text}` | the opposite: use the text only if there **is** a value |

```sh
port=${PORT:-8080}
file=${1:?usage: count.sh FILE}
```

Without the colon, `${x-text}`, only a variable that does not exist counts, and not an empty one.

### Quoting

`${x@Q}` gives the value with quotes, so that it can be pasted in a shell. `printf %q` does the same.

```console
$ s="a b"; echo "${s@Q}"
'a b'
```

## Arithmetic

```console
$ echo $((7 / 2)) $((7 % 2)) $((2 ** 10))
3 1 1024
$ i=5; ((i++)); ((i > 5)) && echo big
big
```

`$(( ))` gives a result, and `(( ))` is a command, for conditions and increments. Inside, variables do not need the `$`. The operators are those of C: `+ - * / %`, `< <= == != && ||`, `& | ^ << >>`, `? :`.

- **Only integers**, of 64 bits. For decimals, use `awk`: `awk 'BEGIN {print 7/2}'` prints 3.5. Or count in smaller units: cents, or tenths.
- **A zero at the start means octal**:

  ```console
  $ echo $((010))
  8
  $ echo $((08))
  bash: 08: value too great for base (error token is "08")
  ```

  It happens with dates, `date +%m`, in August and September. `$((10#$month))` forces base 10.
- Never put text from a user there without checking it first. Arithmetic evaluates it, and it can run commands.

## Braces and tilde

```console
$ echo {01..10..3} {a..e} {3..1}
01 04 07 10 a b c d e 3 2 1
$ echo ~ ~root "~"
/home/ana /root ~
```

Inside quotes, neither of them works: `"~/docs"` is a folder called `~`. Write `~/docs`, `~/"my docs"`, or `"$HOME/docs"`.

## `printf`

```console
$ printf '%05.2f|%-6s|%3d|%x\n' 3.14159 ab 7 255
03.14|ab    |  7|ff
$ printf '%s;' a b c; echo
a;b;c;
```

`printf -v var ...` stores the result in a variable, without a subshell.

## Why not just use programs?

`$(basename "$path")` starts a process. That takes about a millisecond, which does not matter once, and does in a loop of 10 000 files. For heavier text processing, one `awk` or `sed` for the whole file is faster than any loop in Bash (exercise 10).

## Debugging tips

- `set -x` shows the result of every expansion.
- `"${x@A}"` or `declare -p x` print the variable as an assignment.
- `bad substitution`: the syntax is wrong, or an old Bash (macOS), or `sh`, is running the script.

## Common pitfalls

- `${x%.*}` on `dir.d/README` cuts in the folder. Separate the name from the folder first.
- `((i++))` when `i` is 0: the result is 0, which counts as false, so the exit code is 1. With `set -e`, the script ends (exercise 08). `((i += 1))` is also 1 only when the result is 0.
- `${var//\//-}`: the `/` needs a backslash.

## Further reading

- `man bash`, the section "EXPANSION"
- The Bash manual, "Shell Parameter Expansion"
