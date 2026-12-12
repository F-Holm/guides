use std::fmt;
use std::io;

#[derive(Debug)]
pub enum Error {
    Io(io::Error),
    /// Not a file made by `file::encrypt`, or an unreasonable header.
    Format(&'static str),
    /// Wrong password, or a modified file: the cipher cannot tell which, and
    /// the message should not pretend otherwise.
    Decrypt,
    /// The chunk counter would overflow.
    TooLarge,
    Key(String),
    BadSignature,
    Password(&'static str),
    Argon2(String),
    Random(getrandom::Error),
}

impl fmt::Display for Error {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Error::Io(e) => e.fmt(f),
            Error::Format(why) => write!(f, "not a valid sealed file: {why}"),
            Error::Decrypt => f.write_str("wrong password, or the file was modified"),
            Error::TooLarge => f.write_str("the file is too large"),
            Error::Key(why) => write!(f, "invalid key: {why}"),
            Error::BadSignature => f.write_str("the signature does not match"),
            Error::Password(why) => f.write_str(why),
            Error::Argon2(why) => write!(f, "argon2: {why}"),
            Error::Random(e) => write!(f, "no random bytes: {e}"),
        }
    }
}

impl std::error::Error for Error {}

impl From<io::Error> for Error {
    fn from(e: io::Error) -> Error {
        Error::Io(e)
    }
}

impl From<getrandom::Error> for Error {
    fn from(e: getrandom::Error) -> Error {
        Error::Random(e)
    }
}

impl From<argon2::Error> for Error {
    fn from(e: argon2::Error) -> Error {
        Error::Argon2(e.to_string())
    }
}
