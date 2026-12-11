#include "ossl/crypto.hpp"

#include <array>
#include <limits>

namespace ossl {

namespace {

using CipherCtx = Handle<EVP_CIPHER_CTX, EVP_CIPHER_CTX_free>;
using Nonce = std::array<std::uint8_t, gcm_nonce_size>;
using Tag = std::array<std::uint8_t, gcm_tag_size>;

int to_int(std::size_t n) {
    if (n > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        throw std::length_error("buffer too large for one EVP call");  // the EVP cipher API takes int lengths
    }
    return static_cast<int>(n);
}

CipherCtx gcm_context(const AesKey &key, const Nonce &nonce, ByteView aad, bool encrypt) {
    CipherCtx ctx(check(EVP_CIPHER_CTX_new(), "EVP_CIPHER_CTX_new"));
    const Handle<EVP_CIPHER, EVP_CIPHER_free> cipher(check(EVP_CIPHER_fetch(nullptr, "AES-256-GCM", nullptr), "EVP_CIPHER_fetch"));
    // The default GCM nonce size is 12 bytes: no need to set it.
    check(EVP_CipherInit_ex2(ctx.get(), cipher.get(), key.data(), nonce.data(), encrypt ? 1 : 0, nullptr), "EVP_CipherInit_ex2");
    if (!aad.empty()) {
        int n = 0;  // additional authenticated data: an update with a null output buffer
        check(EVP_CipherUpdate(ctx.get(), nullptr, &n, aad.data(), to_int(aad.size())), "EVP_CipherUpdate (aad)");
    }
    return ctx;
}

// Encrypts or decrypts one chunk; the output has the same size (GCM is a stream mode).
template <typename Out>
void update(EVP_CIPHER_CTX *ctx, ByteView in, Out &out) {
    const auto start = out.size();
    out.resize(start + in.size());
    int n = 0;
    check(EVP_CipherUpdate(ctx, out.data() + start, &n, in.data(), to_int(in.size())), "EVP_CipherUpdate");
    out.resize(start + static_cast<std::size_t>(n));
}

Tag finish_encrypt(EVP_CIPHER_CTX *ctx) {
    std::array<std::uint8_t, 16> scratch;  // GCM produces no final block; the buffer is required anyway
    int n = 0;
    check(EVP_EncryptFinal_ex(ctx, scratch.data(), &n), "EVP_EncryptFinal_ex");
    Tag tag;
    check(EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, static_cast<int>(tag.size()), tag.data()), "get tag");
    return tag;
}

// true if the tag matches. A mismatch is not an OpenSSL error: no exception.
bool finish_decrypt(EVP_CIPHER_CTX *ctx, const Tag &tag) {
    Tag expected = tag;  // EVP_CTRL_GCM_SET_TAG takes a non-const pointer
    check(EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, static_cast<int>(expected.size()), expected.data()), "set tag");
    std::array<std::uint8_t, 16> scratch;
    int n = 0;
    return EVP_DecryptFinal_ex(ctx, scratch.data(), &n) == 1;
}

} // namespace

Sealed seal_with_nonce(const AesKey &key, const Nonce &nonce, ByteView plaintext, ByteView aad) {
    auto ctx = gcm_context(key, nonce, aad, true);
    Sealed s{nonce, {}, {}};
    s.ciphertext.reserve(plaintext.size());
    update(ctx.get(), plaintext, s.ciphertext);
    s.tag = finish_encrypt(ctx.get());
    return s;
}

Sealed seal(const AesKey &key, ByteView plaintext, ByteView aad) {
    Nonce nonce;
    const Bytes random = random_bytes(nonce.size());
    std::ranges::copy(random, nonce.begin());
    return seal_with_nonce(key, nonce, plaintext, aad);
}

std::optional<SecureBytes> open(const AesKey &key, const Sealed &sealed, ByteView aad) {
    auto ctx = gcm_context(key, sealed.nonce, aad, false);
    SecureBytes plain;
    plain.reserve(sealed.ciphertext.size());
    update(ctx.get(), sealed.ciphertext, plain);
    if (!finish_decrypt(ctx.get(), sealed.tag)) {
        return std::nullopt;  // `plain` is wiped and freed here: never handed out unverified
    }
    return plain;
}

Tag seal_stream(const AesKey &key, const Nonce &nonce, ByteView aad, std::istream &in, std::ostream &out) {
    auto ctx = gcm_context(key, nonce, aad, true);
    std::array<char, 64 * 1024> buffer;
    Bytes chunk;
    while (in) {
        in.read(buffer.data(), buffer.size());
        const auto n = static_cast<std::size_t>(in.gcount());
        chunk.clear();
        update(ctx.get(), ByteView(reinterpret_cast<const std::uint8_t *>(buffer.data()), n), chunk);
        out.write(reinterpret_cast<const char *>(chunk.data()), static_cast<std::streamsize>(chunk.size()));
    }
    if (in.bad() || !out) {
        throw std::runtime_error("I/O error while encrypting");
    }
    return finish_encrypt(ctx.get());
}

bool open_stream(const AesKey &key, const Nonce &nonce, ByteView aad, const Tag &tag, std::istream &in,
                 std::uint64_t length, std::ostream &out) {
    auto ctx = gcm_context(key, nonce, aad, false);
    std::array<char, 64 * 1024> buffer;
    SecureBytes chunk;
    while (length > 0) {
        const auto want = static_cast<std::size_t>(std::min<std::uint64_t>(length, buffer.size()));
        in.read(buffer.data(), static_cast<std::streamsize>(want));
        if (static_cast<std::size_t>(in.gcount()) != want) {
            return false;  // truncated
        }
        length -= want;
        chunk.clear();
        update(ctx.get(), ByteView(reinterpret_cast<const std::uint8_t *>(buffer.data()), want), chunk);
        out.write(reinterpret_cast<const char *>(chunk.data()), static_cast<std::streamsize>(chunk.size()));
    }
    if (!out) {
        throw std::runtime_error("I/O error while decrypting");
    }
    return finish_decrypt(ctx.get(), tag);
}

} // namespace ossl
