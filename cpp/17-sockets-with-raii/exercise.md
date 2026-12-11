# 17 · Exercise: a key-value server over RAII sockets

## Dependencies

- `g++` ≥ 14 or `clang++` ≥ 18, `make` or `cmake`
- `netcat` (OpenBSD variant) and `iproute2` (`ss`) to test and inspect by hand; `gdb` or `lldb`

```sh
sudo apt install build-essential clang cmake ninja-build netcat-openbsd iproute2 gdb lldb   # Debian/Ubuntu
sudo dnf install gcc-c++ clang cmake ninja-build netcat iproute gdb lldb                   # Fedora
xcode-select --install && brew install cmake ninja                                          # macOS (see the note below)
```

The solution targets Linux: it uses `accept4`, `MSG_NOSIGNAL` and `SOCK_CLOEXEC`. On macOS, use `accept` + `fcntl(FD_CLOEXEC)` and the `SO_NOSIGPIPE` socket option instead (a stretch goal).

## Goal

Write a small library that makes POSIX TCP sockets safe to use from C++, then a key-value server and client on top of it. No descriptor may leak or be closed twice on any path, exceptions included. The server must keep running when one client misbehaves, and must stop cleanly on `SIGINT`/`SIGTERM`.

## Requirements

1. **`net::Socket`**: owns one descriptor, as described in the theory:
   - move-only, with `noexcept` moves; a moved-from `Socket` owns nothing;
   - closes in its destructor; `reset(fd = -1)`;
   - safe under self-move-assignment;
   - `fd()` and `explicit operator bool`.
2. **`net::TcpStream`**:
   - `connect(host, port)` tries every address of `getaddrinfo`, IPv6 and IPv4;
   - `send_all` handles partial writes and `EINTR`, and never raises `SIGPIPE`;
   - `read_line(max)`:
     - returns one line without `\n` (and without a `\r` before it);
     - returns a final line without `\n`, then `std::nullopt` at end of stream;
     - throws when a line exceeds `max` bytes;
   - `set_timeout`, `shutdown_write`.
3. **`net::TcpListener`**:
   - `bind(host, port)`: `""` means every address, IPv6 and IPv4 on one socket; port 0 picks a free port; uses `SO_REUSEADDR`;
   - `accept`, `port()`, and `shutdown()`, which wakes a thread blocked in `accept`.
4. Every system call failure throws `std::system_error` carrying `errno` and a message naming the operation (`connect 127.0.0.1:1: Connection refused`). A name that cannot be resolved throws a `std::runtime_error` with `gai_strerror`'s message.
5. **`kv::Store`** and **`kv::handle(store, line)`**:
   - a thread-safe map (`std::shared_mutex`) and the line protocol below;
   - kept apart from the sockets, so they can be tested without a network.

   | Command | Reply |
   |---------|-------|
   | `SET key value...` | `OK` (the value is the rest of the line) |
   | `GET key` | `VALUE value` or `NOT_FOUND` |
   | `DEL key` | `DELETED` or `NOT_FOUND` |
   | `KEYS` | `KEYS k1 k2 ...`, sorted |
   | `QUIT` | `BYE`, then the server closes the connection |
   | anything else | `ERR message`: `ERR empty command`, `ERR unknown command 'x'`, `ERR usage: GET key` |

6. **`kvserver [-H host] [-p port] [-t idle-seconds]`** (defaults: every address, 7878, 300):
   - prints `listening on ADDRESS` on stdout;
   - serves each client in its own `std::jthread` and logs connections to stderr;
   - disconnects a client idle for longer than `-t` seconds;
   - one client's error never stops the server.
7. On `SIGINT` or `SIGTERM`, `kvserver`:
   - stops accepting;
   - disconnects every client at once, even idle ones;
   - joins every thread;
   - prints `kvserver: stopped after N connection(s)`, and exits 0, all within a second.
   Use a `sigwait` thread, not a signal handler.
8. **`kvclient [-H host] [-p port] [command...]`** (defaults: `localhost`, 7878):
   - sends each argument as a command, or each line of stdin when there are no arguments;
   - prints each reply;
   - exits 1 with a message if the connection fails or the server closes it, and 2 on a usage error.
9. Tests:
   - unit tests for ownership (check with `fcntl(fd, F_GETFD)` that a descriptor is closed exactly when it should be);
   - unit tests for line framing across writes, large transfers, each error case, and the protocol;
   - a descriptor-leak check that counts `/proc/self/fd` before and after many connections and failures;
   - an end-to-end script that starts the server on a free port.

## Example

Terminal 1:

```console
$ kvserver -p 7878
listening on [::]:7878
kvserver: [::ffff:127.0.0.1]:36440 connected
kvserver: [::ffff:127.0.0.1]:36440 disconnected
kvserver: [::ffff:127.0.0.1]:36446 connected
kvserver: [::ffff:127.0.0.1]:36446 disconnected
kvserver: SIGTERM, shutting down
kvserver: stopped after 2 connection(s)
```

Terminal 2:

```console
$ kvclient 'SET greeting hello world' 'GET greeting' 'GET nothing'
OK
VALUE hello world
NOT_FOUND
$ printf 'SET a 1\nKEYS\n' | kvclient
OK
KEYS a greeting
$ kvclient -p 1 KEYS
kvclient: connect localhost:1: Connection refused
$ kill -TERM $(pidof kvserver)
```

With Ctrl-C, the server says `SIGINT` instead of `SIGTERM`. IPv4 clients appear as IPv6-mapped addresses (`::ffff:127.0.0.1`) because the wildcard listener is one dual-stack IPv6 socket.

## How to test

```sh
cd solution
make test                         # unit tests + tests/cli.sh (a real server on a free port)
make MODE=asan test               # AddressSanitizer + LeakSanitizer
make MODE=tsan test               # ThreadSanitizer: the server and the store are multithreaded
cmake -B build -G Ninja && cmake --build build && ctest --test-dir build
```

`tests/cli.sh` covers:
- the protocol;
- 20 concurrent clients;
- the idle timeout;
- connection refused and port in use;
- `SIGTERM` with a client connected (exit code and time).

## Stretch goals

- Port it to macOS: `SO_NOSIGPIPE`, and `accept` + `fcntl(FD_CLOEXEC)`.
- Limit the number of clients: past N, accept the connection, reply `ERR busy` and close it.
- Replace thread-per-client with a fixed pool of threads that take connections from a queue (exercise 12). What happens to slow clients?
- Add `SAVE file` and load the file at startup, writing it atomically (exercise 13).
- Make a debug build hang on purpose (a `sleep` in `serve`). Then find which thread is stuck and where with `thread apply all bt` (gdb) or `bt all` (lldb).
