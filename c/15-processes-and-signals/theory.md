# 15 · Processes and signals

## Goals

- Create processes with `fork`, run programs with `exec`, and reap them with `waitpid`.
- Connect processes with pipes and redirect their I/O with `dup2`.
- Handle signals correctly with `sigaction`.
- Debug programs that fork.

## Processes

A process is a running program: its own address space, open file descriptors, environment and process ID (PID). Explore them with `ps`, `pstree`, `top` and `/proc/<pid>/`.

### `fork`: duplicate the process

```c
#include <sys/types.h>
#include <unistd.h>

pid_t pid = fork();
if (pid < 0) {
    perror("fork");
} else if (pid == 0) {
    /* child: a copy of the parent (copy-on-write); getpid() is new */
} else {
    /* parent: pid is the child's PID */
}
```

Both processes continue from the same point. The child inherits copies of the memory, the file descriptors (which share file offsets with the parent's), the environment, and the signal dispositions.

Flush stdio before `fork`, or the unflushed buffer is duplicated and printed twice: `fflush(stdout)`.

### `exec`: replace the program

```c
char *argv[] = {"ls", "-l", "/tmp", NULL};
execvp(argv[0], argv);        /* searches PATH; only returns on failure */
perror("execvp");
_exit(127);                   /* in a child after a failed exec: _exit, not exit */
```

The family: `execl`, `execlp`, `execle`, `execv`, `execvp`, `execve` (`l` = list of arguments, `v` = vector, `p` = search `PATH`, `e` = explicit environment). File descriptors stay open across `exec` unless they are marked `O_CLOEXEC`/`FD_CLOEXEC`.

`_exit` skips `atexit` handlers and stdio flushing, which belong to the parent's copy of the state.

### `waitpid`: collect the child

```c
#include <sys/wait.h>

int status;
if (waitpid(pid, &status, 0) < 0) { perror("waitpid"); }
if (WIFEXITED(status)) {
    printf("exited with %d\n", WEXITSTATUS(status));
} else if (WIFSIGNALED(status)) {
    printf("killed by signal %d\n", WTERMSIG(status));
}
```

A child that has exited but has not been waited for is a **zombie**. It keeps its PID and exit status until its parent reaps it. If the parent dies first, the child becomes an **orphan** and is adopted by `init` (PID 1), which reaps it. `waitpid(-1, &st, WNOHANG)` reaps any child without blocking.

`posix_spawn` is a simpler, often faster, alternative to fork + exec when you need nothing in between.

## Pipes and redirection

```c
int fds[2];
pipe(fds);               /* fds[0]: read end, fds[1]: write end */
```

A pipe is a one-way kernel buffer. Readers get EOF only when **every** write end is closed, in every process. That is the most common bug: forgetting to close an unused end, so the reader waits forever.

`ls | wc -l`, by hand:

```c
int fds[2];
pipe(fds);

if (fork() == 0) {                  /* ls */
    dup2(fds[1], STDOUT_FILENO);    /* stdout -> the pipe's write end */
    close(fds[0]);
    close(fds[1]);
    execlp("ls", "ls", (char *)NULL);
    _exit(127);
}
if (fork() == 0) {                  /* wc -l */
    dup2(fds[0], STDIN_FILENO);     /* stdin <- the pipe's read end */
    close(fds[0]);
    close(fds[1]);
    execlp("wc", "wc", "-l", (char *)NULL);
    _exit(127);
}
close(fds[0]);                      /* the parent must close both ends too! */
close(fds[1]);
while (wait(NULL) > 0) { }
```

`dup2(old, new)` makes `new` refer to the same open file as `old`. Redirecting `> out.txt` is `open` + `dup2(fd, STDOUT_FILENO)` in the child, before `exec`.

## Signals

Signals are asynchronous notifications sent to a process: `SIGINT` (Ctrl-C), `SIGTERM` (polite termination), `SIGKILL` (cannot be caught), `SIGCHLD` (a child changed state), `SIGPIPE` (writing to a pipe or socket nobody reads), `SIGSEGV` (invalid memory access), `SIGALRM`, `SIGUSR1`/`SIGUSR2`. `kill -l` lists them, and `kill(pid, sig)` sends one.

Each signal has a *disposition*: the default action (terminate, ignore, stop, or core dump), ignore (`SIG_IGN`), or a handler function.

### `sigaction`

Use `sigaction`, not `signal`, whose behavior varies between systems:

```c
#include <signal.h>

static volatile sig_atomic_t got_sigint = 0;

static void on_sigint(int sig) {
    (void)sig;
    got_sigint = 1;               /* only set a flag */
}

struct sigaction sa = {0};
sa.sa_handler = on_sigint;
sigemptyset(&sa.sa_mask);         /* signals blocked while the handler runs */
sa.sa_flags = SA_RESTART;         /* restart interrupted read() and others, instead of EINTR */
sigaction(SIGINT, &sa, NULL);
```

### What a handler may do

A handler can interrupt the program **anywhere**, even halfway through `malloc` or `printf`. It may only call **async-signal-safe** functions (`write`, `_exit`, `waitpid`, `kill`... see `man 7 signal-safety`), and should only touch `volatile sig_atomic_t` variables. **No `printf`, no `malloc`.** The safe pattern is to set a flag and act on it in the main loop. For event loops, the *self-pipe trick* writes a byte to a pipe that `poll` watches (exercise 19).

### Signals and child processes

- A shell **ignores** `SIGINT`, but restores the default in the child before `exec`. Otherwise Ctrl-C would kill the shell instead of the running command. Ignored dispositions are inherited across `exec`; handlers are reset to the default.
- Writing to a closed pipe raises `SIGPIPE`, which kills the process by default. Servers usually ignore it (`signal(SIGPIPE, SIG_IGN)`) and handle the `EPIPE` error instead.

## Debugging tips

```
# gdb                                         # lldb
(gdb) set follow-fork-mode child              (lldb) settings set target.process.follow-fork-mode child
(gdb) set detach-on-fork off                  # debug both parent and child (gdb: `info inferiors`)
(gdb) catch fork / catch exec                 (lldb) process attach --name prog --waitfor
(gdb) handle SIGINT stop print pass           (lldb) process handle SIGINT -s true -p true -n true
(gdb) info signals
```

- `strace -f ./prog` follows children: every `clone`, `execve`, `wait4` and `pipe2` call.
- `ls -l /proc/<pid>/fd` shows which pipe ends a process still holds (the usual reason a pipeline hangs).

## Common pitfalls

- Not closing unused pipe ends, so the pipeline hangs.
- Calling `exit` instead of `_exit` in a child after a failed `exec`: stdio buffers are flushed twice.
- Not reaping children, which leaves zombies behind.
- `printf` in a signal handler.
- Forgetting that `fork` duplicates unflushed stdio buffers.
- Building an argument vector without the terminating `NULL`.

## Further reading

- `man 2 fork`, `man 3 exec`, `man 2 waitpid`, `man 2 pipe`, `man 2 sigaction`, `man 7 signal`, `man 7 signal-safety`
- *Advanced Programming in the UNIX Environment* (Stevens & Rago), chapters 8–10
