//! Semantic version numbers ([semver.org](https://semver.org) 2.0.0) and
//! version requirements in the style Cargo uses.
//!
//! ```
//! use semverlite::{Version, VersionReq};
//!
//! # fn main() -> Result<(), semverlite::Error> {
//! let req: VersionReq = "^1.2".parse()?;
//! assert!(req.matches(&"1.9.0".parse()?));
//! assert!(!req.matches(&"2.0.0".parse()?));
//! # Ok(())
//! # }
//! ```
//!
//! The lines starting with `# ` above are compiled and run by `cargo test`,
//! but hidden from the rendered documentation.

#![warn(missing_docs)]

mod req;
mod version;

pub use req::{Comparator, Op, VersionReq};
pub use version::{Identifier, Version};

use std::fmt;

/// Why a version or a requirement could not be parsed.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Error {
    input: String,
    reason: &'static str,
}

impl Error {
    pub(crate) fn new(input: &str, reason: &'static str) -> Error {
        Error {
            input: input.to_string(),
            reason,
        }
    }

    /// The reason, without the input: `"leading zero in a numeric part"`.
    pub fn reason(&self) -> &'static str {
        self.reason
    }
}

impl fmt::Display for Error {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(f, "invalid version {:?}: {}", self.input, self.reason)
    }
}

impl std::error::Error for Error {}

/// The highest version in `versions` that satisfies `req`, if any.
///
/// ```
/// use semverlite::{max_satisfying, Version};
/// let versions: Vec<Version> = ["1.2.0", "1.10.0", "2.0.0", "1.11.0-beta.1"]
///     .iter()
///     .map(|v| v.parse().unwrap())
///     .collect();
/// let best = max_satisfying(&versions, &"^1".parse().unwrap());
/// assert_eq!(best.map(ToString::to_string), Some("1.10.0".into())); // not the pre-release
/// ```
pub fn max_satisfying<'v>(versions: &'v [Version], req: &VersionReq) -> Option<&'v Version> {
    versions.iter().filter(|v| req.matches(v)).max()
}
