//! `semcheck [--max] REQ [VERSION...]`: prints the versions (from the
//! arguments, or one per line on stdin) that satisfy REQ, sorted.
//! With `--max`, only the highest. Exit status 1 if none matches.
use std::io::BufRead;
use std::process::ExitCode;

use semverlite::{Version, VersionReq};

fn run(args: &[String]) -> Result<bool, String> {
    let (max, args) = match args.split_first() {
        Some((flag, rest)) if flag == "--max" => (true, rest),
        _ => (false, args),
    };
    let Some((req, given)) = args.split_first() else {
        return Err("usage: semcheck [--max] REQ [VERSION...]".into());
    };
    let req: VersionReq = req.parse().map_err(|e| format!("{e}"))?;
    let lines: Vec<String> = if given.is_empty() {
        std::io::stdin()
            .lock()
            .lines()
            .map_while(Result::ok)
            .filter(|l| !l.trim().is_empty())
            .collect()
    } else {
        given.to_vec()
    };
    let mut versions = lines
        .iter()
        .map(|s| s.trim().parse::<Version>())
        .collect::<Result<Vec<_>, _>>()
        .map_err(|e| e.to_string())?;
    versions.sort();
    let matching: Vec<&Version> = versions.iter().filter(|v| req.matches(v)).collect();
    let shown = if max {
        matching.last().into_iter().copied().collect()
    } else {
        matching
    };
    for v in &shown {
        println!("{v}");
    }
    Ok(!shown.is_empty())
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().skip(1).collect();
    match run(&args) {
        Ok(true) => ExitCode::SUCCESS,
        Ok(false) => ExitCode::FAILURE,
        Err(e) => {
            eprintln!("semcheck: {e}");
            ExitCode::from(2)
        }
    }
}
