//! `confconv FILE.{json,toml} FORMAT`: reads a configuration, validates it,
//! and prints it as json, toml or env.
use std::path::Path;
use std::process::ExitCode;

use confconv::{Format, parse, render};

fn run(file: &str, to: &str) -> Result<String, String> {
    let to: Format = to.parse().map_err(|e| format!("{e}"))?;
    let from = Format::of(Path::new(file))
        .ok_or_else(|| format!("{file}: expected a .json or .toml file"))?;
    let text = std::fs::read_to_string(file).map_err(|e| format!("{file}: {e}"))?;
    let config = parse(&text, from).map_err(|e| format!("{file}: {e}"))?;
    render(&config, to).map_err(|e| e.to_string())
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let [file, to] = args.as_slice() else {
        eprintln!("usage: confconv FILE.{{json,toml}} json|toml|env");
        return ExitCode::from(2);
    };
    match run(file, to) {
        Ok(text) => {
            print!("{text}");
            ExitCode::SUCCESS
        }
        Err(e) => {
            eprintln!("confconv: {}", e.trim_end());
            ExitCode::FAILURE
        }
    }
}
