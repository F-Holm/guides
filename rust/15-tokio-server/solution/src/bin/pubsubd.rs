//! `pubsubd [ADDR]`: the broker (default 127.0.0.1:7171). Logs with
//! `RUST_LOG` (default `info`); Ctrl-C shuts down cleanly.
use std::process::ExitCode;

use pubsub::{Config, Server};
use tokio_util::sync::CancellationToken;

#[tokio::main]
async fn main() -> ExitCode {
    tracing_subscriber::fmt()
        .with_env_filter(
            tracing_subscriber::EnvFilter::try_from_default_env().unwrap_or_else(|_| "info".into()),
        )
        .with_writer(std::io::stderr)
        .with_ansi(std::io::IsTerminal::is_terminal(&std::io::stderr()))
        .init();
    let addr = std::env::args()
        .nth(1)
        .unwrap_or_else(|| "127.0.0.1:7171".into());
    let server = match Server::bind(&addr, Config::default()).await {
        Ok(s) => s,
        Err(e) => {
            eprintln!("pubsubd: {addr}: {e}");
            return ExitCode::FAILURE;
        }
    };
    tracing::info!(
        "listening on {}",
        server.local_addr().expect("a bound socket has an address")
    );
    let shutdown = CancellationToken::new();
    tokio::spawn({
        let shutdown = shutdown.clone();
        async move {
            let _ = tokio::signal::ctrl_c().await;
            shutdown.cancel();
        }
    });
    let stats = server.run(shutdown).await;
    tracing::info!(?stats, "stopped");
    ExitCode::SUCCESS
}
