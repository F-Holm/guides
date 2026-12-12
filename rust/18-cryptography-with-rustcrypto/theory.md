# 18 · Cryptography with RustCrypto

## Goals

- Hash and authenticate data with `sha2` and `hmac`.
- Encrypt with an AEAD (`aes-gcm`), and manage nonces correctly.
- Turn passwords into keys, and store them, with `argon2`.
- Sign and verify with `ed25519-dalek`, using keys that OpenSSL can read.
- Encrypt files of any size, in chunks that cannot be reordered or truncated.

## Which tool for which job

| You need | Use | Not |
|----------|-----|-----|
| detect accidental changes, identify content | SHA-256 | MD5, SHA-1 |
| prove that a message comes from someone who shares your key | HMAC-SHA-256 | `sha256(key + message)` |
| keep data secret **and** unmodified | an AEAD: AES-256-GCM, ChaCha20-Poly1305 | AES-CBC or CTR without a MAC |
| store users' passwords | Argon2id | SHA-256, salted or not |
| a key from a password | Argon2id | a hash of the password |
| prove authorship to anyone | Ed25519 signatures | HMAC (the verifier could forge it) |

Use the algorithms through these high-level interfaces, and design as little as possible yourself. Where a protocol exists (TLS, exercise 19; or the `age` format for files), prefer it. This exercise builds a file format to show what those protocols take care of.

## The crates

RustCrypto is a family of crates with shared traits: `Digest` (hashes), `Mac`, `Aead`, `Signer`/`Verifier`. Code written for one algorithm works for another by changing a type. The crates of one generation fit together: `sha2` 0.11, `hmac` 0.13, `aes-gcm` 0.11, `argon2` 0.6, `ed25519-dalek` 3.

> Many tutorials show the previous generation (`sha2` 0.10, `aes-gcm` 0.10, `OsRng`). Mixing both gives confusing errors such as "the trait `Digest` is not implemented for `Sha256`": two versions of the `digest` crate. `cargo tree -d` lists the duplicates.

**Build with optimizations.** Argon2 with 64 MiB and 3 passes takes 114 ms in release and 2.1 s without optimization, 18 times more. Optimize only the dependencies in debug builds:

```toml
[profile.dev.package."*"]
opt-level = 3
```

## Randomness

`getrandom::fill(&mut buf)?` asks the operating system for random bytes. Use it for keys, salts and nonces. Never use a seeded or general-purpose generator for them.

## Hashing and HMAC

```rust
use sha2::{Digest, Sha256};
let hash: [u8; 32] = Sha256::digest(b"abc").into();     // at once

let mut hasher = Sha256::new();                          // in pieces, for files
hasher.update(piece);
let hash: [u8; 32] = hasher.finalize().into();
```

```rust
use hmac::{Hmac, KeyInit, Mac};
let mut mac = Hmac::<Sha256>::new_from_slice(key)?;
mac.update(message);
mac.verify_slice(&tag)?;                                 // constant time
```

### Comparing secrets

`==` on slices may stop at the first difference, so its duration tells an attacker how much of a guess is right. `verify_slice` takes the same time always. For other secrets, such as API tokens, use the `subtle` crate:

```rust
Sha256::digest(given).as_slice().ct_eq(Sha256::digest(expected).as_slice()).into()
```

`ct_eq` on slices returns early if the lengths differ. Hashing both sides first makes the lengths equal.

## Authenticated encryption

```rust
use aes_gcm::{Aes256Gcm, Nonce, aead::{Aead, KeyInit, Payload}};
let cipher = Aes256Gcm::new_from_slice(&key)?;           // 32 bytes
let nonce = Nonce::from(nonce_bytes);                    // 12 bytes
let sealed = cipher.encrypt(&nonce, plaintext)?;         // ciphertext + 16-byte tag
let plain = cipher.decrypt(&nonce, &sealed[..])?;        // Err if anything changed
```

- The **nonce** is not secret, and it must **never repeat with the same key**. GCM is a stream cipher: two messages with the same nonce are XORed with the same keystream. The solution's `tests/nonce_reuse.rs` recovers one message from the other, without the key:

  ```rust
  let recovered = xor(&xor(&first[..14], &second[..14]), b"attack at dawn");
  assert_eq!(recovered, b"defend at dusk");
  ```

  Reuse also allows forging messages. Use a counter, or random nonces if one key encrypts fewer than 2^32 messages.
- **Associated data** is authenticated but not encrypted: headers, ids, versions. Pass it in `Payload { msg, aad }`, or as the second argument of `encrypt_in_place`.
- **Errors carry no details** by design. A wrong key and a modified message look the same, and your own message should say so.

## Passwords

A password has little entropy, so an attacker with the hash can guess. Argon2id makes each guess expensive, in time **and memory**. A SHA-256 takes 38 ns on the machine used for this guide (26 million per second on one core). Argon2id takes:

