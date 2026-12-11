//! One probe: can we open a TCP connection to this address, and how fast?

use std::fmt;
use std::future::Future;
use std::io;
use std::sync::Arc;
use std::time::Duration;

use tokio::net::TcpStream;
use tokio::sync::Semaphore;
use tokio::task::JoinSet;
use tokio::time::{Instant, timeout};

/// Something that can try to connect to an address. The real one is
/// [`Tcp`]; tests use a fake one, so that they need no network and can run
/// with the clock paused.
pub trait Connector: Send + Sync + 'static {
    fn connect(&self, addr: &str) -> impl Future<Output = io::Result<()>> + Send;
}

/// Connects with `tokio::net::TcpStream`, and closes the connection at once.
pub struct Tcp;

impl Connector for Tcp {
    async fn connect(&self, addr: &str) -> io::Result<()> {
        TcpStream::connect(addr).await.map(drop)
    }
}

/// A service to watch: `name=host:port`, or just `host:port`.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Target {
    pub name: String,
    pub addr: String,
}

impl std::str::FromStr for Target {
    type Err = String;
    fn from_str(s: &str) -> Result<Target, String> {
        let (name, addr) = s.split_once('=').unwrap_or((s, s));
        if name.is_empty() || !addr.contains(':') {
            return Err(format!("{s:?}: expected [NAME=]HOST:PORT"));
        }
        Ok(Target {
            name: name.to_string(),
            addr: addr.to_string(),
        })
    }
}

#[derive(Debug, Clone, PartialEq)]
pub enum Status {
    Up { latency: Duration },
    Down { reason: String },
}

impl Status {
    pub fn is_up(&self) -> bool {
        matches!(self, Status::Up { .. })
    }
}

impl fmt::Display for Status {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Status::Up { latency } => write!(f, "up ({:.1} ms)", latency.as_secs_f64() * 1000.0),
            Status::Down { reason } => write!(f, "down ({reason})"),
        }
    }
}

/// Tries to connect, giving up after `limit`.
///
/// `timeout` wraps any future: if the limit passes first, the inner future
/// is **dropped**, which cancels the connection attempt.
pub async fn probe<C: Connector>(connector: &C, addr: &str, limit: Duration) -> Status {
    let start = Instant::now(); // tokio's Instant: follows the paused clock in tests
    match timeout(limit, connector.connect(addr)).await {
        Ok(Ok(())) => Status::Up {
            latency: start.elapsed(),
        },
        Ok(Err(e)) => Status::Down {
            reason: e.to_string(),
        },
        Err(_elapsed) => Status::Down {
            reason: format!("timed out after {} ms", limit.as_millis()),
        },
    }
}

/// Probes every target, at most `concurrency` at a time. The results are in
/// the order of `targets`, whatever order the probes finish in.
pub async fn probe_all<C: Connector>(
    connector: &Arc<C>,
    targets: &[Target],
    concurrency: usize,
    limit: Duration,
) -> Vec<Status> {
    let permits = Arc::new(Semaphore::new(concurrency.max(1)));
    let mut tasks = JoinSet::new();
    for (i, target) in targets.iter().enumerate() {
        // Spawned tasks must be 'static: give each its own Arcs and String.
        let connector = Arc::clone(connector);
        let permits = Arc::clone(&permits);
        let addr = target.addr.clone();
        tasks.spawn(async move {
            // Wait for a permit; it is released when `_permit` is dropped.
            let _permit = permits
                .acquire_owned()
                .await
                .expect("the semaphore is never closed");
            (i, probe(&*connector, &addr, limit).await)
        });
    }
    let mut results = vec![None; targets.len()];
    while let Some(joined) = tasks.join_next().await {
        let (i, status) = joined.expect("a probe task panicked");
        results[i] = Some(status);
    }
    results
        .into_iter()
        .map(|r| r.expect("every task reported"))
        .collect()
}
