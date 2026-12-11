# 15 · Exercise: `msh`, a minimal shell

## Dependencies

- `make` or `cmake`, and `gcc` or `clang` (see the [C README](../README.md#install))
- A POSIX system (Linux, macOS, or WSL2)

## Goal

Write a small shell that runs programs, connects them with pipes, redirects their input and output, and handles Ctrl-C like a real shell does.

## Requirements

1. Read commands line by line from `stdin` with `getline`. Print the prompt `msh$ ` only when `stdin` is a terminal (`isatty`).
2. Split each line on whitespace. `|`, `<` and `>` are separate tokens even without spaces around them (`ls|wc` works). Quoting is not required.
3. Run pipelines of any length: `cat /etc/passwd | grep root | wc -l`. Every stage is a child process connected with `pipe` + `dup2`, and the shell closes **every** pipe descriptor it does not need.
4. Redirection: `< file` for the first command and `> file` for the last one (create or truncate, mode `0644`).
5. Built-ins, run inside the shell process itself: `cd [dir]` (no argument: `$HOME`), `exit [status]`.
6. After a pipeline finishes, wait for **all** its processes. If the last one exited with a non-zero status, print `[exit N]`. If it was killed by a signal, print `[signal N]` (`[signal 2]` for Ctrl-C).
7. Signals:
   - The shell ignores `SIGINT` and `SIGQUIT` itself; children restore the default disposition before `exec`.
   - So Ctrl-C during `sleep 10` kills `sleep`, not the shell.
8. Errors: an unknown command prints `msh: <cmd>: command not found` (from the child, with exit status 127). Syntax errors such as `| wc` or `ls >` print a message and run nothing.
9. No zombies, and no descriptor leaks: `ls -l /proc/$(pgrep msh)/fd` shows only 0, 1 and 2 between commands.

## Example

```
$ ./build/release/msh
msh$ echo hello world | tr a-z A-Z
HELLO WORLD
msh$ ls /nonexistent
ls: cannot access '/nonexistent': No such file or directory
[exit 2]
msh$ sort < /etc/hostname > /tmp/out.txt
msh$ nosuchcmd
msh: nosuchcmd: command not found
[exit 127]
msh$ sleep 10
^C[signal 2]
msh$ cd /tmp
msh$ exit 3
$ echo $?
3
```

## How to test

```sh
printf 'echo a b c | wc -w\nfalse\ncd /\npwd\n' | ./build/asan/msh
yes | head -n 100000 | ./build/release/msh    # 'y' is not a command: 100000 errors, no fd leaks
strace -f -e trace=pipe2,dup2,close,execve ./build/release/msh <<< 'ls | wc -l'
```

## Stretch goals

- Run a pipeline in the background with `&`. Reap it with a `SIGCHLD` handler that uses `waitpid(-1, ..., WNOHANG)` in a loop, and print `[done]`.
- Support single and double quotes.
- `>>` (append) and `2>` (stderr).
- Job control: put each pipeline in its own process group, and give it the terminal with `tcsetpgrp`.
