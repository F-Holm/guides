//! orders FILE: the total quantity of each item. Lines are "item quantity";
//! lines starting with '#' are comments.
use std::collections::BTreeMap;

fn parse_line(line: &str) -> (String, u32) {
    let mut parts = line.split_whitespace();
    let item = parts.next().unwrap().to_string();
    let quantity = parts.next().unwrap().parse().unwrap();
    (item, quantity)
}

fn load(text: &str) -> BTreeMap<String, u32> {
    let mut totals = BTreeMap::new();
    for line in text.lines() {
        if line.starts_with('#') {
            continue;
        }
        let (item, quantity) = parse_line(line);
        *totals.entry(item).or_insert(0) += quantity;
    }
    totals
}

fn main() {
    let path = std::env::args().nth(1).expect("usage: orders FILE");
    let text = std::fs::read_to_string(path).unwrap();
    for (item, total) in load(&text) {
        println!("{item} {total}");
    }
}
