use std::cmp::Ordering;
use std::fmt;
use std::str::FromStr;

use crate::Error;

/// A version number: `MAJOR.MINOR.PATCH[-PRERELEASE][+BUILD]`.
///
/// Versions are ordered by [precedence](Version::cmp_precedence), with the
/// build metadata as a final tie-break, so that `Ord` agrees with `Eq`:
///
/// ```
/// use semverlite::Version;
/// let mut vs: Vec<Version> = ["1.0.0", "1.0.0-rc.1", "1.0.0-alpha", "0.9.9"]
///     .iter().map(|s| s.parse().unwrap()).collect();
/// vs.sort();
/// let shown: Vec<String> = vs.iter().map(ToString::to_string).collect();
/// assert_eq!(shown, ["0.9.9", "1.0.0-alpha", "1.0.0-rc.1", "1.0.0"]);
/// ```
#[derive(Debug, Clone, PartialEq, Eq, Hash)]
pub struct Version {
    /// Incompatible API changes.
    pub major: u64,
    /// Backward compatible additions.
    pub minor: u64,
    /// Backward compatible fixes.
    pub patch: u64,
    /// Pre-release identifiers: `alpha.1` is `[Alpha("alpha"), Numeric(1)]`.
    pub pre: Vec<Identifier>,
    /// Build metadata (after `+`): ignored for precedence.
    pub build: String,
}

/// One dot-separated part of a pre-release.
#[derive(Debug, Clone, PartialEq, Eq, Hash)]
pub enum Identifier {
    /// Digits only, compared as a number.
    Numeric(u64),
    /// Anything else, compared as ASCII text.
    Alpha(String),
}

impl Version {
    /// A release version, with no pre-release and no build metadata.
    pub const fn new(major: u64, minor: u64, patch: u64) -> Version {
        Version {
            major,
            minor,
            patch,
            pre: Vec::new(),
            build: String::new(),
        }
    }

    /// Whether this is a pre-release (`1.0.0-beta`).
    pub fn is_prerelease(&self) -> bool {
        !self.pre.is_empty()
    }

    /// Compares by semver precedence: build metadata is ignored, and a
    /// pre-release is lower than the release it precedes.
    ///
    /// ```
    /// # use semverlite::Version;
    /// # use std::cmp::Ordering;
    /// let a: Version = "1.0.0+linux".parse().unwrap();
    /// let b: Version = "1.0.0+mac".parse().unwrap();
    /// assert_eq!(a.cmp_precedence(&b), Ordering::Equal);
    /// assert_ne!(a, b);
    /// ```
    pub fn cmp_precedence(&self, other: &Version) -> Ordering {
        (self.major, self.minor, self.patch)
            .cmp(&(other.major, other.minor, other.patch))
            .then_with(|| match (self.pre.is_empty(), other.pre.is_empty()) {
                (true, true) => Ordering::Equal,
                (true, false) => Ordering::Greater, // 1.0.0 > 1.0.0-anything
                (false, true) => Ordering::Less,
                (false, false) => self.pre.cmp(&other.pre), // lexicographic: longer wins a tie
            })
    }
}

impl Ord for Identifier {
    fn cmp(&self, other: &Identifier) -> Ordering {
        match (self, other) {
            (Identifier::Numeric(a), Identifier::Numeric(b)) => a.cmp(b),
            (Identifier::Numeric(_), Identifier::Alpha(_)) => Ordering::Less,
            (Identifier::Alpha(_), Identifier::Numeric(_)) => Ordering::Greater,
            (Identifier::Alpha(a), Identifier::Alpha(b)) => a.cmp(b),
        }
    }
}

impl PartialOrd for Identifier {
    fn partial_cmp(&self, other: &Identifier) -> Option<Ordering> {
        Some(self.cmp(other))
    }
}

impl Ord for Version {
    fn cmp(&self, other: &Version) -> Ordering {
        self.cmp_precedence(other)
            .then_with(|| self.build.cmp(&other.build))
    }
}

impl PartialOrd for Version {
    fn partial_cmp(&self, other: &Version) -> Option<Ordering> {
        Some(self.cmp(other))
    }
}

/// A numeric part: digits only, no leading zero (except "0" itself).
pub(crate) fn parse_number(part: &str, whole: &str) -> Result<u64, Error> {
    if part.is_empty() {
        return Err(Error::new(whole, "empty numeric part"));
    }
    if !part.bytes().all(|b| b.is_ascii_digit()) {
        return Err(Error::new(whole, "non-digit in a numeric part"));
    }
    if part.len() > 1 && part.starts_with('0') {
        return Err(Error::new(whole, "leading zero in a numeric part"));
    }
    part.parse()
        .map_err(|_| Error::new(whole, "number too large"))
}

fn valid_ident(s: &str) -> bool {
    !s.is_empty() && s.bytes().all(|b| b.is_ascii_alphanumeric() || b == b'-')
}

impl FromStr for Version {
    type Err = Error;

