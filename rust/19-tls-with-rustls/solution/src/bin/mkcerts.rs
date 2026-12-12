//! `mkcerts DIR ca`, `mkcerts DIR server NAME...`, `mkcerts DIR client NAME`
use std::path::Path;
use std::process::ExitCode;

use notes_tls::pki::{Ca, Pair, Validity};
use notes_tls::tls::Error;

fn run(args: &[&str]) -> Result<bool, Error> {
    match args {
        [dir, "ca"] => {
            std::fs::create_dir_all(dir)?;
            Ca::new("Notes development CA")?
                .pair()
                .save(Path::new(dir), "ca")?;
        }
        [dir, "server", names @ ..] if !names.is_empty() => {
            let dir = Path::new(dir);
            let ca = Ca::from_pair(Pair::load(dir, "ca")?)?;
            ca.issue_server(names, Validity::default())?
                .save(dir, "server")?;
        }
        [dir, "client", name] => {
            let dir = Path::new(dir);
            let ca = Ca::from_pair(Pair::load(dir, "ca")?)?;
            ca.issue_client(name, Validity::default())?
                .save(dir, name)?;
        }
        _ => return Ok(false),
    }
    Ok(true)
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().skip(1).collect();
    match run(&args.iter().map(String::as_str).collect::<Vec<_>>()) {
        Ok(true) => ExitCode::SUCCESS,
        Ok(false) => {
            eprintln!(
                "usage: mkcerts DIR ca\n       mkcerts DIR server NAME...\n       mkcerts DIR client NAME"
            );
            ExitCode::from(2)
        }
        Err(e) => {
            eprintln!("mkcerts: {e}");
            ExitCode::FAILURE
        }
    }
}
