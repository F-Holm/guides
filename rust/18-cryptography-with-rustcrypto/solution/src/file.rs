//! Password-based file encryption, in chunks.
//!
//! ```text
//! header (43 bytes): "SEAL0001" | m u32 | t u32 | p u32 | salt 16 | nonce prefix 7
//! chunks:            64 KiB of plaintext -> the same length + a 16-byte tag
//! ```
//!
//! - The key is Argon2id(password, salt) with the header's costs.
//! - Chunk i is sealed with AES-256-GCM, using the nonce
//!   `prefix 7 | i u32 | last 1`, where `last` is 1 only for the final chunk.
//!   The counter makes reordered chunks fail, and the flag makes a truncated
//!   file fail. This is the STREAM construction.
//! - The header is the associated data of every chunk, so it cannot be
//!   modified either.

use std::io::{self, Read, Write};

use aes_gcm::aead::{AeadInOut, KeyInit};
use aes_gcm::{Aes256Gcm, Nonce};
use argon2::{Algorithm, Argon2, Params, Version};
use zeroize::Zeroizing;

use crate::Error;

const MAGIC: &[u8; 8] = b"SEAL0001";
pub const HEADER_LEN: usize = 43;
pub const CHUNK: usize = 64 * 1024;
pub const TAG: usize = 16;

/// Limits when reading: the header is not yet authenticated when Argon2
/// runs, and a hostile file must not be able to ask for 4 TiB of memory.
const MAX_MEMORY_KIB: u32 = 1024 * 1024;
const MAX_ITERATIONS: u32 = 16;
const MAX_PARALLELISM: u32 = 16;

/// Argon2id's cost: memory in KiB, iterations, parallelism.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Cost {
    pub memory_kib: u32,
    pub iterations: u32,
    pub parallelism: u32,
}

impl Default for Cost {
    /// RFC 9106's second recommendation, 64 MiB and 3 passes, with one lane.
    fn default() -> Cost {
        Cost {
            memory_kib: 64 * 1024,
            iterations: 3,
            parallelism: 1,
        }
    }
}

struct Header {
    cost: Cost,
    salt: [u8; 16],
    prefix: [u8; 7],
}

impl Header {
    fn to_bytes(&self) -> [u8; HEADER_LEN] {
        let mut out = [0; HEADER_LEN];
        out[..8].copy_from_slice(MAGIC);
        out[8..12].copy_from_slice(&self.cost.memory_kib.to_be_bytes());
        out[12..16].copy_from_slice(&self.cost.iterations.to_be_bytes());
        out[16..20].copy_from_slice(&self.cost.parallelism.to_be_bytes());
        out[20..36].copy_from_slice(&self.salt);
        out[36..].copy_from_slice(&self.prefix);
        out
    }

    fn from_bytes(b: &[u8; HEADER_LEN]) -> Result<Header, Error> {
        if &b[..8] != MAGIC {
            return Err(Error::Format("wrong magic number"));
        }
        let u32_at = |i: usize| u32::from_be_bytes(b[i..i + 4].try_into().expect("4 bytes"));
        let cost = Cost {
            memory_kib: u32_at(8),
            iterations: u32_at(12),
            parallelism: u32_at(16),
        };
        if cost.memory_kib > MAX_MEMORY_KIB
            || cost.iterations > MAX_ITERATIONS
            || cost.parallelism > MAX_PARALLELISM
        {
            return Err(Error::Format("the Argon2 cost is too high"));
        }
        Ok(Header {
            cost,
            salt: b[20..36].try_into().expect("16 bytes"),
            prefix: b[36..].try_into().expect("7 bytes"),
        })
    }

