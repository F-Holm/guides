//! `shorty [ADDR]`: serves the API (default 127.0.0.1:8080). The admin token
//! comes from the `SHORTY_TOKEN` environment variable.
use std::process::ExitCode;

#[tokio::main]
async fn main() -> ExitCode {
    tracing_subscriber::fmt()
        .with_env_filter(
            tracing_subscriber::EnvFilter::try_from_default_env()
                .unwrap_or_else(|_| "shorty=info,tower_http=info".into()),
        )
        .with_ansi(std::io::IsTerminal::is_terminal(&std::io::stdout()))
        .init();
    let Ok(token) = std::env::var("SHORTY_TOKEN") else {
        eprintln!("shorty: set SHORTY_TOKEN to the admin token");
        return ExitCode::from(2);
    };
    let addr = std::env::args()
        .nth(1)
        .unwrap_or_else(|| "127.0.0.1:8080".into());
    let listener = match tokio::net::TcpListener::bind(&addr).await {
        Ok(l) => l,
        Err(e) => {
            eprintln!("shorty: {addr}: {e}");
            return ExitCode::FAILURE;
        }
    };
    tracing::info!(
        "listening on http://{}",
        listener.local_addr().expect("bound")
    );
    let app = shorty::app(shorty::AppState::new(token));
    let shutdown = async {
        let _ = tokio::signal::ctrl_c().await;
        tracing::info!("shutting down");
    };
    if let Err(e) = axum::serve(listener, app)
        .with_graceful_shutdown(shutdown)
        .await
    {
        eprintln!("shorty: {e}");
        return ExitCode::FAILURE;
    }
    ExitCode::SUCCESS
}
