//! seal: hashing, password-based file encryption, signatures and password
//! storage, built on the RustCrypto crates.

pub mod error;
pub mod file;
pub mod hash;
pub mod password;
pub mod sign;

pub use error::Error;

/// Bytes as lowercase hexadecimal.
pub fn hex(bytes: &[u8]) -> String {
    bytes.iter().map(|b| format!("{b:02x}")).collect()
}
