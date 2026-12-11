//! wordfreq [--mode seq|scoped|pool|rayon|mutex] [--threads N] [--top N] PATH...
//! Counts words in every file under the given paths, in parallel.
use std::path::Path;
use std::process::ExitCode;
use std::sync::atomic::Ordering;
use std::time::Instant;

use wordfreq::{Mode, Progress, collect_files, count_all, top};

fn run() -> Result<(), String> {
    let mut mode = Mode::Rayon;
    let mut threads = std::thread::available_parallelism().map_or(4, |n| n.get());
    let mut n_top = 10;
    let mut paths = Vec::new();
    let mut args = std::env::args().skip(1);
    while let Some(arg) = args.next() {
        let mut value = |name: &str| args.next().ok_or(format!("{name} needs a value"));
        match arg.as_str() {
            "--mode" => mode = value("--mode")?.parse()?,
            "--threads" => {
                threads = value("--threads")?
                    .parse()
                    .map_err(|e| format!("--threads: {e}"))?
            }
            "--top" => n_top = value("--top")?.parse().map_err(|e| format!("--top: {e}"))?,
            _ => paths.push(arg),
        }
    }
    if paths.is_empty() {
        return Err(
            "usage: wordfreq [--mode seq|scoped|pool|rayon|mutex] [--threads N] [--top N] PATH..."
                .into(),
        );
    }
    let mut files = Vec::new();
    for p in &paths {
        collect_files(Path::new(p), &mut files).map_err(|e| format!("{p}: {e}"))?;
    }
    let texts: Vec<String> = files
        .iter()
        .map(|f| {
            std::fs::read(f)
                .map(|b| String::from_utf8_lossy(&b).into_owned())
                .map_err(|e| format!("{}: {e}", f.display()))
        })
        .collect::<Result<_, _>>()?;

    let progress = Progress::default();
    let start = Instant::now();
    let counts = count_all(&texts, mode, threads, &progress);
    let elapsed = start.elapsed();

    for (word, n) in top(&counts, n_top) {
        println!("{n:>8}  {word}");
    }
    eprintln!(
        "{} files, {} bytes, {} distinct words; {mode:?} with {threads} thread(s): {:.1} ms",
        progress.texts.load(Ordering::Relaxed),
        progress.bytes.load(Ordering::Relaxed),
        counts.len(),
        elapsed.as_secs_f64() * 1000.0
    );
    Ok(())
}

fn main() -> ExitCode {
    match run() {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            eprintln!("wordfreq: {e}");
            ExitCode::FAILURE
        }
    }
}
