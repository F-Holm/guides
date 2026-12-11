# 17 · Sockets with RAII

## Goals

- Wrap POSIX file descriptors in a move-only RAII type, so that no error path can leak or double-close a socket.
- Build stream and listener classes on top of it, with errors reported as `std::system_error`.
- Handle what TCP really does: byte streams, partial writes, `SIGPIPE`, timeouts, IPv4 and IPv6.
- Write a thread-per-client server that shuts down cleanly on `SIGINT`/`SIGTERM`.

[C exercise 17](../../c/17-tcp-sockets/theory.md) explains the socket calls themselves (`socket`, `bind`, `listen`, `accept`, `connect`, `getaddrinfo`, byte order). This exercise is about making them safe and pleasant to use from C++.

## The problem: every path must close

In C, every early return must remember to close what was opened:

```c
int fd = socket(...);
if (fd < 0) return -1;
if (bind(fd, ...) != 0) { close(fd); return -1; }       // remember to close
if (listen(fd, 64) != 0) { close(fd); return -1; }      // and again
```

In C++ an exception can leave a function at almost any line, so "remember to close" cannot work. The answer is the same as for memory (exercise 05): an object that owns the descriptor and closes it in its destructor.

## An owning descriptor type

```cpp
class Socket {
public:
    Socket() noexcept = default;
    explicit Socket(int fd) noexcept : fd_(fd) {}
    ~Socket() { reset(); }

    Socket(const Socket &) = delete;                    // two owners would close twice
    Socket &operator=(const Socket &) = delete;
    Socket(Socket &&other) noexcept : fd_(std::exchange(other.fd_, -1)) {}
    Socket &operator=(Socket &&other) noexcept {
        if (this != &other) {
            reset(std::exchange(other.fd_, -1));        // close ours, take theirs
        }
        return *this;
    }

    int fd() const noexcept { return fd_; }
    explicit operator bool() const noexcept { return fd_ >= 0; }
    void reset(int fd = -1) noexcept {
        if (fd_ >= 0) ::close(fd_);
        fd_ = fd;
    }

private:
    int fd_ = -1;    // -1: owns nothing
};
```

- **Move-only**, like `std::unique_ptr`: one owner, so one `close`. A moved-from `Socket` holds -1 and closes nothing.
- `std::exchange(other.fd_, -1)` reads the old value and writes the new one in one expression.
- **Moves are `noexcept`**: `std::vector<Socket>` then moves its elements when it grows, instead of trying to copy them (exercise 06).
- **The destructor ignores `close` errors**: it cannot throw, and there is nothing useful to do. On Linux, do not retry `close` after `EINTR`: the descriptor is already closed, and its number may already belong to another thread's new file.

Why not `std::unique_ptr`? Its deleter works with pointers, and a descriptor is an `int`. A small class is clearer. (`unique_resource` was proposed for that, but is not in the standard.) `unique_ptr` with a custom deleter is perfect for C APIs that do use pointers, such as `getaddrinfo`:

```cpp
using AddrInfo = std::unique_ptr<addrinfo, decltype(&freeaddrinfo)>;

addrinfo *res = nullptr;
if (int rc = getaddrinfo(host, port, &hints, &res); rc != 0)
    throw std::runtime_error(gai_strerror(rc));
AddrInfo list(res, &freeaddrinfo);         // freed on every path from here on
```

## Layers: ownership, then operations

```
Socket        owns the descriptor; knows nothing about TCP
TcpStream     a connected socket: connect, send_all, read_line, timeouts, shutdown_write
TcpListener   a listening socket: bind, accept, shutdown
```

`TcpStream` and `TcpListener` contain a `Socket`. They need no destructor, copy or move operations of their own: the defaults do the right thing (the rule of zero, exercise 05).

## Errors: `std::system_error`

Each failing call becomes an exception carrying `errno`:

```cpp
[[noreturn]] void throw_errno(const std::string &what) {
    throw std::system_error(errno, std::generic_category(), what);
}

if (::listen(fd, backlog) != 0) throw_errno("listen");
```

`what()` gives a readable message (`bind 127.0.0.1:7878: Address already in use`), and callers compare the code portably with `std::errc`:

```cpp
try {
    auto conn = net::TcpStream::connect("127.0.0.1", port);
} catch (const std::system_error &e) {
    if (e.code() == std::errc::connection_refused) { /* nothing listens there */ }
}
```

Read `errno` immediately: any other call, even logging, may change it. `getaddrinfo` does not use `errno`; it returns its own codes, described by `gai_strerror`.

## TCP is a byte stream

TCP delivers bytes in order, but it does **not** preserve the boundaries between your `send` calls. Two writes may arrive as one read, and one write may arrive as several:

```cpp
client.send_all("hello\r\nwor");
client.send_all("ld\n");
server.read_line();   // "hello"
server.read_line();   // "world", assembled from both writes
```

So a protocol needs framing: here, one command per line. `read_line` keeps the bytes it has received after the last `'\n'` in a buffer, for the next call.

### Partial writes and `SIGPIPE`