    fn from_str(s: &str) -> Result<Version, Error> {
        let (rest, build) = match s.split_once('+') {
            Some((r, b)) if b.split('.').all(valid_ident) => (r, b),
            Some(_) => return Err(Error::new(s, "invalid build metadata")),
            None => (s, ""),
        };
        let (core, pre) = match rest.split_once('-') {
            Some((c, p)) => (c, Some(p)),
            None => (rest, None),
        };
        let mut nums = core.split('.');
        let (Some(major), Some(minor), Some(patch), None) =
            (nums.next(), nums.next(), nums.next(), nums.next())
        else {
            return Err(Error::new(s, "expected MAJOR.MINOR.PATCH"));
        };
        let mut version = Version::new(
            parse_number(major, s)?,
            parse_number(minor, s)?,
            parse_number(patch, s)?,
        );
        version.build = build.to_string();
        if let Some(pre) = pre {
            for ident in pre.split('.') {
                if !valid_ident(ident) {
                    return Err(Error::new(s, "invalid pre-release identifier"));
                }
                version
                    .pre
                    .push(if ident.bytes().all(|b| b.is_ascii_digit()) {
                        Identifier::Numeric(parse_number(ident, s)?)
                    } else {
                        Identifier::Alpha(ident.to_string())
                    });
            }
        }
        Ok(version)
    }
}

impl fmt::Display for Identifier {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Identifier::Numeric(n) => write!(f, "{n}"),
            Identifier::Alpha(s) => f.write_str(s),
        }
    }
}

impl fmt::Display for Version {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(f, "{}.{}.{}", self.major, self.minor, self.patch)?;
        for (i, id) in self.pre.iter().enumerate() {
            write!(f, "{}{id}", if i == 0 { '-' } else { '.' })?;
        }
        if !self.build.is_empty() {
            write!(f, "+{}", self.build)?;
        }
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A test helper: panics with the input in the message, so a failing
    /// test says which literal was wrong.
    fn v(s: &str) -> Version {
        s.parse()
            .unwrap_or_else(|e| panic!("bad test version {s:?}: {e}"))
    }

    #[test]
    fn parses_every_part() {
        let ver = v("1.2.3-alpha.10.x-y+build.5");
        assert_eq!((ver.major, ver.minor, ver.patch), (1, 2, 3));
        assert_eq!(
            ver.pre,
            [
                Identifier::Alpha("alpha".into()),
                Identifier::Numeric(10),
                Identifier::Alpha("x-y".into())
            ]
        );
        assert_eq!(ver.build, "build.5");
        assert_eq!(ver.to_string(), "1.2.3-alpha.10.x-y+build.5");
    }

    #[test]
    fn rejects_invalid_versions() {
        for (input, reason) in [
            ("1.2", "expected MAJOR.MINOR.PATCH"),
            ("1.2.3.4", "expected MAJOR.MINOR.PATCH"),
            ("01.2.3", "leading zero in a numeric part"),
            ("1.2.3-01", "leading zero in a numeric part"),
            ("1.x.3", "non-digit in a numeric part"),
            ("1..3", "empty numeric part"),
            ("1.2.3-", "invalid pre-release identifier"),
            ("1.2.3-a..b", "invalid pre-release identifier"),
            ("1.2.3+", "invalid build metadata"),
            ("99999999999999999999.0.0", "number too large"),
        ] {
            assert_eq!(
                input.parse::<Version>().map_err(|e| e.reason()),
                Err(reason),
                "{input}"
            );
        }
    }

    /// The example list from semver.org section 11, in increasing order.
    #[test]
    fn precedence_from_the_spec() {
        let ordered = [
            "1.0.0-alpha",
            "1.0.0-alpha.1",
            "1.0.0-alpha.beta",
            "1.0.0-beta",
            "1.0.0-beta.2",
            "1.0.0-beta.11",
            "1.0.0-rc.1",
            "1.0.0",
        ];
        for pair in ordered.windows(2) {
            assert!(v(pair[0]) < v(pair[1]), "{} < {}", pair[0], pair[1]);
        }
    }

    /// Tests can return a Result: `?` fails the test with the error.
    #[test]
    fn build_metadata_does_not_affect_precedence() -> Result<(), Error> {
        let a: Version = "1.0.0+a".parse()?;
        let b: Version = "1.0.0+b".parse()?;
        assert_eq!(a.cmp_precedence(&b), Ordering::Equal);
        assert!(a < b); // but Ord breaks the tie, to agree with Eq
        Ok(())
    }

    /// `should_panic` checks that the code panics, and with `expected`, that
    /// the message contains this text.
    #[test]
    #[should_panic(expected = "bad test version \"1.0\"")]
    fn helper_reports_bad_literals() {
        v("1.0");
    }

    /// Slow: compares every pair of a few thousand versions. Skipped by
    /// default; run it with `cargo test -- --ignored`.
    #[test]
    #[ignore = "slow: run with --ignored"]
    fn ordering_is_a_total_order() {
        let mut all = Vec::new();
        for (ma, mi, pa) in itertools(0..4) {
            all.push(Version::new(ma, mi, pa));
            for pre in ["alpha", "alpha.1", "beta", "1", "rc.2"] {
                all.push(v(&format!("{ma}.{mi}.{pa}-{pre}")));
            }
        }
        for a in &all {
            for b in &all {
                assert_eq!(a.cmp(b), b.cmp(a).reverse(), "{a} vs {b}");
                assert_eq!(a.cmp(b) == Ordering::Equal, a == b);
                for c in &all {
                    if a < b && b < c {
                        assert!(a < c, "{a} < {b} < {c}");
                    }
                }
            }
        }
    }

    fn itertools(r: std::ops::Range<u64>) -> impl Iterator<Item = (u64, u64, u64)> {
        let r2 = r.clone();
        r.flat_map(move |a| r2.clone().flat_map(move |b| (0..4).map(move |c| (a, b, c))))
    }
}
