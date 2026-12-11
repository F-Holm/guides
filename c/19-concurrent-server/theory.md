# 19 · Concurrent server with `poll`

## Goals

- Serve many clients from **one thread** with I/O multiplexing (`poll`).
- Use non-blocking sockets, with per-connection input and output buffers.
- Handle slow clients, partial lines and graceful shutdown.
- Know `epoll` and `kqueue`, and when to use them.

## The problem with blocking I/O

A server that calls `recv` on client A blocks until A sends something. Meanwhile, B and C are ignored. Exercise 17 solved this with one process per client. That is simple, but a process or thread per connection costs memory and scheduling time, and sharing state between them (a chat room!) needs IPC or locks.

**I/O multiplexing** asks the kernel: "tell me which of these descriptors are ready", then handles only those. One thread, thousands of connections, and shared state with no locks.

## `poll`

```c
#include <poll.h>

struct pollfd fds[MAX];
fds[0] = (struct pollfd){.fd = listen_fd, .events = POLLIN};
fds[1] = (struct pollfd){.fd = client_fd, .events = POLLIN | POLLOUT};

int n = poll(fds, nfds, timeout_ms);       /* -1 = wait forever */
for (nfds_t i = 0; i < nfds; i++) {
    if (fds[i].revents & (POLLERR | POLLHUP)) { /* error, or the peer hung up */ }
    if (fds[i].revents & POLLIN)  { /* readable: data, a new connection, or EOF */ }
    if (fds[i].revents & POLLOUT) { /* writable: there is room in the send buffer */ }
}
```

- **The listening socket is readable** when a connection is waiting: `accept` will not block.
- **A connected socket is readable** when data **or EOF** is available (`recv` returns 0).
- `select` is the older API, limited to descriptor numbers below `FD_SETSIZE` (1024). Prefer `poll`.

## Non-blocking sockets

Readiness is a hint, not a guarantee, and one readable event may cover more data than one `recv` reads. So make every socket **non-blocking**, and treat `EAGAIN`/`EWOULDBLOCK` as "nothing more for now":

```c
#include <fcntl.h>

int flags = fcntl(fd, F_GETFL, 0);
fcntl(fd, F_SETFL, flags | O_NONBLOCK);

ssize_t n = recv(fd, buf, sizeof buf, 0);
if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
    /* no data right now: go back to poll */
}
```

On Linux, `accept4(lfd, NULL, NULL, SOCK_NONBLOCK)` creates the client socket non-blocking directly.

## Per-connection state

With a single thread there is no call stack per client, so each client's progress lives in a struct:

```c
struct client {
    int fd;
    char in[4096];   size_t in_len;      /* bytes received, not yet a complete line */
    char *out;       size_t out_len;     /* bytes waiting to be sent */
    char nick[32];
};
```

- **Input**: append what `recv` returns to `in`, extract every complete line (up to `'\n'`), and keep the remainder for next time. A line can arrive split over several reads, or several lines in one read.
- **Output**: never block on `send`. Append the data to `out`, try to send it immediately, and keep the rest. Ask for `POLLOUT` **only** while `out_len > 0`. A socket is almost always writable, so asking permanently makes `poll` return immediately in a busy loop.

## Slow clients and backpressure

A client that never reads makes its output buffer grow without bound when you broadcast to it. Set a limit (say 64 KiB): when a client exceeds it, disconnect it. A single slow consumer must not exhaust the server's memory.

Similarly, limit the input: a "line" with no `'\n'` after 4 KiB is an error, not something to buffer forever.

## The event loop

```
loop:
    build pollfd array: listener (POLLIN), self-pipe (POLLIN), each client (POLLIN, + POLLOUT if out_len > 0)
    poll(...)
    if listener readable: accept every pending connection (until EAGAIN)
    for each client:
        if POLLIN:  read until EAGAIN; split lines; handle each line (may queue output for many clients)
        if POLLOUT: flush its output buffer
        if error / EOF / over limits: mark it for removal
    remove the marked clients (not while iterating!)
```

Removing clients while iterating over them, for example because a broadcast to a slow client disconnects it, is a classic source of bugs. Mark them, then sweep afterwards.

## Graceful shutdown: the self-pipe trick

A signal handler cannot safely call the server's code. But it may call `write`, so:

```c
static int wake_pipe[2];

static void on_signal(int sig) {
    int saved = errno;
    char c = (char)sig;
    (void)write(wake_pipe[1], &c, 1);     /* async-signal-safe */
    errno = saved;
}
```

`poll` watches `wake_pipe[0]`. When it becomes readable, the main loop knows a signal arrived, tells every client "server shutting down", flushes, and exits cleanly. (Linux also offers `signalfd`.)

## Scaling: `epoll` and `kqueue`

`poll` passes the whole array to the kernel on every call: O(n) per iteration. With 10,000 mostly idle connections, that adds up. Linux's `epoll` (and BSD/macOS's `kqueue`) keep the interest list *in the kernel*, and only return the ready descriptors:

```c
int ep = epoll_create1(0);
struct epoll_event ev = {.events = EPOLLIN, .data.ptr = client};
epoll_ctl(ep, EPOLL_CTL_ADD, client->fd, &ev);

struct epoll_event ready[64];
int n = epoll_wait(ep, ready, 64, -1);
```

Libraries like **libevent**, **libuv** (Node.js) and **libev** wrap these APIs portably. The *architecture* (non-blocking I/O, per-connection buffers, an event loop) is the same for all of them.

## Debugging tips

- Log every state transition with the client's fd and nick: "fd 7 (ana): +POLLOUT, 120 bytes queued".
- Hangs: attach gdb/lldb and print the `pollfd` array (`print *fds@nfds` in gdb, `parray nfds fds` in lldb). Is a descriptor missing, or are you asking for `POLLOUT` forever?
- `strace -e trace=poll,recvfrom,sendto,accept4 ./server` shows the loop in action.
- Simulate a slow client: `nc localhost 9000 > /dev/null & kill -STOP $!` (it stops reading).
- Load test: `for i in $(seq 500); do (sleep 30 | nc localhost 9000 > /dev/null &); done`, then check `ls /proc/<pid>/fd | wc -l`.

## Common pitfalls

- Forgetting `O_NONBLOCK`, so one client stalls everybody.
- Requesting `POLLOUT` permanently: a 100% CPU busy loop.
- Assuming one `recv` is one line.
- Calling `close` on a client but leaving it in the array.
- Modifying the client list while iterating over it.
- Unbounded buffers.

## Further reading

- `man 2 poll`, `man 7 epoll`, `man 2 accept4`
- Dan Kegel, *The C10K problem*: <http://www.kegel.com/c10k.html>
- libuv design overview: <https://docs.libuv.org/en/v1.x/design.html>
