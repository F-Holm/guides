//! `note DIR NAME HOST:PORT`: sends each line of standard input to the
//! server, as NAME (`DIR/NAME.pem` and its key), or anonymously if NAME is
//! `-`. Trusts only `DIR/ca.pem`.
use std::path::Path;
use std::process::ExitCode;

use notes_tls::client::Client;
use notes_tls::pki::Pair;
use notes_tls::tls::{Error, client_config};
use tokio::io::{AsyncBufReadExt, BufReader};

async fn run(dir: &str, name: &str, addr: &str) -> Result<(), Error> {
    let dir = Path::new(dir);
    let ca = std::fs::read_to_string(dir.join("ca.pem"))?;
    let identity = if name == "-" {
        None
    } else {
        Some(Pair::load(dir, name)?)
    };
    let (host, _) = addr.rsplit_once(':').ok_or("expected HOST:PORT")?;
    let mut client = Client::connect(addr, host, client_config(&ca, identity.as_ref())?).await?;
    let mut input = BufReader::new(tokio::io::stdin()).lines();
    while let Some(line) = input.next_line().await? {
        println!("{}", client.request(&line).await?);
    }
    Ok(client.close().await?)
}

#[tokio::main]
async fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let [dir, name, addr] = args.as_slice() else {
        eprintln!("usage: note DIR NAME|- HOST:PORT");
        return ExitCode::from(2);
    };
    match run(dir, name, addr).await {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            eprintln!("note: {e}");
            ExitCode::FAILURE
        }
    }
}
