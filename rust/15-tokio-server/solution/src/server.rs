//! The accept loop and one task per connection.

use std::io;
use std::net::SocketAddr;
use std::sync::Arc;
use std::sync::atomic::{AtomicU64, Ordering};
use std::time::Duration;

use futures_util::SinkExt;
use tokio::io::{AsyncReadExt, AsyncWriteExt};
use tokio::net::{TcpListener, TcpStream, ToSocketAddrs};
use tokio::sync::{OwnedSemaphorePermit, Semaphore};
use tokio::time::{Instant, sleep, timeout};
use tokio_stream::StreamExt;
use tokio_stream::StreamMap;
use tokio_stream::wrappers::BroadcastStream;
use tokio_stream::wrappers::errors::BroadcastStreamRecvError;
use tokio_util::codec::{Framed, LinesCodec, LinesCodecError};
use tokio_util::sync::CancellationToken;
use tokio_util::task::TaskTracker;
use tracing::{debug, info, warn};

use crate::broker::{Broker, Message};
use crate::protocol::{Command, parse};

#[derive(Debug, Clone)]
pub struct Config {
    pub max_connections: usize,
    pub idle_timeout: Duration,
    /// A client that does not read its messages for this long is dropped.
    pub write_timeout: Duration,
    pub max_line: usize,
    /// Messages a topic keeps for its slowest subscriber.
    pub channel_capacity: usize,
}

impl Default for Config {
    fn default() -> Self {
        Config {
            max_connections: 10_000,
            idle_timeout: Duration::from_secs(300),
            write_timeout: Duration::from_secs(10),
            max_line: 4096,
            channel_capacity: 256,
        }
    }
}

#[derive(Debug, Default)]
pub struct Stats {
    pub connections: AtomicU64,
    pub active: AtomicU64,
    pub published: AtomicU64,
    pub delivered: AtomicU64,
}

/// The counters at one moment, as plain numbers.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Snapshot {
    pub connections: u64,
    pub active: u64,
    pub published: u64,
    pub delivered: u64,
}

impl Stats {
    pub fn snapshot(&self) -> Snapshot {
        let get = |n: &AtomicU64| n.load(Ordering::Relaxed);
        Snapshot {
            connections: get(&self.connections),
            active: get(&self.active),
            published: get(&self.published),
            delivered: get(&self.delivered),
        }
    }

    fn line(&self) -> String {
        let get = |n: &AtomicU64| n.load(Ordering::Relaxed);
        format!(
            "STATS connections={} active={} published={} delivered={}",
            get(&self.connections),
            get(&self.active),
            get(&self.published),
            get(&self.delivered)
        )
    }
}

/// What every connection task shares.
struct Context {
    broker: Broker,
    config: Config,
    stats: Stats,
}

pub struct Server {
    listener: TcpListener,
    context: Arc<Context>,
}

impl Server {
    pub async fn bind(addr: impl ToSocketAddrs, config: Config) -> io::Result<Server> {
        let listener = TcpListener::bind(addr).await?;
        let context = Arc::new(Context {
            broker: Broker::new(config.channel_capacity),
            config,
            stats: Stats::default(),
        });
        Ok(Server { listener, context })
    }

    pub fn local_addr(&self) -> io::Result<SocketAddr> {
        self.listener.local_addr()
    }

    /// Serves until `shutdown` is cancelled, then tells every client and
    /// waits for every connection task to finish. Returns the final stats.
    pub async fn run(self, shutdown: CancellationToken) -> Snapshot {
        let tracker = TaskTracker::new();
        let permits = Arc::new(Semaphore::new(self.context.config.max_connections));
        loop {
            let (stream, peer) = tokio::select! {
                accepted = self.listener.accept() => match accepted {
                    Ok(pair) => pair,
                    Err(e) => {
                        // EMFILE and the like: wait a little instead of spinning.
                        warn!("accept: {e}");
                        sleep(Duration::from_millis(100)).await;
                        continue;
                    }
                },
                () = shutdown.cancelled() => break,
            };
            match Arc::clone(&permits).try_acquire_owned() {
                Ok(permit) => {
                    let context = Arc::clone(&self.context);
                    tracker.spawn(connection(stream, peer, context, shutdown.clone(), permit));
                }
                Err(_) => {
                    tracker.spawn(close_with(
                        Framed::new(stream, LinesCodec::new()),
                        "ERR server busy".into(),
                    ));
                }
            }
        }
        info!(open = tracker.len(), "shutting down");
        tracker.close();
        tracker.wait().await;
        self.context.stats.snapshot()
    }
}

type Lines = Framed<TcpStream, LinesCodec>;

