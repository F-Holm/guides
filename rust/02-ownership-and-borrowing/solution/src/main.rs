//! textstat [FILE...]: lines, words, the longest line and the most frequent
//! words of the files (or of stdin).
use std::io::Read;
use std::process::ExitCode;

fn main() -> ExitCode {
    let paths: Vec<String> = std::env::args().skip(1).collect();
    // `text` owns all the input. Everything below borrows from it.
    let mut text = String::new();
    if paths.is_empty() {
        if let Err(e) = std::io::stdin().read_to_string(&mut text) {
            eprintln!("textstat: stdin: {e}");
            return ExitCode::FAILURE;
        }
    }
    for path in &paths {
        match std::fs::read_to_string(path) {
            Ok(contents) => text.push_str(&contents),
            Err(e) => {
                eprintln!("textstat: {path}: {e}");
                return ExitCode::FAILURE;
            }
        }
    }
    // One lower-cased copy, so "The" and "the" count as one word. The stats
    // borrow from it, so it must live until they are printed.
    let lower = text.to_lowercase();
    let stats = textstat::stats(&lower, 5);
    println!("lines: {}", stats.lines);
    println!("words: {}", stats.words);
    if let Some(line) = stats.longest {
        println!("longest line: {:?}", textstat::truncate_chars(line, 60));
    }
    for (word, n) in &stats.top {
        println!("{n:>6} {word}");
    }
    ExitCode::SUCCESS
}
