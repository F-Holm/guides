//! The lines waiting to be written to one client.
//!
//! Sending never waits, because the sender is the hub, which serves
//! everyone. So the queue needs a limit: past it, the client is too slow,
//! and it is disconnected. The limit counts bytes, which is what costs
//! memory.

use std::sync::Arc;
use std::sync::atomic::{AtomicUsize, Ordering};

use tokio::sync::mpsc::{UnboundedReceiver, UnboundedSender, unbounded_channel};
use tokio_util::sync::CancellationToken;

pub struct Outbox {
    tx: UnboundedSender<Arc<str>>,
    queued: Arc<AtomicUsize>,
    limit: usize,
    overflow: CancellationToken,
}

pub struct Pending {
    rx: UnboundedReceiver<Arc<str>>,
    queued: Arc<AtomicUsize>,
    overflow: CancellationToken,
}

pub fn channel(limit: usize) -> (Outbox, Pending) {
    let (tx, rx) = unbounded_channel();
    let queued = Arc::new(AtomicUsize::new(0));
    let overflow = CancellationToken::new();
    (
        Outbox {
            tx,
            queued: Arc::clone(&queued),
            limit,
            overflow: overflow.clone(),
        },
        Pending {
            rx,
            queued,
            overflow,
        },
    )
}

impl Outbox {
    /// `false` if the client is too slow. The session is then told to end
    /// at once, without writing what is left.
    pub fn push(&self, line: Arc<str>) -> bool {
        let before = self.queued.fetch_add(line.len(), Ordering::Relaxed);
        if before + line.len() > self.limit {
            self.overflow.cancel();
            return false;
        }
        // An error means that the session is ending by itself.
        let _ = self.tx.send(line);
        true
    }
}

impl Pending {
    /// `None` when the hub has dropped the [`Outbox`] and every line has
    /// been taken: the session is over.
    pub async fn next(&mut self) -> Option<Arc<str>> {
        let line = self.rx.recv().await?;
        self.queued.fetch_sub(line.len(), Ordering::Relaxed);
        Some(line)
    }

    pub fn is_empty(&self) -> bool {
        self.rx.is_empty()
    }

    pub fn overflow(&self) -> CancellationToken {
        self.overflow.clone()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[tokio::test]
    async fn the_limit_counts_what_is_waiting() {
        let (outbox, mut pending) = channel(10);
        let overflow = pending.overflow();
        assert!(outbox.push("12345".into()));
        assert!(outbox.push("12345".into()));
        assert_eq!(pending.next().await.as_deref(), Some("12345"));
        assert!(outbox.push("12345".into()), "there is room again");
        assert!(!overflow.is_cancelled());
        assert!(!outbox.push("1".into()));
        assert!(overflow.is_cancelled());
    }

    #[tokio::test]
    async fn dropping_the_outbox_ends_after_the_last_line() {
        let (outbox, mut pending) = channel(10);
        outbox.push("bye".into());
        drop(outbox);
        assert_eq!(pending.next().await.as_deref(), Some("bye"));
        assert_eq!(pending.next().await, None);
    }
}
