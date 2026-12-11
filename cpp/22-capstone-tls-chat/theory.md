# 22 · Capstone: a TLS chat server

## Goals

- Combine the earlier exercises: RAII and ownership (05, 09), concurrency (12), Asio coroutines and strands (18), TLS and certificates (21), debugging and sanitizers (15, 16).
- Design a server where many clients talk **to each other**: shared state, fan-out, and clients that read slower than others write.
- Use client certificates as identity: no passwords anywhere.

[C exercise 27](../../c/27-capstone-encrypted-chat/theory.md) builds the same kind of server with `poll` and one thread. Compare the two as you go. In C, the event loop and every buffer are yours. Here, Asio provides the loop, and the design questions are about ownership and threads.

## The shape of the program

```
            ┌────────────── chatd ───────────────┐
 alice ─TLS─┤ Session ─┐                         │
 bob   ─TLS─┤ Session ─┼─► Hub (users, rooms) ───┤
 carol ─TLS─┤ Session ─┘   one mutex, no I/O     │
            └────────────────────────────────────┘
```

- **`Hub`**: the rules. Users, rooms, commands (`/join`, `/msg`, `/who`, `/rooms`, `/quit`). It does no I/O, so it can be tested with fake members, without sockets or threads (`hub_rules()` in the tests).
- **`Session`**: one per connection. It owns the TLS stream, does the handshake, reads lines, hands them to the `Hub`, and writes what the `Hub` delivers to it.
- **`Member`**: the interface between them. The `Hub` sees only a name and a `deliver(line)` function.

Separating the rules from the I/O is the most useful decision in the program. Every rule gets a test that runs in microseconds. The network tests then only need to check that the plumbing works.

## Identity from certificates

The server requires a client certificate signed by the chat's CA (exercise 21), and takes the user name from it:

```cpp
X509_NAME_get_text_by_NID(X509_get_subject_name(cert), NID_commonName, cn, sizeof cn);   // "alice"
```

OpenSSL has already verified the chain, so the name is as trustworthy as the CA. To add a user, sign a certificate (`scripts/make-certs.sh certs dave`). To remove one, a real system publishes a revocation list (CRL) or uses short-lived certificates. Since the name comes from the certificate, the server allows one connection per name: a second `alice` is refused.

## Shared state across threads

`chatd -j 4` runs the `io_context` on four threads, so sessions run in parallel, and they all touch the `Hub`.

- **One mutex for the whole `Hub`.** Each operation (`handle`, `login`, `logout`) holds it from start to end. A message's fan-out is then atomic: every member of a room sees messages in the same order. Finer-grained locks would be faster and much harder to get right. Measure before you go there.
- **Never do I/O, or anything slow, under the lock.** `deliver` only **posts** the line to the session's strand, and returns:

  ```cpp
  void deliver(std::string line) override {
      asio::post(stream_.get_executor(), [self = shared_from_this(), line = std::move(line)]() mutable {
          self->enqueue(std::move(line));
      });
  }
  ```

  `deliver` also never calls back into the `Hub`. If it did, it would try to lock the mutex the `Hub` already holds: a deadlock, or with a recursive mutex, a `Hub` modified halfway through an operation.
- **`weak_ptr` in the `Hub`.** Sessions own themselves (see below). The `Hub` only refers to them, so it never keeps a dead connection alive. `lock()` tells it whether the session still exists.

## One session, two coroutines

A chat connection reads and writes **independently**: a message for alice can arrive at any time, including while she is typing. So each session runs two coroutines:

- the **reader** loops on `async_read_until` and calls `hub_.handle(...)`;
- the **writer** waits for lines in a queue and writes them, one at a time.

Both run on the session's **strand** (the stream's executor), so they never run at the same time, and the queue, `closed_` and the other members need no lock. An `ssl::stream` allows one outstanding read and one outstanding write at the same time, but never two writes. The queue guarantees that.

The writer must sleep when the queue is empty. Asio has no condition variable for coroutines, but a timer that never expires works as one:

```cpp
wake_.expires_at(asio::steady_timer::time_point::max());
co_await wake_.async_wait(use_tuple);   // returns when someone calls wake_.cancel_one()
```

`enqueue()` pushes a line and calls `wake_.cancel_one()`. If the writer was in the middle of a write, nothing is waiting on the timer and the call does nothing, but the writer finds the line when its write finishes.

## Lifetime: who owns a session?

No object in the program owns the sessions. Each **coroutine** holds a `shared_ptr` to its session:

```cpp
asio::co_spawn(stream_.get_executor(), run(shared_from_this()), asio::detached);
asio::awaitable<void> writer([[maybe_unused]] std::shared_ptr<Session> self);
```

The coroutine frame stores its parameters, so the session lives exactly as long as one of its coroutines, or a posted `deliver`, still needs it. A `this` pointer in place of `self` compiles, and works until the first time a session is destroyed while its writer is still suspended. Then it is a use-after-free, which ASan reports.

## Slow readers: backpressure

Alice writes. Carol's client stops reading (a stopped process, a dead mobile network). Every message for carol is queued: first in the kernel's socket buffers, then in her session's queue. Without a limit, one stalled client can make the server run out of memory.

There are three possible policies: block the writers (one slow reader would stall the whole room), drop messages, or disconnect the slow reader. `chatd` disconnects a client whose queue exceeds `max_queued_bytes` (256 KiB). Writes also have a timeout, in case the queue stays small but no write ever completes.

