//! The encrypted format: round trips, and every way to tamper with it.
use seal::Error;
use seal::file::{CHUNK, Cost, HEADER_LEN, TAG, decrypt, encrypt};

/// As cheap as Argon2 allows: these tests are about the format.
const CHEAP: Cost = Cost {
    memory_kib: 8,
    iterations: 1,
    parallelism: 1,
};

fn seal(plain: &[u8]) -> Vec<u8> {
    let mut out = Vec::new();
    encrypt(plain, &mut out, b"pass", CHEAP).unwrap();
    out
}

fn open(sealed: &[u8], password: &[u8]) -> Result<Vec<u8>, Error> {
    let mut out = Vec::new();
    decrypt(sealed, &mut out, password).map(|()| out)
}

fn pattern(len: usize) -> Vec<u8> {
    (0..len).map(|i| (i % 251) as u8).collect()
}

#[test]
fn round_trips_around_the_chunk_size() {
    for len in [0, 1, CHUNK - 1, CHUNK, CHUNK + 1, 3 * CHUNK, 3 * CHUNK + 5] {
        let plain = pattern(len);
        let sealed = seal(&plain);
        let chunks = len.div_ceil(CHUNK).max(1);
        assert_eq!(sealed.len(), HEADER_LEN + len + chunks * TAG, "{len}");
        assert_eq!(open(&sealed, b"pass").unwrap(), plain, "{len}");
    }
}

#[test]
fn the_same_input_never_gives_the_same_output() {
    let (a, b) = (seal(b"hello"), seal(b"hello"));
    assert_ne!(a[20..], b[20..]);
}

#[test]
fn wrong_password() {
    assert!(matches!(
        open(&seal(b"hello"), b"Pass"),
        Err(Error::Decrypt)
    ));
}

#[test]
fn changing_any_byte_is_detected() {
    let sealed = seal(b"attack at dawn");
    for i in 0..sealed.len() {
        // Flipping the top bits of a cost asks for too much work; flipping
        // the lowest bit gives another key. Both must fail.
        for mask in [0x01, 0x80] {
            let mut bad = sealed.clone();
            bad[i] ^= mask;
            assert!(open(&bad, b"pass").is_err(), "byte {i}, mask {mask:#x}");
        }
    }
}

#[test]
fn chunks_cannot_be_dropped_swapped_or_added() {
    let sealed = seal(&pattern(3 * CHUNK));
    let (header, body) = sealed.split_at(HEADER_LEN);
    let c: Vec<&[u8]> = body.chunks(CHUNK + TAG).collect();
    assert_eq!(c.len(), 3);
    let rebuild = |chunks: &[&[u8]]| [&[header], chunks].concat().concat();
    assert!(open(&rebuild(&[c[0], c[1], c[2]]), b"pass").is_ok());
    let tampered: [&[&[u8]]; 5] = [
        &[c[0], c[1]],
        &[c[1], c[0], c[2]],
        &[c[1], c[2]],
        &[c[0], c[1], c[2], c[2]],
        &[],
    ];
    for (i, chunks) in tampered.iter().enumerate() {
        assert!(
            matches!(open(&rebuild(chunks), b"pass"), Err(Error::Decrypt)),
            "case {i}"
        );
    }
}

#[test]
fn hostile_headers_are_refused_before_argon2_runs() {
    let mut sealed = seal(b"x");
    sealed[8..12].copy_from_slice(&u32::MAX.to_be_bytes()); // 4 TiB of memory
    let e = open(&sealed, b"pass").unwrap_err();
    assert_eq!(
        e.to_string(),
        "not a valid sealed file: the Argon2 cost is too high"
    );
    assert_eq!(
        open(b"short", b"pass").unwrap_err().to_string(),
        "not a valid sealed file: too short"
    );
    let e = open(&[0; 100], b"pass").unwrap_err();
    assert_eq!(e.to_string(), "not a valid sealed file: wrong magic number");
}
