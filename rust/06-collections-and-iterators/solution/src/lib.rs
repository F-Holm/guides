//! Statistics over web server access logs (Common Log Format), built from the
//! standard collections and iterator chains.
//!
//! ```text
//! 203.0.113.9 - - [10/Oct/2026:13:55:36 +0000] "GET /index.html HTTP/1.1" 200 2326
//! ```

use std::cmp::Reverse;
use std::collections::{BTreeMap, BinaryHeap, HashMap, HashSet, VecDeque};
use std::fmt;
use std::hash::Hash;

/// One request.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Entry {
    pub ip: String,
    /// Seconds since 1970-01-01 UTC.
    pub time: i64,
    pub method: String,
    pub path: String,
    pub status: u16,
    pub bytes: u64,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct ParseError {
    pub line: usize,
    pub reason: &'static str,
}

impl fmt::Display for ParseError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(f, "line {}: {}", self.line, self.reason)
    }
}

impl std::error::Error for ParseError {}

/// Parses one line. `None` explains nothing: the caller adds the line number.
pub fn parse_line(line: &str) -> Result<Entry, &'static str> {
    let (ip, rest) = line.split_once(' ').ok_or("no client address")?;
    let (_, rest) = rest.split_once('[').ok_or("no [timestamp]")?;
    let (stamp, rest) = rest.split_once(']').ok_or("unterminated [timestamp]")?;
    let time = parse_time(stamp).ok_or("bad timestamp")?;
    let (_, rest) = rest.split_once('"').ok_or("no \"request\"")?;
    let (request, rest) = rest.split_once('"').ok_or("unterminated \"request\"")?;
    let mut parts = request.split(' ');
    let (Some(method), Some(path)) = (parts.next(), parts.next()) else {
        return Err("bad request line");
    };
    let mut fields = rest.split_whitespace();
    let status = fields
        .next()
        .and_then(|s| s.parse().ok())
        .ok_or("bad status")?;
    let bytes = match fields.next() {
        Some("-") => 0, // no body
        Some(b) => b.parse().map_err(|_| "bad size")?,
        None => return Err("no size"),
    };
    Ok(Entry {
        ip: ip.into(),
        time,
        method: method.into(),
        path: path.into(),
        status,
        bytes,
    })
}

/// "10/Oct/2026:13:55:36 +0000" -> seconds since the epoch (UTC).
fn parse_time(stamp: &str) -> Option<i64> {
    const MONTHS: [&str; 12] = [
        "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec",
    ];
    let (datetime, zone) = stamp.split_once(' ')?;
    let mut it = datetime.split(['/', ':']);
    let day: i64 = it.next()?.parse().ok()?;
    let name = it.next()?;
    let month = MONTHS.iter().position(|&m| m == name)? as i64 + 1;
    // A closure that captures `it` mutably (FnMut): each call takes the next field.
    let mut num = || it.next()?.parse::<i64>().ok();
    let (year, h, m, s) = (num()?, num()?, num()?, num()?);
    let sign = if zone.starts_with('-') { -1 } else { 1 };
    let zone: i64 = zone.get(1..)?.parse().ok()?;
    let offset = sign * ((zone / 100) * 3600 + (zone % 100) * 60);
    Some(days_from_civil(year, month, day) * 86_400 + h * 3600 + m * 60 + s - offset)
}

/// Days since 1970-01-01 for a date in the proleptic Gregorian calendar
/// (Howard Hinnant's algorithm).
fn days_from_civil(y: i64, m: i64, d: i64) -> i64 {
    let y = if m <= 2 { y - 1 } else { y };
    let era = y.div_euclid(400);
    let yoe = y - era * 400;
    let doy = (153 * (if m > 2 { m - 3 } else { m + 9 }) + 2) / 5 + d - 1;
    let doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    era * 146_097 + doe - 719_468
}

/// An iterator adapter of our own: turns lines into parsed entries, counting
/// lines so errors can say where. Generic over any iterator of `&str`.
pub struct Entries<'a, I: Iterator<Item = &'a str>> {
    lines: I,
    line: usize,
}

impl<'a, I: Iterator<Item = &'a str>> Iterator for Entries<'a, I> {
    type Item = Result<Entry, ParseError>;

    fn next(&mut self) -> Option<Self::Item> {
        loop {
            let text = self.lines.next()?; // the end of the lines is our end
            self.line += 1;
            if text.trim().is_empty() {
                continue;
            }
            let line = self.line;
            return Some(parse_line(text).map_err(|reason| ParseError { line, reason }));
        }
    }
}