`send` may write only part of the data (when the socket buffer is full). `send_all` loops:

```cpp
void TcpStream::send_all(std::string_view data) {
    while (!data.empty()) {
        const ssize_t n = ::send(fd, data.data(), data.size(), MSG_NOSIGNAL);
        if (n < 0) {
            if (errno == EINTR) continue;    // interrupted by a signal: retry
            throw_errno("send");
        }
        data.remove_prefix(static_cast<std::size_t>(n));
    }
}
```

Writing to a connection the peer has closed raises `SIGPIPE`, whose default action **kills the process**. That is fatal for a server: one client that disconnects would stop it. `MSG_NOSIGNAL` turns the signal into an `EPIPE` error, which becomes an exception like any other. (Alternatives: `signal(SIGPIPE, SIG_IGN)` for the whole process; on macOS, the `SO_NOSIGPIPE` socket option.)

## Addresses: IPv4, IPv6, any port

- `getaddrinfo` returns a **list** of addresses (`localhost` is `::1` and `127.0.0.1`). `connect` tries each in turn. Each attempt uses a `Socket`, so a failed attempt closes its own descriptor.
- A wildcard listener (`""`) binds the IPv6 any-address `::` with `IPV6_V6ONLY` set to 0. One socket then accepts both families, and IPv4 clients appear as `[::ffff:127.0.0.1]:port`.
- `SO_REUSEADDR` lets a restarted server bind its port at once, instead of failing with `EADDRINUSE` while old connections sit in `TIME_WAIT`.
- **Port 0** asks the kernel for any free port. `getsockname` tells you which one it picked. Tests use it, so that they never collide with another program.
- `SOCK_CLOEXEC` closes the descriptor in child processes after `exec`, so that a child does not keep a connection open by accident.

## Small messages: `TCP_NODELAY`

By default, TCP uses Nagle's algorithm: while a small segment is unacknowledged, it holds back the next small write, to combine them. The receiver, meanwhile, delays its acknowledgements (up to about 40 ms on Linux), hoping to send them with a reply. A server that answers two pipelined commands with two small writes hits both: the second reply waits for an acknowledgement that the client is delaying.

```cpp
const int one = 1;
setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);   // send small writes at once
```

Exercise 18's load generator measured this server on a 12-thread laptop. It sends a `SET` and a `GET` in one write, then waits for both replies:

| Server | 50 connections × 200 rounds (20 000 requests) |
|--------|-----------------------------------------------|
| without `TCP_NODELAY` on accepted sockets | 8.80 s, about 2 300 requests/s |
| with `TCP_NODELAY` | 0.30–0.34 s, about 60 000 requests/s |

`TcpStream::connect` and `TcpListener::accept` both set it. The alternative is to combine the replies into one write yourself.

## Timeouts

A blocking `recv` waits forever for a silent client. `SO_RCVTIMEO` sets a limit; when it expires, `recv` fails with `EAGAIN`, so `read_line` throws `std::errc::resource_unavailable_try_again`:

```cpp
conn.set_timeout(std::chrono::seconds(300));
```

## A thread-per-client server

```cpp
auto listener = net::TcpListener::bind("", 7878);
while (true) {
    net::TcpStream conn = listener.accept();
    workers.emplace_back([&store, c = std::move(conn)]() mutable {   // the thread owns the connection
        serve(std::move(c), store);
    });
}
```

- The lambda **captures the connection by move**. The worker thread owns it, and its descriptor closes when `serve` returns, however it returns.
- Shared state (the key-value store) needs synchronization: a `std::shared_mutex`, so that many `GET`s can run at once (exercise 12).
- `std::osyncstream(std::cerr) << ...` (C++20, `<syncstream>`) writes each message as a whole, so log lines from different threads never interleave.
- A thread per client is simple, and fine for tens or hundreds of clients. For thousands, one thread per connection costs too much memory and switching: that is what the asynchronous I/O of exercise 18 solves.

## Clean shutdown

`SIGTERM` (from `kill`, systemd or `docker stop`) should stop the server cleanly: stop accepting, disconnect every client, join every thread, exit 0. Three techniques make that work.

**1. Receive signals in a thread, with `sigwait`.** A signal handler may only call async-signal-safe functions: no locks, no `std::cout`, no `new`. Instead, block the signals in every thread (threads inherit the mask of their creator, so do it first), and wait for them in one ordinary thread:

```cpp
sigset_t signals;
sigemptyset(&signals);
sigaddset(&signals, SIGINT);
sigaddset(&signals, SIGTERM);
pthread_sigmask(SIG_BLOCK, &signals, nullptr);      // before creating any thread

std::jthread signal_thread([&] {
    int sig;
    sigwait(&signals, &sig);                        // ordinary code from here on
    stopping = true;
    listener.shutdown();
    registry.shutdown_all();
});
```

**2. Wake blocked threads with `shutdown()`, not `close()`.** `shutdown(fd, SHUT_RDWR)` makes a thread blocked in `accept` fail, and one blocked in `recv` return 0 (end of stream). Each thread still owns its descriptor and closes it itself. Closing a descriptor that another thread is using is a race: the number can be reused at once for a new file.

