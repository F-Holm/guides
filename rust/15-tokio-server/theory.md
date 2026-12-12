# 15 · An async server with tokio

## Goals

- Accept connections with `tokio::net::TcpListener` and serve each in its own task.
- Frame a byte stream with `tokio_util::codec` (`Framed`, `LinesCodec`).
- Handle several event sources per connection with `select!`: requests, pushed messages, timers, shutdown.
- Fan messages out with `broadcast` channels, and deal with slow consumers.
- Limit connections, time out idle and stuck clients, and shut down gracefully with `CancellationToken` and `TaskTracker`.
- Know what async buys: thousands of connections on a dozen threads.

## From threads to tasks

Exercise 14's server spent one OS thread per connection. The async version has the same shape, with tasks instead of threads:

```rust
let listener = TcpListener::bind("127.0.0.1:7171").await?;
loop {
    let (stream, peer) = listener.accept().await?;
    tokio::spawn(connection(stream, peer, Arc::clone(&context)));
}
```

A task waiting for data costs its state machine and buffers (a few KB). Measured with the exercise's broker and its load example:

```
idle: threads 13, VmRSS:	    3840 kB
with 100: established 100, threads 13, VmRSS:	    4864 kB
with 5000: established 5000, threads 13, VmRSS:	   59648 kB
5000 subscribers connected in 1.411918058s
1000000 deliveries in 0.77 s: 1298183 messages/s
```

The server has 13 threads (12 workers, one per core, and the main thread) whether it serves 100 connections or 5000. That is about 11 KB per connection, mostly the read and write buffers.

## Framing with codecs

`tokio_util::codec` turns a byte stream into a `Stream` of frames and a `Sink` of frames:

```rust
use tokio_util::codec::{Framed, LinesCodec};
use futures_util::SinkExt;      // .send()
use tokio_stream::StreamExt;    // .next()

let mut lines = Framed::new(stream, LinesCodec::new_with_max_length(4096));
while let Some(line) = lines.next().await {        // Result<String, LinesCodecError>
    let line = line?;
    lines.send(format!("echo {line}")).await?;     // writes and flushes
}
```

- `LinesCodec` handles partial reads, `\r\n`, and UTF-8. **Always set a maximum length.** Without one, a client that never sends `\n` makes the buffer grow until memory runs out. Past the limit, `next()` returns `Err(MaxLineLengthExceeded)`.
- `LengthDelimitedCodec` does exercise 14's length prefixes. Writing your own codec means implementing `Decoder` (bytes in a `BytesMut` → frames) and `Encoder`.
- `send` waits until the frame has been written to the socket. A client that stops reading eventually makes it wait forever (see "slow consumers" below).

## Many event sources: `select!` in the connection loop

A subscriber's connection must react to whichever comes first: a request line, a message on one of its topics, its idle timer, or server shutdown:

```rust
let idle = sleep(config.idle_timeout);
tokio::pin!(idle);
loop {
    let outgoing = tokio::select! {
        line = lines.next() => match line {
            None => break,                                    // the client closed
            Some(Ok(line)) => {
                idle.as_mut().reset(Instant::now() + config.idle_timeout);
                execute(parse(&line), ...)
            }
            ...
        },
        Some((topic, item)) = subscriptions.next() => ...,    // a pushed message
        () = &mut idle => break "BYE idle timeout",
        () = shutdown.cancelled() => break "BYE server shutting down",
    };
    timeout(config.write_timeout, lines.send(outgoing)).await??;
}
```

- `tokio::pin!(idle)` lets the same `Sleep` be polled on every iteration and **reset**, instead of creating a new timer for each one.
- A branch whose pattern does not match (`Some(..) = subscriptions.next()` when there are no subscriptions, so `next()` returns `None`) is disabled for that iteration.
- All the branches here are cancel-safe: `Framed::next`, `StreamMap::next`, `Sleep` and `cancelled()` lose nothing when another branch wins.

Reading and writing happen in the same task, so they need no locks. The alternative is to split the stream (`into_split()`), with one task reading and another writing from an `mpsc` queue. That is useful when writes come from many places, as in the chat capstone.

## Fan-out with `broadcast`

```rust
let (tx, _) = broadcast::channel::<Arc<str>>(256);   // one per topic
let mut rx = tx.subscribe();                          // one per subscriber
let receivers = tx.send("MSG news hello".into())?;   // Err if there are no receivers
match rx.recv().await {
    Ok(msg) => ...,
    Err(RecvError::Lagged(n)) => ...,                 // n messages were overwritten
    Err(RecvError::Closed) => ...,                    // every Sender is gone
}
```

- Every receiver sees every message sent after it subscribed. Values are cloned per receiver: an `Arc<str>` makes that a pointer copy.
- The channel is a ring of `capacity` slots shared by all receivers. A receiver that falls more than `capacity` behind **skips** messages, and learns how many through `Lagged(n)`. The broker passes this on to the client (`LAGGED topic n`). The sender never waits for slow receivers, so one slow subscriber cannot slow down the publisher or anyone else.
- `StreamMap<K, BroadcastStream<T>>` (from `tokio_stream`) merges one stream per topic into a single stream of `(topic, item)` pairs. Order is preserved **within** a topic, but not **across** topics. A client subscribed to `news` and `sport` received this:

  ```
  bob< OK delivered to 1          (PUB news rain tomorrow)
  bob< OK delivered to 1          (PUB sport 2-1)
  alice< MSG sport 2-1
  alice< MSG news rain tomorrow
  ```

