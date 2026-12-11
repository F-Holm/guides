//! orders FILE: the total quantity of each item. Lines are "item quantity";
//! blank lines and lines starting with '#' (after any indentation) are
//! skipped. Bad lines are reported with their number; exit status 1.
use std::collections::BTreeMap;
use std::process::ExitCode;

/// `Ok(None)` for a line with no order on it.
fn parse_line(line: &str) -> Result<Option<(String, u32)>, String> {
    let line = line.trim();
    if line.is_empty() || line.starts_with('#') {
        return Ok(None);
    }
    let mut parts = line.split_whitespace();
    let item = parts.next().expect("a non-empty line has a first word");
    let quantity = parts.next().ok_or("missing quantity")?;
    let quantity = quantity
        .parse()
        .map_err(|_| format!("bad quantity {quantity:?}"))?;
    Ok(Some((item.to_string(), quantity)))
}

fn load(text: &str) -> (BTreeMap<String, u32>, Vec<String>) {
    let mut totals = BTreeMap::new();
    let mut errors = Vec::new();
    for (n, line) in text.lines().enumerate() {
        match parse_line(line) {
            Ok(Some((item, quantity))) => *totals.entry(item).or_insert(0) += quantity,
            Ok(None) => {}
            Err(e) => errors.push(format!("line {}: {e}", n + 1)),
        }
    }
    (totals, errors)
}

fn main() -> ExitCode {
    let Some(path) = std::env::args().nth(1) else {
        eprintln!("usage: orders FILE");
        return ExitCode::from(2);
    };
    let text = match std::fs::read_to_string(&path) {
        Ok(t) => t,
        Err(e) => {
            eprintln!("orders: {path}: {e}");
            return ExitCode::from(2);
        }
    };
    let (totals, errors) = load(&text);
    for (item, total) in totals {
        println!("{item} {total}");
    }
    for e in &errors {
        eprintln!("orders: {e}");
    }
    if errors.is_empty() {
        ExitCode::SUCCESS
    } else {
        ExitCode::FAILURE
    }
}
