// Hashing, MACs, key derivation, authenticated encryption and signatures,
// as small C++ types over OpenSSL 3's EVP interfaces.
#pragma once

#include <array>
#include <cstdint>
#include <istream>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>

#include <openssl/evp.h>

#include "ossl/core.hpp"

namespace ossl {

// ---- Hashing -----------------------------------------------------------------
// A streaming hash: update() any number of times, then finish() once.
class Digest {
public:
    explicit Digest(std::string_view algorithm = "SHA256");  // any name OpenSSL knows: SHA512, SHA3-256, BLAKE2b512...
    Digest &update(ByteView data);
    Bytes finish();  // the object cannot be updated afterwards
    std::size_t size() const;

private:
    Handle<EVP_MD, EVP_MD_free> md_;
    Handle<EVP_MD_CTX, EVP_MD_CTX_free> ctx_;
    bool finished_ = false;
};

Bytes digest(std::string_view algorithm, ByteView data);
Bytes digest_stream(std::string_view algorithm, std::istream &in);  // reads in 64 KiB chunks

// ---- HMAC --------------------------------------------------------------------
Bytes hmac(std::string_view digest_algorithm, ByteView key, ByteView data);
Bytes hmac_stream(std::string_view digest_algorithm, ByteView key, std::istream &in);

// ---- Key derivation ----------------------------------------------------------
// PBKDF2-HMAC-SHA256: turns a password into a key, slowly on purpose.
SecureBytes pbkdf2(ByteView password, ByteView salt, std::uint32_t iterations, std::size_t length);

// ---- AES-256-GCM -------------------------------------------------------------
using AesKey = std::array<std::uint8_t, 32>;  // the size is part of the type
inline constexpr std::size_t gcm_nonce_size = 12;
inline constexpr std::size_t gcm_tag_size = 16;

struct Sealed {
    std::array<std::uint8_t, gcm_nonce_size> nonce;
    Bytes ciphertext;
    std::array<std::uint8_t, gcm_tag_size> tag;
};

// With a caller-chosen nonce: for test vectors only. A nonce must never be
// reused with the same key; seal() picks a random one.
Sealed seal_with_nonce(const AesKey &key, const std::array<std::uint8_t, gcm_nonce_size> &nonce, ByteView plaintext,
                       ByteView aad = {});
Sealed seal(const AesKey &key, ByteView plaintext, ByteView aad = {});
// std::nullopt if the key, the data or the aad do not match: the plaintext is
// only returned after the tag has been verified.
std::optional<SecureBytes> open(const AesKey &key, const Sealed &sealed, ByteView aad = {});

// Streaming, for files: encrypts `in` to `out`, returns the tag.
std::array<std::uint8_t, gcm_tag_size> seal_stream(const AesKey &key, const std::array<std::uint8_t, gcm_nonce_size> &nonce,
                                                   ByteView aad, std::istream &in, std::ostream &out);
// Decrypts exactly `length` bytes of `in` to `out`; false if the tag does not
// match. `out` then holds unauthenticated data: the caller must discard it.
bool open_stream(const AesKey &key, const std::array<std::uint8_t, gcm_nonce_size> &nonce, ByteView aad,
                 const std::array<std::uint8_t, gcm_tag_size> &tag, std::istream &in, std::uint64_t length,
                 std::ostream &out);

// ---- Ed25519 -----------------------------------------------------------------
class PublicKey {
public:
    static PublicKey from_pem(std::string_view pem);
    static PublicKey from_raw(ByteView raw32);
    std::string to_pem() const;
    Bytes raw() const;
    bool verify(ByteView message, ByteView signature) const;

    // Copying shares the key: EVP_PKEY is reference-counted, like shared_ptr.
    PublicKey(const PublicKey &other);
    PublicKey &operator=(const PublicKey &other);
    PublicKey(PublicKey &&) noexcept = default;
    PublicKey &operator=(PublicKey &&) noexcept = default;
    ~PublicKey() = default;

private:
    friend class PrivateKey;
    explicit PublicKey(EVP_PKEY *key) : key_(key) {}
    Handle<EVP_PKEY, EVP_PKEY_free> key_;
};

class PrivateKey {
public:
    static PrivateKey generate();
    static PrivateKey from_pem(std::string_view pem);
    static PrivateKey from_raw(ByteView raw32);
    std::string to_pem() const;  // PKCS#8, unencrypted
    PublicKey public_key() const;
    Bytes sign(ByteView message) const;  // 64 bytes; Ed25519 signatures are deterministic

    // Move-only: a private key has one owner.
    PrivateKey(PrivateKey &&) noexcept = default;
    PrivateKey &operator=(PrivateKey &&) noexcept = default;

private:
    explicit PrivateKey(EVP_PKEY *key) : key_(key) {}
    Handle<EVP_PKEY, EVP_PKEY_free> key_;
};

} // namespace ossl