/// Sends a last line and closes without risking a reset (see exercise 14):
/// shut down our sending side, then discard input briefly before closing.
async fn close_with(mut lines: Lines, last: String) {
    let _ = timeout(Duration::from_secs(1), lines.send(last)).await;
    let mut stream = lines.into_inner();
    let _ = stream.shutdown().await;
    let mut sink = [0u8; 1024];
    let _ = timeout(Duration::from_secs(1), async {
        while matches!(stream.read(&mut sink).await, Ok(n) if n > 0) {}
    })
    .await;
}

async fn connection(
    stream: TcpStream,
    peer: SocketAddr,
    context: Arc<Context>,
    shutdown: CancellationToken,
    _permit: OwnedSemaphorePermit, // released when this task ends
) {
    let stats = &context.stats;
    stats.connections.fetch_add(1, Ordering::Relaxed);
    stats.active.fetch_add(1, Ordering::Relaxed);
    info!(%peer, "connected");
    let _ = stream.set_nodelay(true);
    let config = &context.config;
    let mut lines = Framed::new(stream, LinesCodec::new_with_max_length(config.max_line));
    // One stream of messages per subscribed topic, polled as one.
    let mut subscriptions: StreamMap<String, BroadcastStream<Message>> = StreamMap::new();
    let idle = sleep(config.idle_timeout);
    tokio::pin!(idle);

    let goodbye: String = loop {
        let outgoing: String = tokio::select! {
            line = lines.next() => match line {
                None => break String::new(),                       // the client closed
                Some(Err(LinesCodecError::MaxLineLengthExceeded)) => break "ERR line too long".into(),
                Some(Err(LinesCodecError::Io(e))) => {
                    debug!(%peer, "read: {e}");
                    break String::new();
                }
                Some(Ok(line)) => {
                    idle.as_mut().reset(Instant::now() + config.idle_timeout);
                    match parse(&line) {
                        Ok(Command::Quit) => break "BYE".into(),
                        Ok(command) => execute(command, &context, &mut subscriptions),
                        Err(e) => format!("ERR {e}"),
                    }
                }
            },
            // Disabled while there are no subscriptions: next() then returns
            // None at once, which does not match the pattern.
            Some((topic, item)) = subscriptions.next() => match item {
                Ok(message) => {
                    stats.delivered.fetch_add(1, Ordering::Relaxed);
                    message.to_string()
                }
                Err(BroadcastStreamRecvError::Lagged(skipped)) => format!("LAGGED {topic} {skipped}"),
            },
            () = &mut idle => break "BYE idle timeout".into(),
            () = shutdown.cancelled() => break "BYE server shutting down".into(),
        };
        // A client that stops reading fills its TCP buffers, and then `send`
        // waits. Do not wait forever: everything else on this connection,
        // shutdown included, waits with it.
        match timeout(config.write_timeout, lines.send(outgoing)).await {
            Ok(Ok(())) => {}
            Ok(Err(e)) => {
                debug!(%peer, "write: {e}");
                break String::new();
            }
            Err(_) => {
                warn!(%peer, "slow consumer: disconnected");
                break String::new();
            }
        }
    };
    if goodbye.is_empty() {
        drop(lines);
    } else {
        close_with(lines, goodbye).await;
    }
    stats.active.fetch_sub(1, Ordering::Relaxed);
    info!(%peer, "disconnected");
}

fn execute(
    command: Command,
    context: &Context,
    subscriptions: &mut StreamMap<String, BroadcastStream<Message>>,
) -> String {
    match command {
        Command::Sub(topic) if subscriptions.contains_key(&topic) => {
            format!("ERR already subscribed to {topic}")
        }
        Command::Sub(topic) => {
            let receiver = context.broker.subscribe(&topic);
            subscriptions.insert(topic.clone(), BroadcastStream::new(receiver));
            format!("OK subscribed {topic}")
        }
        Command::Unsub(topic) => match subscriptions.remove(&topic) {
            Some(_) => format!("OK unsubscribed {topic}"),
            None => format!("ERR not subscribed to {topic}"),
        },
        Command::Pub(topic, text) => {
            context.stats.published.fetch_add(1, Ordering::Relaxed);
            format!("OK delivered to {}", context.broker.publish(&topic, &text))
        }
        Command::Topics => {
            let list: Vec<String> = context
                .broker
                .topics()
                .iter()
                .map(|(t, n)| format!("{t}:{n}"))
                .collect();
            format!("TOPICS {}", list.join(" ")).trim_end().to_string()
        }
        Command::Ping => "PONG".into(),
        Command::Stats => context.stats.line(),
        Command::Quit => unreachable!("handled by the caller"),
    }
}