The kernel's buffers absorb more than you might expect. In this run, carol's client was stopped with `kill -STOP`, and alice sent 10 000 lines of 900 characters. `ss -tn` shows where the data piled up:

```
Recv-Q Send-Q   Local Address:Port  Peer Address:Port
0      1771693  127.0.0.1:6697      127.0.0.1:44406     ← chatd's send buffer for carol: 1.7 MB
115488 0        127.0.0.1:44406     127.0.0.1:6697      ← carol's receive buffer, never read
```

About 1.9 MB fit in the kernel before the queue started growing. Then the limit was reached, and the server log showed:

```
chatd: 127.0.0.1:44406 (carol): too slow, disconnecting
```

## Shutting down

On `SIGINT`/`SIGTERM`, `chatd` stops accepting, announces `* server shutting down`, waits 300 ms so the writers can send it, then stops the `io_context`. Destruction order does the rest:

- the `Hub` and the `ssl::context` are declared **before** the `io_context`, so they outlive every session the `io_context` destroys;
- the worker `jthread`s are declared **after** it, so they are joined before it is destroyed.

A server that must not lose messages would instead shut down each session with `close_notify` and wait for all of them. The client tells the two kinds of ending apart: after `/quit`, the server sends `close_notify` and the client sees an end of file. After a shutdown or a disconnect, it sees `stream_truncated` and prints `chat: connection closed by the server`.

## The client

`chat` reads stdin and the connection at the same time, with two coroutines on one thread. Reading a terminal or a pipe asynchronously uses `asio::posix::stream_descriptor`. But epoll refuses regular files (`EPERM`), so when stdin is a file, the client reads it with plain `getline`. Reading a disk file blocks only briefly.

## Testing a concurrent system

- **Unit tests** check the `Hub` with fake members that record what they receive.
- **In-process tests** start a real server on port 0 with four threads, and connect blocking TLS clients. `SO_RCVTIMEO` turns a missing reply into a test failure after 5 seconds, not a hung test.
- **The slow-reader test** gives carol a 4 KiB receive buffer (set before `connect`, so it limits the TCP window), sets a 64 KiB queue limit, and checks that the server disconnects her: after 2 039 lines here.
- **The end-to-end script** controls a background client through a FIFO (`mkfifo`), so it decides exactly when bob speaks. It never relies on `sleep` for the order of events, and waits for output with `wait_for FILE PATTERN`.
- Everything also runs under ASan and TSan, with GCC and Clang. With four server threads, TSan checks the `Hub` locking and the strand discipline on every run.

## Debugging tips

- **Backtraces in coroutines** show who **resumed** the coroutine, not who started it. Asio's scheduler sits under every frame. There is no "async stack" to see which operation led here. Logs that carry the session's identity (`chatd: 127.0.0.1:47432 (alice): ...`) fill that gap:

  ```console
  (gdb) break chat::Hub::handle
  (gdb) run -c certs/server.pem -k certs/server.key -a certs/ca.pem -j 2
  Thread 2 "chatd" hit Breakpoint 1, chat::Hub::handle (this=0x7fffffffd3c0, m=..., line="hi there") at src/hub.cpp:102
  (gdb) print m.name()
  $2 = "alice"
  (gdb) bt 5
  #0  chat::Hub::handle (this=0x7fffffffd3c0, m=..., line="hi there") at src/hub.cpp:102
  #1  chat::(anonymous namespace)::Session::run (frame_ptr=0x7ffff0016340) at src/server.cpp:131
  #2  std::__n4861::coroutine_handle<void>::resume (this=0x7ffff0016350) at /usr/include/c++/15/coroutine:142
  #3  asio::detail::awaitable_frame_base<asio::any_io_executor>::resume (this=0x7ffff0016350) at .../asio/impl/awaitable.hpp:507
  #4  asio::detail::awaitable_thread<asio::any_io_executor>::pump (this=0x7ffff6ffe738) at .../asio/impl/awaitable.hpp:781
  ```

  `info threads` shows the other worker blocked in `epoll_wait`, waiting for work.
- **Simulate a slow client** with `kill -STOP <pid>` and `kill -CONT <pid>`, and watch the queues with `ss -tn` (`Send-Q` on the server's side, `Recv-Q` on the client's side).
- **Talk to the server by hand** with `openssl s_client -connect localhost:6697 -CAfile ca.pem -cert alice.pem -key alice.key`.
- **Find deadlocks** (all threads stuck) with `thread apply all bt` in gdb, or `bt all` in lldb. Look for two threads in `std::mutex::lock`.

## Common pitfalls

- Doing I/O while holding the shared lock, or calling back into the `Hub` from `deliver`.
- Two `async_write`s in flight on the same stream: interleaved, corrupted records.
- Capturing `this` in a coroutine or handler, instead of a `shared_ptr`.
- Unbounded per-client queues.
- Trusting a user name the client sends, when the certificate already proves one.
- Tests that depend on `sleep` for ordering.

## Further reading

- Asio examples: `src/examples/cpp20/coroutines/chat_server.cpp` in the Asio release (the reader/writer/timer pattern, without TLS)
- Christopher Kohlhoff, *Talking Async* (videos on Asio's design)
- `ss(8)`; `tcp(7)` (socket buffers and autotuning)
- RFC 5280 (certificates and revocation)
