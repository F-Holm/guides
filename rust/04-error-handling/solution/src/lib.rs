//! Configuration files in an INI-like format, with errors that say exactly
//! what went wrong, and where.
//!
//! ```text
//! # a comment
//! include = common.ini        # merged first; later values win
//! [server]
//! port = 8080
//! host = "0.0.0.0"
//! ```
//!
//! Two error types: [`ConfigError`] for loading, written with `thiserror`,
//! and [`GetError`] for reading values, written by hand to show what
//! `thiserror` generates.

use std::collections::BTreeMap;
use std::error::Error as StdError;
use std::fmt;
use std::path::{Path, PathBuf};
use std::str::FromStr;

/// What can go wrong while loading a file.
#[derive(Debug, thiserror::Error)]
pub enum ConfigError {
    /// `#[source]` keeps the underlying error, for the caller to inspect or print.
    #[error("cannot read {}", path.display())]
    Io {
        path: PathBuf,
        #[source]
        source: std::io::Error,
    },

    #[error("{}:{line}: {kind}", path.display())]
    Syntax {
        path: PathBuf,
        line: usize,
        kind: SyntaxError,
    },

    /// An error inside an included file: a chain of two `ConfigError`s.
    #[error("{}:{line}: in included file", path.display())]
    Include {
        path: PathBuf,
        line: usize,
        #[source]
        source: Box<ConfigError>,
    },

    #[error("include cycle: {}", show_chain(chain))]
    IncludeCycle { chain: Vec<PathBuf> },
}

/// The kinds of syntax error. `#[error]` writes `Display` for each variant.
#[derive(Debug, Clone, PartialEq, Eq, thiserror::Error)]
pub enum SyntaxError {
    #[error("expected `key = value` or `[section]`")]
    NotAnEntry,
    #[error("unterminated section header")]
    UnterminatedSection,
    #[error("empty key")]
    EmptyKey,
    #[error("`{key}` is already set in this file")]
    DuplicateKey { key: String },
}

/// What can go wrong while reading a value. Written by hand: this is what
/// `#[derive(thiserror::Error)]` would generate.
#[derive(Debug)]
pub enum GetError {
    Missing {
        key: String,
    },
    Invalid {
        key: String,
        value: String,
        source: Box<dyn StdError + Send + Sync>,
    },
}

impl fmt::Display for GetError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            GetError::Missing { key } => write!(f, "`{key}` is not set"),
            GetError::Invalid { key, value, .. } => {
                write!(f, "`{key}` has an invalid value {value:?}")
            }
        }
    }
}

impl StdError for GetError {
    /// The error that caused this one, if any. Display shows only this level;
    /// callers walk `source()` to print the whole chain.
    fn source(&self) -> Option<&(dyn StdError + 'static)> {
        match self {
            GetError::Missing { .. } => None,
            GetError::Invalid { source, .. } => Some(source.as_ref()),
        }
    }
}

/// The files being loaded: (canonical path, path as written in messages).
type Stack = Vec<(PathBuf, PathBuf)>;

/// A loaded configuration: `section.key` -> value. Keys before any section
/// header have no prefix.
#[derive(Debug, Default, Clone, PartialEq)]
pub struct Config {
    values: BTreeMap<String, String>,
}

impl Config {
    pub fn load(path: impl AsRef<Path>) -> Result<Config, ConfigError> {
        let mut config = Config::default();
        config.load_into(path.as_ref(), &mut Vec::new())?;
        Ok(config)
    }

    /// Parses text that did not come from a file (`path` is used in messages).
    pub fn parse(text: &str, path: impl AsRef<Path>) -> Result<Config, ConfigError> {
        let mut config = Config::default();
        config.parse_into(text, path.as_ref(), &mut Vec::new())?;
        Ok(config)
    }

    /// `stack`: the files being loaded, to detect include cycles.
    fn load_into(&mut self, path: &Path, stack: &mut Stack) -> Result<(), ConfigError> {
        // `map_err` adds what the io::Error lacks: which file.
        let text = std::fs::read_to_string(path).map_err(|source| ConfigError::Io {
            path: path.to_path_buf(),
            source,
        })?;
        self.parse_into(&text, path, stack)
    }

