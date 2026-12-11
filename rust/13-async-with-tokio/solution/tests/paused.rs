//! Tests with a fake connector and tokio's clock paused: `sleep` returns as
//! soon as every task is idle, with the clock advanced by exactly the sleep.
//! Timeouts of seconds take microseconds, and the timings are exact.
use std::collections::HashMap;
use std::io;
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::{Arc, Mutex};
use std::time::Duration;

use pingmon::{Config, Connector, Event, Status, Target, probe, probe_all, run};
use tokio::sync::{mpsc, watch};
use tokio::time::{Instant, sleep};

/// How a fake address behaves: wait this long, then succeed or fail.
#[derive(Clone, Copy)]
struct Behavior {
    delay: Duration,
    up: bool,
}

#[derive(Default)]
struct Fake {
    behaviors: Mutex<HashMap<String, Behavior>>,
    in_flight: AtomicUsize,
    max_in_flight: AtomicUsize,
    cancelled: AtomicUsize,
}

impl Fake {
    fn set(&self, addr: &str, delay_ms: u64, up: bool) {
        self.behaviors.lock().unwrap().insert(
            addr.into(),
            Behavior {
                delay: Duration::from_millis(delay_ms),
                up,
            },
        );
    }
}

/// Counts attempts that were dropped before they finished.
struct InFlight<'a>(&'a Fake, bool);

impl Drop for InFlight<'_> {
    fn drop(&mut self) {
        self.0.in_flight.fetch_sub(1, Ordering::SeqCst);
        if !self.1 {
            self.0.cancelled.fetch_add(1, Ordering::SeqCst);
        }
    }
}

impl Connector for Fake {
    async fn connect(&self, addr: &str) -> io::Result<()> {
        let b = self.behaviors.lock().unwrap()[addr]; // copied out: the lock is not held across .await
        let now = self.in_flight.fetch_add(1, Ordering::SeqCst) + 1;
        self.max_in_flight.fetch_max(now, Ordering::SeqCst);
        let mut guard = InFlight(self, false);
        sleep(b.delay).await;
        guard.1 = true;
        if b.up {
            Ok(())
        } else {
            Err(io::Error::from(io::ErrorKind::ConnectionRefused))
        }
    }
}

fn targets(n: usize) -> Vec<Target> {
    (0..n)
        .map(|i| Target {
            name: format!("t{i}"),
            addr: format!("10.0.0.{i}:80"),
        })
        .collect()
}

#[tokio::test(start_paused = true)]
async fn timeout_gives_up_at_the_limit() {
    let fake = Fake::default();
    fake.set("slow:1", 5_000, true);
    let start = Instant::now();
    let status = probe(&fake, "slow:1", Duration::from_secs(1)).await;
    assert_eq!(
        status,
        Status::Down {
            reason: "timed out after 1000 ms".into()
        }
    );
    assert_eq!(start.elapsed(), Duration::from_secs(1)); // exact: the clock is virtual
    assert_eq!(fake.cancelled.load(Ordering::SeqCst), 1); // the attempt was dropped
}

#[tokio::test(start_paused = true)]
async fn latency_and_refusal() {
    let fake = Fake::default();
    fake.set("a:1", 40, true);
    fake.set("b:1", 10, false);
    assert_eq!(
        probe(&fake, "a:1", Duration::from_secs(1)).await,
        Status::Up {
            latency: Duration::from_millis(40)
        }
    );
    let down = probe(&fake, "b:1", Duration::from_secs(1)).await;
    assert_eq!(down.to_string(), "down (connection refused)");
}

