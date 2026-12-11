//! Rounds of probes on a schedule, until a round limit or a shutdown signal.

use std::sync::Arc;
use std::time::Duration;

use tokio::sync::{mpsc, watch};
use tokio::time::{MissedTickBehavior, interval};
use tracing::{debug, info, instrument};

use crate::probe::{Connector, Status, Target, probe_all};

#[derive(Debug, Clone)]
pub struct Config {
    pub interval: Duration,
    pub timeout: Duration,
    pub concurrency: usize,
    /// Stop after this many rounds; `None` runs until shutdown.
    pub rounds: Option<u64>,
}

#[derive(Debug, Clone, PartialEq)]
pub enum Event {
    /// A target's first status, or a change between up and down.
    Changed { target: String, status: Status },
    /// A round finished.
    Round { number: u64, up: usize, down: usize },
}

/// Per-target totals, for the final report.
#[derive(Debug, Default, Clone, PartialEq)]
pub struct TargetSummary {
    pub name: String,
    pub up: u64,
    pub total: u64,
    pub latency_sum: Duration,
}

#[derive(Debug, Default, Clone, PartialEq)]
pub struct Summary {
    pub rounds: u64,
    pub targets: Vec<TargetSummary>,
    /// Whether a shutdown signal ended the run (possibly mid-round).
    pub interrupted: bool,
}

/// Runs rounds until `config.rounds` is reached or `shutdown` becomes true.
/// Events go to `events`; if nobody listens any more, they are dropped.
#[instrument(skip_all, fields(targets = targets.len()))]
pub async fn run<C: Connector>(
    connector: Arc<C>,
    targets: Vec<Target>,
    config: Config,
    events: mpsc::Sender<Event>,
    mut shutdown: watch::Receiver<bool>,
) -> Summary {
    let mut summary = Summary {
        targets: targets
            .iter()
            .map(|t| TargetSummary {
                name: t.name.clone(),
                ..Default::default()
            })
            .collect(),
        ..Default::default()
    };
    let mut last: Vec<Option<bool>> = vec![None; targets.len()];
    let mut ticker = interval(config.interval);
    // If a round takes longer than the interval, start the next one late
    // rather than firing the missed ticks in a burst.
    ticker.set_missed_tick_behavior(MissedTickBehavior::Delay);

    loop {
        if config.rounds.is_some_and(|max| summary.rounds >= max) {
            break;
        }
        // Wait for the next tick, or for the shutdown signal, whichever
        // comes first. The first tick completes immediately.
        tokio::select! {
            _ = ticker.tick() => {}
            _ = shutdown.changed() => {
                summary.interrupted = true;
                break;
            }
        }
        let number = summary.rounds + 1;
        debug!(number, "round starts");
        // The round itself can be interrupted too: when the shutdown branch
        // wins, the probe_all future is dropped, and dropping its JoinSet
        // aborts every probe still running.
        let results = tokio::select! {
            results = probe_all(&connector, &targets, config.concurrency, config.timeout) => results,
            _ = shutdown.changed() => {
                info!(number, "round cancelled by shutdown");
                summary.interrupted = true;
                break;
            }
        };
        summary.rounds = number;

        for (i, status) in results.iter().enumerate() {
            let t = &mut summary.targets[i];
            t.total += 1;
            if let Status::Up { latency } = status {
                t.up += 1;
                t.latency_sum += *latency;
            }
            if last[i] != Some(status.is_up()) {
                last[i] = Some(status.is_up());
                let _ = events
                    .send(Event::Changed {
                        target: targets[i].name.clone(),
                        status: status.clone(),
                    })
                    .await;
            }
        }
        let up = results.iter().filter(|s| s.is_up()).count();
        let _ = events
            .send(Event::Round {
                number,
                up,
                down: results.len() - up,
            })
            .await;
    }
    summary
}
