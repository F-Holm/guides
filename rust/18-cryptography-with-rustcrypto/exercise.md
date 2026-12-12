# 18 · Exercise: `seal`, encrypted and signed files

## Dependencies

- Rust ≥ 1.88 with `cargo`, `clippy` and `rustfmt` (see [exercise 01](../01-cargo-basics/exercise.md#dependencies))
- The crates `sha2` 0.11, `hmac` 0.13, `aes-gcm` 0.11, `argon2` 0.6, `ed25519-dalek` 3 (feature `pem`), `getrandom` 0.4, `subtle` and `zeroize` (Cargo downloads them)
- The `openssl` command, to check the results: `sudo apt install openssl`

## Goal

Write a command that hashes files, encrypts them with a password, signs them, and stores passwords. The encrypted format must detect any modification, work in constant memory, and resist hostile files. The signatures must be interchangeable with OpenSSL's.

> This is for learning. To protect real files, use an audited tool such as `age`.

## The command

```
seal sha256 FILE
seal encrypt|decrypt IN OUT         password on standard input
seal keygen NAME                    writes NAME.key (mode 0600) and NAME.pub
seal sign NAME.key FILE             writes FILE.sig
seal verify NAME.pub FILE FILE.sig
seal passwd                         prints the Argon2id hash of a password
seal check HASH                     checks a password against it
```

It exits with 0 on success, 1 on failure (including a bad signature or password), and 2 on wrong usage.

## The encrypted format

| Part | Bytes | |
|------|-------|--|
| magic | 8 | `SEAL0001` |
| Argon2id cost | 12 | memory in KiB, iterations, parallelism (`u32`, big-endian) |
| salt | 16 | random |
| nonce prefix | 7 | random |
| chunks | | 64 KiB of plaintext each (the last may be shorter), plus a 16-byte tag |

The nonce of chunk *i* is `prefix | i (u32, big-endian) | 1 if last, else 0`. The associated data of every chunk is the whole header. An empty file has one empty chunk.

## Requirements

1. **`hash`**: SHA-256 and HMAC-SHA-256 over any `Read`, in constant memory; constant-time verification; `secrets_match(a, b)`.
2. **`file`**: `encrypt(input, output, password, cost)` and `decrypt(input, output, password)`:
   - the default cost is 64 MiB, 3 iterations, 1 lane;
   - `decrypt` refuses costs above 1 GiB, 16 iterations or 16 lanes **before** deriving the key;
   - a wrong password and a modified file give the same error.
3. **`sign`**: key generation from the system's random numbers, PEM encoding, signing, and `verify_strict`.
4. **`password`**: PHC strings. A wrong password is `Ok(false)`, and a damaged hash is an `Err`.
5. **The command**:
   - output files appear complete or not at all (a temporary file, then a rename);
   - it never overwrites a key;
   - secrets in memory are wrapped in `Zeroizing`.
6. **Tests**:
   - known answers for SHA-256, HMAC (RFC 4231) and Ed25519 (RFC 8032);
   - round trips for sizes around multiples of the chunk size;
   - flipping a bit in **every** byte of a small sealed file is detected;
   - chunks removed, swapped, repeated or cut off are detected;
   - OpenSSL verifies your signatures, and you verify OpenSSL's;
   - a demonstration of what reusing a nonce reveals.

Use Argon2's minimum cost in the tests of the format (8 KiB, 1 iteration), so that they run in milliseconds.

## Example

```console
$ echo 'correct horse' | seal encrypt plan.txt plan.sealed
$ xxd plan.sealed
00000000: 5345 414c 3030 3031 0001 0000 0000 0003  SEAL0001........
00000010: 0000 0001 ecd9 56ca b0fb 9892 a203 bc1b  ......V.........
00000020: 3d8e 54e3 ef1b eb42 ccd5 fffe 4c3f b436  =.T....B....L?.6
00000030: ca90 7a28 861a 3f4b 4bd3 2f1f e820 8829  ..z(..?KK./.. .)
00000040: b0e9 36c6                                ..6.
$ echo 'wrong' | seal decrypt plan.sealed out
seal: wrong password, or the file was modified
$ echo 'correct horse' | seal decrypt plan.sealed out && cat out
the plan
$ seal keygen release && seal sign release.key plan.txt
$ openssl pkeyutl -verify -pubin -inkey release.pub -rawin -in plan.txt -sigfile plan.txt.sig
Signature Verified Successfully
$ echo x >> plan.txt; seal verify release.pub plan.txt plan.txt.sig
seal: the signature does not match
$ echo hunter2 | seal passwd
$argon2id$v=19$m=19456,t=2,p=1$FsnDqDSgvnRBLDdMFzWUIA$tDvDfqPL3UQlvYOuLdlN7P7jaO4ScGB/csxZL8Knw1M
```

## Questions

1. In the dump above, find the magic number, the three costs, the salt and the nonce prefix. How many of the remaining bytes are ciphertext, and how many are the tag?
2. Make the nonce's last byte always 0. Which test fails, and what could an attacker do with a backup encrypted that way?
3. How many chunks can one file have? What would happen at the limit if the counter wrapped around instead of returning an error?
4. Two files are encrypted with the same password. Do they share a key? Is it a problem if their nonce prefixes happen to be equal?
5. Why does the header's cost need limits, when the header is authenticated?
6. `sign` reads the whole file into memory. Could it hash the file in pieces and sign the hash? What would OpenSSL say about the signature? (Look up Ed25519ph.)

## Stretch goals

- Read the password without showing it, with the `rpassword` crate, and ask twice when encrypting.
- Encrypt to a public key: X25519 with an ephemeral key (`x25519-dalek`), HKDF (`hkdf`), and the same chunk format.
- Make the cipher a type parameter (`C: AeadInOut + KeyInit`), and add ChaCha20-Poly1305.
- Change a file's password without encrypting it again: a random file key, itself encrypted with the password's key.