    fn parse_into(
        &mut self,
        text: &str,
        path: &Path,
        stack: &mut Stack,
    ) -> Result<(), ConfigError> {
        let canonical = path.canonicalize().unwrap_or_else(|_| path.to_path_buf());
        if let Some(start) = stack.iter().position(|(c, _)| *c == canonical) {
            let mut chain: Vec<PathBuf> = stack[start..]
                .iter()
                .map(|(_, shown)| shown.clone())
                .collect();
            chain.push(path.to_path_buf());
            return Err(ConfigError::IncludeCycle { chain });
        }
        stack.push((canonical, path.to_path_buf()));
        let mut section = String::new();
        let mut seen = std::collections::HashSet::new();
        for (index, raw) in text.lines().enumerate() {
            let line = index + 1;
            let syntax = |kind| ConfigError::Syntax {
                path: path.to_path_buf(),
                line,
                kind,
            };
            let content = strip_comment(raw).trim();
            if content.is_empty() {
                continue;
            }
            if let Some(header) = content.strip_prefix('[') {
                let name = header
                    .strip_suffix(']')
                    .ok_or(syntax(SyntaxError::UnterminatedSection))?;
                section = name.trim().to_string();
                continue;
            }
            let (key, value) = content
                .split_once('=')
                .ok_or(syntax(SyntaxError::NotAnEntry))?;
            let (key, value) = (key.trim(), unquote(value.trim()));
            if key.is_empty() {
                return Err(syntax(SyntaxError::EmptyKey));
            }
            if key == "include" && section.is_empty() {
                let target = path.parent().unwrap_or(Path::new(".")).join(value);
                self.load_into(&target, stack).map_err(|e| match e {
                    // A cycle is reported once, at the include that closes it.
                    e @ ConfigError::IncludeCycle { .. } => e,
                    e => ConfigError::Include {
                        path: path.to_path_buf(),
                        line,
                        source: Box::new(e),
                    },
                })?;
                continue;
            }
            let full = if section.is_empty() {
                key.to_string()
            } else {
                format!("{section}.{key}")
            };
            if !seen.insert(full.clone()) {
                return Err(syntax(SyntaxError::DuplicateKey { key: full }));
            }
            self.values.insert(full, value.to_string());
        }
        stack.pop();
        Ok(())
    }

    /// The raw text of a value, if it is set.
    pub fn get_str(&self, key: &str) -> Option<&str> {
        self.values.get(key).map(String::as_str)
    }

    /// A value parsed as any `FromStr` type: `config.get::<u16>("server.port")`.
    /// The parse error, whatever its type, becomes the `source` of the GetError.
    pub fn get<T>(&self, key: &str) -> Result<T, GetError>
    where
        T: FromStr,
        T::Err: StdError + Send + Sync + 'static,
    {
        let value = self
            .get_str(key)
            .ok_or_else(|| GetError::Missing { key: key.into() })?;
        value.parse().map_err(|e: T::Err| GetError::Invalid {
            key: key.into(),
            value: value.into(),
            source: Box::new(e),
        })
    }

    /// Like `get`, but a missing key gives the default. An invalid one is
    /// still an error: a typo in a value must not be silently ignored.
    pub fn get_or<T>(&self, key: &str, default: T) -> Result<T, GetError>
    where
        T: FromStr,
        T::Err: StdError + Send + Sync + 'static,
    {
        match self.get(key) {
            Err(GetError::Missing { .. }) => Ok(default),
            other => other,
        }
    }

    pub fn keys(&self) -> impl Iterator<Item = &str> {
        self.values.keys().map(String::as_str)
    }
}

fn show_chain(chain: &[PathBuf]) -> String {
    let names: Vec<String> = chain.iter().map(|p| p.display().to_string()).collect();
    names.join(" -> ")
}

fn strip_comment(line: &str) -> &str {
    // A '#' starts a comment, unless it is inside quotes.
    let mut quoted = false;
    for (i, c) in line.char_indices() {
        match c {
            '"' => quoted = !quoted,
            '#' if !quoted => return &line[..i],
            _ => {}
        }
    }
    line
}

fn unquote(value: &str) -> &str {
    value
        .strip_prefix('"')
        .and_then(|v| v.strip_suffix('"'))
        .unwrap_or(value)
}

/// Formats an error and all its sources: "a: b: c". This is what anyhow's
/// `{:#}` does.
pub fn chain(error: &dyn StdError) -> String {
    let mut text = error.to_string();
    let mut source = error.source();
    while let Some(e) = source {
        text.push_str(": ");
        text.push_str(&e.to_string());
        source = e.source();
    }
    text
}

#[cfg(test)]
mod tests {
    use super::*;

    const TEXT: &str = "name = demo\n[server]\nport = 8080   # comment\nhost = \"0.0.0.0\"\nmotd = \"a # b\"\n\n[log]\nverbose = true\n";

