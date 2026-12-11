//! Word frequencies over many texts, computed four ways: sequentially, with
//! scoped threads, with a hand-made thread pool, and with rayon. All four
//! must agree.

pub mod pool;

use std::collections::HashMap;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{Arc, Mutex};
use std::thread;

use rayon::prelude::*;

pub use pool::ThreadPool;

pub type Counts = HashMap<String, u64>;

/// Splits on anything that is not a letter, a digit or an apostrophe, and
/// lowercases.
pub fn words(text: &str) -> impl Iterator<Item = String> + '_ {
    text.split(|c: char| !c.is_alphanumeric() && c != '\'')
        .map(|w| w.trim_matches('\''))
        .filter(|w| !w.is_empty())
        .map(str::to_lowercase)
}

pub fn count(text: &str) -> Counts {
    let mut counts = Counts::new();
    for w in words(text) {
        *counts.entry(w).or_default() += 1;
    }
    counts
}

/// Adds two maps together, consuming both.
pub fn merge(a: Counts, b: Counts) -> Counts {
    // Insert the smaller map into the larger one: fewer insertions.
    let (mut big, small) = if a.len() >= b.len() { (a, b) } else { (b, a) };
    for (w, n) in small {
        *big.entry(w).or_default() += n;
    }
    big
}

/// Progress counters shared by all threads. Atomics: no lock needed to add.
#[derive(Default, Debug)]
pub struct Progress {
    pub texts: AtomicU64,
    pub bytes: AtomicU64,
}

