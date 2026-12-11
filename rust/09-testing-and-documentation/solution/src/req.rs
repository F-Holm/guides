use std::fmt;
use std::str::FromStr;

use crate::version::parse_number;
use crate::{Error, Identifier, Version};

/// A comparison operator.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Op {
    /// `=1.2.3`, or `=1.2` (any 1.2.x)
    Exact,
    /// `>1.2.3`
    Greater,
    /// `>=1.2.3`
    GreaterEq,
    /// `<1.2.3`
    Less,
    /// `<=1.2.3`
    LessEq,
    /// `~1.2.3`: patch updates only
    Tilde,
    /// `^1.2.3`, or just `1.2.3`: updates that semver says are compatible
    Caret,
    /// `*`, `1.*`, `1.2.*`
    Wildcard,
}

/// One comparison, such as `>=1.2` or `^0.3.1-beta`. Missing parts are `None`.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Comparator {
    /// The operator.
    pub op: Op,
    /// The major version (`None` only for `*`).
    pub major: Option<u64>,
    /// The minor version, if given.
    pub minor: Option<u64>,
    /// The patch version, if given.
    pub patch: Option<u64>,
    /// A pre-release, allowed only with all three numbers.
    pub pre: Vec<Identifier>,
}

/// Comparators joined by commas: a version must satisfy all of them.
///
/// ```
/// use semverlite::{Version, VersionReq};
/// let req: VersionReq = ">=1.2, <1.5".parse().unwrap();
/// let ok = |s: &str| req.matches(&s.parse::<Version>().unwrap());
/// assert!(ok("1.2.0") && ok("1.4.9"));
/// assert!(!ok("1.5.0") && !ok("1.1.9"));
/// ```
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct VersionReq {
    /// The comparators; all must match.
    pub comparators: Vec<Comparator>,
}

/// One end of a range: a version, and whether it is included.
type Bound = Option<(Version, bool)>;

impl Comparator {
    fn base(&self) -> Version {
        let mut v = Version::new(
            self.major.unwrap_or(0),
            self.minor.unwrap_or(0),
            self.patch.unwrap_or(0),
        );
        v.pre = self.pre.clone();
        v
    }

    /// The first version past every version matching the given parts:
    /// `1` -> 2.0.0, `1.2` -> 1.3.0.
    fn next_after_partial(&self) -> Version {
        match (self.major.unwrap_or(0), self.minor) {
            (major, None) => Version::new(major + 1, 0, 0),
            (major, Some(minor)) => Version::new(major, minor + 1, 0),
        }
    }

    /// The range this comparator accepts, as (lower, upper) bounds.
    fn bounds(&self) -> (Bound, Bound) {
        let full = self.patch.is_some();
        let base = self.base();
        match self.op {
            Op::Wildcard if self.major.is_none() => (None, None),
            Op::Exact if full => (Some((base.clone(), true)), Some((base, true))),
            Op::Exact | Op::Wildcard => {
                (Some((base, true)), Some((self.next_after_partial(), false)))
            }
            Op::Greater if full => (Some((base, false)), None),
            Op::Greater => (Some((self.next_after_partial(), true)), None),
            Op::GreaterEq => (Some((base, true)), None),
            Op::Less => (None, Some((base, false))),
            Op::LessEq if full => (None, Some((base, true))),
            Op::LessEq => (None, Some((self.next_after_partial(), false))),
            Op::Tilde => {
                let upper = match (self.major.unwrap_or(0), self.minor) {
                    (major, Some(minor)) => Version::new(major, minor + 1, 0),
                    (major, None) => Version::new(major + 1, 0, 0),
                };
                (Some((base, true)), Some((upper, false)))
            }
            Op::Caret => {
                // The leftmost non-zero part may not change; with only zeros
                // given, the last part given may not change.
                let upper = match (self.major.unwrap_or(0), self.minor, self.patch) {
                    (major, _, _) if major > 0 => Version::new(major + 1, 0, 0),
                    (0, None, _) => Version::new(1, 0, 0),
                    (0, Some(minor), _) if minor > 0 => Version::new(0, minor + 1, 0),
                    (0, Some(_), None) => Version::new(0, 1, 0),
                    (0, Some(_), Some(patch)) => Version::new(0, 0, patch + 1),
                    _ => unreachable!("major > 0 is handled by the first arm"),
                };
                (Some((base, true)), Some((upper, false)))
            }
        }
    }

