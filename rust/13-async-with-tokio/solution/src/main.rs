//! pingmon [--interval SECS] [--timeout MS] [--concurrency N] [--rounds N] TARGET...
//! TARGET is [NAME=]HOST:PORT. Runs until Ctrl-C (or N rounds), printing
//! each change between up and down, then a summary.
use std::process::ExitCode;
use std::sync::Arc;
use std::time::Duration;

use pingmon::{Config, Event, Target, Tcp};
use tokio::sync::{mpsc, watch};

fn parse_args() -> Result<(Config, Vec<Target>), String> {
    let mut config = Config {
        interval: Duration::from_secs(5),
        timeout: Duration::from_millis(1000),
        concurrency: 16,
        rounds: None,
    };
    let mut targets = Vec::new();
    let mut args = std::env::args().skip(1);
    while let Some(arg) = args.next() {
        let mut number = |name: &str| -> Result<u64, String> {
            let v = args.next().ok_or(format!("{name} needs a value"))?;
            v.parse()
                .map_err(|_| format!("{name}: not a number: {v:?}"))
        };
        match arg.as_str() {
            "--interval" => config.interval = Duration::from_secs(number("--interval")?),
            "--timeout" => config.timeout = Duration::from_millis(number("--timeout")?),
            "--concurrency" => config.concurrency = number("--concurrency")? as usize,
            "--rounds" => config.rounds = Some(number("--rounds")?),
            _ => targets.push(arg.parse()?),
        }
    }
    if targets.is_empty() {
        return Err("usage: pingmon [--interval SECS] [--timeout MS] [--concurrency N] [--rounds N] [NAME=]HOST:PORT...".into());
    }
    Ok((config, targets))
}

fn init_tracing() {
    #[cfg(feature = "console")]
    console_subscriber::init(); // serves tokio-console on 127.0.0.1:6669
    #[cfg(not(feature = "console"))]
    tracing_subscriber::fmt()
        .with_env_filter(
            tracing_subscriber::EnvFilter::try_from_default_env().unwrap_or_else(|_| "warn".into()),
        )
        .with_writer(std::io::stderr)
        .with_ansi(std::io::IsTerminal::is_terminal(&std::io::stderr()))
        .init();
}

#[tokio::main]
async fn main() -> ExitCode {
    let (config, targets) = match parse_args() {
        Ok(parsed) => parsed,
        Err(e) => {
            eprintln!("pingmon: {e}");
            return ExitCode::from(2);
        }
    };
    init_tracing();

    // Ctrl-C flips the watch channel; every task holding a receiver sees it.
    let (shutdown_tx, shutdown_rx) = watch::channel(false);
    tokio::spawn(async move {
        if tokio::signal::ctrl_c().await.is_ok() {
            let _ = shutdown_tx.send(true);
        }
    });

    // The printer runs concurrently with the monitor, fed by a bounded
    // channel: if it falls behind, the monitor waits (backpressure).
    let (events_tx, mut events_rx) = mpsc::channel(64);
    let width = targets.iter().map(|t| t.name.len()).max().unwrap_or(0);
    let printer = tokio::spawn(async move {
        while let Some(event) = events_rx.recv().await {
            match event {
                Event::Changed { target, status } => println!("{target:<width$}  {status}"),
                Event::Round { number, up, down } => tracing::info!(number, up, down, "round done"),
            }
        }
    });

    let summary = pingmon::run(Arc::new(Tcp), targets, config, events_tx, shutdown_rx).await;
    printer.await.expect("the printer task panicked"); // ends when run() drops the sender

    if summary.interrupted {
        println!("interrupted");
    }
    println!("{} round(s)", summary.rounds);
    for t in &summary.targets {
        let avg = if t.up > 0 {
            format!(
                ", avg {:.1} ms",
                t.latency_sum.as_secs_f64() * 1000.0 / t.up as f64
            )
        } else {
            String::new()
        };
        println!("{:<width$}  up {}/{}{avg}", t.name, t.up, t.total);
    }
    let all_up = summary.targets.iter().all(|t| t.up == t.total);
    if all_up {
        ExitCode::SUCCESS
    } else {
        ExitCode::FAILURE
    }
}
