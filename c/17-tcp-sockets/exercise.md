# 17 · Exercise: a framed request/response protocol over TCP

## Dependencies

- `make` or `cmake`, and `gcc` or `clang` (see the [C README](../README.md#install))
- `ss` (from `iproute2`) and `netcat` for poking around: `sudo apt install iproute2 netcat-openbsd`

## Goal

Write a TCP server and a client that exchange **length-prefixed messages**. The server handles several clients at once by forking.

## Protocol

Every message, in either direction, is a frame:

```
+----------------------+---------------------+
| length: u32, network | payload: length     |
| byte order           | bytes of UTF-8 text |
+----------------------+---------------------+
```

Requests and their responses:

| Request | Response |
|---------|----------|
| `UPPER <text>` | `OK <TEXT>` |
| `REV <text>` | `OK <txet>` |
| `TIME` | `OK 2026-12-10T21:04:05Z` (UTC, ISO 8601) |
| `STATS` | `OK requests=<n>`, the number of requests on **this** connection |
| `QUIT` | `OK bye`, then the server closes the connection |
| anything else | `ERR unknown command` |

The maximum payload is 64 KiB. A frame announcing more than that is a protocol error: the server replies `ERR frame too large` and closes the connection, **without** reading or allocating the claimed size.

## Requirements

1. A shared module `net.h/.c`:
   - `int tcp_listen(const char *port)`: `getaddrinfo` with `AI_PASSIVE`. Prefer an IPv6 socket with `IPV6_V6ONLY = 0` so IPv4 clients work too, and fall back to IPv4. Set `SO_REUSEADDR`. Returns the listening descriptor.
   - `int tcp_connect(const char *host, const char *port)`: tries every address `getaddrinfo` returns.
   - `int send_all(int fd, const void *buf, size_t len)` and `int recv_all(int fd, void *buf, size_t len)`, handling short transfers and `EINTR`. `recv_all` reports a clean EOF separately from an error.
   - `int send_frame(int fd, const char *data, uint32_t len)` and `int recv_frame(int fd, char *buf, uint32_t max, uint32_t *len)`.
2. `server <port>`:
   - `fork`s a child per connection. The parent closes the client socket immediately; the child closes the listening socket.
   - Reaps children in a `SIGCHLD` handler (`waitpid(-1, NULL, WNOHANG)` in a loop, saving and restoring `errno`), installed with `SA_RESTART`.
   - Ignores `SIGPIPE`.
   - Logs `connect <addr>:<port>` and `disconnect <addr>:<port> (<n> requests)` to `stderr`, using `getnameinfo` with numeric flags.
3. `client <host> <port>`: reads lines from `stdin`, sends each one as a frame, and prints each response. It exits after `QUIT`, or at EOF on `stdin`. It handles the server closing the connection gracefully.
4. No zombies: after 100 client sessions, `ps` shows no `<defunct>` children of the server.

## Example

```
$ ./build/release/server 9000 &
$ printf 'UPPER hello\nREV abc\nSTATS\nPING\nQUIT\n' | ./build/release/client localhost 9000
OK HELLO
OK cba
OK requests=3
ERR unknown command
OK bye
server: connect ::ffff:127.0.0.1:51234
server: disconnect ::ffff:127.0.0.1:51234 (5 requests)
$ printf 'TIME\n' | ./build/release/client ::1 9000            # IPv6 too: one dual-stack socket
OK 2026-12-10T21:04:05Z
```

## How to test

```sh
ss -tlnp | grep 9000                                       # the listening socket
for i in $(seq 100); do echo STATS | ./build/release/client localhost 9000 >/dev/null & done; wait
ps --ppid $(pgrep -x server) -o stat,pid,cmd                # no zombies
printf '\xff\xff\xff\xffxx' | nc localhost 9000 | xxd       # a malicious length: ERR, then the connection is closed
```

## Stretch goals

- Make the client send several requests before reading the responses (*pipelining*). Does the server handle it correctly? Why?
- Add a read timeout with `SO_RCVTIMEO`, so idle clients are disconnected after 30 seconds.
- Replace fork-per-client with a thread pool built on exercise 16's queue.
