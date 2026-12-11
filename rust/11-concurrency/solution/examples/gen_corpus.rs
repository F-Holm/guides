//! cargo run --release --example gen_corpus -- DIR FILES WORDS_PER_FILE
//! Writes a deterministic corpus of fake text, for benchmarking.
use std::io::Write;

fn main() -> std::io::Result<()> {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let [dir, files, words] = args.as_slice() else {
        eprintln!("usage: gen_corpus DIR FILES WORDS_PER_FILE");
        std::process::exit(2);
    };
    let (files, words): (usize, usize) = (files.parse().unwrap(), words.parse().unwrap());
    std::fs::create_dir_all(dir)?;
    // A vocabulary with a Zipf-like distribution: word k appears ~1/k as often.
    let vocab: Vec<String> = (0..5000).map(|k| format!("w{k:x}")).collect();
    let mut state: u64 = 0x2545_f491_4f6c_dd1d;
    let mut next = move || {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        state
    };
    for f in 0..files {
        let mut out = std::io::BufWriter::new(std::fs::File::create(format!("{dir}/{f:05}.txt"))?);
        for i in 0..words {
            let u = (next() % 1_000_000) as f64 / 1_000_000.0;
            let k = ((vocab.len() as f64).powf(u) as usize).saturating_sub(1);
            write!(
                out,
                "{}{}",
                vocab[k],
                if i % 12 == 11 { ".\n" } else { " " }
            )?;
        }
    }
    Ok(())
}