To find the clients, the server keeps a registry of their descriptors. An RAII `Registration` object adds a descriptor and removes it before the connection closes it, so the registry never holds a closed (possibly reused) number. A `closed_` flag handles the last race: a client accepted just before the signal, whose thread registers just after `shutdown_all` ran.

**3. Mind the destruction order.** Local objects are destroyed in reverse order of declaration. In `kvserver`, the workers are declared after the store and the registry, so they are joined while those still exist. If `main` leaves by an exception, `signal_thread` is still blocked in `sigwait`, and joining it would wait forever. A scope guard, **declared last** so that it is destroyed **first**, sends the process the signal that `signal_thread` waits for:

```cpp
std::list<Worker> workers;
const ScopeExit wake_signal_thread([&] {
    if (!stopping) ::kill(::getpid(), SIGTERM);
});
```

While writing this solution, the guard was first declared **before** `workers`. On an error, the workers' destructors then waited for their clients to disconnect before the guard ever ran: the server took 3 seconds to exit instead of 40 ms.

## Debugging tips

Talk to the server by hand with netcat. `QUIT` makes the server close the connection, which ends `nc`:

```console
$ printf 'SET greeting hello world\nGET greeting\nKEYS\nQUIT\n' | nc localhost 7878
OK
VALUE hello world
KEYS greeting
BYE
```

See the sockets: `ss -tlnp` lists listening sockets with their process, and `ss -tnp` lists connections. `/proc/PID/fd` lists every open descriptor, so a leak shows up as a growing list:

```console
$ ss -tlnp 'sport = :7878'
State  Recv-Q Send-Q Local Address:Port Peer Address:PortProcess
LISTEN 0      64                 *:7878            *:*    users:(("kvserver",pid=65955,fd=3))
$ ss -tnp 'sport = :7878 or dport = :7878'
State Recv-Q Send-Q      Local Address:Port        Peer Address:Port Process
ESTAB 0      0               127.0.0.1:41814          127.0.0.1:7878  users:(("kvclient",pid=65966,fd=3))
ESTAB 0      0      [::ffff:127.0.0.1]:7878  [::ffff:127.0.0.1]:41814 users:(("kvserver",pid=65955,fd=4))
$ ls -l /proc/65955/fd
3 -> socket:[709887]           the listener
4 -> socket:[709888]           the connected client
```

Stop in the handler of one client's thread. gdb switches to the thread that hit the breakpoint:

```console
$ gdb -q build/debug/kvserver
(gdb) break kv::handle
(gdb) run -p 7878
        ... in another terminal: kvclient 'GET a'
Thread 3 "kvserver" hit Breakpoint 1, kv::handle (store=..., line="GET a") at src/kv.cpp:56
(gdb) info threads
  Id   Target Id                                    Frame
  1    Thread 0x7ffff7f77780 (LWP 66199) "kvserver" __syscall_cancel_arch () ...     main, in accept()
  2    Thread 0x7ffff77ff6c0 (LWP 66202) "kvserver" __syscall_cancel_arch () ...     signal_thread, in sigwait()
* 3    Thread 0x7ffff6ffe6c0 (LWP 66233) "kvserver" kv::handle (store=..., line="GET a") at src/kv.cpp:56
(gdb) frame 1
#1  ... in (anonymous namespace)::serve (conn=..., store=..., registry=..., idle=std::chrono::duration = { 300s }) at src/kvserver.cpp:81
(gdb) print peer
$1 = "[::ffff:127.0.0.1]:56296"
```

lldb, with a clang++ build: `breakpoint set -n kv::handle`, `process launch -- -p 7878`, `thread list`, `frame select 1`, `frame variable peer`. `thread apply all bt` (gdb) or `bt all` (lldb) shows where **every** thread is waiting: the first command to run when a server hangs.

A server under the debugger stops every thread at a breakpoint, so clients may time out meanwhile. Use long timeouts (`-t 3600`) while debugging.

## Common pitfalls

- Copying a descriptor-owning type (two closes), or using a moved-from one.
- Assuming one `send` is one `recv`: TCP has no message boundaries.
- Ignoring the return value of `send` (partial writes).
- Dying from `SIGPIPE` when a client disconnects.
- Calling non-async-signal-safe functions in a signal handler.
- `close()`-ing a descriptor that another thread is blocked on, instead of `shutdown()`.
- Forgetting that `localhost` may be IPv6 first, or binding only `0.0.0.0` (IPv4).
- **ADL surprises**: an unqualified call `exchange(conn, line)` to your own helper also finds `std::exchange` (because `line` is a `std::string`), which may be the better match. This solution's first draft failed to compile with that call. Give helpers distinctive names, or qualify the call.

## Further reading

- `man 7 socket`, `man 7 tcp`, `man 7 ipv6`, `man 2 send`, `man 3 getaddrinfo`, `man 3 sigwait`
- W. Richard Stevens, *UNIX Network Programming, Vol. 1*
- cppreference: *std::system_error*, *std::errc*, *std::osyncstream*, *std::jthread*
