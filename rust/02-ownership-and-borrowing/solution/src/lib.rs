//! Text statistics that borrow from the text instead of copying it.
//!
//! Most functions take `&str` and return `&str` slices of it: no allocation,
//! and the borrow checker makes sure the results never outlive the text.

pub mod borrow_errors;

use std::collections::HashMap;

/// The words of `text`: runs of letters, digits and apostrophes. Each one is a
/// slice of `text`, so the result borrows from it.
///
/// ```
/// let text = String::from("It's a test, a TEST.");
/// assert_eq!(textstat::words(&text), ["It's", "a", "test", "a", "TEST"]);
/// ```
pub fn words(text: &str) -> Vec<&str> {
    text.split(|c: char| !(c.is_alphanumeric() || c == '\''))
        .filter(|w| !w.is_empty())
        .collect()
}

/// The longest line, without its line ending. The first one wins a tie.
pub fn longest_line(text: &str) -> Option<&str> {
    let mut best: Option<&str> = None;
    for line in text.lines() {
        if best.is_none_or(|b| line.chars().count() > b.chars().count()) {
            best = Some(line);
        }
    }
    best
}

/// Counts each word, most frequent first, then alphabetically. The keys are
/// the caller's slices: nothing is copied.
pub fn frequencies<'a>(words: &[&'a str]) -> Vec<(&'a str, usize)> {
    let mut counts: HashMap<&'a str, usize> = HashMap::new();
    for &w in words {
        *counts.entry(w).or_insert(0) += 1;
    }
    let mut sorted: Vec<(&str, usize)> = counts.into_iter().collect();
    sorted.sort_by(|a, b| b.1.cmp(&a.1).then(a.0.cmp(b.0)));
    sorted
}

/// At most `max` characters of `s` (not bytes: slicing a `&str` in the middle
/// of a UTF-8 character panics). Borrows: returns a slice of `s`.
pub fn truncate_chars(s: &str, max: usize) -> &str {
    match s.char_indices().nth(max) {
        Some((byte, _)) => &s[..byte],
        None => s,
    }
}

/// Upper-cases the first letter of every word, in place. Takes `&mut String`:
/// it changes the caller's string and returns nothing.
pub fn capitalize_words(s: &mut String) {
    let mut out = String::with_capacity(s.len());
    let mut at_start = true;
    for c in s.chars() {
        if at_start && c.is_alphabetic() {
            out.extend(c.to_uppercase());
        } else {
            out.push(c);
        }
        at_start = !(c.is_alphanumeric() || c == '\'');
    }
    *s = out; // the old String is dropped here, the new one moves in
}

/// Takes ownership of the lines, and gives back only the unique ones, in their
/// first order. No line is copied: each String is moved into the result or
/// dropped.
pub fn unique_lines(lines: Vec<String>) -> Vec<String> {
    let mut seen = std::collections::HashSet::new();
    let mut out = Vec::new();
    for line in lines {
        // `seen` needs its own copy of the key, because `line` moves into `out`.
        if seen.insert(line.clone()) {
            out.push(line);
        }
    }
    out
}

/// The statistics printed by the `textstat` binary. It borrows from the
/// lower-cased text it was computed from, so it cannot outlive it.
#[derive(Debug, PartialEq)]
pub struct Stats<'a> {
    pub lines: usize,
    pub words: usize,
    pub longest: Option<&'a str>,
    pub top: Vec<(&'a str, usize)>,
}

pub fn stats(text: &str, top: usize) -> Stats<'_> {
    let ws = words(text);
    let mut freq = frequencies(&ws);
    freq.truncate(top);
    Stats {
        lines: text.lines().count(),
        words: ws.len(),
        longest: longest_line(text),
        top: freq,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn words_are_slices_of_the_input() {
        let text = String::from("one, two;three");
        let ws = words(&text);
        assert_eq!(ws, ["one", "two", "three"]);
        // Same memory: `two` starts 5 bytes into `text`.
        assert_eq!(ws[1].as_ptr(), text[5..].as_ptr());
    }

    #[test]
    fn longest_line_first_wins() {
        assert_eq!(longest_line("ab\ncd\nx"), Some("ab"));
        assert_eq!(longest_line("añb\nabc\n"), Some("añb")); // characters, not bytes
        assert_eq!(longest_line(""), None);
    }

    #[test]
    fn frequencies_sorted() {
        let ws = ["b", "a", "b", "c", "a", "b"];
        assert_eq!(frequencies(&ws), [("b", 3), ("a", 2), ("c", 1)]);
    }

    #[test]
    fn truncate_respects_utf8() {
        assert_eq!(truncate_chars("héllo", 2), "hé");
        assert_eq!(truncate_chars("hi", 10), "hi");
    }

    #[test]
    fn capitalize() {
        let mut s = String::from("it's a fine-day, ok");
        capitalize_words(&mut s);
        assert_eq!(s, "It's A Fine-Day, Ok");
    }

    #[test]
    fn unique() {
        let lines = vec![
            "a".to_string(),
            "b".into(),
            "a".into(),
            "c".into(),
            "b".into(),
        ];
        assert_eq!(unique_lines(lines), ["a", "b", "c"]);
        // `lines` was moved: using it here would not compile (E0382).
    }

    #[test]
    fn stats_of_a_text() {
        let text = "the cat\nthe dog and the bird\n".to_lowercase();
        let s = stats(&text, 2);
        assert_eq!(s.lines, 2);
        assert_eq!(s.words, 7);
        assert_eq!(s.longest, Some("the dog and the bird"));
        assert_eq!(s.top, [("the", 3), ("and", 1)]);
    }
}
