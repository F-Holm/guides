use std::collections::BTreeMap;
use std::io::Write;
use std::path::Path;

use crate::Error;
use crate::codec;

// A submodule in src/store/prefix.rs. Private: only this module uses it.
mod prefix;

/// An ordered map from string keys to string values.
#[derive(Debug, Clone, Default, PartialEq, Eq)]
pub struct Store {
    // Private: the representation can change without breaking users.
    pub(crate) entries: BTreeMap<String, String>,
}

impl Store {
    /// An empty store.
    pub fn new() -> Store {
        Store::default()
    }

    /// The value for `key`, if any.
    pub fn get(&self, key: &str) -> Option<&str> {
        self.entries.get(key).map(String::as_str)
    }

    /// Sets `key`, and returns the previous value, if any.
    pub fn set(&mut self, key: impl Into<String>, value: impl Into<String>) -> Option<String> {
        self.entries.insert(key.into(), value.into())
    }

    /// Removes `key`, and returns its value, if it was set.
    pub fn remove(&mut self, key: &str) -> Option<String> {
        self.entries.remove(key)
    }

    /// The number of entries.
    pub fn len(&self) -> usize {
        self.entries.len()
    }

    /// Whether the store has no entries.
    pub fn is_empty(&self) -> bool {
        self.entries.is_empty()
    }

    /// Every entry, in key order.
    pub fn iter(&self) -> impl Iterator<Item = (&str, &str)> {
        self.entries.iter().map(|(k, v)| (k.as_str(), v.as_str()))
    }

    /// The entries whose key starts with `prefix`, in key order. Uses a range
    /// of the B-tree: it does not scan the other keys.
    pub fn with_prefix<'s>(&'s self, prefix: &'s str) -> impl Iterator<Item = (&'s str, &'s str)> {
        prefix::range(&self.entries, prefix).map(|(k, v)| (k.as_str(), v.as_str()))
    }

    /// Loads a store saved by [`Store::save`]. A missing file is an empty store.
    pub fn load(path: impl AsRef<Path>) -> Result<Store, Error> {
        let text = match std::fs::read_to_string(path) {
            Ok(text) => text,
            Err(e) if e.kind() == std::io::ErrorKind::NotFound => return Ok(Store::new()),
            Err(e) => return Err(e.into()),
        };
        let mut store = Store::new();
        for (i, line) in text.lines().enumerate() {
            let (key, value) = codec::decode_line(line).map_err(|source| Error::Decode {
                line: i + 1,
                source,
            })?;
            store.entries.insert(key, value);
        }
        Ok(store)
    }

    /// Saves atomically: writes a temporary file next to `path`, then
    /// renames it over `path`, so a crash never leaves half a file.
    pub fn save(&self, path: impl AsRef<Path>) -> Result<(), Error> {
        let path = path.as_ref();
        let tmp = path.with_extension("tmp");
        {
            let mut file = std::io::BufWriter::new(std::fs::File::create(&tmp)?);
            for (k, v) in &self.entries {
                writeln!(file, "{}", codec::encode_line(k, v))?;
            }
            file.into_inner().map_err(|e| e.into_error())?.sync_all()?;
        }
        std::fs::rename(&tmp, path)?;
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn basic_operations() {
        let mut s = Store::new();
        assert_eq!(s.set("b", "2"), None);
        assert_eq!(s.set("a", "1"), None);
        assert_eq!(s.set("a", "one"), Some("1".into()));
        assert_eq!(s.iter().collect::<Vec<_>>(), [("a", "one"), ("b", "2")]);
        assert_eq!(s.remove("b"), Some("2".into()));
        assert_eq!(s.len(), 1);
    }
}
