//! Storing passwords: a salted, slow Argon2id hash as a PHC string.

use argon2::Argon2;
use argon2::password_hash::phc::PasswordHash;
use argon2::password_hash::{Error as HashError, PasswordHasher, PasswordVerifier};

use crate::Error;

/// `$argon2id$v=19$m=19456,t=2,p=1$SALT$HASH`: everything that `verify`
/// needs is in the string, with a new random salt each time.
pub fn hash(password: &[u8]) -> Result<String, Error> {
    let hash = Argon2::default()
        .hash_password(password)
        .map_err(|e| Error::Argon2(e.to_string()))?;
    Ok(hash.to_string())
}

/// `Ok(false)` is a wrong password; `Err` is a damaged hash.
pub fn verify(password: &[u8], stored: &str) -> Result<bool, Error> {
    let parsed = PasswordHash::new(stored).map_err(|e| Error::Argon2(e.to_string()))?;
    // Uses the algorithm and parameters of the string, not the defaults, so
    // old hashes still verify after the defaults change.
    match Argon2::default().verify_password(password, &parsed) {
        Ok(()) => Ok(true),
        Err(HashError::PasswordInvalid) => Ok(false),
        Err(e) => Err(Error::Argon2(e.to_string())),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn hashes_are_salted_and_verify() {
        let (a, b) = (hash(b"hunter2").unwrap(), hash(b"hunter2").unwrap());
        assert_ne!(a, b, "a different salt each time");
        assert!(a.starts_with("$argon2id$v=19$m=19456,t=2,p=1$"), "{a}");
        assert!(verify(b"hunter2", &a).unwrap());
        assert!(!verify(b"hunter3", &a).unwrap());
        assert!(verify(b"hunter2", "not a hash").is_err());
    }
}