    #[test]
    fn parses_and_converts() {
        let c = Config::parse(TEXT, "t.ini").unwrap();
        assert_eq!(c.get_str("name"), Some("demo"));
        assert_eq!(c.get::<u16>("server.port").unwrap(), 8080);
        assert_eq!(c.get_str("server.host"), Some("0.0.0.0"));
        assert_eq!(c.get_str("server.motd"), Some("a # b"));
        assert!(c.get::<bool>("log.verbose").unwrap());
        assert_eq!(c.get_or("log.level", 3u8).unwrap(), 3);
    }

    #[test]
    fn get_errors_keep_their_cause() {
        let c = Config::parse(TEXT, "t.ini").unwrap();
        let e = c.get::<u8>("server.port").unwrap_err();
        assert_eq!(e.to_string(), "`server.port` has an invalid value \"8080\"");
        assert_eq!(
            e.source().unwrap().to_string(),
            "number too large to fit in target type"
        );
        // The source keeps its type: callers can downcast to it.
        assert!(
            e.source()
                .unwrap()
                .downcast_ref::<std::num::ParseIntError>()
                .is_some()
        );
        assert!(matches!(c.get::<u8>("nope"), Err(GetError::Missing { .. })));
        // get_or does not hide an invalid value.
        assert!(c.get_or::<bool>("server.port", false).is_err());
    }

    #[test]
    fn syntax_errors_have_lines() {
        let cases = [
            ("a = 1\n[oops\n", 2, SyntaxError::UnterminatedSection),
            ("\n\njust words\n", 3, SyntaxError::NotAnEntry),
            (" = 1\n", 1, SyntaxError::EmptyKey),
            (
                "[s]\nk = 1\nk = 2\n",
                3,
                SyntaxError::DuplicateKey { key: "s.k".into() },
            ),
        ];
        for (text, want_line, want_kind) in cases {
            match Config::parse(text, "x.ini") {
                Err(ConfigError::Syntax { line, kind, .. }) => {
                    assert_eq!((line, kind), (want_line, want_kind), "{text:?}")
                }
                other => panic!("{text:?}: {other:?}"),
            }
        }
        let e = Config::parse("[oops\n", "x.ini").unwrap_err();
        assert_eq!(e.to_string(), "x.ini:1: unterminated section header");
    }

    fn temp_dir(name: &str) -> PathBuf {
        let dir = std::env::temp_dir().join(format!("settings-{name}-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        dir
    }

    #[test]
    fn includes() {
        let dir = temp_dir("includes");
        std::fs::write(
            dir.join("common.ini"),
            "[log]\nlevel = 3\n[server]\nport = 1\n",
        )
        .unwrap();
        std::fs::write(
            dir.join("app.ini"),
            "include = common.ini\n[server]\nport = 8080\n",
        )
        .unwrap();
        let c = Config::load(dir.join("app.ini")).unwrap();
        assert_eq!(c.get::<u16>("server.port").unwrap(), 8080); // later values win
        assert_eq!(c.get::<u8>("log.level").unwrap(), 3);

        std::fs::write(dir.join("top.ini"), "include = bad.ini\n").unwrap();
        std::fs::write(dir.join("bad.ini"), "x = 1\n[broken\n").unwrap();
        let e = Config::load(dir.join("top.ini")).unwrap_err();
        let ConfigError::Include {
            line: 1, source, ..
        } = &e
        else {
            panic!("{e:?}")
        };
        assert!(matches!(
            **source,
            ConfigError::Syntax {
                line: 2,
                kind: SyntaxError::UnterminatedSection,
                ..
            }
        ));

        std::fs::write(dir.join("c1.ini"), "include = c2.ini\n").unwrap();
        std::fs::write(dir.join("c2.ini"), "include = c1.ini\n").unwrap();
        let e = Config::load(dir.join("c1.ini")).unwrap_err();
        let ConfigError::IncludeCycle { chain } = &e else {
            panic!("{e:?}")
        };
        let names: Vec<_> = chain
            .iter()
            .map(|p| p.file_name().unwrap().to_str().unwrap())
            .collect();
        assert_eq!(names, ["c1.ini", "c2.ini", "c1.ini"]);
        std::fs::remove_dir_all(dir).unwrap();
    }

    #[test]
    fn chain_formats_every_level() {
        let e = Config::load("/nonexistent/app.ini").unwrap_err();
        assert_eq!(
            chain(&e),
            "cannot read /nonexistent/app.ini: No such file or directory (os error 2)"
        );
        // The io::Error is reachable and typed.
        let io = e
            .source()
            .unwrap()
            .downcast_ref::<std::io::Error>()
            .unwrap();
        assert_eq!(io.kind(), std::io::ErrorKind::NotFound);
    }
}
