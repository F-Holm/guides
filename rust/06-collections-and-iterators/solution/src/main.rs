//! logstat [--top N] [FILE...]: statistics over access logs (or stdin).
//! Lines that cannot be parsed are reported and skipped.
use std::io::Read;
use std::process::ExitCode;

use logstat::{Entry, entries, format_time, report};

fn main() -> ExitCode {
    let mut args = std::env::args().skip(1).peekable();
    let mut top = 5;
    if args.peek().map(String::as_str) == Some("--top") {
        args.next();
        match args.next().and_then(|n| n.parse().ok()) {
            Some(n) => top = n,
            None => {
                eprintln!("usage: logstat [--top N] [FILE...]");
                return ExitCode::from(2);
            }
        }
    }
    let files: Vec<String> = args.collect();
    let mut inputs: Vec<(String, String)> = Vec::new();
    if files.is_empty() {
        let mut text = String::new();
        if let Err(e) = std::io::stdin().read_to_string(&mut text) {
            eprintln!("logstat: stdin: {e}");
            return ExitCode::FAILURE;
        }
        inputs.push(("<stdin>".into(), text));
    }
    for f in files {
        match std::fs::read_to_string(&f) {
            Ok(text) => inputs.push((f, text)),
            Err(e) => {
                eprintln!("logstat: {f}: {e}");
                return ExitCode::FAILURE;
            }
        }
    }

    let mut all: Vec<Entry> = Vec::new();
    let mut skipped = 0;
    for (name, text) in &inputs {
        for result in entries(text) {
            match result {
                Ok(entry) => all.push(entry),
                Err(e) => {
                    eprintln!("logstat: {name}: {e}");
                    skipped += 1;
                }
            }
        }
    }

    let r = report(&all, top);
    println!("requests:       {}", r.requests);
    println!("unique clients: {}", r.unique_clients);
    println!("bytes sent:     {}", r.bytes);
    let classes: Vec<String> = r
        .by_class
        .iter()
        .map(|(c, n)| format!("{}xx {n}", c / 100))
        .collect();
    println!("status:         {}", classes.join(", "));
    let methods: Vec<String> = r
        .by_method
        .iter()
        .map(|(m, n)| format!("{m} {n}"))
        .collect();
    println!("methods:        {}", methods.join(", "));
    if let (Some(p50), Some(p99)) = (r.size_p50, r.size_p99) {
        println!("response size:  p50 {p50}, p99 {p99}");
    }
    if let Some((start, n)) = r.busiest_minute {
        println!("busiest minute: {n} requests from {}", format_time(start));
    }
    for (title, list) in [("top paths", &r.top_paths), ("top 404s", &r.top_not_found)] {
        if !list.is_empty() {
            println!("{title}:");
            for (path, n) in list {
                println!("  {n:>6}  {path}");
            }
        }
    }
    if skipped > 0 {
        ExitCode::FAILURE
    } else {
        ExitCode::SUCCESS
    }
}
