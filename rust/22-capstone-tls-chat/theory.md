# 22 · Capstone: a TLS chat server

## Goals

- Build a complete program from the pieces of this guide: ownership, errors, async, TLS, command lines, tests.
- Separate the rules from the I/O.
- Share state between tasks by giving it one owner (the actor pattern).
- Protect a server from slow, silent and hostile clients.
- Measure it.

The chat speaks the same protocol as [C++ exercise 22](../../cpp/22-capstone-tls-chat/theory.md), so each client works with the other's server. Comparing the two programs is part of the exercise.

## The shape of the program

```
                 Event (bounded)                  lines (limited)
 ┌─ session ─┐   Login, Line, Logout  ┌─ hub ──┐                  ┌─ session ─┐
 │  reader   │ ─────────────────────▶ │  task  │ ──── Outbox ───▶ │  writer   │
 └───────────┘                        └────────┘                  └───────────┘
   one per connection                   one, owns the Hub           the same task
```

| Module | Knows about |
|--------|-------------|
| `hub` | rooms, names, commands. Nothing about sockets, tasks or time |
| `outbox` | a queue with a limit |
| `server` | connections, timeouts, shutdown |
| `tls` | certificates |
| `bin/chatd`, `bin/chat` | arguments, signals, the terminal |

## Rules without I/O

The `Hub` is a state machine. Lines go in through a method, and the results accumulate in a queue:

```rust
pub fn handle(&mut self, id: Id, line: &str) -> Action;
pub fn next_output(&mut self) -> Option<(Id, Arc<str>)>;
```

So a test is a call and a comparison, with no sockets, no timeouts, and no mock objects:

```rust
assert_eq!(say(&mut h, 1, "/msg bob psst"), ["2: [private] <alice> psst", "1: [private to bob] psst"]);
```

This style is called *sans-I/O*. rustls itself is written this way, which is how the same code serves blocking and async programs.

A line for a thousand members is one `Arc<str>`, cloned a thousand times: a counter goes up, and no text is copied.

## One owner instead of a lock

The C++ version protects its hub with a mutex. Here a single task **owns** it, and the sessions send it messages:

```rust
enum Event {
    Login { id: Id, name: String, outbox: Outbox, accepted: oneshot::Sender<bool> },
    Line { id: Id, line: String },
    Logout { id: Id },
}
```

- There is no lock to forget, or to hold across an `.await`.
- Everything happens in one order, which is the same for everybody. A test with eight simultaneous speakers checks it.
- For an answer, the event carries a `oneshot` channel.
- The hub's task must **never wait for a client**. Its only `.await` is the next event, and pushing to an outbox returns at once.

The cost is that one task handles all the lines. Moving a line to 1000 queues is quick, though. Encrypting and writing, the expensive part, happens in the sessions, in parallel.

### Cycles of channels

Two tasks that wait for room in each other's bounded queue are deadlocked. Here the cycle session → hub → session exists, and it is safe because one of its sides never waits: the outboxes have a limit, but exceeding it disconnects instead of blocking.

## Backpressure in both directions

**A client that writes too fast.** The event queue is bounded. When it is full, the readers wait, the kernel's buffers fill, and TCP stops the sender. Nobody needs to count lines.

**A client that reads too slowly.** Its lines accumulate in its outbox. Waiting would punish everyone else, and having no limit would eat the memory. So past 256 KiB it is disconnected:

```rust
pub fn push(&self, line: Arc<str>) -> bool {
    let before = self.queued.fetch_add(line.len(), Ordering::Relaxed);
    if before + line.len() > self.limit {
        self.overflow.cancel();
        return false;
    }
    ...
```

To see it, stop a client with `kill -STOP`, and let another one talk. The kernel absorbs the first megabytes, then the outbox grows, and then:

```
$ ss -tn state established 'sport = :7001'
Recv-Q Send-Q  Local Address:Port Peer Address:Port
0      0           127.0.0.1:7001    127.0.0.1:38908
0      1900666     127.0.0.1:7001    127.0.0.1:38904       ← bob, stopped

INFO session{id=1 peer=127.0.0.1:38904}: tls_chat::server: disconnected: too slow
```

## A session

After the handshake, the session is a `select!` of three futures:

```rust
tokio::select! {
    () = overflow.cancelled() => return "too slow".into(),
    result = &mut writing => ...,                 // the hub ended the session, or the write failed
    end = read_lines(reader, id, context) => {    // the client left
        let _ = context.events.send(Event::Logout { id }).await;
        let _ = writing.await;                    // its last lines
        end
    }
}
```

