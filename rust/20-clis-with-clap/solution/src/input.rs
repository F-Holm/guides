//! Reading JSON objects from files and standard input.

use std::fs::File;
use std::io::{self, BufRead, BufReader};
use std::path::{Path, PathBuf};

use anyhow::{Context, Result, bail};
use serde_json::Value;

use crate::cli::{Global, Selection};

fn open(path: &Path) -> Result<Box<dyn BufRead>> {
    if path.as_os_str() == "-" {
        return Ok(Box::new(io::stdin().lock()));
    }
    let file = File::open(path).with_context(|| format!("cannot open {}", path.display()))?;
    Ok(Box::new(BufReader::new(file)))
}

/// Calls `f` with each object that passes the filters, until it returns
/// `false`.
pub fn for_each_match(
    selection: &Selection,
    global: &Global,
    mut f: impl FnMut(Value) -> Result<bool>,
) -> Result<()> {
    let stdin = [PathBuf::from("-")];
    let files = if selection.files.is_empty() {
        &stdin[..]
    } else {
        &selection.files
    };
    for path in files {
        for (i, line) in open(path)?.lines().enumerate() {
            let place = || format!("{}:{}", path.display(), i + 1);
            let line = line.with_context(place)?;
            if line.trim().is_empty() {
                continue;
            }
            let problem = match serde_json::from_str::<Value>(&line) {
                Ok(value) if value.is_object() => {
                    if selection
                        .filters
                        .iter()
                        .all(|filter| filter.matches(&value))
                        && !f(value)?
                    {
                        return Ok(());
                    }
                    continue;
                }
                Ok(_) => "not an object".to_string(),
                Err(e) => e.to_string(),
            };
            if global.strict {
                bail!("{}: {problem}", place());
            }
            if !global.quiet {
                anstream::eprintln!("jl: {}: {problem} (skipped)", place());
            }
        }
    }
    Ok(())
}
