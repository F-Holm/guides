//! The configuration's types. The derives generate `Serialize` and
//! `Deserialize`; the attributes adjust the mapping to the data formats.

use std::collections::BTreeMap;
use std::fmt;
use std::net::SocketAddr;
use std::str::FromStr;
use std::time::Duration;

use serde::de::{self, Visitor};
use serde::{Deserialize, Deserializer, Serialize, Serializer};

#[derive(Debug, Clone, PartialEq, Serialize, Deserialize)]
#[serde(deny_unknown_fields)] // a typo is an error, not a silently ignored field
pub struct Config {
    pub name: String,
    pub version: Version,
    /// "1m30s", "250ms", or a number of seconds.
    #[serde(with = "crate::duration")]
    pub timeout: Duration,
    /// `SocketAddr` implements Serialize/Deserialize as "ip:port".
    pub listen: SocketAddr,
    #[serde(default = "default_workers")]
    pub workers: u16,
    /// BTreeMap, not HashMap: the output is sorted, and so reproducible.
    #[serde(default, skip_serializing_if = "BTreeMap::is_empty")]
    pub env: BTreeMap<String, String>,
    /// Singular in the files: TOML writes `[[service]]` for each element.
    #[serde(default, rename = "service")]
    pub services: Vec<Service>,
}

fn default_workers() -> u16 {
    4
}

/// Internally tagged: `{"kind": "http", "port": 8080}`. The tag lives
/// inside the object, next to the variant's fields.
#[derive(Debug, Clone, PartialEq, Serialize, Deserialize)]
#[serde(tag = "kind", rename_all = "lowercase")]
pub enum Service {
    Http {
        port: u16,
        #[serde(default, skip_serializing_if = "Vec::is_empty")]
        routes: Vec<String>,
        #[serde(default, skip_serializing_if = "std::ops::Not::not")]
        tls: bool,
    },
    Worker {
        queue: String,
        #[serde(default = "one")]
        concurrency: u32,
    },
    Cron {
        schedule: String,
        command: String,
    },
}

fn one() -> u32 {
    1
}

/// A version number, written as one string ("1.4.2") rather than as a
/// struct with three fields: Serialize and Deserialize by hand.
#[derive(Debug, Clone, Copy, PartialEq, Eq, PartialOrd, Ord)]
pub struct Version {
    pub major: u64,
    pub minor: u64,
    pub patch: u64,
}

impl fmt::Display for Version {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(f, "{}.{}.{}", self.major, self.minor, self.patch)
    }
}

impl FromStr for Version {
    type Err = String;
    fn from_str(s: &str) -> Result<Version, String> {
        let parts: Vec<&str> = s.split('.').collect();
        let [major, minor, patch] = parts.as_slice() else {
            return Err(format!("expected MAJOR.MINOR.PATCH, got {s:?}"));
        };
        let n = |p: &str| {
            p.parse::<u64>()
                .map_err(|_| format!("not a number: {p:?} in {s:?}"))
        };
        Ok(Version {
            major: n(major)?,
            minor: n(minor)?,
            patch: n(patch)?,
        })
    }
}

impl Serialize for Version {
    fn serialize<S: Serializer>(&self, serializer: S) -> Result<S::Ok, S::Error> {
        // Uses Display, without building an intermediate String.
        serializer.collect_str(self)
    }
}

impl<'de> Deserialize<'de> for Version {
    fn deserialize<D: Deserializer<'de>>(deserializer: D) -> Result<Version, D::Error> {
        // The deserializer drives: it calls the visitor method matching what
        // it finds in the input. We only accept strings.
        struct VersionVisitor;

        impl Visitor<'_> for VersionVisitor {
            type Value = Version;

            // Used in error messages: "invalid type: integer `1`, expected ..."
            fn expecting(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
                f.write_str("a version string like \"1.4.2\"")
            }

            fn visit_str<E: de::Error>(self, s: &str) -> Result<Version, E> {
                s.parse().map_err(E::custom)
            }
        }

        deserializer.deserialize_str(VersionVisitor)
    }
}