| Memory | Passes | Time |
|--------|--------|------|
| 19 MiB | 2 (the crate's default) | 26 ms |
| 64 MiB | 3 | 114 ms |
| 256 MiB | 3 | 494 ms |

Choose the most that your users or your server can bear. Parallelism above 1 only saves time if the crate's `parallel` feature is enabled.

**Storing** a password:

```rust
let stored = Argon2::default().hash_password(password)?.to_string();
// $argon2id$v=19$m=19456,t=2,p=1$FsnDqDSgvnRBLDdMFzWUIA$tDvDfqPL3UQlvYOu...
Argon2::default().verify_password(password, &PasswordHash::new(&stored)?)?;
```

The string holds the algorithm, its parameters, the salt and the hash. The salt is random, so equal passwords have different strings. Verification uses the parameters in the string, so you can raise the default later and old hashes keep working.

**Deriving a key** is `hash_password_into(password, &salt, &mut key)`. Store the salt and the parameters next to the ciphertext.

## Encrypting files in chunks

An AEAD needs the whole message to check its tag. For a large file that means either all of it in memory, or writing plaintext that is not yet verified. So split the file, and seal each chunk. Then protect the **sequence** too, which the STREAM construction does through the nonce:

```
nonce = random prefix (7 bytes) | chunk number (4 bytes) | last chunk? (1 byte)
```

| Attack | Why it fails |
|--------|--------------|
| modify a chunk | its tag |
| swap, repeat or remove chunks | the number is part of the nonce |
| cut the file at a chunk boundary | the new last chunk was sealed with the flag 0 |
| modify the header | it is the associated data of every chunk |
| a header that asks for 4 TiB of memory | limits, checked **before** running Argon2 |

Decrypting 1 GiB this way used 68 MB of memory, of which 64 are Argon2's.

Chunks before a damaged one are written before the damage is found. So write to a temporary file, and rename it only on success.

## Signatures

```rust
let key = SigningKey::from_bytes(&random_32_bytes);
let signature = key.sign(message);                        // 64 bytes
key.verifying_key().verify_strict(message, &signature)?;
```

- Ed25519 is deterministic: no nonce to get wrong. The same key and message always give the same signature.
- `verify_strict` also rejects weak public keys, which `verify` accepts.
- With the `pem` feature, keys are read and written in standard PEM. OpenSSL verifies the result:

  ```console
  $ seal keygen release && seal sign release.key plan.txt
  $ openssl pkeyutl -verify -pubin -inkey release.pub -rawin -in plan.txt -sigfile plan.txt.sig
  Signature Verified Successfully
  ```

- A signature proves which **key** signed. Trusting that the key belongs to someone is a separate problem, which certificates solve (exercise 19).

## Secrets in memory

`Zeroizing<T>` wipes its contents when dropped, and the crates do the same for their keys with the `zeroize` feature:

```rust
let mut key = Zeroizing::new([0u8; 32]);
```

It does not reach copies: a `Vec` that grows leaves its old buffer behind, and moving an array may copy it. Reserve the capacity first, and pass secrets by reference. Do not derive `Debug` or `Serialize` on types that hold them.

Secret files must be created with mode 0600 from the start (`OpenOptions::mode`). Restricting them afterwards leaves a moment in which others can read them. Arguments are visible in `ps`, so read passwords from standard input.

## Debugging tips

- **Test against known answers**: the RFCs include test vectors (RFC 4231 for HMAC, RFC 8032 for Ed25519). A round trip alone proves little, since a wrong implementation also agrees with itself.
- **Compare with OpenSSL**: `openssl dgst -sha256 -r FILE`, `openssl pkeyutl -verify`, `openssl pkey -in KEY -text`.
- **Decryption fails**: print (in a test, never in production) the length and a hash of each input on both sides: key, nonce, associated data, ciphertext. The usual cause is the associated data, or a newline at the end of a password.
- **Look at the bytes**: `xxd plan.sealed | head` shows the magic number, the costs (`0001 0000` is 65536 KiB) and the salt.
- Core dumps and debuggers show keys. Disable core dumps (`ulimit -c 0`) in services that handle them.

## Common pitfalls

- A fixed nonce, or a counter that restarts at zero with the same key.
- Using a password, or its SHA-256, as a key.
- `unwrap()` on decryption: invalid input is an expected case, not a bug.
- Trusting lengths and costs from a header before checking them.
- Using the decrypted output after an error.
- Comparing tags or tokens with `==`.

## Further reading

- RustCrypto: github.com/RustCrypto, and docs.rs for each crate
- RFC 5116 (AEAD), RFC 9106 (Argon2), RFC 8032 (Ed25519)
- OWASP *Password Storage Cheat Sheet*
- Hoang, Reyhanitabar, Rogaway, Vizár: *Online Authenticated-Encryption and its Nonce-Reuse Misuse-Resistance* (STREAM)
