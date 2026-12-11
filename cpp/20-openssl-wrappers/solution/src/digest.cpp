#include "ossl/crypto.hpp"

#include <array>
#include <limits>
#include <openssl/core_names.h>
#include <openssl/kdf.h>
#include <string>

namespace ossl {

Digest::Digest(std::string_view algorithm)
    // EVP_MD_fetch (OpenSSL 3): look the algorithm up by name in the loaded providers.
    : md_(check(EVP_MD_fetch(nullptr, std::string(algorithm).c_str(), nullptr), "unknown digest algorithm")),
      ctx_(check(EVP_MD_CTX_new(), "EVP_MD_CTX_new")) {
    check(EVP_DigestInit_ex2(ctx_.get(), md_.get(), nullptr), "EVP_DigestInit_ex2");
}

Digest &Digest::update(ByteView data) {
    if (finished_) {
        throw std::logic_error("Digest::update after finish");
    }
    check(EVP_DigestUpdate(ctx_.get(), data.data(), data.size()), "EVP_DigestUpdate");
    return *this;
}

Bytes Digest::finish() {
    if (finished_) {
        throw std::logic_error("Digest::finish called twice");
    }
    Bytes out(size());
    unsigned int n = 0;
    check(EVP_DigestFinal_ex(ctx_.get(), out.data(), &n), "EVP_DigestFinal_ex");
    finished_ = true;
    out.resize(n);
    return out;
}

std::size_t Digest::size() const { return static_cast<std::size_t>(EVP_MD_get_size(md_.get())); }

Bytes digest(std::string_view algorithm, ByteView data) { return Digest(algorithm).update(data).finish(); }

namespace {

// Calls f(chunk) for each piece of the stream, in 64 KiB chunks.
template <typename F>
void for_each_chunk(std::istream &in, F f) {
    std::array<char, 64 * 1024> buffer;
    while (in) {
        in.read(buffer.data(), buffer.size());
        const auto n = static_cast<std::size_t>(in.gcount());
        if (n > 0) {
            f(ByteView(reinterpret_cast<const std::uint8_t *>(buffer.data()), n));
        }
    }
    if (in.bad()) {
        throw std::runtime_error("read error");
    }
}

} // namespace

Bytes digest_stream(std::string_view algorithm, std::istream &in) {
    Digest d(algorithm);
    for_each_chunk(in, [&](ByteView chunk) { d.update(chunk); });
    return d.finish();
}

namespace {

// The EVP_MAC interface (OpenSSL 3): one API for HMAC, CMAC, KMAC, Poly1305...
// Algorithm parameters go in an OSSL_PARAM array, terminated by an end marker.
Handle<EVP_MAC_CTX, EVP_MAC_CTX_free> hmac_init(std::string_view digest_algorithm, ByteView key) {
    const Handle<EVP_MAC, EVP_MAC_free> mac(check(EVP_MAC_fetch(nullptr, "HMAC", nullptr), "EVP_MAC_fetch"));
    Handle<EVP_MAC_CTX, EVP_MAC_CTX_free> ctx(check(EVP_MAC_CTX_new(mac.get()), "EVP_MAC_CTX_new"));
    std::string name(digest_algorithm);
    const OSSL_PARAM params[] = {
        OSSL_PARAM_construct_utf8_string(OSSL_MAC_PARAM_DIGEST, name.data(), 0),
        OSSL_PARAM_construct_end(),
    };
    check(EVP_MAC_init(ctx.get(), key.data(), key.size(), params), "EVP_MAC_init");
    return ctx;  // the context keeps its own reference to the EVP_MAC
}

Bytes hmac_finish(EVP_MAC_CTX *ctx) {
    Bytes out(EVP_MAC_CTX_get_mac_size(ctx));
    std::size_t n = 0;
    check(EVP_MAC_final(ctx, out.data(), &n, out.size()), "EVP_MAC_final");
    out.resize(n);
    return out;
}

} // namespace

Bytes hmac(std::string_view digest_algorithm, ByteView key, ByteView data) {
    auto ctx = hmac_init(digest_algorithm, key);
    check(EVP_MAC_update(ctx.get(), data.data(), data.size()), "EVP_MAC_update");
    return hmac_finish(ctx.get());
}

Bytes hmac_stream(std::string_view digest_algorithm, ByteView key, std::istream &in) {
    auto ctx = hmac_init(digest_algorithm, key);
    for_each_chunk(in, [&](ByteView chunk) { check(EVP_MAC_update(ctx.get(), chunk.data(), chunk.size()), "EVP_MAC_update"); });
    return hmac_finish(ctx.get());
}

SecureBytes pbkdf2(ByteView password, ByteView salt, std::uint32_t iterations, std::size_t length) {
    const Handle<EVP_KDF, EVP_KDF_free> kdf(check(EVP_KDF_fetch(nullptr, "PBKDF2", nullptr), "EVP_KDF_fetch"));
    const Handle<EVP_KDF_CTX, EVP_KDF_CTX_free> ctx(check(EVP_KDF_CTX_new(kdf.get()), "EVP_KDF_CTX_new"));
    char digest_name[] = "SHA256";
    unsigned int iter = iterations;
    const OSSL_PARAM params[] = {
        // OSSL_PARAM takes non-const pointers, but does not modify the inputs.
        OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_PASSWORD, const_cast<std::uint8_t *>(password.data()), password.size()),
        OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_SALT, const_cast<std::uint8_t *>(salt.data()), salt.size()),
        OSSL_PARAM_construct_uint(OSSL_KDF_PARAM_ITER, &iter),
        OSSL_PARAM_construct_utf8_string(OSSL_KDF_PARAM_DIGEST, digest_name, 0),
        OSSL_PARAM_construct_end(),
    };
    SecureBytes key(length);
    check(EVP_KDF_derive(ctx.get(), key.data(), key.size(), params), "EVP_KDF_derive");
    return key;
}

} // namespace ossl
