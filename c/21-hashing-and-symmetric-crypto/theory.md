# 21 · Hashing and symmetric cryptography

## Goals

- Use cryptographic hash functions and HMAC for integrity.
- Derive keys from passwords safely (salt + a slow KDF).
- Encrypt with an **authenticated** cipher (AES-256-GCM), and understand nonces, tags and AAD.
- Use OpenSSL 3's EVP API correctly, including error handling and secret wiping.

> **Rule zero**: never invent your own cryptography, or your own constructions from primitives. Use well-reviewed algorithms through a well-reviewed library, in the standard way. This exercise shows that standard way.

## Hash functions

A cryptographic hash maps any input to a fixed-size digest (SHA-256: 32 bytes) such that it is infeasible to:

- find an input for a given digest (*preimage resistance*);
- find two inputs with the same digest (*collision resistance*).

Use **SHA-256**, SHA-512, SHA-3 or BLAKE2. MD5 and SHA-1 are broken for collisions: never use them for security.

```c
#include <openssl/evp.h>

unsigned char md[EVP_MAX_MD_SIZE];
unsigned int md_len;
EVP_MD_CTX *ctx = EVP_MD_CTX_new();
EVP_DigestInit_ex(ctx, EVP_sha256(), NULL);
EVP_DigestUpdate(ctx, data, len);          /* call as often as needed: streaming */
EVP_DigestFinal_ex(ctx, md, &md_len);
EVP_MD_CTX_free(ctx);
```

Check it with `openssl dgst -sha256 file` or `sha256sum file`.

A hash alone proves nothing about *who* produced the data: an attacker who changes the file can recompute the hash. For that you need a key.

## HMAC: integrity and authenticity with a shared key

`HMAC(key, message)` can only be computed (and verified) by someone who knows the key. Do not build `SHA256(key || message)` yourself: SHA-2 is vulnerable to *length-extension attacks*, which HMAC's construction prevents.

```c
#include <openssl/core_names.h>

EVP_MAC *mac = EVP_MAC_fetch(NULL, "HMAC", NULL);
EVP_MAC_CTX *ctx = EVP_MAC_CTX_new(mac);
OSSL_PARAM params[] = {
    OSSL_PARAM_construct_utf8_string(OSSL_MAC_PARAM_DIGEST, "SHA256", 0),
    OSSL_PARAM_construct_end(),
};
EVP_MAC_init(ctx, key, key_len, params);
EVP_MAC_update(ctx, data, len);
EVP_MAC_final(ctx, out, &out_len, sizeof out);
EVP_MAC_CTX_free(ctx);
EVP_MAC_free(mac);
```

Check it with `openssl dgst -sha256 -hmac "secret" file`.

**Compare MACs in constant time** with `CRYPTO_memcmp(a, b, n)`, not `memcmp`. `memcmp` returns at the first difference, and the response time then leaks how many leading bytes matched.

## Randomness

Keys, salts and nonces must come from a cryptographically secure generator: `RAND_bytes(buf, n)` (OpenSSL), `getrandom()` (Linux), or `arc4random_buf()` (BSD/macOS). **Never** use `rand()`.

## Passwords are not keys: KDFs

A password has little entropy and can be guessed. A **key derivation function** turns it into a key, and is deliberately **slow**, so that each guess costs the attacker real work:

```c
unsigned char salt[16];
RAND_bytes(salt, sizeof salt);             /* unique per file/user: defeats precomputed tables */
unsigned char key[32];
PKCS5_PBKDF2_HMAC(password, (int)strlen(password), salt, sizeof salt,
                  600000, EVP_sha256(), sizeof key, key);
```

- **Salt**: random, stored in the clear next to the ciphertext. Its job is to make every derivation unique.
- **Cost**: OWASP recommends at least 600,000 iterations for PBKDF2-HMAC-SHA256. Store the iteration count in the file, so you can raise it later.
- Memory-hard KDFs (**Argon2id**, **scrypt**) are better against GPU attacks; OpenSSL 3.2+ has Argon2. PBKDF2 is the most widely available.
- To *store* passwords (rather than derive keys from them), use the same functions and keep the salt with the hash.

## Symmetric encryption: use AEAD

AES is a *block cipher*: it encrypts 16-byte blocks. A *mode* turns it into a cipher for arbitrary data:

