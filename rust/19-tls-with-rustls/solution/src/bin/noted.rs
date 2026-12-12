//! `noted DIR ADDR [--optional]`: the server, with `DIR/server.pem`, its key
//! and `DIR/ca.pem`. `--optional` also admits clients with no certificate.
use std::io::IsTerminal;
use std::path::Path;
use std::process::ExitCode;

use notes_tls::pki::Pair;
use notes_tls::server::Server;
use notes_tls::tls::{ClientAuth, Error, server_config};
use tokio_util::sync::CancellationToken;

async fn run(dir: &str, addr: &str, auth: ClientAuth) -> Result<(), Error> {
    let dir = Path::new(dir);
    let ca = std::fs::read_to_string(dir.join("ca.pem"))?;
    let config = server_config(&Pair::load(dir, "server")?, &ca, auth)?;
    let server = Server::bind(addr, config).await?;
    tracing::info!(
        "listening on {}, client certificates: {auth:?}",
        server.local_addr()?
    );
    let shutdown = CancellationToken::new();
    tokio::spawn({
        let shutdown = shutdown.clone();
        async move {
            let _ = tokio::signal::ctrl_c().await;
            shutdown.cancel();
        }
    });
    server.run(shutdown).await;
    Ok(())
}

#[tokio::main]
async fn main() -> ExitCode {
    tracing_subscriber::fmt()
        .with_env_filter(
            tracing_subscriber::EnvFilter::try_from_default_env().unwrap_or_else(|_| "info".into()),
        )
        .with_ansi(std::io::stdout().is_terminal())
        .init();
    let args: Vec<String> = std::env::args().skip(1).collect();
    let result = match args.iter().map(String::as_str).collect::<Vec<_>>()[..] {
        [dir, addr] => run(dir, addr, ClientAuth::Required).await,
        [dir, addr, "--optional"] => run(dir, addr, ClientAuth::Optional).await,
        _ => {
            eprintln!("usage: noted DIR ADDR [--optional]");
            return ExitCode::from(2);
        }
    };
    match result {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            eprintln!("noted: {e}");
            ExitCode::FAILURE
        }
    }
}
