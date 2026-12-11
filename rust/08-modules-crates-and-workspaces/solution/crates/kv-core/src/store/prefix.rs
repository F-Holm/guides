use std::collections::BTreeMap;
use std::ops::Bound;

/// The entries whose key starts with `prefix`: the range from `prefix` up to,
/// but not including, the first string after every string with that prefix.
/// `pub(super)`: visible to the parent module (`store`) only.
pub(super) fn range<'m>(
    map: &'m BTreeMap<String, String>,
    prefix: &str,
) -> impl Iterator<Item = (&'m String, &'m String)> + use<'m> {
    let end = match successor(prefix) {
        Some(s) => Bound::Excluded(s),
        None => Bound::Unbounded,
    };
    map.range::<String, _>((Bound::Included(prefix.to_string()), end))
}

/// The smallest string greater than every string starting with `prefix`:
/// increment the last character that can be incremented ("ab" -> "ac").
fn successor(prefix: &str) -> Option<String> {
    let mut chars: Vec<char> = prefix.chars().collect();
    while let Some(last) = chars.pop() {
        if let Some(next) = char::from_u32(last as u32 + 1) {
            chars.push(next);
            return Some(chars.into_iter().collect());
        }
    }
    None // empty prefix, or only char::MAX: everything matches
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn prefix_ranges() {
        let map: BTreeMap<String, String> = ["a", "ab", "abc", "abd", "ac", "b"]
            .into_iter()
            .map(|k| (k.to_string(), String::new()))
            .collect();
        let keys = |p: &str| range(&map, p).map(|(k, _)| k.as_str()).collect::<Vec<_>>();
        assert_eq!(keys("ab"), ["ab", "abc", "abd"]);
        assert_eq!(keys(""), ["a", "ab", "abc", "abd", "ac", "b"]);
        assert_eq!(keys("z"), Vec::<&str>::new());
        assert_eq!(successor("ab"), Some("ac".into()));
    }
}
