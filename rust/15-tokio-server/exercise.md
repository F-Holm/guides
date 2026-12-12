# 15 · Exercise: `pubsubd`, a publish/subscribe broker

## Dependencies

- Rust ≥ 1.85 with `cargo`, `clippy` and `rustfmt` (see [exercise 01](../01-cargo-basics/exercise.md#dependencies))
- The crates `tokio`, `tokio-util` (features `codec`, `rt`), `tokio-stream` (feature `sync`), `futures-util`, `tracing` and `tracing-subscriber` (Cargo downloads them)
- `nc` and `ss` to try it out: `sudo apt install netcat-openbsd iproute2`

## Goal

Write a message broker. Clients subscribe to topics and publish messages, and every subscriber of a topic receives what is published to it. It must serve thousands of clients on a few threads, protect itself from clients that are slow, silent or malicious, and shut down cleanly.

## The protocol

One command per line; replies and pushed messages are lines too.

| Client sends | Server replies |
|--------------|----------------|
| `SUB topic` | `OK subscribed topic`, or `ERR already subscribed to topic` |
| `UNSUB topic` | `OK unsubscribed topic`, or `ERR not subscribed to topic` |
| `PUB topic message text` | `OK delivered to N` |
| `TOPICS` | `TOPICS name:subscribers ...` |
| `PING` | `PONG` |
| `STATS` | `STATS connections=.. active=.. published=.. delivered=..` |
| `QUIT` | `BYE`, then the server closes |
| anything else | `ERR reason` |

The server pushes:

- `MSG topic text` for each message;
- `LAGGED topic N` when the client fell behind and N messages were skipped;
- `BYE idle timeout` or `BYE server shutting down` before closing.

Topics are 1 to 64 characters from `[A-Za-z0-9._-]`.

## Requirements

1. **`protocol::parse(line) -> Result<Command, String>`**:
   - commands are case-insensitive, and a trailing `\r` is ignored;
   - `PUB` keeps the message text exactly, inner spaces included;
   - extra arguments are an error.
2. **`Broker`**:
   - one `broadcast::Sender<Arc<str>>` per topic, created on the first `SUB`;
   - `publish` returns the number of receivers, and forgets a topic nobody listens to;
   - `topics()` lists the topics that have subscribers.
3. **`Server::bind(addr, Config)`, `local_addr()`, `run(CancellationToken) -> Snapshot`**:
   - a task per connection, tracked by a `TaskTracker`, and at most `max_connections` (`Semaphore`); the others get `ERR server busy`;
   - `Framed` + `LinesCodec::new_with_max_length(max_line)`; a longer line gets `ERR line too long`, and the connection is closed;
   - each connection keeps its subscriptions in a `StreamMap<String, BroadcastStream<..>>`, and `select!`s over requests, messages, an idle timer that every request resets, and the shutdown token;
   - every write has a `write_timeout`: a client that does not read is disconnected;
   - final lines are sent with a lingering close;
   - on shutdown: stop accepting, say `BYE server shutting down` to every client, wait for every task, and return the stats.
4. **`pubsubd [ADDR]`** logs with `tracing` (`RUST_LOG`), and shuts down on Ctrl-C.
5. **Tests**: unit tests for the parser and the broker, including lagging. Integration tests on port 0 cover:
   - publishing and subscribing among three clients, `UNSUB`, errors, `QUIT`, and the final stats;
   - a slow subscriber receives `LAGGED` and then the newest messages;
   - the connection limit, the line limit and the idle timeout;
   - shutdown with 50 subscribers connected;
   - a client that never reads (small receive buffer) is dropped.

   Run them with `--stress-count 20`.
6. **`examples/load.rs ADDR SUBSCRIBERS MESSAGES`** measures delivery throughput. It pauses for two seconds after connecting, so that the server can be inspected.

## Example

```console
$ pubsubd &
INFO pubsubd: listening on 127.0.0.1:7171
$ nc 127.0.0.1 7171               # alice
SUB news
OK subscribed news
SUB sport
OK subscribed sport
                                  # meanwhile, bob:
                                  # $ printf 'TOPICS\nPUB news rain tomorrow\nPUB sport 2-1\nQUIT\n' | nc -N 127.0.0.1 7171
                                  # TOPICS news:1 sport:1
                                  # OK delivered to 1
                                  # OK delivered to 1
                                  # BYE
MSG sport 2-1
MSG news rain tomorrow
BYE server shutting down          # after Ctrl-C on the server
```

```console
$ cargo run --release --example load -- 127.0.0.1:7171 5000 200
5000 subscribers connected in 1.411918058s
1000000 deliveries in 0.77 s: 1298183 messages/s
```

## Questions

1. While `load` pauses with 5000 subscribers, count the server's threads (`ls /proc/PID/task | wc -l`) and look at its memory (`VmRSS` in `/proc/PID/status`). How do they compare with exercise 14's design for the same number of clients?
2. Why did alice receive `MSG sport` before `MSG news`, though bob published them in the other order? Within one topic, is the order guaranteed?
3. Remove the `write_timeout` around `send`. Which test hangs, and why does the shutdown no longer work for that client?
4. Set `channel_capacity` to 1 and run `load` with 100 subscribers. What do they receive? What does `OK delivered to N` count exactly: messages received, or receivers that existed at the time?
5. Why is the idle timer created once and `reset`, rather than written as `_ = sleep(idle_timeout)` inside the `select!`? What would go wrong with the second form when a subscriber receives a steady flow of messages but sends nothing?
6. The publisher may also be a subscriber of the topic it publishes to. Does it receive its own message? Is that a bug?

## Stretch goals

- Wildcard subscriptions (`SUB news.*`). Can you still use one `broadcast` channel per topic?
- Message history: a new subscriber can ask for the last N messages of a topic (`SUB news 10`).
- Per-client rate limiting for `PUB` (a token bucket), answered with `ERR rate limited`.
- Expose the stats on a second port as plain text, and watch them during a load test.