/// `entries(text)` yields one `Result` per non-empty line. Nothing is parsed
/// until someone asks for the next item: iterators are lazy.
pub fn entries(text: &str) -> Entries<'_, std::str::Lines<'_>> {
    Entries {
        lines: text.lines(),
        line: 0,
    }
}

/// Counts how many times each item occurs.
pub fn count<T: Hash + Eq>(items: impl IntoIterator<Item = T>) -> HashMap<T, usize> {
    let mut counts = HashMap::new();
    for item in items {
        *counts.entry(item).or_insert(0) += 1;
    }
    counts
}

/// The `k` largest counts, largest first; ties in key order. A min-heap of
/// size k: O(n log k), instead of sorting all n.
pub fn top_k<T: Ord + Clone>(counts: &HashMap<T, usize>, k: usize) -> Vec<(T, usize)> {
    let mut heap = BinaryHeap::with_capacity(k + 1);
    for (key, &n) in counts {
        // BinaryHeap is a max-heap; Reverse turns it into a min-heap, so the
        // smallest of the k kept so far is on top, ready to be evicted.
        heap.push(Reverse((n, Reverse(key.clone()))));
        if heap.len() > k {
            heap.pop();
        }
    }
    let mut top: Vec<(T, usize)> = heap
        .into_iter()
        .map(|Reverse((n, Reverse(key)))| (key, n))
        .collect();
    top.sort_by(|a, b| b.1.cmp(&a.1).then_with(|| a.0.cmp(&b.0)));
    top
}

/// Nearest-rank percentile of sorted data: the smallest value with at least
/// p% of the data at or below it.
pub fn percentile(sorted: &[u64], p: f64) -> Option<u64> {
    if sorted.is_empty() || !(0.0..=100.0).contains(&p) {
        return None;
    }
    let rank = ((p / 100.0) * sorted.len() as f64).ceil().max(1.0) as usize;
    sorted.get(rank - 1).copied()
}

/// The most requests in any `window` seconds, and when that window starts.
/// Entries must be sorted by time. A VecDeque holds the requests inside the
/// current window: new ones enter at the back, old ones leave at the front.
pub fn busiest_window(times: &[i64], window: i64) -> Option<(i64, usize)> {
    let mut inside: VecDeque<i64> = VecDeque::new();
    let mut best: Option<(i64, usize)> = None;
    for &t in times {
        inside.push_back(t);
        while let Some(&first) = inside.front() {
            if first > t - window {
                break;
            }
            inside.pop_front();
        }
        if best.is_none_or(|(_, n)| inside.len() > n) {
            best = Some((inside[0], inside.len()));
        }
    }
    best
}

/// Everything `logstat` prints.
#[derive(Debug, PartialEq)]
pub struct Report {
    pub requests: usize,
    pub unique_clients: usize,
    pub bytes: u64,
    pub by_class: BTreeMap<u16, usize>,
    pub by_method: BTreeMap<String, usize>,
    pub top_paths: Vec<(String, usize)>,
    pub top_not_found: Vec<(String, usize)>,
    pub size_p50: Option<u64>,
    pub size_p99: Option<u64>,
    pub busiest_minute: Option<(i64, usize)>,
}

pub fn report(entries: &[Entry], top: usize) -> Report {
    let mut sizes: Vec<u64> = entries.iter().map(|e| e.bytes).collect();
    sizes.sort_unstable();
    let mut times: Vec<i64> = entries.iter().map(|e| e.time).collect();
    times.sort_unstable();
    Report {
        requests: entries.len(),
        unique_clients: entries
            .iter()
            .map(|e| e.ip.as_str())
            .collect::<HashSet<_>>()
            .len(),
        bytes: entries.iter().map(|e| e.bytes).sum(),
        by_class: entries.iter().fold(BTreeMap::new(), |mut m, e| {
            *m.entry(e.status / 100 * 100).or_insert(0) += 1;
            m
        }),
        by_method: count(entries.iter().map(|e| e.method.clone()))
            .into_iter()
            .collect(),
        top_paths: top_k(&count(entries.iter().map(|e| e.path.clone())), top),
        top_not_found: top_k(
            &count(
                entries
                    .iter()
                    .filter(|e| e.status == 404)
                    .map(|e| e.path.clone()),
            ),
            top,
        ),
        size_p50: percentile(&sizes, 50.0),
        size_p99: percentile(&sizes, 99.0),
        busiest_minute: busiest_window(&times, 60),
    }
}

