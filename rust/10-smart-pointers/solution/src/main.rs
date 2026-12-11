//! vfs: an in-memory file system shell. Reads commands from stdin; `help`
//! lists them. Exit status 1 if any command failed.
use std::io::{BufRead, IsTerminal, Write};
use std::process::ExitCode;

fn main() -> ExitCode {
    let mut shell = vfs::shell::Shell::new();
    let interactive = std::io::stdin().is_terminal();
    let mut failed = false;
    let mut lines = std::io::stdin().lock().lines();
    loop {
        if interactive {
            print!("{}$ ", shell.fs.pwd());
            std::io::stdout().flush().ok();
        }
        let Some(Ok(line)) = lines.next() else { break };
        match shell.run(&line) {
            Ok(out) if out.is_empty() => {}
            Ok(out) => println!("{out}"),
            Err(e) => {
                eprintln!("vfs: {e}");
                failed = true;
            }
        }
    }
    if failed {
        ExitCode::FAILURE
    } else {
        ExitCode::SUCCESS
    }
}
