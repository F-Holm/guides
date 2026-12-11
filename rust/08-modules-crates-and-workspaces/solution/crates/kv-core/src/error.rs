use std::fmt;

use crate::codec::DecodeError;

/// Everything that can go wrong while loading or saving a store.
#[derive(Debug)]
#[non_exhaustive] // more variants may come: callers must have a `_` arm
pub enum Error {
    /// Reading or writing the file failed.
    Io(std::io::Error),
    /// A line of the file is malformed.
    Decode {
        /// The 1-based line number.
        line: usize,
        /// What is wrong with it.
        source: DecodeError,
    },
    /// The JSON could not be read or written.
    #[cfg(feature = "json")]
    Json(serde_json::Error),
}

impl fmt::Display for Error {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Error::Io(_) => write!(f, "I/O error"),
            Error::Decode { line, .. } => write!(f, "line {line}"),
            #[cfg(feature = "json")]
            Error::Json(_) => write!(f, "invalid JSON"),
        }
    }
}

impl std::error::Error for Error {
    fn source(&self) -> Option<&(dyn std::error::Error + 'static)> {
        match self {
            Error::Io(e) => Some(e),
            Error::Decode { source, .. } => Some(source),
            #[cfg(feature = "json")]
            Error::Json(e) => Some(e),
        }
    }
}

impl From<std::io::Error> for Error {
    fn from(e: std::io::Error) -> Self {
        Error::Io(e)
    }
}
