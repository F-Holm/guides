//! The links, in memory.

use std::collections::HashMap;

use serde::Serialize;

#[derive(Debug, Clone, Serialize, PartialEq, Eq)]
pub struct Link {
    pub slug: String,
    pub url: String,
    pub hits: u64,
    /// Creation order, for listing.
    #[serde(skip)]
    pub seq: u64,
}

#[derive(Default)]
pub struct Store {
    links: HashMap<String, Link>,
    next_seq: u64,
}

const ALPHABET: &[u8] = b"0123456789abcdefghijklmnopqrstuvwxyz";

/// Base 36: 1 -> "1", 36 -> "10". Generated slugs are short and readable.
fn base36(mut n: u64) -> String {
    let mut out = Vec::new();
    loop {
        out.push(ALPHABET[(n % 36) as usize]);
        n /= 36;
        if n == 0 {
            break;
        }
    }
    out.reverse();
    String::from_utf8(out).expect("ASCII")
}

impl Store {
    /// Inserts a link. With no slug, one is generated. `Err` if the slug is
    /// taken.
    pub fn insert(&mut self, url: String, slug: Option<String>) -> Result<Link, String> {
        self.next_seq += 1;
        let slug = match slug {
            Some(s) if self.links.contains_key(&s) => return Err(s),
            Some(s) => s,
            None => {
                // Skip generated slugs that a user already chose.
                let mut n = self.next_seq;
                while self.links.contains_key(&base36(n)) {
                    n += 1_000_000;
                }
                base36(n)
            }
        };
        let link = Link {
            slug: slug.clone(),
            url,
            hits: 0,
            seq: self.next_seq,
        };
        self.links.insert(slug, link.clone());
        Ok(link)
    }

    pub fn get(&self, slug: &str) -> Option<&Link> {
        self.links.get(slug)
    }

    /// Counts a visit and returns the target URL.
    pub fn hit(&mut self, slug: &str) -> Option<String> {
        let link = self.links.get_mut(slug)?;
        link.hits += 1;
        Some(link.url.clone())
    }

    pub fn remove(&mut self, slug: &str) -> Option<Link> {
        self.links.remove(slug)
    }

    /// A page of links, oldest first, and the total count.
    pub fn page(&self, offset: usize, limit: usize) -> (Vec<Link>, usize) {
        let mut all: Vec<&Link> = self.links.values().collect();
        all.sort_by_key(|l| l.seq);
        (
            all.into_iter().skip(offset).take(limit).cloned().collect(),
            self.links.len(),
        )
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn base36_slugs() {
        assert_eq!(base36(0), "0");
        assert_eq!(base36(35), "z");
        assert_eq!(base36(36), "10");
        assert_eq!(base36(46_655), "zzz");
    }

    #[test]
    fn generated_slugs_avoid_chosen_ones() {
        let mut s = Store::default();
        s.insert("https://a.example".into(), Some("2".into()))
            .unwrap();
        let generated = s.insert("https://b.example".into(), None).unwrap();
        assert_ne!(generated.slug, "2");
        assert_eq!(
            s.insert("https://c.example".into(), Some("2".into())),
            Err("2".into())
        );
    }
}
