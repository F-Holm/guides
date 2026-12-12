//! SHA-256, HMAC-SHA-256 and constant-time comparison.

use std::io::{self, Read};

use hmac::{Hmac, KeyInit, Mac};
use sha2::{Digest, Sha256};
use subtle::ConstantTimeEq;

/// Calls `f` with each piece of the input, so that a file of any size is
/// processed in constant memory.
fn for_each_piece(mut input: impl Read, mut f: impl FnMut(&[u8])) -> io::Result<()> {
    let mut buf = vec![0; 64 * 1024];
    loop {
        match input.read(&mut buf) {
            Ok(0) => return Ok(()),
            Ok(n) => f(&buf[..n]),
            Err(e) if e.kind() == io::ErrorKind::Interrupted => {}
            Err(e) => return Err(e),
        }
    }
}

pub fn sha256(input: impl Read) -> io::Result<[u8; 32]> {
    let mut hasher = Sha256::new();
    for_each_piece(input, |piece| hasher.update(piece))?;
    Ok(hasher.finalize().into())
}

fn hmac(key: &[u8], input: impl Read) -> io::Result<Hmac<Sha256>> {
    let mut mac = Hmac::<Sha256>::new_from_slice(key).expect("HMAC accepts keys of any length");
    for_each_piece(input, |piece| mac.update(piece))?;
    Ok(mac)
}

pub fn hmac_sha256(key: &[u8], input: impl Read) -> io::Result<[u8; 32]> {
    Ok(hmac(key, input)?.finalize().into_bytes().into())
}

/// `verify_slice` compares in constant time. `tag == expected` would not.
pub fn verify_hmac(key: &[u8], input: impl Read, tag: &[u8]) -> io::Result<bool> {
    Ok(hmac(key, input)?.verify_slice(tag).is_ok())
}

/// Compares two secrets (an API token, for example) without revealing, by
/// its duration, where they differ. Hashing first also hides the length.
pub fn secrets_match(a: &[u8], b: &[u8]) -> bool {
    Sha256::digest(a)
        .as_slice()
        .ct_eq(Sha256::digest(b).as_slice())
        .into()
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::hex;

    #[test]
    fn sha256_known_answers() {
        // FIPS 180 examples.
        let cases = [
            (
                "",
                "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
            ),
            (
                "abc",
                "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
            ),
        ];
        for (text, expected) in cases {
            assert_eq!(hex(&sha256(text.as_bytes()).unwrap()), expected);
        }
        // A million times 'a': many reads.
        let million = vec![b'a'; 1_000_000];
        assert_eq!(
            hex(&sha256(&million[..]).unwrap()),
            "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"
        );
    }

    #[test]
    fn hmac_known_answer() {
        // RFC 4231, test case 2.
        let tag = hmac_sha256(b"Jefe", &b"what do ya want for nothing?"[..]).unwrap();
        assert_eq!(
            hex(&tag),
            "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"
        );
        assert!(verify_hmac(b"Jefe", &b"what do ya want for nothing?"[..], &tag).unwrap());
        assert!(!verify_hmac(b"Jefe", &b"what do ya want for nothing!"[..], &tag).unwrap());
        assert!(!verify_hmac(b"Jefe", &b"what do ya want for nothing?"[..], &tag[..16]).unwrap());
    }

    #[test]
    fn comparing_secrets() {
        assert!(secrets_match(b"s3cret", b"s3cret"));
        assert!(!secrets_match(b"s3cret", b"s3cres"));
        assert!(!secrets_match(b"s3cret", b"s3cret\0"));
    }
}
