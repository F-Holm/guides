//! The line format: `key<TAB>value`, with `\\`, `\t` and `\n` escaped in
//! both, so any string round-trips.
//!
//! ```
//! use kv_core::codec::{decode_line, encode_line};
//! let line = encode_line("a\tkey", "two\nlines");
//! assert_eq!(line, "a\\tkey\ttwo\\nlines");
//! assert_eq!(decode_line(&line).unwrap(), ("a\tkey".to_string(), "two\nlines".to_string()));
//! ```

use std::fmt;

/// Why a line could not be decoded.
#[derive(Debug, Clone, PartialEq, Eq)]
pub enum DecodeError {
    /// There is no tab between the key and the value.
    MissingTab,
    /// A backslash is followed by something other than `\`, `t` or `n`.
    BadEscape(char),
    /// The line ends with a lone backslash.
    TrailingBackslash,
}

impl fmt::Display for DecodeError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            DecodeError::MissingTab => write!(f, "expected key<TAB>value"),
            DecodeError::BadEscape(c) => write!(f, "unknown escape \\{c}"),
            DecodeError::TrailingBackslash => write!(f, "line ends with a backslash"),
        }
    }
}

impl std::error::Error for DecodeError {}

/// Encodes one entry as a line, without the final newline.
pub fn encode_line(key: &str, value: &str) -> String {
    let mut line = escape(key);
    line.push('\t');
    line.push_str(&escape(value));
    line
}

/// Decodes a line produced by [`encode_line`].
pub fn decode_line(line: &str) -> Result<(String, String), DecodeError> {
    let (key, value) = line.split_once('\t').ok_or(DecodeError::MissingTab)?;
    Ok((unescape(key)?, unescape(value)?))
}

/// Visible in the whole crate, but not outside it: not part of the public API.
pub(crate) fn escape(s: &str) -> String {
    let mut out = String::with_capacity(s.len());
    for c in s.chars() {
        match c {
            '\\' => out.push_str("\\\\"),
            '\t' => out.push_str("\\t"),
            '\n' => out.push_str("\\n"),
            c => out.push(c),
        }
    }
    out
}

fn unescape(s: &str) -> Result<String, DecodeError> {
    let mut out = String::with_capacity(s.len());
    let mut chars = s.chars();
    while let Some(c) = chars.next() {
        if c != '\\' {
            out.push(c);
            continue;
        }
        match chars.next() {
            Some('\\') => out.push('\\'),
            Some('t') => out.push('\t'),
            Some('n') => out.push('\n'),
            Some(other) => return Err(DecodeError::BadEscape(other)),
            None => return Err(DecodeError::TrailingBackslash),
        }
    }
    Ok(out)
}

#[cfg(test)]
mod tests {
    // A child module sees its parent's private items through `super`.
    use super::*;

    #[test]
    fn round_trip() {
        for (k, v) in [
            ("plain", "value"),
            ("tab\there", "back\\slash"),
            ("", "new\nline"),
            ("ü", ""),
        ] {
            assert_eq!(
                decode_line(&encode_line(k, v)),
                Ok((k.to_string(), v.to_string()))
            );
        }
    }

    #[test]
    fn errors() {
        assert_eq!(decode_line("no tab"), Err(DecodeError::MissingTab));
        assert_eq!(decode_line("k\tbad\\x"), Err(DecodeError::BadEscape('x')));
        assert_eq!(decode_line("k\tend\\"), Err(DecodeError::TrailingBackslash));
        assert_eq!(unescape("a\\\\b"), Ok("a\\b".to_string()));
    }
}
