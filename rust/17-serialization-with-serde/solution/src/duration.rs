//! `#[serde(with = "crate::duration")]`: a `Duration` written for humans,
//! "1h30m", "90s" or "250ms", and read from such a string or from a plain
//! number of seconds.

use std::fmt;
use std::time::Duration;

use serde::de::{self, Visitor};
use serde::{Deserializer, Serializer};

/// "1h30m5s250ms" -> Duration. Units: h, m, s, ms; each at most once, in
/// that order.
pub fn parse(s: &str) -> Result<Duration, String> {
    let mut total = Duration::ZERO;
    let mut rest = s.trim();
    if rest.is_empty() {
        return Err("empty duration".into());
    }
    let mut last_rank = 0;
    while !rest.is_empty() {
        let digits = rest
            .find(|c: char| !c.is_ascii_digit())
            .unwrap_or(rest.len());
        if digits == 0 {
            return Err(format!("expected a number in {s:?}"));
        }
        let n: u64 = rest[..digits]
            .parse()
            .map_err(|_| format!("number too large in {s:?}"))?;
        rest = &rest[digits..];
        let unit_len = rest
            .find(|c: char| c.is_ascii_digit())
            .unwrap_or(rest.len());
        let (unit, rank) = match &rest[..unit_len] {
            "h" => (Duration::from_secs(3600), 1),
            "m" => (Duration::from_secs(60), 2),
            "s" => (Duration::from_secs(1), 3),
            "ms" => (Duration::from_millis(1), 4),
            "" => return Err(format!("missing unit after {n} in {s:?} (h, m, s, ms)")),
            other => return Err(format!("unknown unit {other:?} in {s:?} (h, m, s, ms)")),
        };
        if rank <= last_rank {
            return Err(format!("units out of order or repeated in {s:?}"));
        }
        last_rank = rank;
        total += unit * u32::try_from(n).map_err(|_| format!("number too large in {s:?}"))?;
        rest = &rest[unit_len..];
    }
    Ok(total)
}

/// Duration -> "1h30m", the shortest form; zero is "0s".
pub fn format(d: Duration) -> String {
    let mut ms = d.as_millis();
    if ms == 0 {
        return "0s".into();
    }
    let mut out = String::new();
    for (unit, name) in [(3_600_000, "h"), (60_000, "m"), (1000, "s"), (1, "ms")] {
        if ms >= unit {
            out += &format!("{}{name}", ms / unit);
            ms %= unit;
        }
    }
    out
}

pub fn serialize<S: Serializer>(d: &Duration, serializer: S) -> Result<S::Ok, S::Error> {
    serializer.serialize_str(&format(*d))
}

pub fn deserialize<'de, D: Deserializer<'de>>(deserializer: D) -> Result<Duration, D::Error> {
    struct DurationVisitor;

    impl Visitor<'_> for DurationVisitor {
        type Value = Duration;

        fn expecting(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
            f.write_str("a duration like \"1m30s\", or a number of seconds")
        }

        fn visit_str<E: de::Error>(self, s: &str) -> Result<Duration, E> {
            parse(s).map_err(E::custom)
        }

        // JSON numbers arrive as u64; TOML integers as i64.
        fn visit_u64<E: de::Error>(self, n: u64) -> Result<Duration, E> {
            Ok(Duration::from_secs(n))
        }

        fn visit_i64<E: de::Error>(self, n: i64) -> Result<Duration, E> {
            u64::try_from(n)
                .map(Duration::from_secs)
                .map_err(|_| E::custom("a duration cannot be negative"))
        }
    }

    // `deserialize_any`: let the input say what it is (string or number).
    // Only self-describing formats (JSON, TOML) support this.
    deserializer.deserialize_any(DurationVisitor)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn parses_and_formats() {
        for (text, ms, canonical) in [
            ("1h30m", 5_400_000, "1h30m"),
            ("90s", 90_000, "1m30s"),
            ("250ms", 250, "250ms"),
            ("2m0s", 120_000, "2m"),
        ] {
            let d = parse(text).unwrap();
            assert_eq!(d.as_millis(), ms, "{text}");
            assert_eq!(format(d), canonical);
        }
        assert_eq!(format(Duration::ZERO), "0s");
    }

    #[test]
    fn rejects_bad_durations() {
        assert_eq!(
            parse("10"),
            Err("missing unit after 10 in \"10\" (h, m, s, ms)".into())
        );
        assert_eq!(
            parse("5d"),
            Err("unknown unit \"d\" in \"5d\" (h, m, s, ms)".into())
        );
        assert_eq!(
            parse("1s1m"),
            Err("units out of order or repeated in \"1s1m\"".into())
        );
        assert_eq!(parse("m"), Err("expected a number in \"m\"".into()));
    }
}
