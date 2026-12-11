# 22 · Public-key cryptography

## Goals

- Understand key pairs, digital signatures and key agreement.
- Sign and verify with Ed25519, and agree on keys with X25519, through OpenSSL's `EVP_PKEY` API.
- Build *hybrid encryption*: public-key agreement plus a symmetric AEAD.
- Store keys as PEM, and identify them with fingerprints.

## Why public keys?

Symmetric cryptography (exercise 21) needs both parties to already share a secret key. Public-key (asymmetric) cryptography uses a **key pair**:

- the **private key** stays secret with its owner;
- the **public key** can be published.

It enables two things symmetric cryptography cannot:

| Operation | Who uses which key | Gives you |
|-----------|--------------------|-----------|
| **Signature** | sign with the private key, anyone verifies with the public key | authenticity and integrity, from someone you have never shared a secret with |
| **Key agreement** (Diffie–Hellman) | my private key + your public key = your private key + my public key | a shared secret over an insecure channel |

Public-key operations are slow, and work on small inputs. Real systems combine them with symmetric cryptography: TLS, SSH, Signal, `age` and PGP all do.

## Algorithms to use today

| Purpose | Modern choice | Older and widely deployed |
|---------|---------------|---------------------------|
| Signatures | **Ed25519** | ECDSA P-256, RSA-PSS (≥ 3072-bit) |
| Key agreement | **X25519** | ECDH P-256, finite-field DH |
| Encryption to a public key | X25519 + HKDF + AEAD (hybrid) | RSA-OAEP |

Curve25519-based algorithms are fast, have small keys (32 bytes), and are designed to be hard to misuse: no random number is needed while signing, and every 32-byte string is a valid public key. Never use textbook RSA or RSA with PKCS#1 v1.5 encryption padding. Post-quantum algorithms (ML-KEM, ML-DSA) are arriving, usually in *hybrid* combinations with X25519; OpenSSL 3.5 includes them.

## `EVP_PKEY`: one API for every algorithm

```c
#include <openssl/evp.h>
#include <openssl/pem.h>

EVP_PKEY *key = EVP_PKEY_Q_keygen(NULL, NULL, "ED25519");      /* or "X25519" */

FILE *f = fopen("priv.pem", "w");                             /* chmod 600! */
PEM_write_PrivateKey(f, key, NULL, NULL, 0, NULL, NULL);       /* PKCS#8 */
PEM_write_PUBKEY(pubf, key);                                   /* SubjectPublicKeyInfo */

EVP_PKEY *priv = PEM_read_PrivateKey(f, NULL, NULL, NULL);
EVP_PKEY *pub  = PEM_read_PUBKEY(f, NULL, NULL, NULL);
EVP_PKEY_free(key);
```

PEM is Base64-encoded DER between `-----BEGIN ...-----` lines. These are the same files the `openssl` command line produces:

```sh
openssl genpkey -algorithm ed25519 -out priv.pem
openssl pkey -in priv.pem -pubout -out pub.pem
openssl pkey -in pub.pem -pubin -text -noout
```

Private key files should be readable only by their owner: `umask(077)` before creating them, or `chmod 600` afterwards. PEM private keys can also be encrypted with a passphrase (`PEM_write_PrivateKey` with a cipher).

## Signatures with Ed25519

```c
EVP_MD_CTX *ctx = EVP_MD_CTX_new();
EVP_DigestSignInit(ctx, NULL, NULL, NULL, priv);          /* md = NULL: Ed25519 hashes internally */
size_t sig_len = 64;
EVP_DigestSign(ctx, sig, &sig_len, msg, msg_len);          /* one-shot */

EVP_DigestVerifyInit(vctx, NULL, NULL, NULL, pub);
int ok = EVP_DigestVerify(vctx, sig, sig_len, msg, msg_len) == 1;
```

Ed25519 is **one-shot**: it needs the whole message at once (it hashes the message twice internally), so `EVP_DigestSignUpdate` is not supported. For huge files, sign a SHA-512 hash of the file instead, and document that you do (or use the pre-hashed variant, Ed25519ph).

Interoperate with the CLI: `openssl pkeyutl -sign -rawin -inkey priv.pem -in file -out sig` and `openssl pkeyutl -verify -rawin -pubin -inkey pub.pem -in file -sigfile sig`.

