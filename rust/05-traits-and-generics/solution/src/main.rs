//! ledger [--format text|csv|md] [--summary] [FILE]: prints the expenses in
//! FILE (or stdin) as a table, or their totals per category.
use std::io::Read;
use std::process::ExitCode;

use ledger::{Expense, Money, Render, Table, renderer, summarize};

struct Options {
    render: Box<dyn Render>,
    summary: bool,
    file: Option<String>,
}

fn parse_args(args: &[String]) -> Result<Options, String> {
    let mut options = Options {
        render: Box::new(ledger::Text),
        summary: false,
        file: None,
    };
    let mut args = args.iter();
    while let Some(arg) = args.next() {
        match arg.as_str() {
            "--summary" => options.summary = true,
            "--format" => {
                let name = args.next().ok_or("--format needs a value")?;
                options.render =
                    renderer(name).ok_or(format!("unknown format `{name}` (text, csv, md)"))?;
            }
            flag if flag.starts_with("--") => return Err(format!("unknown option `{flag}`")),
            file if options.file.is_none() => options.file = Some(file.to_string()),
            _ => return Err("usage: ledger [--format text|csv|md] [--summary] [FILE]".into()),
        }
    }
    Ok(options)
}

fn run(args: &[String]) -> Result<(), String> {
    let options = parse_args(args)?;
    let text = match &options.file {
        Some(path) => std::fs::read_to_string(path).map_err(|e| format!("{path}: {e}"))?,
        None => {
            let mut s = String::new();
            std::io::stdin()
                .read_to_string(&mut s)
                .map_err(|e| format!("stdin: {e}"))?;
            s
        }
    };
    let name = options.file.as_deref().unwrap_or("<stdin>");
    let mut expenses = Vec::new();
    for (i, line) in text.lines().enumerate() {
        let line = line.trim();
        if line.is_empty() || line.starts_with('#') {
            continue;
        }
        expenses.push(
            line.parse::<Expense>()
                .map_err(|e| format!("{name}:{}: {e}", i + 1))?,
        );
    }
    // Two different Row types, one rendering path.
    let table = if options.summary {
        Table::from_rows(&summarize(&expenses))
    } else {
        Table::from_rows(&expenses)
    };
    print!("{}", options.render.render(&table));
    if !options.summary {
        let total: Money = expenses.iter().map(|e| e.amount).sum();
        eprintln!("{} expense(s), total {total}", expenses.len());
    }
    Ok(())
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().skip(1).collect();
    match run(&args) {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            eprintln!("ledger: {e}");
            ExitCode::FAILURE
        }
    }
}
