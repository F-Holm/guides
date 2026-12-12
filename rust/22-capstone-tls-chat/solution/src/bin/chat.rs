//! The chat client: standard input goes to the server, and what it sends
//! goes to standard output.
use std::path::PathBuf;
use std::process::ExitCode;

use anyhow::{Context, Result};
use clap::Parser;
use futures_util::SinkExt;
use tls_chat::tls::client_config;
use tokio::io::{AsyncBufReadExt, BufReader, split};
use tokio::net::TcpStream;
use tokio_rustls::TlsConnector;
use tokio_rustls::rustls::pki_types::ServerName;
use tokio_stream::StreamExt;
use tokio_util::codec::{FramedRead, FramedWrite, LinesCodec};

/// A chat client. The name of your certificate is your user name
#[derive(Debug, Parser)]
#[command(version)]
struct Args {
    /// The CA that signs the server's certificate
    #[arg(short = 'C', long, value_name = "PEM")]
    ca: PathBuf,
    /// Your certificate
    #[arg(short, long, value_name = "PEM")]
    cert: PathBuf,
    /// Your private key
    #[arg(short = 'K', long, value_name = "PEM")]
    key: PathBuf,
    host: String,
    #[arg(default_value_t = 6697)]
    port: u16,
}

async fn chat(args: Args) -> Result<()> {
    let config = client_config(&args.ca, &args.cert, &args.key)?;
    let name = ServerName::try_from(args.host.clone())?;
    let tcp = TcpStream::connect((args.host.as_str(), args.port))
        .await
        .with_context(|| format!("cannot connect to {} port {}", args.host, args.port))?;
    tcp.set_nodelay(true)?;
    let tls = TlsConnector::from(config).connect(name, tcp).await?;

    let (reader, writer) = split(tls);
    let mut incoming = FramedRead::new(reader, LinesCodec::new_with_max_length(64 * 1024));
    let mut outgoing = FramedWrite::new(writer, LinesCodec::new());
    let mut input = BufReader::new(tokio::io::stdin()).lines();
    let mut quitting = false;
    loop {
        // Both branches are safe to cancel: `Lines` and `FramedRead` keep
        // what they have read so far.
        tokio::select! {
            line = input.next_line(), if !quitting => {
                let line = line?.unwrap_or_else(|| "/quit".into());
                quitting = line == "/quit";
                // If the server has gone, the other branch will say why.
                let _ = outgoing.send(line).await;
            }
            line = incoming.next() => match line {
                Some(line) => println!("{}", line?),
                None if quitting => return Ok(()),
                None => {
                    eprintln!("chat: connection closed by the server");
                    return Ok(());
                }
            },
        }
    }
}

fn main() -> ExitCode {
    let args = Args::parse();
    let runtime = tokio::runtime::Builder::new_current_thread()
        .enable_all()
        .build()
        .expect("cannot start the runtime");
    let result = runtime.block_on(chat(args));
    // tokio reads standard input in a thread that cannot be interrupted.
    // Dropping the runtime would wait for it, until the user pressed Enter.
    runtime.shutdown_background();
    match result {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            eprintln!("chat: {e:#}");
            ExitCode::FAILURE
        }
    }
}