### Slow consumers

Pushing data to clients raises the question of what to do with one that does not read. Possible policies:

| Policy | Cost |
|--------|------|
| Buffer without limit | memory grows until the server dies |
| Block the publisher | one slow client slows everyone |
| Drop messages for that client (`Lagged`) | the client misses data, but knows it |
| Disconnect it | it must reconnect and resynchronize |

The broker combines the last two. `broadcast` drops the messages a lagging subscriber cannot keep up with. A write that does not complete within `write_timeout` disconnects the client, because its connection task would otherwise wait in `send` forever, unable to notice even the shutdown.

## Limits and timeouts

```rust
let permits = Arc::new(Semaphore::new(config.max_connections));
match Arc::clone(&permits).try_acquire_owned() {
    Ok(permit) => { tracker.spawn(connection(stream, ..., permit)); }  // released when the task ends
    Err(_) => { tracker.spawn(close_with(lines, "ERR server busy".into())); }
}
```

- Idle clients time out (the `idle` timer), stuck clients too (`write_timeout`), and lines are limited (`max_line`).
- A refusal is sent with the same lingering close as in exercise 14: send, `shutdown()` the write side, drain the input briefly. Otherwise the message can be lost to a TCP reset.
- `accept()` can fail, for example with `EMFILE` (too many open files). Log it and pause briefly: retrying immediately would spin at 100% CPU.

## Graceful shutdown: `CancellationToken` and `TaskTracker`

```rust
let shutdown = CancellationToken::new();
tokio::spawn({
    let shutdown = shutdown.clone();
    async move { let _ = tokio::signal::ctrl_c().await; shutdown.cancel(); }
});

let tracker = TaskTracker::new();
loop {
    let (stream, peer) = tokio::select! {
        accepted = listener.accept() => accepted?,
        () = shutdown.cancelled() => break,          // stop accepting
    };
    tracker.spawn(connection(stream, peer, ctx.clone(), shutdown.clone()));
}
tracker.close();          // no more tasks will be added...
tracker.wait().await;     // ...wait for the ones running
```

1. Stop accepting.
2. Each connection's `select!` sees `cancelled()`, says goodbye, and ends.
3. `wait()` returns when the last one has finished.

Both types come from `tokio_util`. `CancellationToken` is like a `watch<bool>` that can only go from false to true, with child tokens. `TaskTracker` is like a `JoinSet` that does not keep the results, so it uses no memory for finished tasks.

Add an overall deadline in production: `timeout(Duration::from_secs(30), tracker.wait())`, then exit anyway.

## Testing a server

- Bind port 0 and pass the address to the clients. Run the server in a task, and stop it with its token.
- Write a small test client over `Framed<TcpStream, LinesCodec>`, with a timeout on every read, so that a hung test fails instead of hanging.
- Paused time does not mix with real sockets: the clock jumps ahead whenever the runtime waits for I/O. Use short real timeouts instead (300 ms).
- To make a client's buffers fill up quickly, shrink its receive buffer: `TcpSocket::new_v4()?.set_recv_buffer_size(4096)` before `connect`.
- Stress the tests (`cargo nextest run --stress-count 20`): server tests are where races show up.

## Debugging tips

- `RUST_LOG=pubsub=debug` logs every connection and its errors. In production, give each connection a `tracing` span with the peer address.
- **tokio-console** (exercise 13) lists one task per connection. Look for:
  - a task stuck in "Busy": it blocks the runtime;
  - many tasks idle for a long time: idle clients, or a missing timeout;
  - a task count that keeps growing: a leak, such as tasks that never end.
- `ss -tn state established 'sport = :7171'` counts connections. Look at **Send-Q** on the server's side: a large, growing value means that client is not reading, a slow consumer.
- `ls /proc/PID/task | wc -l` counts threads, and `grep VmRSS /proc/PID/status` shows memory. Watch both while connections are added.
- For load, the `load` example connects thousands of clients. `ulimit -n` must allow them: each connection is a file descriptor on each side.

## Common pitfalls

- No maximum line length.
- `send().await` to a client with no timeout: one stuck client freezes its task, and with it the shutdown.
- Unbounded per-client queues (`mpsc::unbounded_channel`), so a slow client grows memory without limit.
- Holding a `std::sync::Mutex` guard across an `.await` in a connection task.
- `tokio::spawn` without tracking the tasks: shutdown cannot wait for them, and their panics go unnoticed.
- Expecting a global order across merged streams.

## Further reading

- *Tokio tutorial*: I/O, Framing, Channels, Select, Graceful shutdown
- `tokio_util` documentation: `codec`, `sync::CancellationToken`, `task::TaskTracker`
- `tokio::sync::broadcast` documentation: lagging
