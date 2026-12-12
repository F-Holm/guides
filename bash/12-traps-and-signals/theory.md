# 12 · Traps and signals

## Goals

- Clean up at the end of a script, whatever happens.
- Create temporary files safely.
- React to signals: finish well, or reload a configuration.

## Signals

A signal is a message, with only a number, from the system or from another process:

| Signal | Number | Who sends it | By default |
|--------|--------|--------------|------------|
| INT | 2 | Ctrl-C | ends |
| TERM | 15 | `kill`, a system that shuts down, `docker stop` | ends |
| HUP | 1 | the terminal closes. For services, by custom, "reload" | ends |
| QUIT | 3 | Ctrl-\\ | ends, with a core dump |
| PIPE | 13 | writing to a pipe that nobody reads | ends |
| KILL | 9 | `kill -9` | ends, and **cannot be caught** |
| STOP, TSTP, CONT | | Ctrl-Z is TSTP | stop and continue |
| USR1, USR2 | | whatever you want | ends |

`trap -l` lists them. The exit code of a process killed by a signal is 128 plus its number: 143 for TERM.

## `trap`

`trap 'COMMANDS' SIGNAL...` says what to do when one arrives:

```console
$ cat s.sh
trap 'echo "got TERM"' TERM
kill -TERM $$
echo "goes on"
$ bash s.sh
got TERM
goes on
```

After the trap, the script **continues where it was**. To end, the trap must say `exit`.

| | |
|---|---|
| `trap '' INT` | ignore it. The programs that you start ignore it too |
| `trap - INT` | back to the default |
| `trap -p` | list the traps |

Besides signals, there are four events of Bash: `EXIT`, `ERR` (exercise 08), `DEBUG` (exercise 14) and `RETURN`.

## `EXIT`: cleaning up

It runs when the script ends, for any reason: the last line, `exit`, `set -e`, Ctrl-C, or TERM. Only KILL, or a power cut, escape it.

```sh
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
```

```console
$ cat s.sh
trap 'echo bye' EXIT
kill -TERM $$
echo never
$ bash s.sh; echo "code $?"
bye
code 143
```

- Write the trap **right after** creating what it deletes.
- Use single quotes, so that the variables are read at the end, and not when defining it.
- On entry, `$?` is the exit code of the script. A function can save it: `local code=$?`. The trap does not change the code, unless it calls `exit`.
- A second `trap ... EXIT` **replaces** the first. If you have several things to clean, use one function.
- Subshells do not inherit it, so they do not delete your files.

### Temporary files

`mktemp` creates a file, and `mktemp -d` a folder, with a name that nobody can guess, and that only you can read:

```console
$ mktemp -d
/tmp/tmp.e4IPpn0kFk
```

`/tmp/myscript.$$` is not safe. Somebody else can predict it, and put a link there to one of your files.

If you are going to replace a file, create the temporary one **in the same folder**: `mktemp "$file.XXXXXX"`. Only within the same file system is `mv` atomic.

## When traps run

Bash runs the trap **between** commands. If a program is running in the foreground, it waits for it to end:

```console
$ cat slow.sh
trap 'echo "got it after ${SECONDS}s"; exit' TERM
sleep 2
$ cat fast.sh
trap 'echo "got it after ${SECONDS}s"; kill "$pid"; exit' TERM
sleep 2 & pid=$!
wait "$pid"
$ for s in slow fast; do bash $s.sh & sleep 0.3; kill $!; wait $!; done
got it after 2s
got it after 0s
```

The exception is `wait`, which a signal interrupts. So a script that must react quickly runs its slow commands in the background, and waits for them.

With Ctrl-C there is a difference: the terminal sends INT to **all** the processes in the foreground, so the program also receives it. With `kill PID`, only the script does. Its children go on alone, unless the trap kills them.

## A service that stops well

A process that is told to stop should finish what it has in its hands, and not start anything new. The simplest is that the traps only take note:

```sh
stop=no
trap 'stop=yes' TERM INT
while [[ $stop == no ]]; do
    process_one
done
```

In Docker or systemd, after TERM you have some seconds (10 and 90, by default) before KILL arrives.

In a container, your script may be process number 1, which has another rule: signals without a trap are **ignored**. Without a trap for TERM, `docker stop` takes ten seconds.

### Dying from the signal

If your script handles INT only to clean up, the best is to clean in `EXIT`, and leave INT alone. So whoever called it sees that it died from the signal, and a Ctrl-C also stops the loop in which it was running.

## Debugging tips

- `kill -l 143` says the name: `TERM`.
- `kill -TERM PID` from another terminal, to try a trap.
- `strace -f -e trace=signal ./script.sh` shows each signal that arrives.
- An `echo` at the start of the trap, towards stderr.

## Common pitfalls

- `trap "rm -rf $tmp" EXIT`, with double quotes, before giving `tmp` a value.
- `rm -rf "$tmp"` with an empty `tmp` does nothing, but `rm -rf "$tmp"/*` deletes everything. Check it.
- A trap for `INT` without `exit`: Ctrl-C no longer stops the script.
- Doing complicated things inside a trap. It can run between any two commands.

## Further reading

- `help trap`; `man 7 signal`; `man mktemp`
- [mywiki.wooledge.org/SignalTrap](https://mywiki.wooledge.org/SignalTrap)
