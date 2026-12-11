//! Unit conversions: lengths and temperatures.
//!
//! ```
//! use convert::{Length, Unit, convert};
//! let km: Unit = "km".parse().unwrap();
//! let mi: Unit = "mi".parse().unwrap();
//! assert!((convert(100.0, km, mi).unwrap() - 62.1371).abs() < 1e-4);
//! assert_eq!(km, Unit::Length(Length::Kilometer));
//! ```

use std::fmt;
use std::str::FromStr;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Length {
    Meter,
    Kilometer,
    Mile,
    Foot,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Temperature {
    Celsius,
    Fahrenheit,
    Kelvin,
}

/// Any unit the converter knows.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Unit {
    Length(Length),
    Temperature(Temperature),
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub enum Error {
    UnknownUnit(String),
    Incompatible(Unit, Unit),
}

impl fmt::Display for Error {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Error::UnknownUnit(s) => write!(f, "unknown unit '{s}' (try m km mi ft C F K)"),
            Error::Incompatible(a, b) => write!(f, "cannot convert {a} to {b}"),
        }
    }
}

impl std::error::Error for Error {}

impl FromStr for Unit {
    type Err = Error;

    fn from_str(s: &str) -> Result<Self, Self::Err> {
        use {Length::*, Temperature::*};
        Ok(match s {
            "m" => Unit::Length(Meter),
            "km" => Unit::Length(Kilometer),
            "mi" => Unit::Length(Mile),
            "ft" => Unit::Length(Foot),
            "C" => Unit::Temperature(Celsius),
            "F" => Unit::Temperature(Fahrenheit),
            "K" => Unit::Temperature(Kelvin),
            _ => return Err(Error::UnknownUnit(s.to_string())),
        })
    }
}

impl fmt::Display for Unit {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        use {Length::*, Temperature::*};
        f.write_str(match self {
            Unit::Length(Meter) => "m",
            Unit::Length(Kilometer) => "km",
            Unit::Length(Mile) => "mi",
            Unit::Length(Foot) => "ft",
            Unit::Temperature(Celsius) => "C",
            Unit::Temperature(Fahrenheit) => "F",
            Unit::Temperature(Kelvin) => "K",
        })
    }
}

impl Length {
    fn meters(self) -> f64 {
        match self {
            Length::Meter => 1.0,
            Length::Kilometer => 1000.0,
            Length::Mile => 1609.344,
            Length::Foot => 0.3048,
        }
    }
}

fn to_celsius(value: f64, from: Temperature) -> f64 {
    match from {
        Temperature::Celsius => value,
        Temperature::Fahrenheit => (value - 32.0) * 5.0 / 9.0,
        Temperature::Kelvin => value - 273.15,
    }
}

fn from_celsius(c: f64, to: Temperature) -> f64 {
    match to {
        Temperature::Celsius => c,
        Temperature::Fahrenheit => c * 9.0 / 5.0 + 32.0,
        Temperature::Kelvin => c + 273.15,
    }
}

/// Converts `value` from one unit to another of the same kind.
pub fn convert(value: f64, from: Unit, to: Unit) -> Result<f64, Error> {
    match (from, to) {
        (Unit::Length(a), Unit::Length(b)) => Ok(value * a.meters() / b.meters()),
        (Unit::Temperature(a), Unit::Temperature(b)) => Ok(from_celsius(to_celsius(value, a), b)),
        _ => Err(Error::Incompatible(from, to)),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn unit(s: &str) -> Unit {
        s.parse().unwrap()
    }

    #[test]
    fn lengths() {
        assert_eq!(convert(1.0, unit("km"), unit("m")), Ok(1000.0));
        assert!((convert(1.0, unit("mi"), unit("ft")).unwrap() - 5280.0).abs() < 1e-9);
    }

    #[test]
    fn temperatures() {
        assert_eq!(convert(-40.0, unit("F"), unit("C")), Ok(-40.0));
        assert_eq!(convert(100.0, unit("C"), unit("F")), Ok(212.0));
        assert!((convert(0.0, unit("K"), unit("C")).unwrap() + 273.15).abs() < 1e-9);
    }

    #[test]
    fn errors() {
        assert_eq!(
            "parsec".parse::<Unit>(),
            Err(Error::UnknownUnit("parsec".into()))
        );
        assert_eq!(
            convert(1.0, unit("km"), unit("C")).unwrap_err().to_string(),
            "cannot convert km to C"
        );
    }

    #[test]
    fn symbols_round_trip() {
        for s in ["m", "km", "mi", "ft", "C", "F", "K"] {
            assert_eq!(unit(s).to_string(), s);
        }
    }
}