## Key agreement with X25519

```c
EVP_PKEY_CTX *ctx = EVP_PKEY_CTX_new(my_priv, NULL);
EVP_PKEY_derive_init(ctx);
EVP_PKEY_derive_set_peer(ctx, their_pub);
size_t len = 32;
EVP_PKEY_derive(ctx, shared, &len);                       /* both sides get the same 32 bytes */
```

The raw shared secret is **not** a good key by itself. Pass it through a KDF, usually **HKDF**, together with context: both public keys, and a label for the protocol. The result is a uniformly random key that is bound to this exchange:

```c
EVP_KDF *kdf = EVP_KDF_fetch(NULL, "HKDF", NULL);
EVP_KDF_CTX *kctx = EVP_KDF_CTX_new(kdf);
OSSL_PARAM params[] = {
    OSSL_PARAM_construct_utf8_string("digest", "SHA256", 0),
    OSSL_PARAM_construct_octet_string("key", shared, 32),
    OSSL_PARAM_construct_octet_string("salt", salt, salt_len),
    OSSL_PARAM_construct_octet_string("info", "my-protocol v1", 14),
    OSSL_PARAM_construct_end(),
};
EVP_KDF_derive(kctx, key, 32, params);
```

## Hybrid encryption ("sealed boxes")

To encrypt a file for someone who has an X25519 public key:

1. Generate an **ephemeral** X25519 key pair, used only for this file.
2. `shared = X25519(ephemeral_private, recipient_public)`.
3. `key = HKDF(shared, salt = ephemeral_public || recipient_public, info = "pk-seal v1")`.
4. Encrypt with AES-256-GCM under `key`. Store the ephemeral **public** key in the header, and discard the ephemeral private key.

The recipient computes `X25519(recipient_private, ephemeral_public)`, which is the same shared secret, and derives the same key. This is the design of `age`, HPKE (RFC 9180), and libsodium's `crypto_box_seal`. Since the key is new for every file, nonce reuse is impossible across files. Note that a sealed box is **anonymous**: it proves nothing about who sent it. Add a signature if that matters.

## Raw keys and fingerprints

```c
unsigned char raw[32];
size_t len = sizeof raw;
EVP_PKEY_get_raw_public_key(key, raw, &len);                         /* export */
EVP_PKEY *k = EVP_PKEY_new_raw_public_key(EVP_PKEY_X25519, NULL, raw, 32);   /* import */
```

A **fingerprint** is a hash of the public key, short enough for humans to compare over a phone call: `SHA256(raw public key)`, shown in groups of hex digits. SSH shows `SHA256:...` fingerprints when you first connect to a host.

## The remaining problem: trust

A signature proves that *the holder of this public key* signed the file. But how do you know whose key it is? An attacker can hand you *their* public key and claim it is Alice's. Solutions:

- compare fingerprints over another channel (Signal's safety numbers, SSH's first-connect prompt);
- a **certificate**: a trusted authority signs "this public key belongs to example.com" (X.509, TLS: exercise 23);
- a web of trust (PGP).

## Debugging tips

- Inspect keys: `openssl pkey -in priv.pem -text -noout` and `openssl pkey -pubin -in pub.pem -text -noout`.
- Cross-check *every* step with the CLI: signatures with `openssl pkeyutl`, and X25519 secrets with `openssl pkeyutl -derive -inkey a.pem -peerkey b_pub.pem | xxd`.
- `ERR_print_errors_fp(stderr)` after any failure. Messages such as `unsupported` or `operation not supported for this keytype` usually mean the wrong algorithm (an X25519 key passed to the signing code).

## Common pitfalls

- World-readable private key files.
- Using the raw ECDH output directly as a symmetric key.
- Reusing "ephemeral" keys.
- Verifying a signature and then using a *different* copy of the data.
- Forgetting that encryption to a public key does not authenticate the sender.
- Trusting a public key without checking its fingerprint or certificate.

## Further reading

- `man 7 EVP_PKEY-ED25519`, `man 7 EVP_PKEY-X25519`, `man 3 EVP_DigestSignInit`, `man 7 EVP_KDF-HKDF`
- RFC 8032 (EdDSA), RFC 7748 (X25519), RFC 5869 (HKDF), RFC 9180 (HPKE)
- The `age` file encryption specification: <https://age-encryption.org/v1>
