# 21 · Exercise: `vault`, file hashing and encryption

## Dependencies

- `make` or `cmake`, `gcc` or `clang`, and `pkg-config`
- OpenSSL 3 development files, and the `openssl` command-line tool (to cross-check your output)

```sh
sudo apt install build-essential cmake pkg-config libssl-dev openssl    # Debian/Ubuntu
sudo dnf install gcc make cmake pkgconf-pkg-config openssl-devel openssl # Fedora
brew install cmake pkg-config openssl@3                                  # macOS
```

## Goal

Build a command-line tool that hashes, authenticates and encrypts files the standard, safe way, with output that interoperates with the `openssl` command-line tool where possible.

## Requirements

1. `vault hash <file>`: SHA-256, streamed in 64 KiB chunks, printed as lowercase hex followed by the file name (the same format as `sha256sum`).
2. `vault hmac <keyfile> <file>`: HMAC-SHA256 using the raw bytes of `keyfile` as the key, through the OpenSSL 3 `EVP_MAC` API. It must match `openssl dgst -sha256 -mac HMAC -macopt hexkey:$(xxd -p -c 256 keyfile) file`.
3. `vault verify <keyfile> <file> <hex-mac>`: recompute the MAC and compare it with `CRYPTO_memcmp`. Exit status 0 if it matches, 1 if not.
4. `vault encrypt <in> <out>` and `vault decrypt <in> <out>`:
   - The password comes from the environment variable `VAULT_PASSWORD` if it is set. Otherwise it is read from the terminal **with echo disabled** (`termios`). Never from `argv`.
   - Key: PBKDF2-HMAC-SHA256, with a random 16-byte salt from `RAND_bytes` and 600,000 iterations.
   - Cipher: AES-256-GCM with a random 12-byte nonce, streamed in chunks.
   - File format: `"VLT1" | iterations u32 BE | salt[16] | nonce[12] | ciphertext | tag[16]`. The 36-byte header is passed as **AAD**.
   - Decryption writes to `<out>.tmp`, and renames it to `<out>` **only** if the tag verifies. Otherwise it deletes the temporary file and prints `vault: authentication failed (wrong password or modified file)`, with exit status 1.
   - Decryption rejects files that are too short, have the wrong magic, or claim an iteration count outside 1,000 to 10,000,000 (an attacker-controlled cost parameter!).
5. Every OpenSSL call is checked; failures print `ERR_print_errors_fp`. Keys and passwords are wiped with `OPENSSL_cleanse`. Every context is freed.
6. `tests/crypto_test.sh` checks: `hash` against `sha256sum`, `hmac` against `openssl dgst`, PBKDF2 against `openssl kdf` (through a hidden `vault kdf` subcommand), round trips of empty, small and multi-chunk files, a wrong password, a flipped bit in each section of the file (header, ciphertext, tag), and that a failed decryption leaves no output behind.

## Example

```
$ ./build/release/vault hash /etc/hostname
0ba904eae8773b70c75333db4de2f3ac45a8ad4ddba1b242f0b3cfc199391dd8  /etc/hostname
$ export VAULT_PASSWORD='correct horse battery staple'
$ ./build/release/vault encrypt report.pdf report.pdf.vlt
$ xxd report.pdf.vlt | head -3
00000000: 564c 5431 0009 27c0 ....                VLT1..'.
$ ./build/release/vault decrypt report.pdf.vlt copy.pdf && cmp report.pdf copy.pdf && echo identical
identical
$ VAULT_PASSWORD=wrong ./build/release/vault decrypt report.pdf.vlt copy2.pdf
vault: authentication failed (wrong password or modified file)
```

## Stretch goals

- Add a `--cipher chacha20-poly1305` option, and record the algorithm in the header.
- Use Argon2id through `EVP_KDF_fetch(NULL, "ARGON2ID", NULL)` (OpenSSL ≥ 3.2), with configurable memory cost.
- Split large files into independently authenticated segments (like the STREAM construction), so decryption can verify and release data in chunks.
