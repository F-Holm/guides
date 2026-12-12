//! `paste [--addr ADDR] put|get ID|list`
//!   put     stores stdin, prints the new id
//!   get ID  prints the paste
//!   list    prints every id
use std::io::{Read, Write};
use std::process::ExitCode;
use std::time::Duration;

use paste::Client;

fn run(args: &[String]) -> Result<(), String> {
    let (addr, args) = match args {
        [flag, addr, rest @ ..] if flag == "--addr" => (addr.as_str(), rest),
        _ => ("127.0.0.1:7070", args),
    };
    let mut client =
        Client::connect(addr, Duration::from_secs(5)).map_err(|e| format!("{addr}: {e}"))?;
    match args {
        [cmd] if cmd == "put" => {
            let mut data = Vec::new();
            std::io::stdin()
                .read_to_end(&mut data)
                .map_err(|e| e.to_string())?;
            println!("{}", client.put(&data).map_err(|e| e.to_string())?);
        }
        [cmd, id] if cmd == "get" => {
            let id = id.parse().map_err(|_| format!("not an id: {id:?}"))?;
            let data = client.get(id).map_err(|e| e.to_string())?;
            std::io::stdout()
                .write_all(&data)
                .map_err(|e| e.to_string())?;
        }
        [cmd] if cmd == "list" => {
            for id in client.list().map_err(|e| e.to_string())? {
                println!("{id}");
            }
        }
        _ => return Err("usage: paste [--addr ADDR] put|get ID|list".into()),
    }
    Ok(())
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().skip(1).collect();
    match run(&args) {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            eprintln!("paste: {e}");
            ExitCode::FAILURE
        }
    }
}
