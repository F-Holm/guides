# 20 · Exercise: RAII wrappers for OpenSSL, and a crypto tool

## Dependencies

- `g++` ≥ 14 or `clang++` ≥ 18, `make` or `cmake`
- OpenSSL 3 development files and command line tool
- `xxd` and coreutils (`sha256sum`, `sha512sum`, `b2sum`) for the tests

```sh
sudo apt install build-essential clang cmake ninja-build libssl-dev openssl xxd   # Debian/Ubuntu
sudo dnf install gcc-c++ clang cmake ninja-build openssl-devel openssl vim-common  # Fedora
xcode-select --install && brew install cmake ninja openssl@3                    # macOS (b2sum: brew install coreutils)
```

## Goal

Write a small C++ library, `ossl`, over OpenSSL 3's EVP interfaces, in which leaks, double frees, unchecked errors and wrong key sizes cannot happen. Then use it to write `cryptool`, and check both against published test vectors and the `openssl` command line tool.

## Requirements

1. **Handles**: `template <auto Free> struct Deleter` and `Handle<T, Free>` (a `unique_ptr`). A `static_assert` shows that a handle is one pointer wide.
2. **Errors**:
   - `check()` for `int` results and for pointer results;
   - `ossl::Error` carries a message plus every entry of OpenSSL's error queue, and empties the queue.
   - A failed signature or tag check is **not** an exception, and leaves the queue empty.
3. **Bytes**:
   - `Bytes` and `ByteView` (`std::span`), `as_bytes(std::string_view)`, `to_hex`/`from_hex`;
   - `equal()` in constant time, `random_bytes()`;
   - `SecureBytes`, a vector whose allocator wipes memory with `OPENSSL_cleanse` before freeing it.
4. **Hashing and MACs**:
   - `Digest(algorithm)` with `update` (chainable) and `finish`. Algorithms are fetched by name (`EVP_MD_fetch`), and `update` after `finish` is a `std::logic_error`;
   - `digest`, `digest_stream` (64 KiB chunks), `hmac` and `hmac_stream` (`EVP_MAC`).
5. **`pbkdf2`**: PBKDF2-HMAC-SHA256 through `EVP_KDF`, returning `SecureBytes`.
6. **AES-256-GCM**:
   - `AesKey` is `std::array<uint8_t, 32>`;
   - `seal` (random 12-byte nonce), `seal_with_nonce` (for test vectors), and `open`, which returns `std::optional<SecureBytes>`: never plaintext whose tag failed;
   - `seal_stream` / `open_stream` for files.
7. **Ed25519**:
   - `PrivateKey` (move-only): `generate`, `from_pem`, `from_raw`, `to_pem`, `public_key`, `sign`;
   - `PublicKey` (copyable through `EVP_PKEY_up_ref`): `from_pem`, `from_raw`, `to_pem`, `raw`, `verify`;
   - keys of other types are refused, and an encrypted PEM fails without prompting for a password.
8. **`cryptool`**:
   - `hash [-a ALG] FILE...` in `sha256sum`'s format;
   - `hmac -k KEYFILE [-a ALG] FILE`;
   - `encrypt -p PASSFILE [-i ITER] IN OUT` and `decrypt -p PASSFILE IN OUT`:
     - format `"CTL1" | iterations | salt(16) | nonce(12) | ciphertext | tag(16)`, with the 36-byte header as AAD; 600 000 iterations by default;
     - `decrypt` writes to a temporary file and renames it only after the tag checks.
   - `keygen PRIVATE.pem PUBLIC.pem` (the private key mode 600), `sign PRIVATE.pem FILE SIG`, and `verify PUBLIC.pem FILE SIG`.

   Exit codes: 0 on success, 1 on failure (including a bad signature or a wrong password), 2 on a usage error.
9. Tests:
   - **Vectors**:
     - SHA-256 and SHA3-256 of `"abc"` and of the empty string;
     - RFC 4231 test case 2 (HMAC);
     - RFC 7914's PBKDF2 vector;
     - GCM test cases 13 and 14 (AES-256, zero key and nonce);
     - RFC 8032 test 1 (Ed25519).
   - **Behavior**: round trips, every tamper case, an empty error queue after failures, and copies and self-assignment of `PublicKey`.
   - **CLI**, compared against the other tools:
     - `hash` against `sha256sum`, `sha512sum` and `b2sum`, and `hmac` against `openssl dgst`;
     - `openssl pkey -pubout` gives the same public key, and `openssl pkeyutl -verify` accepts your signatures;
     - `openssl pkeyutl -sign` produces the **same bytes** as `cryptool sign`;
     - a bit flipped in each region of an encrypted file makes `decrypt` fail, and leaves no output behind.

## Example

```console
$ cryptool hash -a SHA3-256 notes.txt
3a985da74fe225b2045c172d6bd390bd855f086e3e9d525b46bfe24511431532  notes.txt
$ cryptool keygen me.pem me.pub
public key 5b0c9e...
$ cryptool sign me.pem release.tar.gz release.sig
$ cryptool verify me.pub release.tar.gz release.sig
signature OK
$ openssl pkeyutl -verify -pubin -inkey me.pub -rawin -in release.tar.gz -sigfile release.sig
Signature Verified Successfully
$ cryptool encrypt -p pass.txt diary.txt diary.ctl
$ cryptool decrypt -p wrong.txt diary.ctl out.txt
cryptool: diary.ctl: wrong password, or the file was modified
$ ls out.txt
ls: cannot access 'out.txt': No such file or directory
```

(`notes.txt` contains `abc`, without a newline. Key bytes differ on each run.)

## How to test

```sh
cd solution
make test                    # test_ossl (vectors) + tests/cli.sh (against coreutils and openssl)
make MODE=asan test          # every handle freed exactly once
cmake -B build -G Ninja && cmake --build build && ctest --test-dir build
```

## Stretch goals

- Add `Hmac` as a streaming class like `Digest`, and implement `hmac_stream` with it.
- Support encrypted private keys: `PrivateKey::from_pem(pem, password)` with a callback that receives the password through its `void *` argument, and `to_pem(password)` with AES-256-CBC + scrypt.
- Replace PBKDF2 with scrypt or Argon2 (`EVP_KDF_fetch(nullptr, "ARGON2ID", nullptr)` in OpenSSL 3.2+), and store the parameters in the header.
- X25519 key agreement followed by HKDF and AES-GCM: encrypt a file for someone's public key (the "seal" of C exercise 22, with these wrappers).
- Check with gdb that a `SecureBytes` buffer is zero after it is destroyed, and that a plain `Bytes` buffer is not. Use `x/32xb` on the address before and after.
