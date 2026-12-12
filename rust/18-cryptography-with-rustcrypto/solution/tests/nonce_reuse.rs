//! Why a nonce must never repeat with the same key: a demonstration.
use aes_gcm::aead::{Aead, KeyInit};
use aes_gcm::{Aes256Gcm, Nonce};

fn xor(a: &[u8], b: &[u8]) -> Vec<u8> {
    a.iter().zip(b).map(|(a, b)| a ^ b).collect()
}

#[test]
fn reusing_a_nonce_reveals_the_other_message() {
    let cipher = Aes256Gcm::new_from_slice(&[7; 32]).unwrap();
    let nonce = Nonce::from([0; 12]);
    let first = cipher.encrypt(&nonce, &b"attack at dawn"[..]).unwrap();
    let second = cipher.encrypt(&nonce, &b"defend at dusk"[..]).unwrap();

    // Both were XORed with the same keystream, so it cancels out. Whoever
    // knows one message reads the other, without the key.
    let recovered = xor(&xor(&first[..14], &second[..14]), b"attack at dawn");
    assert_eq!(recovered, b"defend at dusk");
}