    /// Whether `v` satisfies this comparator, ignoring the pre-release rule
    /// (see [`VersionReq::matches`]).
    pub fn matches_range(&self, v: &Version) -> bool {
        let (lower, upper) = self.bounds();
        let above = lower.is_none_or(|(lo, incl)| if incl { *v >= lo } else { *v > lo });
        let below = upper.is_none_or(|(hi, incl)| if incl { *v <= hi } else { *v < hi });
        above && below
    }
}

impl VersionReq {
    /// The requirement that every version satisfies: `*`.
    pub fn any() -> VersionReq {
        VersionReq {
            comparators: vec![Comparator {
                op: Op::Wildcard,
                major: None,
                minor: None,
                patch: None,
                pre: vec![],
            }],
        }
    }

    /// Whether `v` satisfies every comparator.
    ///
    /// A pre-release version only matches if some comparator names the same
    /// `MAJOR.MINOR.PATCH` with a pre-release: asking for `^1.2` must not
    /// pull in `1.3.0-alpha`, but `>=1.3.0-alpha` may.
    ///
    /// ```
    /// # use semverlite::{Version, VersionReq};
    /// let pre: Version = "1.3.0-alpha".parse().unwrap();
    /// assert!(!"^1.2".parse::<VersionReq>().unwrap().matches(&pre));
    /// assert!(">=1.3.0-alpha".parse::<VersionReq>().unwrap().matches(&pre));
    /// ```
    pub fn matches(&self, v: &Version) -> bool {
        if !self.comparators.iter().all(|c| c.matches_range(v)) {
            return false;
        }
        !v.is_prerelease()
            || self.comparators.iter().any(|c| {
                !c.pre.is_empty()
                    && (c.major, c.minor, c.patch) == (Some(v.major), Some(v.minor), Some(v.patch))
            })
    }
}

impl FromStr for Comparator {
    type Err = Error;

    fn from_str(input: &str) -> Result<Comparator, Error> {
        let s = input.trim();
        let (op, rest) = [
            (">=", Op::GreaterEq),
            ("<=", Op::LessEq),
            (">", Op::Greater),
            ("<", Op::Less),
            ("=", Op::Exact),
            ("~", Op::Tilde),
            ("^", Op::Caret),
        ]
        .iter()
        .find_map(|&(prefix, op)| s.strip_prefix(prefix).map(|r| (Some(op), r.trim_start())))
        .unwrap_or((None, s));
        if rest.contains('+') {
            return Err(Error::new(
                input,
                "build metadata is not allowed in a requirement",
            ));
        }
        let (numbers, pre) = match rest.split_once('-') {
            Some((n, p)) => (n, Some(p)),
            None => (rest, None),
        };
        let parts: Vec<&str> = numbers.split('.').collect();
        if parts.len() > 3 {
            return Err(Error::new(input, "too many parts"));
        }
        let is_wild = |p: &str| matches!(p, "*" | "x" | "X");
        let mut nums = [None; 3];
        let mut wildcard = false;
        for (slot, part) in nums.iter_mut().zip(&parts) {
            if is_wild(part) {
                wildcard = true;
            } else if wildcard {
                return Err(Error::new(input, "a number after a wildcard"));
            } else {
                *slot = Some(parse_number(part, input)?);
            }
        }
        let op = match (op, wildcard) {
            (None, true) | (Some(Op::Exact), true) => Op::Wildcard,
            (Some(_), true) => return Err(Error::new(input, "a wildcard with an operator")),
            (None, false) => Op::Caret,
            (Some(op), false) => op,
        };
        let pre = match pre {
            None => Vec::new(),
            Some(_) if nums[2].is_none() => {
                return Err(Error::new(input, "a pre-release needs MAJOR.MINOR.PATCH"));
            }
            Some(p) => {
                format!("0.0.0-{p}")
                    .parse::<Version>()
                    .map_err(|e| Error::new(input, e.reason()))?
                    .pre
            }
        };
        Ok(Comparator {
            op,
            major: nums[0],
            minor: nums[1],
            patch: nums[2],
            pre,
        })
    }
}

impl FromStr for VersionReq {
    type Err = Error;

    fn from_str(s: &str) -> Result<VersionReq, Error> {
        if s.trim().is_empty() {
            return Err(Error::new(s, "empty requirement"));
        }
        let comparators = s.split(',').map(str::parse).collect::<Result<_, _>>()?;
        Ok(VersionReq { comparators })
    }
}

