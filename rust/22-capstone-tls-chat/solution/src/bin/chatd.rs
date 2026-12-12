//! The chat server. Try `chatd --help`.
use std::io::IsTerminal;
use std::net::IpAddr;
use std::path::PathBuf;
use std::process::ExitCode;

use anyhow::{Context, Result};
use clap::Parser;
use tls_chat::server::{Options, Server};
use tls_chat::tls::server_config;
use tokio::signal::unix::{SignalKind, signal};
use tokio_util::sync::CancellationToken;

/// A chat server over TLS, with users identified by their certificates
#[derive(Debug, Parser)]
#[command(version)]
struct Args {
    /// The server's certificate
    #[arg(short, long, value_name = "PEM")]
    cert: PathBuf,
    /// Its private key
    #[arg(short, long, value_name = "PEM")]
    key: PathBuf,
    /// The CA that signs the users' certificates
    #[arg(short = 'a', long, value_name = "PEM")]
    client_ca: PathBuf,
    /// The address to listen on
    #[arg(short = 'H', long, default_value = "::")]
    host: IpAddr,
    #[arg(short, long, default_value_t = 6697)]
    port: u16,
    /// Worker threads [default: one for each core]
    #[arg(short = 'j', long, value_name = "N", value_parser = clap::value_parser!(u16).range(1..))]
    threads: Option<u16>,
}

async fn serve(args: Args) -> Result<()> {
    let config = server_config(&args.cert, &args.key, &args.client_ca)?;
    let server = Server::bind((args.host, args.port), config, Options::default())
        .await
        .with_context(|| format!("cannot listen on {} port {}", args.host, args.port))?;
    println!("listening on {}", server.local_addr()?);

    let shutdown = CancellationToken::new();
    let (mut interrupt, mut terminate) = (
        signal(SignalKind::interrupt())?,
        signal(SignalKind::terminate())?,
    );
    tokio::spawn({
        let shutdown = shutdown.clone();
        async move {
            tokio::select! { _ = interrupt.recv() => {}, _ = terminate.recv() => {} }
            shutdown.cancel();
        }
    });
    let t = server.run(shutdown).await;
    tracing::info!(
        "stopped: {} connection(s), {} login(s), {} too slow, {} line(s)",
        t.connections,
        t.logins,
        t.too_slow,
        t.lines
    );
    Ok(())
}

fn main() -> ExitCode {
    let args = Args::parse();
    tracing_subscriber::fmt()
        .with_env_filter(
            tracing_subscriber::EnvFilter::try_from_default_env().unwrap_or_else(|_| "info".into()),
        )
        .with_writer(std::io::stderr)
        .with_ansi(std::io::stderr().is_terminal())
        .init();
    let mut runtime = tokio::runtime::Builder::new_multi_thread();
    if let Some(n) = args.threads {
        runtime.worker_threads(n.into());
    }
    let runtime = runtime
        .enable_all()
        .build()
        .expect("cannot start the runtime");
    match runtime.block_on(serve(args)) {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            eprintln!("chatd: {e:#}");
            ExitCode::FAILURE
        }
    }
}
