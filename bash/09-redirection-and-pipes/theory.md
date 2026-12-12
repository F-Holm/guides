# 09 · Redirection and pipes

## Goals

- Send the input, the output and the errors wherever you want.
- Read complicated redirections, knowing that the order matters.
- Use here documents, and process substitution.

## File descriptors

Each process has numbered open files. By convention, the first three are:

| | | |
|---|---|---|
| 0 | stdin | where it reads |
| 1 | stdout | its results |
| 2 | stderr | messages for a person |

In a terminal, the three are the terminal. The shell changes them **before** starting the program, which does not notice.

| | |
|---|---|
| `cmd > file` | stdout to a file, which is emptied first |
| `cmd >> file` | add at the end |
| `cmd 2> file` | stderr |
| `cmd < file` | stdin |
| `cmd > out 2> err` | one to each |
| `cmd &> file` | both to the same file |
| `cmd > /dev/null` | throw it away |
| `cmd >&2` | stdout to where stderr goes: for messages |

```console
$ ls f nosuch > out 2> err
$ cat out
f
$ cat err
ls: cannot access 'nosuch': No such file or directory
```

The file is opened, and emptied, before the command starts. Hence this loses everything:

```console
$ sort f > f; wc -c f
0 f
```

Use `sort -o f f`, or a temporary file and `mv`. `set -o noclobber` makes `>` refuse to overwrite files, and then `>|` forces it.

### The order matters

`2>&1` means "make 2 a copy of what 1 is **now**". Bash applies the redirections from left to right:

| | stdout | stderr |
|---|---|---|
| `cmd > file 2>&1` | the file | the file |
| `cmd 2>&1 > file` | the file | where stdout went **before**: the terminal, or the pipe |

The second is useful: `cmd 2>&1 > file | grep ...` filters only the errors.

## Pipes

`a | b` connects the stdout of `a` with the stdin of `b`. Both run **at the same time**, and the data never touches the disk. If `b` ends, `a` receives the signal SIGPIPE the next time that it writes, and normally dies: `yes | head -2` ends at once.

`|&` also sends stderr. `tee` copies its input to a file and to stdout:

```sh
make |& tee build.log
echo "127.0.0.1 test" | sudo tee -a /etc/hosts > /dev/null
```

The exit code is that of the last command, except with `pipefail` (exercise 08). Each part runs in a subshell (exercise 05).

## Groups

Braces group commands to redirect them together, without a subshell. They need a space after `{`, and a `;` or a newline before `}`:

```console
$ { echo one; echo two; } | wc -l
2
```

## Here documents

Text inside the script, as the stdin of a command:

```console
$ name=Ana
$ cat << END
Hello, $name: $((1 + 1))
END
Hello, Ana: 2
```

With quotes around the word, `<< 'END'`, nothing is replaced. With `<<-`, the **tabs** at the start of each line are removed. For a single line, a *here string*: `read -r a b <<< "$line"`. It adds a newline at the end.

## Process substitution

`<(command)` is replaced with the name of a file from which the output of the command can be read. So programs that only accept files can work with commands:

```console
$ diff <(printf 'a\nb\n') <(printf 'a\nc\n')
2c2
< b
---
> c
$ echo <(true)
/dev/fd/63
```

And for a loop that keeps its variables: `while read ...; done < <(command)`.

`>(command)` is the opposite: a file that the command reads. `cmd > >(tee log)` has a trap: the script can go on, or end, before `tee` has finished.

## More descriptors

`exec` with only redirections changes those of the script itself:

```sh
exec > script.log 2>&1         # from here on, everything goes to the log
exec 3> results.txt            # opens 3 for writing
echo "one" >&3
exec 3>&-                      # closes it
```

```sh
exec {fd}< data.txt            # Bash chooses a free number, and stores it in fd
read -r line <&"$fd"
exec {fd}<&-
```

A descriptor of your own is useful to read from a file in a loop whose body needs the normal stdin.

## Named pipes

`mkfifo NAME` creates a pipe with a name in the file system. A process writes, another reads, and opening it waits for the other side.

## Debugging tips

- `ls -l /proc/self/fd` (Linux) shows where each descriptor goes. For another process, `/proc/PID/fd`.
- Insert a `tee /dev/stderr` in a pipe to see what goes by.
- A script that "hangs" may be waiting for stdin. Try it with `< /dev/null`.
- Output that appears late in a pipe: many programs accumulate it when stdout is not a terminal. `stdbuf -oL`, or `grep --line-buffered`.

## Common pitfalls

- Errors on stdout, where they mix with the data of whoever is using your script.
- `cmd 2>1` creates a file called `1`. It is `2>&1`.
- `sudo cmd > /root/file`: your shell opens the file, and not `sudo`.
- `cat file | grep x`. It works, but `grep x file` is enough.
- Spaces before the `END` that closes a here document.

## Further reading

- `man bash`, "REDIRECTION"
- [mywiki.wooledge.org/BashGuide/InputAndOutput](https://mywiki.wooledge.org/BashGuide/InputAndOutput)
