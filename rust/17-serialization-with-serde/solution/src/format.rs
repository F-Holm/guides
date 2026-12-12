//! The formats confconv reads and writes, and one error type for them.

use std::fmt;
use std::path::Path;
use std::str::FromStr;

use crate::env;
use crate::model::Config;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Format {
    Json,
    Toml,
    /// `NAME=value` lines. Write only.
    Env,
}

impl Format {
    /// From a file's extension.
    pub fn of(path: &Path) -> Option<Format> {
        path.extension()?.to_str()?.parse().ok()
    }
}

impl FromStr for Format {
    type Err = Error;
    fn from_str(s: &str) -> Result<Format, Error> {
        match s {
            "json" => Ok(Format::Json),
            "toml" => Ok(Format::Toml),
            "env" => Ok(Format::Env),
            other => Err(Error::UnknownFormat(other.into())),
        }
    }
}

#[derive(Debug)]
pub enum Error {
    Json(serde_json::Error),
    TomlRead(toml::de::Error),
    TomlWrite(toml::ser::Error),
    Env(env::Error),
    EnvIsWriteOnly,
    UnknownFormat(String),
}

impl fmt::Display for Error {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Error::Json(e) => e.fmt(f),
            Error::TomlRead(e) => e.fmt(f),
            Error::TomlWrite(e) => e.fmt(f),
            Error::Env(e) => e.fmt(f),
            Error::EnvIsWriteOnly => f.write_str("the env format can be written, but not read"),
            Error::UnknownFormat(s) => write!(f, "unknown format {s:?} (json, toml, env)"),
        }
    }
}

impl std::error::Error for Error {}

pub fn parse(text: &str, format: Format) -> Result<Config, Error> {
    match format {
        Format::Json => serde_json::from_str(text).map_err(Error::Json),
        Format::Toml => toml::from_str(text).map_err(Error::TomlRead),
        Format::Env => Err(Error::EnvIsWriteOnly),
    }
}

/// The text always ends with a newline.
pub fn render(config: &Config, format: Format) -> Result<String, Error> {
    let mut text = match format {
        Format::Json => serde_json::to_string_pretty(config).map_err(Error::Json)?,
        Format::Toml => toml::to_string_pretty(config).map_err(Error::TomlWrite)?,
        Format::Env => env::to_string(config, "APP").map_err(Error::Env)?,
    };
    if !text.ends_with('\n') {
        text.push('\n');
    }
    Ok(text)
}
