//! `pasted [ADDR]`: the paste server (default 127.0.0.1:7070). Ctrl-C closes
//! every connection, waits for them, and exits.
use std::process::ExitCode;

use paste::{Config, Server};

fn main() -> ExitCode {
    let addr = std::env::args()
        .nth(1)
        .unwrap_or_else(|| "127.0.0.1:7070".into());
    let server = match Server::bind(
        &addr,
        Config {
            verbose: true,
            ..Config::default()
        },
    ) {
        Ok(s) => s,
        Err(e) => {
            eprintln!("pasted: {addr}: {e}");
            return ExitCode::FAILURE;
        }
    };
    let handle = server.handle();
    ctrlc::set_handler(move || handle.shutdown()).expect("install the Ctrl-C handler");
    eprintln!("pasted: listening on {}", server.local_addr());
    match server.run() {
        Ok(served) => {
            eprintln!("pasted: stopped after {served} request(s)");
            ExitCode::SUCCESS
        }
        Err(e) => {
            eprintln!("pasted: {e}");
            ExitCode::FAILURE
        }
    }
}
