# 19 · Exercise: a multi-client chat server with `poll`

## Dependencies

- `make` or `cmake`, and `gcc` or `clang` (see the [C README](../README.md#install))
- `netcat-openbsd` (the client): `sudo apt install netcat-openbsd`

## Goal

Write a single-threaded chat server that serves hundreds of clients at once with `poll`, non-blocking sockets and per-client buffers. Any `nc` is a client.

## Protocol

Plain text lines terminated by `\n` (a `\r` before it is ignored, so `telnet` also works).

| A client sends | The server does |
|----------------|-----------------|
| `/nick <name>` | renames the client (1–16 chars, `[A-Za-z0-9_-]`, unique), and announces `* <old> is now <new>` |
| `/who` | replies with `* online: ana, bob, ...` |
| `/msg <name> <text>` | sends `[private] <from>: <text>` to that client only |
| `/quit` | replies `* bye` and disconnects the client |
| anything else | broadcasts `<nick>: <text>` to **everyone else** |

New clients get the nick `guestN` and a welcome line. Everybody else sees `* <nick> joined` and `* <nick> left`.

## Requirements

1. One process, one thread, one `poll` loop. Every socket is non-blocking.
2. The listening socket is dual-stack (reuse `tcp_listen` from exercise 17), and up to 1,024 clients are allowed. Beyond that, new connections receive `* server full` and are closed.
3. Input: lines are assembled from arbitrary chunks; several lines in one `recv` are all handled. A line longer than 512 bytes gets `* line too long` and the client is disconnected.
4. Output: every message goes into the receiver's output buffer and is flushed when the socket is writable. `POLLOUT` is requested **only** while a buffer is not empty. A client whose buffer exceeds 64 KiB is disconnected as too slow (log it).
5. Clients are removed in a separate sweep after each loop iteration, never in the middle of a broadcast.
6. `SIGINT`/`SIGTERM` trigger a graceful shutdown through the self-pipe trick: every client receives `* server shutting down`, the buffers are flushed (best effort, for at most 1 second), and the server exits with status 0. `SIGPIPE` is ignored.
7. The server logs connections, disconnections (with the reason) and nick changes to `stderr`.
8. Clean under ASan, including the shutdown path: no leaks at exit.

## Example

```
terminal 1 $ ./build/release/chatd 9000
terminal 2 $ nc localhost 9000
* welcome, guest1! commands: /nick /who /msg /quit
/nick ana
* guest1 is now ana
terminal 3 $ nc localhost 9000
* welcome, guest2! commands: /nick /who /msg /quit
hi all
terminal 2 shows:  guest2: hi all
/msg guest2 psst
terminal 3 shows:  [private] ana: psst
```

## How to test

```sh
tests/chat_test.sh build/release/chatd           # scripted multi-client test
# Slow client: a client that stops reading gets disconnected, others are unaffected
(nc localhost 9000 > /dev/null & echo $! > /tmp/slow.pid; wait) & sleep 0.5; kill -STOP $(cat /tmp/slow.pid)
yes "spam spam spam" | head -n 20000 | nc -q 1 localhost 9000 > /dev/null
# 500 idle clients, then check the descriptor count
for i in $(seq 500); do (sleep 20 | nc localhost 9000 > /dev/null &); done; sleep 1; ls /proc/$(pgrep -x chatd)/fd | wc -l
```

## Stretch goals

- Replace `poll` with `epoll` behind a small abstraction (`loop_add`, `loop_mod`, `loop_wait`), and keep the `poll` version for macOS.
- Rooms: `/join <room>`, where broadcasts go to the current room only.
- Rate-limit each client to 10 lines per second.