/// "2026-10-10 13:55:36" for seconds since the epoch (UTC).
pub fn format_time(t: i64) -> String {
    let (days, secs) = (t.div_euclid(86_400), t.rem_euclid(86_400));
    // civil_from_days, the inverse of days_from_civil.
    let z = days + 719_468;
    let era = z.div_euclid(146_097);
    let doe = z - era * 146_097;
    let yoe = (doe - doe / 1460 + doe / 36_524 - doe / 146_096) / 365;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let d = doy - (153 * mp + 2) / 5 + 1;
    let m = if mp < 10 { mp + 3 } else { mp - 9 };
    let y = yoe + era * 400 + i64::from(m <= 2);
    format!(
        "{y:04}-{m:02}-{d:02} {:02}:{:02}:{:02}",
        secs / 3600,
        secs % 3600 / 60,
        secs % 60
    )
}

#[cfg(test)]
mod tests {
    use super::*;

    const LINE: &str =
        r#"203.0.113.9 - - [10/Oct/2026:13:55:36 +0000] "GET /index.html HTTP/1.1" 200 2326"#;

    #[test]
    fn parses_a_line() {
        let e = parse_line(LINE).unwrap();
        assert_eq!(
            (e.ip.as_str(), e.method.as_str(), e.path.as_str()),
            ("203.0.113.9", "GET", "/index.html")
        );
        assert_eq!((e.status, e.bytes), (200, 2326));
        assert_eq!(format_time(e.time), "2026-10-10 13:55:36");
        let e =
            parse_line(r#"::1 - - [01/Jan/2026:01:00:00 +0200] "HEAD / HTTP/1.1" 304 -"#).unwrap();
        assert_eq!(format_time(e.time), "2025-12-31 23:00:00"); // the zone is applied
        assert_eq!(e.bytes, 0);
    }

    #[test]
    fn rejects_bad_lines() {
        assert_eq!(parse_line("garbage"), Err("no client address"));
        assert_eq!(
            parse_line(&LINE.replace("Oct", "Okt")),
            Err("bad timestamp")
        );
        assert_eq!(
            parse_line(&LINE.replace(" 200 ", " ok ")),
            Err("bad status")
        );
    }

    #[test]
    fn dates_round_trip() {
        for t in [0, 951_782_400 /* 2000-02-29 */, 1_790_000_000, -86_400] {
            let s = format_time(t);
            let (date, time) = s.split_once(' ').unwrap();
            let mut d = date.split('-').map(|x| x.parse::<i64>().unwrap());
            let (y, m, dd) = (d.next().unwrap(), d.next().unwrap(), d.next().unwrap());
            let mut h = time.split(':').map(|x| x.parse::<i64>().unwrap());
            let secs = h.next().unwrap() * 3600 + h.next().unwrap() * 60 + h.next().unwrap();
            assert_eq!(days_from_civil(y, m, dd) * 86_400 + secs, t, "{s}");
        }
        assert_eq!(format_time(951_782_400), "2000-02-29 00:00:00");
    }

    #[test]
    fn errors_carry_line_numbers() {
        let text = format!("{LINE}\n\nbroken line\n{LINE}\n");
        let all: Vec<_> = entries(&text).collect();
        assert_eq!(all.len(), 3); // the blank line is skipped
        assert_eq!(
            all[1],
            Err(ParseError {
                line: 3,
                reason: "no [timestamp]"
            })
        );
        // Collecting into Result stops at the first error.
        let r: Result<Vec<Entry>, ParseError> = entries(&text).collect();
        assert_eq!(r.unwrap_err().line, 3);
        // partition keeps both sides.
        let (ok, bad): (Vec<_>, Vec<_>) = entries(&text).partition(Result::is_ok);
        assert_eq!((ok.len(), bad.len()), (2, 1));
    }

    #[test]
    fn top_k_and_ties() {
        let counts = count(["b", "a", "c", "a", "b", "d", "a"]);
        assert_eq!(top_k(&counts, 2), [("a", 3), ("b", 2)]);
        assert_eq!(top_k(&counts, 10), [("a", 3), ("b", 2), ("c", 1), ("d", 1)]);
        assert_eq!(top_k(&counts, 0), []);
    }

    #[test]
    fn percentiles() {
        let data: Vec<u64> = (1..=100).collect();
        assert_eq!(percentile(&data, 50.0), Some(50));
        assert_eq!(percentile(&data, 99.0), Some(99));
        assert_eq!(percentile(&data, 0.0), Some(1));
        assert_eq!(percentile(&[7], 99.0), Some(7));
        assert_eq!(percentile(&[], 50.0), None);
    }

    #[test]
    fn sliding_window() {
        assert_eq!(busiest_window(&[0, 10, 59, 60, 61, 200], 60), Some((10, 4)));
        assert_eq!(busiest_window(&[], 60), None);
    }
}
