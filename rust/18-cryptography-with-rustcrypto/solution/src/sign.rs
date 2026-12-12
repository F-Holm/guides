//! Ed25519 signatures. Keys are PEM files in the standard formats (PKCS#8
//! and SPKI), so OpenSSL can use them too.

use ed25519_dalek::pkcs8::spki::der::pem::LineEnding;
use ed25519_dalek::pkcs8::{DecodePrivateKey, DecodePublicKey, EncodePrivateKey, EncodePublicKey};
use ed25519_dalek::{Signature, Signer, SigningKey, VerifyingKey};
use zeroize::Zeroizing;

use crate::Error;

pub fn generate() -> Result<SigningKey, Error> {
    let mut secret = Zeroizing::new([0u8; 32]);
    getrandom::fill(secret.as_mut())?;
    // SigningKey wipes itself on drop (the crate's `zeroize` feature).
    Ok(SigningKey::from_bytes(&secret))
}

pub fn private_to_pem(key: &SigningKey) -> Result<Zeroizing<String>, Error> {
    key.to_pkcs8_pem(LineEnding::LF)
        .map_err(|e| Error::Key(e.to_string()))
}

pub fn public_to_pem(key: &VerifyingKey) -> Result<String, Error> {
    key.to_public_key_pem(LineEnding::LF)
        .map_err(|e| Error::Key(e.to_string()))
}

pub fn private_from_pem(pem: &str) -> Result<SigningKey, Error> {
    SigningKey::from_pkcs8_pem(pem).map_err(|e| Error::Key(e.to_string()))
}

pub fn public_from_pem(pem: &str) -> Result<VerifyingKey, Error> {
    VerifyingKey::from_public_key_pem(pem).map_err(|e| Error::Key(e.to_string()))
}

pub fn sign(key: &SigningKey, message: &[u8]) -> [u8; 64] {
    key.sign(message).to_bytes()
}

/// `verify_strict` also rejects weak public keys, for which one signature
/// can be valid for several messages.
pub fn verify(key: &VerifyingKey, message: &[u8], signature: &[u8]) -> Result<(), Error> {
    let signature = Signature::from_slice(signature).map_err(|_| Error::BadSignature)?;
    key.verify_strict(message, &signature)
        .map_err(|_| Error::BadSignature)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::hex;

    #[test]
    fn rfc8032_test_1() {
        let secret = [
            0x9d, 0x61, 0xb1, 0x9d, 0xef, 0xfd, 0x5a, 0x60, 0xba, 0x84, 0x4a, 0xf4, 0x92, 0xec,
            0x2c, 0xc4, 0x44, 0x49, 0xc5, 0x69, 0x7b, 0x32, 0x69, 0x19, 0x70, 0x3b, 0xac, 0x03,
            0x1c, 0xae, 0x7f, 0x60,
        ];
        let key = SigningKey::from_bytes(&secret);
        assert_eq!(
            hex(key.verifying_key().as_bytes()),
            "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a"
        );
        assert_eq!(
            hex(&sign(&key, b"")),
            "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b"
        );
    }

    #[test]
    fn signatures_cover_the_message_and_the_key() {
        let key = generate().unwrap();
        let public = public_from_pem(&public_to_pem(&key.verifying_key()).unwrap()).unwrap();
        let signature = sign(&key, b"pay 10 to bob");
        verify(&public, b"pay 10 to bob", &signature).unwrap();
        assert!(verify(&public, b"pay 99 to bob", &signature).is_err());
        assert!(verify(&public, b"pay 10 to bob", &signature[..63]).is_err());
        let other = generate().unwrap().verifying_key();
        assert!(verify(&other, b"pay 10 to bob", &signature).is_err());
    }
}