    /// The slow step: derives the key and prepares the cipher.
    fn cipher(&self, password: &[u8]) -> Result<Aes256Gcm, Error> {
        let Cost {
            memory_kib,
            iterations,
            parallelism,
        } = self.cost;
        let params = Params::new(memory_kib, iterations, parallelism, Some(32))?;
        let mut key = Zeroizing::new([0u8; 32]);
        Argon2::new(Algorithm::Argon2id, Version::V0x13, params).hash_password_into(
            password,
            &self.salt,
            key.as_mut(),
        )?;
        Ok(Aes256Gcm::new_from_slice(key.as_ref()).expect("32 bytes"))
    }

    fn nonce(&self, index: u32, last: bool) -> [u8; 12] {
        let mut n = [0; 12];
        n[..7].copy_from_slice(&self.prefix);
        n[7..11].copy_from_slice(&index.to_be_bytes());
        n[11] = last as u8;
        n
    }
}

/// Reads until `buf` holds `len` bytes or the input ends.
fn fill(input: &mut impl Read, buf: &mut Vec<u8>, len: usize) -> io::Result<()> {
    input
        .by_ref()
        .take((len - buf.len()) as u64)
        .read_to_end(buf)?;
    Ok(())
}

/// Passes every chunk of `size` bytes to `f`, with its index and whether it
/// is the last. Knowing that takes reading one chunk ahead. An empty input
/// is one empty last chunk.
fn for_each_chunk(
    mut input: impl Read,
    size: usize,
    mut f: impl FnMut(&mut Vec<u8>, u32, bool) -> Result<(), Error>,
) -> Result<(), Error> {
    // Room for the tag, so that sealing in place does not reallocate and
    // leave a copy of the plaintext behind.
    let mut current = Zeroizing::new(Vec::with_capacity(size + TAG));
    let mut next = Zeroizing::new(Vec::with_capacity(size + TAG));
    fill(&mut input, &mut current, size)?;
    let mut index = 0u32;
    loop {
        fill(&mut input, &mut next, size)?;
        let last = next.is_empty();
        f(&mut current, index, last)?;
        if last {
            return Ok(());
        }
        index = index.checked_add(1).ok_or(Error::TooLarge)?;
        current.clear();
        std::mem::swap(&mut current, &mut next);
    }
}

pub fn encrypt(
    input: impl Read,
    mut output: impl Write,
    password: &[u8],
    cost: Cost,
) -> Result<(), Error> {
    let mut header = Header {
        cost,
        salt: [0; 16],
        prefix: [0; 7],
    };
    getrandom::fill(&mut header.salt)?;
    getrandom::fill(&mut header.prefix)?;
    let aad = header.to_bytes();
    let cipher = header.cipher(password)?;
    output.write_all(&aad)?;
    for_each_chunk(input, CHUNK, |chunk, index, last| {
        let nonce = Nonce::from(header.nonce(index, last));
        // Replaces the plaintext in the buffer, and appends the tag.
        cipher
            .encrypt_in_place(&nonce, &aad, chunk)
            .map_err(|_| Error::TooLarge)?;
        Ok(output.write_all(chunk)?)
    })?;
    Ok(output.flush()?)
}

/// Writes each chunk after authenticating it. If this returns an error, the
/// output holds a valid **prefix** of the plaintext: discard it.
pub fn decrypt(mut input: impl Read, mut output: impl Write, password: &[u8]) -> Result<(), Error> {
    let mut aad = [0; HEADER_LEN];
    input.read_exact(&mut aad).map_err(|e| match e.kind() {
        io::ErrorKind::UnexpectedEof => Error::Format("too short"),
        _ => Error::Io(e),
    })?;
    let header = Header::from_bytes(&aad)?;
    let cipher = header.cipher(password)?;
    for_each_chunk(input, CHUNK + TAG, |chunk, index, last| {
        let nonce = Nonce::from(header.nonce(index, last));
        cipher
            .decrypt_in_place(&nonce, &aad, chunk)
            .map_err(|_| Error::Decrypt)?;
        Ok(output.write_all(chunk)?)
    })?;
    Ok(output.flush()?)
}