impl Progress {
    fn record(&self, text: &str) {
        // Relaxed: each counter only has to be right in the end; no other
        // memory depends on the order in which these updates become visible.
        self.texts.fetch_add(1, Ordering::Relaxed);
        self.bytes.fetch_add(text.len() as u64, Ordering::Relaxed);
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Mode {
    Sequential,
    Scoped,
    Pool,
    Rayon,
    /// Deliberately slow: every word goes through one shared Mutex.
    SharedMutex,
}

impl std::str::FromStr for Mode {
    type Err = String;
    fn from_str(s: &str) -> Result<Mode, String> {
        Ok(match s {
            "seq" => Mode::Sequential,
            "scoped" => Mode::Scoped,
            "pool" => Mode::Pool,
            "rayon" => Mode::Rayon,
            "mutex" => Mode::SharedMutex,
            _ => {
                return Err(format!(
                    "unknown mode {s:?} (seq, scoped, pool, rayon, mutex)"
                ));
            }
        })
    }
}

pub fn count_all(texts: &[String], mode: Mode, threads: usize, progress: &Progress) -> Counts {
    match mode {
        Mode::Sequential => texts
            .iter()
            .map(|t| {
                progress.record(t);
                count(t)
            })
            .fold(Counts::new(), merge),
        Mode::Scoped => count_scoped(texts, threads, progress),
        Mode::Pool => count_pool(texts, threads, progress),
        Mode::Rayon => count_rayon(texts, threads, progress),
        Mode::SharedMutex => count_shared_mutex(texts, threads, progress),
    }
}

/// Scoped threads may borrow from the caller's stack (`texts`, `progress`):
/// the scope guarantees that every thread has finished before it returns.
fn count_scoped(texts: &[String], threads: usize, progress: &Progress) -> Counts {
    let chunk = texts.len().div_ceil(threads.max(1)).max(1);
    thread::scope(|s| {
        let handles: Vec<_> = texts
            .chunks(chunk)
            .map(|part| {
                s.spawn(move || {
                    part.iter().fold(Counts::new(), |acc, t| {
                        progress.record(t);
                        merge(acc, count(t))
                    })
                })
            })
            .collect();
        handles
            .into_iter()
            .map(|h| h.join().expect("worker panicked"))
            .fold(Counts::new(), merge)
    })
}

/// Pool threads outlive this function, so jobs must own their data
/// (`'static`): each job gets an `Arc` to the shared texts.
fn count_pool(texts: &[String], threads: usize, progress: &Progress) -> Counts {
    let pool = ThreadPool::new(threads.max(1));
    let shared: Arc<[String]> = texts.into();
    let handles: Vec<_> = (0..shared.len())
        .map(|i| {
            let shared = Arc::clone(&shared);
            pool.submit(move || {
                let counts = count(&shared[i]);
                (counts, shared[i].len() as u64)
            })
        })
        .collect();
    handles
        .into_iter()
        .map(|h| {
            let (counts, bytes) = h.join().expect("job panicked");
            progress.texts.fetch_add(1, Ordering::Relaxed);
            progress.bytes.fetch_add(bytes, Ordering::Relaxed);
            counts
        })
        .fold(Counts::new(), merge)
}

fn count_rayon(texts: &[String], threads: usize, progress: &Progress) -> Counts {
    let pool = rayon::ThreadPoolBuilder::new()
        .num_threads(threads.max(1))
        .build()
        .expect("rayon pool");
    pool.install(|| {
        texts
            .par_iter()
            .map(|t| {
                progress.record(t);
                count(t)
            })
            .reduce(Counts::new, merge)
    })
}

fn count_shared_mutex(texts: &[String], threads: usize, progress: &Progress) -> Counts {
    let counts = Mutex::new(Counts::new());
    let chunk = texts.len().div_ceil(threads.max(1)).max(1);
    thread::scope(|s| {
        for part in texts.chunks(chunk) {
            let counts = &counts;
            s.spawn(move || {
                for t in part {
                    progress.record(t);
                    for w in words(t) {
                        *counts.lock().unwrap().entry(w).or_default() += 1;
                    }
                }
            });
        }
    });
    counts.into_inner().unwrap()
}

/// The `n` most frequent words, ties broken alphabetically.
pub fn top(counts: &Counts, n: usize) -> Vec<(&str, u64)> {
    let mut all: Vec<(&str, u64)> = counts.iter().map(|(w, &c)| (w.as_str(), c)).collect();
    all.sort_unstable_by(|a, b| b.1.cmp(&a.1).then(a.0.cmp(b.0)));
    all.truncate(n);
    all
}

/// Every regular file under `path` (or `path` itself), sorted.
pub fn collect_files(path: &Path, out: &mut Vec<PathBuf>) -> std::io::Result<()> {
    if path.is_dir() {
        let mut entries: Vec<PathBuf> = std::fs::read_dir(path)?
            .map(|e| e.map(|e| e.path()))
            .collect::<Result<_, _>>()?;
        entries.sort();
        for e in entries {
            collect_files(&e, out)?;
        }
    } else {
        out.push(path.to_path_buf());
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    fn corpus() -> Vec<String> {
        (0..200)
            .map(|i| {
                format!(
                    "The cat's hat {i}. THE end, the END! {}",
                    "word ".repeat(i % 7)
                )
            })
            .collect()
    }

    #[test]
    fn splits_words() {
        let w: Vec<String> = words("It's 'quoted' -- a well-known café, 42x!").collect();
        assert_eq!(w, ["it's", "quoted", "a", "well", "known", "café", "42x"]);
    }

    #[test]
    fn every_mode_agrees() {
        let texts = corpus();
        let expected = count_all(&texts, Mode::Sequential, 1, &Progress::default());
        assert_eq!(expected["the"], 600);
        for mode in [Mode::Scoped, Mode::Pool, Mode::Rayon, Mode::SharedMutex] {
            for threads in [1, 3, 8, 500] {
                let progress = Progress::default();
                assert_eq!(
                    count_all(&texts, mode, threads, &progress),
                    expected,
                    "{mode:?} x{threads}"
                );
                assert_eq!(progress.texts.load(Ordering::Relaxed), 200);
            }
        }
        assert!(count_all(&[], Mode::Scoped, 4, &Progress::default()).is_empty());
    }

    #[test]
    fn top_breaks_ties_alphabetically() {
        let counts = count("b a c b a d");
        assert_eq!(top(&counts, 3), [("a", 2), ("b", 2), ("c", 1)]);
    }
}