**Dropping is the signal.** To end a session, the hub's task drops its `Outbox`. The writer sends what is left, sees the channel closed, and ends. `/quit`, a refused login and the server's shutdown all use this one mechanism, so `* bye` can never be lost or arrive late. There is no flag to check.

**`Logout` is sent however the session ends**, and the hub ignores it if the user has already left. Connections have numbers that are never reused. With names instead, the late `Logout` of one alice could remove the next.

**Writing in groups.** The writer calls `feed` for each line, and flushes only when its queue is empty. Under load, many lines share a TLS record and a system call. With little traffic, each line leaves at once.

**Closing** takes three steps: `close_notify`, then reading for up to a second, then the end. Exercise 14 explains why closing with unread data can destroy the last lines.

## Identity

The user name is the common name of a certificate that the handshake verified. No password ever travels, and the server stores nothing secret about its users.

Two more checks are about content, not cryptography:

- **The name** must match `[a-z][a-z0-9_-]*`. The CA may sign `Alice Smith`, but `/msg Alice Smith hi` would be ambiguous.
- **Control characters** in messages are replaced. A terminal obeys the escape sequences that it prints, so a message with `\x1b[2J` would clear the screen of everyone in the room.

## Shutting down

1. `SIGINT` or `SIGTERM` cancels a `CancellationToken`.
2. The accept loop stops. Handshakes in progress are abandoned.
3. The hub's task announces `* server shutting down`, and ends. Its outboxes are dropped with it.
4. Every writer finishes, and every session closes.
5. `TaskTracker::wait` returns, with a limit of 5 seconds.

## The client

`chat` reads the keyboard and the network at once, with a `select!`. Two details:

- **Both branches must be safe to cancel.** `Lines::next_line` and `FramedRead::next` keep a partial line for the next call. `read_line` into a local `String` would lose it.
- **tokio reads standard input in a blocking thread**, which cannot be interrupted. When `main` ends, dropping the runtime waits for it: the program would hang until the user pressed Enter. `runtime.shutdown_background()` does not wait.

## Testing

| Level | What | How |
|-------|------|-----|
| the hub | every rule and message | calls, no async |
| the outbox | the limit, and the end | `#[tokio::test]` |
| the server | conversations, duplicates, slow, idle and vanished clients, order | in this process, on port 0, with a limit on each read |
| the programs | pipes, exit codes, signals, the log | processes, with `openssl s_client` as a second implementation |

The certificates are created by each test with `rcgen`: nothing to prepare, and nothing that expires in the repository.

Then repeat them: `cargo nextest run --stress-count 30`. Most concurrency bugs pass a test once.

## Measuring

`examples/load.rs` fills a room with clients, and measures how long each line takes to reach each of them. With 1000 clients, 8 of them talking, on a machine with 12 cores (clients included):

| Server threads | Deliveries/s | p50 | p99 |
|---|---|---|---|
| 1 | 600,000 | 25.7 ms | 141 ms |
| 2 | 1,130,000 | 5.6 ms | 23 ms |
| 4 | 1,600,000 | 3.1 ms | 10 ms |
| 8 | 1,510,000 | 3.7 ms | 21 ms |

More threads stop helping at 4, because the clients need the other cores. Each delivery is a line encrypted for one client.

Look at the percentiles, not only the average. And note how the load is generated: each speaker waits for its own line before sending the next. With everyone sending as fast as possible, the numbers would show the length of the queues that the test itself filled.

## Debugging tips

- **Spans**: each log line has the session's number and address. `RUST_LOG=tls_chat=debug,rustls=debug` adds the handshakes.
- **A hang**: which task is waiting, and for what? tokio-console (exercise 13) lists them. In a test, the limit on each read says which line never arrived.
- **`ss -tn`**: a growing Send-Q is a client that does not read. Recv-Q on the server's side is a server that does not read: the hub is behind.
- **By hand**: `openssl s_client -connect localhost:6697 -CAfile ca.pem -cert alice.pem -key alice.key -quiet` is a complete client.
- **Profiling**: `cargo flamegraph --example load -- 1000 2000`, with `debug = true` in `[profile.release]`.

## Common pitfalls

- Awaiting a client's queue in the task that serves everyone.
- `tokio::spawn` for the reader and the writer, without a plan for ending the other when one fails. In a single `select!`, both end together.
- Using the name as the key of a session.
- Trusting what the peer sends: its length, its name, its control characters.
- `select!` over a future that loses data when cancelled, such as `read_line`.

## Further reading

- *Actors with Tokio*, Alice Ryhl, ryhl.io/blog/actors-with-tokio
- *sans-IO: The secret to effective Rust for network services*, firezone.dev/blog/sans-io
- *Tokio tutorial*: "Select", "Graceful shutdown"
- The theory of exercises 13 to 19