| Mode | Verdict |
|------|---------|
| ECB | **never**: equal blocks give equal ciphertext (the famous "ECB penguin") |
| CBC, CTR | confidentiality only: an attacker can modify the ciphertext undetected, and CBC has padding-oracle attacks. Needs a separate MAC (encrypt-then-MAC). |
| **GCM**, **ChaCha20-Poly1305** | **AEAD**: authenticated encryption with associated data. Confidentiality *and* integrity in one primitive. Use these. |

AES-256-GCM takes:

- a **key** (32 bytes);
- a **nonce**/IV (12 bytes): **never reuse a nonce with the same key**. Reuse destroys GCM's security completely (it leaks the XOR of the plaintexts and allows forgeries). With random 12-byte nonces, stay well below 2³² messages per key;
- optional **AAD** (associated data): bytes that are authenticated but not encrypted, such as a file header;

and produces the ciphertext (the same length as the plaintext) plus a 16-byte **tag**.

```c
EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
EVP_EncryptInit_ex(ctx, EVP_aes_256_gcm(), NULL, key, nonce);   /* the default IV length is 12 */
EVP_EncryptUpdate(ctx, NULL, &outl, aad, aad_len);               /* AAD: out = NULL */
EVP_EncryptUpdate(ctx, ct, &outl, pt, pt_len);                   /* streaming: call repeatedly */
EVP_EncryptFinal_ex(ctx, ct + outl, &outl);                      /* GCM: outputs nothing more */
EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, 16, tag);
EVP_CIPHER_CTX_free(ctx);
```

Decryption mirrors it. Set the expected tag **before** `EVP_DecryptFinal_ex`, which returns `<= 0` if the data or the AAD were modified:

```c
EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, 16, tag);
if (EVP_DecryptFinal_ex(ctx, pt + outl, &outl) <= 0) {
    /* authentication failed: the file was tampered with, or the key/password is wrong */
}
```

### Do not release unauthenticated plaintext

When streaming, `EVP_DecryptUpdate` returns plaintext **before** the tag has been checked. If you write it straight to its destination, an attacker's modified data is already out there by the time the check fails. Write to a temporary file, and `rename` it into place only after `EVP_DecryptFinal_ex` succeeds (exercise 14's technique). Otherwise, delete it.

## A file format for encrypted data

```
"VLT1" | iterations (u32 BE) | salt (16) | nonce (12) | ciphertext (n) | tag (16)
└─────────── header: authenticated as AAD ─────────┘
```

Every parameter needed to decrypt is in the header. Authenticating the header as AAD means that changing the iteration count or the salt is also detected.

## OpenSSL hygiene

- Every EVP function returns 1 on success. Check **every** call, and print the reason with `ERR_print_errors_fp(stderr)`.
- Free every context (`*_free` functions accept `NULL`).
- Wipe keys and passwords from memory when you are done: `OPENSSL_cleanse(key, sizeof key)`. A plain `memset` may be optimized away.
- Link with `-lcrypto` (`pkg-config --libs libcrypto`). TLS (`-lssl`) is exercise 23.
- Read passwords from the terminal with echo off, or from an environment variable or file. **Never** from the command line, where `ps` shows them to every user.

## Debugging tips

- Compare every primitive with the CLI: `openssl dgst -sha256`, `openssl dgst -sha256 -hmac KEY`, and `openssl kdf -keylen 32 -kdfopt digest:SHA256 -kdfopt pass:PW -kdfopt hexsalt:... -kdfopt iter:N PBKDF2`.
- Print intermediate values as hex (the key, salt, nonce) **only** in a debug build, and never log real secrets.
- `xxd file.vlt | head` to inspect the header.
- In gdb/lldb, break on `ERR_put_error` (or `ERR_set_error` in OpenSSL 3) to see where an OpenSSL call fails.

## Common pitfalls

- Reusing a nonce with the same key.
- Using ECB, or unauthenticated CBC.
- Ignoring `EVP_DecryptFinal_ex`'s result.
- Using `rand()` for keys or nonces, or a hard-coded salt.
- Comparing MACs with `memcmp`.
- Leaving passwords and keys in memory or in logs.

## Further reading

- OpenSSL EVP: `man 7 evp`, `man 3 EVP_EncryptInit`, `man 3 EVP_MAC`
- OWASP, Password Storage Cheat Sheet
- *Serious Cryptography*, 2nd edition (Jean-Philippe Aumasson)
- *Cryptography Engineering* (Ferguson, Schneier, Kohno)
