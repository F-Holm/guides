use std::io::{self, BufWriter, Write};
use std::process::ExitCode;

use anstream::{AutoStream, ColorChoice};
use anyhow::Result;
use clap::{CommandFactory, Parser};
use jl::cli::{Cli, Color, Command};
use jl::commands;

fn run(cli: &Cli) -> Result<ExitCode> {
    let choice = match cli.global.color {
        Color::Auto => AutoStream::choice(&io::stdout()),
        Color::Always => ColorChoice::AlwaysAnsi,
        Color::Never => ColorChoice::Never,
    };
    // AutoStream removes the colors if they are not wanted. The buffer
    // matters: println! alone flushes every line.
    let mut out = BufWriter::new(AutoStream::new(io::stdout().lock(), choice));
    let matches = match &cli.command {
        Command::Grep(args) => commands::grep(args, &cli.global, &mut out)?,
        Command::Count(args) => commands::count(args, &cli.global, &mut out)?,
        Command::Completions { shell } => {
            clap_complete::generate(*shell, &mut Cli::command(), "jl", &mut out);
            1
        }
    };
    out.flush()?;
    Ok(if matches > 0 {
        ExitCode::SUCCESS
    } else {
        ExitCode::from(1)
    })
}

/// `jl ... | head` closes our output early. That is not an error.
fn is_broken_pipe(e: &anyhow::Error) -> bool {
    e.chain().any(|cause| {
        cause
            .downcast_ref::<io::Error>()
            .is_some_and(|e| e.kind() == io::ErrorKind::BrokenPipe)
    })
}

fn main() -> ExitCode {
    // Prints help, version and usage errors by itself, and exits: 0 for
    // the first two, 2 for errors.
    let cli = Cli::parse();
    match run(&cli) {
        Ok(code) => code,
        Err(e) if is_broken_pipe(&e) => ExitCode::SUCCESS,
        Err(e) => {
            // {:#} prints the whole chain: "cannot open x: No such file..."
            eprintln!("jl: {e:#}");
            ExitCode::from(2)
        }
    }
}