impl fmt::Display for Comparator {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        let op = match self.op {
            Op::Exact => "=",
            Op::Greater => ">",
            Op::GreaterEq => ">=",
            Op::Less => "<",
            Op::LessEq => "<=",
            Op::Tilde => "~",
            Op::Caret => "^",
            Op::Wildcard => "",
        };
        f.write_str(op)?;
        let parts: Vec<String> = [self.major, self.minor, self.patch]
            .iter()
            .flatten()
            .map(u64::to_string)
            .collect();
        if self.op == Op::Wildcard {
            let mut parts = parts;
            parts.push("*".into());
            return f.write_str(&parts.join("."));
        }
        f.write_str(&parts.join("."))?;
        for (i, id) in self.pre.iter().enumerate() {
            write!(f, "{}{id}", if i == 0 { '-' } else { '.' })?;
        }
        Ok(())
    }
}

impl fmt::Display for VersionReq {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        let parts: Vec<String> = self.comparators.iter().map(ToString::to_string).collect();
        f.write_str(&parts.join(", "))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn check(req: &str, yes: &[&str], no: &[&str]) {
        let r: VersionReq = req.parse().unwrap_or_else(|e| panic!("{req}: {e}"));
        for v in yes {
            assert!(r.matches(&v.parse().unwrap()), "{req} should match {v}");
        }
        for v in no {
            assert!(
                !r.matches(&v.parse().unwrap()),
                "{req} should not match {v}"
            );
        }
    }

    #[test]
    fn caret() {
        check("^1.2.3", &["1.2.3", "1.9.0"], &["1.2.2", "2.0.0"]);
        check("1.2", &["1.2.0", "1.99.0"], &["1.1.9", "2.0.0"]); // bare = caret
        check("^0.2.3", &["0.2.3", "0.2.9"], &["0.3.0", "0.2.2"]);
        check("^0.0.3", &["0.0.3"], &["0.0.4", "0.0.2"]);
        check("^0.0", &["0.0.0", "0.0.9"], &["0.1.0"]);
        check("^0", &["0.0.0", "0.9.9"], &["1.0.0"]);
    }

    #[test]
    fn tilde_and_comparisons() {
        check("~1.2.3", &["1.2.3", "1.2.9"], &["1.3.0", "1.2.2"]);
        check("~1", &["1.0.0", "1.9.9"], &["2.0.0"]);
        check(">1.2", &["1.3.0"], &["1.2.9"]);
        check(">1.2.3", &["1.2.4"], &["1.2.3"]);
        check("<=1.2", &["1.2.9", "0.1.0"], &["1.3.0"]);
        check("<1.2", &["1.1.9"], &["1.2.0"]);
        check("=1.2", &["1.2.0", "1.2.7"], &["1.3.0"]);
        check(">=1.2, <1.5", &["1.2.0", "1.4.9"], &["1.5.0", "1.1.0"]);
    }

    #[test]
    fn wildcards() {
        check("*", &["0.0.0", "99.1.2"], &["1.0.0-alpha"]);
        check("1.*", &["1.0.0", "1.9.9"], &["2.0.0", "0.9.0"]);
        check("1.2.x", &["1.2.0", "1.2.9"], &["1.3.0"]);
    }

    #[test]
    fn prereleases_only_when_asked_for() {
        check(
            ">=1.0.0-beta",
            &["1.0.0-beta", "1.0.0-rc.1", "1.0.0", "1.5.0"],
            &["1.0.0-alpha", "1.1.0-beta"],
        );
        check("^1.2", &["1.2.0"], &["1.3.0-alpha", "1.2.0-rc.1"]);
    }

    #[test]
    fn parse_errors_and_display() {
        for (bad, reason) in [
            ("", "empty requirement"),
            (">=1.*", "a wildcard with an operator"),
            ("1.*.3", "a number after a wildcard"),
            ("1.2-beta", "a pre-release needs MAJOR.MINOR.PATCH"),
            ("1.2.3+b", "build metadata is not allowed in a requirement"),
            ("1.2.3.4", "too many parts"),
            ("^01", "leading zero in a numeric part"),
        ] {
            assert_eq!(
                bad.parse::<VersionReq>().map_err(|e| e.reason()),
                Err(reason),
                "{bad:?}"
            );
        }
        let r: VersionReq = " >= 1.2 ,<2, 1.x, ~0.3.1-rc.1".parse().unwrap();
        assert_eq!(r.to_string(), ">=1.2, <2, 1.*, ~0.3.1-rc.1");
        assert_eq!(VersionReq::any().to_string(), "*");
    }
}
