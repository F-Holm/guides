//! calc: reads lines from stdin and evaluates each one.
//!
//!   let r = 2          assigns a variable
//!   pi * r ^ 2         prints the value
//!   :simplify x * 1    prints the simplified expression
//!   :tree 1 + 2        prints the expression tree ({:#?})
//!   :vars              lists the variables
use std::io::{BufRead, IsTerminal, Write};
use std::process::ExitCode;

use calc::{Calculator, Error, Outcome, parse_expr, simplify};

/// Prints an error, with a caret under its position when it has one.
fn report(line: &str, offset: usize, error: &Error) {
    eprintln!("error: {error}");
    // Errors with a position point at it; a premature end points past the text.
    let column = match error.pos() {
        // Count characters, not bytes, so the caret lines up.
        Some(pos) => line[..offset + pos].chars().count(),
        None if matches!(error, Error::UnexpectedEnd) => line.trim_end().chars().count() + 1,
        None => return,
    };
    eprintln!("  {line}");
    eprintln!("  {}^", " ".repeat(column));
}

fn main() -> ExitCode {
    let mut calc = Calculator::new();
    let interactive = std::io::stdin().is_terminal();
    let mut failed = false;
    let mut lines = std::io::stdin().lock().lines();
    loop {
        if interactive {
            print!("> ");
            std::io::stdout().flush().ok();
        }
        let Some(Ok(line)) = lines.next() else { break };
        let trimmed = line.trim();
        // Commands take the rest of the line; `offset` is where it starts.
        let (command, rest, offset) = match trimmed.split_once(' ') {
            Some((cmd, rest)) if cmd.starts_with(':') => (cmd, rest, line.find(rest).unwrap_or(0)),
            _ => (trimmed, "", 0),
        };
        let result = match command {
            "" => continue,
            ":vars" => {
                for (name, value) in calc.vars() {
                    println!("{name} = {value}");
                }
                Ok(())
            }
            ":simplify" => parse_expr(rest).map(|e| println!("{}", simplify(e))),
            ":tree" => parse_expr(rest).map(|e| println!("{e:#?}")),
            _ => calc.run(&line).map(|outcome| match outcome {
                Outcome::Value(v) => println!("{v}"),
                Outcome::Assigned(name, v) => println!("{name} = {v}"),
            }),
        };
        if let Err(e) = result {
            report(&line, offset, &e);
            failed = true;
        }
    }
    if failed {
        ExitCode::FAILURE
    } else {
        ExitCode::SUCCESS
    }
}
