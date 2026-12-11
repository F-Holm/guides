//! tmpl TEMPLATE [key=value...]: renders TEMPLATE (a file, or - for stdin).
//! `tmpl --vars TEMPLATE` lists the variables the template uses.
use std::io::Read;
use std::process::ExitCode;

use tmpl::{Template, parse_vars};

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let (list, rest) = match args.first().map(String::as_str) {
        Some("--vars") => (true, &args[1..]),
        _ => (false, &args[..]),
    };
    let Some((path, assignments)) = rest.split_first() else {
        eprintln!("usage: tmpl [--vars] TEMPLATE [key=value...]");
        return ExitCode::from(2);
    };
    // `source` owns the text. The template, its errors and the output all
    // borrow from it, so it is declared first and outlives them.
    let mut source = String::new();
    let read = if path == "-" {
        std::io::stdin().read_to_string(&mut source).map(|_| ())
    } else {
        std::fs::read_to_string(path).map(|s| source = s)
    };
    if let Err(e) = read {
        eprintln!("tmpl: {path}: {e}");
        return ExitCode::FAILURE;
    }
    let vars = match parse_vars(assignments) {
        Ok(v) => v,
        Err(bad) => {
            eprintln!("tmpl: expected key=value, got `{bad}`");
            return ExitCode::from(2);
        }
    };
    let result = Template::parse(&source).and_then(|t| {
        if list {
            Ok(t.variables().join("\n") + "\n")
        } else {
            t.render(&vars)
        }
    });
    match result {
        Ok(text) => {
            print!("{text}");
            ExitCode::SUCCESS
        }
        Err(e) => {
            eprintln!("tmpl: {path}: {e}");
            ExitCode::FAILURE
        }
    }
}
