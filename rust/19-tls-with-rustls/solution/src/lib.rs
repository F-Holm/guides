//! Private notes over mutual TLS: the client's certificate says who it is,
//! and each identity has its own note.
//!
//! - [`pki`]: a certificate authority, and the certificates it issues.
//! - [`tls`]: rustls configurations for both sides.
//! - [`server`] and [`client`]: a line protocol on top of them.
//!
//! ```text
//! WHOAMI     -> you are alice
//! SET text   -> OK
//! GET        -> NOTE text, or ERR no note
//! QUIT       -> BYE
//! ```

pub mod client;
pub mod pki;
pub mod server;
pub mod tls;
