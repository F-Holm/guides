# 11 · Processes and job control

## Goals

- Run commands in the background, wait for them, and know how they ended.
- Run several at the same time, with a limit.
- Know what a subshell is.
- Avoid races, with a lock.

## Foreground and background

Normally, Bash waits for each command to end. With `&`, it does not:

```console
$ sleep 5 &
[1] 4711
$ jobs
[1]+  Running                    sleep 5 &
```

| | |
|---|---|
| `$!` | the PID of the last one in the background |
| `jobs`, `fg %1`, `bg %1` | list, bring to the foreground, continue in the background |
| Ctrl-Z | stop the one in the foreground. Then, `bg` or `fg` |
| `wait`, `wait PID` | wait for all, or for one. With a PID, `$?` is its exit code |
| `kill PID`, `kill %1` | ask it to end (the signal TERM) |
| `kill -0 PID` | only check that it exists |
| `disown`, `nohup CMD &` | do not end it when the terminal closes |

```console
$ (exit 3) & wait $!; echo "code $?"
code 3
```

`wait` without arguments waits for everything, but its exit code is always 0. The failures are lost. Keep the PIDs:

```sh
pids=()
for host in "${hosts[@]}"; do
    check "$host" &
    pids+=($!)
done
for pid in "${pids[@]}"; do
    wait "$pid" || failed=1
done
```

## In parallel

```console
$ time (for i in 1 2 3 4; do sleep 0.2; done)
real	0m0.807s
$ time (for i in 1 2 3 4; do sleep 0.2 & done; wait)
real	0m0.203s
```

This starts everything at once. With 10 000 files, that is 10 000 processes. A limit is needed, for example the number of processors, `nproc`.

**`xargs -P`** is the easy way:

```sh
find . -name '*.png' -print0 | xargs -0 -P "$(nproc)" -n 1 optimize
```

`-0` is for names separated by zeros, `-n 1` is one for each process, and `-I{}` puts the argument in any place. The code is 123 if any failed. The output of different processes can be mixed.

**`wait -n`** (Bash 4.3) waits for **any** to end, and `-p var` (5.1) says which. With it you can keep N running:

```sh
for item in "${items[@]}"; do
    ((running < limit)) || { wait -n; ((running -= 1)); }
    work "$item" &
    ((running += 1))
done
wait
```

## Subshells

A subshell is a copy of the shell, in another process. It starts with a copy of the variables, and what it changes is lost:

```console
$ x=1; (x=2; echo "in $x"); echo "out $x"
in 2
out 1
```

They are created by `( )`, `$( )`, each part of a pipe, and everything with `&`. `$$` is always the PID of the main shell, and `$BASHPID`, that of the current one.

`exec CMD` without redirections is the opposite: it **replaces** the shell with the program. Nothing after it runs. Wrappers use it as their last line: `exec java -jar app.jar "$@"`. So signals reach the program, with no shell in between.

## Time limits

```console
$ timeout 0.1 sleep 5; echo "code $?"
code 124
```

`timeout -k 5 60 cmd` sends TERM after 60 seconds, and KILL 5 seconds later if it is still alive. Put one on everything that uses the network.

## Races

Two processes that read, compute and write the same file can step on each other:

```console
$ echo 0 > c
$ for i in {1..50}; do (n=$(< c); echo $((n + 1)) > c) & done; wait; cat c
46
```

`flock` (Linux, package util-linux) makes them take turns. The lock belongs to an open file, and it is released when the file is closed, also if the process dies:

```console
$ for i in {1..50}; do (flock 9; n=$(< c); echo $((n + 1)) > c) 9> lock & done; wait; cat c
50
```

So that only one copy of a script runs: `exec 9> /run/lock/my.lock; flock -n 9 || exit 1`.

Without `flock`, `mkdir lock` is a lock: it is atomic, and fails if the folder exists. But nobody deletes it if the script dies.

## Debugging tips

- `ps -f --forest`, `pstree -p $$`, `pgrep -a name`, `top`.
- `STAT` in `ps`: `R` running, `S` sleeping, `T` stopped, `Z` zombie, which has ended, and whose parent has not waited for it.
- `lsof -p PID`, or `/proc/PID/`, for what a process has open.
- With `set -x`, add `$BASHPID` to `PS4` to tell the processes apart.

## Common pitfalls

- Reading from stdin in the background. Without job control, Bash connects it to `/dev/null`.
- `cmd & pid=$!` in a pipe: `$!` is the PID of the last part.
- `kill -9` as the first option. The program cannot clean up. First TERM, and then KILL.
- Killing by name, `pkill python`. It kills others' processes too.
- `sleep 1` so that "surely it has already started". Wait for the condition, in a loop, with a limit.

## Further reading

- `man bash`, "JOB CONTROL"; `help wait`, `man xargs`, `man flock`, `man timeout`
- GNU parallel, for more complex cases: gnu.org/software/parallel