#[tokio::test(start_paused = true)]
async fn concurrency_is_limited_and_results_keep_their_order() {
    let fake = Arc::new(Fake::default());
    let ts = targets(6);
    for (i, t) in ts.iter().enumerate() {
        fake.set(&t.addr, 1000 - 100 * i as u64, true); // later targets finish sooner
    }
    let start = Instant::now();
    let results = probe_all(&fake, &ts, 2, Duration::from_secs(5)).await;
    assert_eq!(fake.max_in_flight.load(Ordering::SeqCst), 2);
    let latencies: Vec<u128> = results
        .iter()
        .map(|s| match s {
            Status::Up { latency } => latency.as_millis(),
            Status::Down { .. } => panic!("{s}"),
        })
        .collect();
    assert_eq!(latencies, [1000, 900, 800, 700, 600, 500]);
    // Two at a time, permits in FIFO order: t0 and t1 start at 0; t2 starts
    // at 900 when t1 ends, t3 at 1000; both end at 1700, and t4 (600 ms)
    // then ends at 2300.
    assert_eq!(start.elapsed(), Duration::from_millis(2300));

    let start = Instant::now();
    probe_all(&fake, &ts, 6, Duration::from_secs(5)).await;
    assert_eq!(start.elapsed(), Duration::from_millis(1000)); // all at once
}

#[tokio::test(start_paused = true)]
async fn monitor_reports_changes_only() {
    let fake = Arc::new(Fake::default());
    fake.set("web:80", 5, true);
    fake.set("db:5432", 5, true);
    let ts = vec!["web=web:80".parse().unwrap(), "db=db:5432".parse().unwrap()];
    let config = Config {
        interval: Duration::from_secs(10),
        timeout: Duration::from_secs(1),
        concurrency: 4,
        rounds: Some(4),
    };
    // db goes down after the second round (t = 10 s) and comes back after
    // the third (t = 20 s).
    let flipper = {
        let fake = Arc::clone(&fake);
        tokio::spawn(async move {
            sleep(Duration::from_secs(15)).await;
            fake.set("db:5432", 5, false);
            sleep(Duration::from_secs(10)).await;
            fake.set("db:5432", 5, true);
        })
    };
    let (tx, mut rx) = mpsc::channel(16);
    let (_shutdown_tx, shutdown_rx) = watch::channel(false);
    let start = Instant::now();
    let summary = run(fake, ts, config, tx, shutdown_rx).await;
    flipper.await.unwrap();

    let mut changes = Vec::new();
    while let Some(event) = rx.recv().await {
        if let Event::Changed { target, status } = event {
            changes.push(format!(
                "{target} {}",
                if status.is_up() { "up" } else { "down" }
            ));
        }
    }
    assert_eq!(changes, ["web up", "db up", "db down", "db up"]);
    assert_eq!(summary.rounds, 4);
    assert_eq!((summary.targets[1].up, summary.targets[1].total), (3, 4));
    assert!(!summary.interrupted);
    // Rounds start at 0, 10, 20 and 30 s; the last takes 5 ms.
    assert_eq!(start.elapsed(), Duration::from_millis(30_005));
}

#[tokio::test(start_paused = true)]
async fn shutdown_cancels_a_round_in_progress() {
    let fake = Arc::new(Fake::default());
    let ts = targets(3);
    for t in &ts {
        fake.set(&t.addr, 30_000, true);
    }
    let config = Config {
        interval: Duration::from_secs(1),
        timeout: Duration::from_secs(60),
        concurrency: 3,
        rounds: None,
    };
    let (tx, _rx) = mpsc::channel(16);
    let (shutdown_tx, shutdown_rx) = watch::channel(false);
    tokio::spawn(async move {
        sleep(Duration::from_secs(5)).await;
        shutdown_tx.send(true).unwrap();
    });
    let start = Instant::now();
    let summary = run(Arc::clone(&fake), ts, config, tx, shutdown_rx).await;
    assert!(summary.interrupted);
    assert_eq!(summary.rounds, 0);
    assert_eq!(start.elapsed(), Duration::from_secs(5));
    // Aborted tasks are dropped at their next .await: let them run once.
    tokio::task::yield_now().await;
    assert_eq!(fake.cancelled.load(Ordering::SeqCst), 3);
    assert_eq!(fake.in_flight.load(Ordering::SeqCst), 0);
}

#[test]
fn parses_targets() {
    assert_eq!(
        "db=localhost:5432".parse(),
        Ok(Target {
            name: "db".into(),
            addr: "localhost:5432".into()
        })
    );
    assert_eq!(
        "localhost:80".parse::<Target>().unwrap().name,
        "localhost:80"
    );
    assert!("db=".parse::<Target>().is_err());
    assert!("nothing".parse::<Target>().is_err());
}
