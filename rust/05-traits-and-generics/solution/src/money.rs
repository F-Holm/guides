//! `Money`: a newtype around a number of cents. Its own type, so that it
//! cannot be mixed up with a plain count, with its own parsing, printing and
//! arithmetic, all through standard traits.

use std::fmt;
use std::iter::Sum;
use std::ops::{Add, AddAssign, Neg, Sub};
use std::str::FromStr;

/// An amount of money, stored as whole cents (never as `f64`: 0.1 + 0.2 != 0.3).
#[derive(Debug, Clone, Copy, PartialEq, Eq, PartialOrd, Ord, Hash, Default)]
pub struct Money(i64);

impl Money {
    pub const ZERO: Money = Money(0);

    pub fn from_cents(cents: i64) -> Money {
        Money(cents)
    }

    pub fn cents(self) -> i64 {
        self.0
    }
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct ParseMoneyError(String);

impl fmt::Display for ParseMoneyError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(f, "invalid amount {:?} (expected e.g. 12.50)", self.0)
    }
}

impl std::error::Error for ParseMoneyError {}

/// "12.50", "-3", "0.5" -> cents. At most two decimals.
impl FromStr for Money {
    type Err = ParseMoneyError;

    fn from_str(s: &str) -> Result<Self, Self::Err> {
        let err = || ParseMoneyError(s.to_string());
        let (negative, digits) = match s.strip_prefix('-') {
            Some(rest) => (true, rest),
            None => (false, s),
        };
        let (whole, frac) = digits.split_once('.').unwrap_or((digits, ""));
        let all_digits = |t: &str| t.bytes().all(|b| b.is_ascii_digit());
        if whole.is_empty() || frac.len() > 2 || !all_digits(whole) || !all_digits(frac) {
            return Err(err());
        }
        let whole: i64 = whole.parse().map_err(|_| err())?;
        let frac: i64 = format!("{frac:0<2}").parse().map_err(|_| err())?; // "5" -> 50
        let cents = whole
            .checked_mul(100)
            .and_then(|c| c.checked_add(frac))
            .ok_or_else(err)?;
        Ok(Money(if negative { -cents } else { cents }))
    }
}

impl fmt::Display for Money {
    /// Honors width and alignment: `{:>10}` right-aligns the whole amount.
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        let sign = if self.0 < 0 { "-" } else { "" };
        let abs = self.0.unsigned_abs();
        f.pad(&format!("{sign}{}.{:02}", abs / 100, abs % 100))
    }
}

impl Add for Money {
    type Output = Money;
    fn add(self, rhs: Money) -> Money {
        Money(self.0 + rhs.0)
    }
}

impl Sub for Money {
    type Output = Money;
    fn sub(self, rhs: Money) -> Money {
        Money(self.0 - rhs.0)
    }
}

impl Neg for Money {
    type Output = Money;
    fn neg(self) -> Money {
        Money(-self.0)
    }
}

impl AddAssign for Money {
    fn add_assign(&mut self, rhs: Money) {
        self.0 += rhs.0;
    }
}

/// Lets an iterator of Money be summed: `amounts.iter().copied().sum::<Money>()`.
impl Sum for Money {
    fn sum<I: Iterator<Item = Money>>(iter: I) -> Money {
        iter.fold(Money::ZERO, Add::add)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn parse_and_display() {
        for (text, cents, shown) in [
            ("12.50", 1250, "12.50"),
            ("12.5", 1250, "12.50"),
            ("-3", -300, "-3.00"),
            ("0.05", 5, "0.05"),
            ("-0.05", -5, "-0.05"),
        ] {
            let m: Money = text.parse().unwrap();
            assert_eq!(m.cents(), cents, "{text}");
            assert_eq!(m.to_string(), shown);
        }
        for bad in [
            "",
            "1.234",
            "abc",
            "1.x",
            ".5",
            "--1",
            "1e3",
            "99999999999999999999",
        ] {
            assert!(bad.parse::<Money>().is_err(), "{bad}");
        }
    }

    #[test]
    fn arithmetic_and_formatting() {
        let a = Money::from_cents(1050);
        let mut b = Money::from_cents(-250);
        assert_eq!(a + b, Money::from_cents(800));
        assert_eq!(a - b, Money::from_cents(1300));
        b += a;
        assert_eq!(-b, Money::from_cents(-800));
        assert_eq!(
            [a, a, b].into_iter().sum::<Money>(),
            Money::from_cents(2900)
        );
        assert_eq!(format!("[{:>8}]", a), "[   10.50]");
        assert!(Money::from_cents(-1) < Money::ZERO);
    }
}
