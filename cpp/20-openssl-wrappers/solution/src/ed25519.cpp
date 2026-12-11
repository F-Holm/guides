#include "ossl/crypto.hpp"

#include <openssl/bio.h>
#include <openssl/err.h>
#include <openssl/pem.h>

namespace ossl {

namespace {

using Bio = Handle<BIO, BIO_free_all>;
using MdCtx = Handle<EVP_MD_CTX, EVP_MD_CTX_free>;

Bio memory_bio(std::string_view text) {
    return Bio(check(BIO_new_mem_buf(text.data(), static_cast<int>(text.size())), "BIO_new_mem_buf"));
}

// Writes with `write` into a memory BIO and returns what was written.
template <typename Write>
std::string to_pem_text(Write write) {
    Bio bio(check(BIO_new(BIO_s_mem()), "BIO_new"));
    check(write(bio.get()), "PEM_write_bio");
    char *data = nullptr;
    const long n = BIO_get_mem_data(bio.get(), &data);
    return std::string(data, static_cast<std::size_t>(n));
}

using Pkey = Handle<EVP_PKEY, EVP_PKEY_free>;

// Owned from the first moment, so that the throw below cannot leak it.
EVP_PKEY *require_ed25519(Pkey key) {
    if (!EVP_PKEY_is_a(key.get(), "ED25519")) {
        throw Error("not an Ed25519 key");
    }
    return key.release();
}

// With a null callback, OpenSSL asks for the password of an encrypted key on
// the terminal: a surprise in a library. This callback refuses instead
// (returns 0 characters), and reading an encrypted key fails.
int no_password(char *, int, int, void *) { return 0; }

} // namespace

// ---- PublicKey -----------------------------------------------------------------

PublicKey::PublicKey(const PublicKey &other) : key_(other.key_.get()) {
    check(EVP_PKEY_up_ref(key_.get()), "EVP_PKEY_up_ref");  // one more reference: each copy frees its own
}

PublicKey &PublicKey::operator=(const PublicKey &other) {
    if (this != &other) {
        check(EVP_PKEY_up_ref(other.key_.get()), "EVP_PKEY_up_ref");
        key_.reset(other.key_.get());  // drops our old reference
    }
    return *this;
}

PublicKey PublicKey::from_pem(std::string_view pem) {
    const Bio bio = memory_bio(pem);
    Pkey key(check(PEM_read_bio_PUBKEY(bio.get(), nullptr, no_password, nullptr), "PEM_read_bio_PUBKEY"));
    return PublicKey(require_ed25519(std::move(key)));
}

PublicKey PublicKey::from_raw(ByteView raw32) {
    return PublicKey(check(EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, nullptr, raw32.data(), raw32.size()),
                           "EVP_PKEY_new_raw_public_key"));
}

std::string PublicKey::to_pem() const {
    return to_pem_text([&](BIO *bio) { return PEM_write_bio_PUBKEY(bio, key_.get()); });
}

Bytes PublicKey::raw() const {
    Bytes out(32);
    std::size_t n = out.size();
    check(EVP_PKEY_get_raw_public_key(key_.get(), out.data(), &n), "EVP_PKEY_get_raw_public_key");
    out.resize(n);
    return out;
}

bool PublicKey::verify(ByteView message, ByteView signature) const {
    const MdCtx ctx(check(EVP_MD_CTX_new(), "EVP_MD_CTX_new"));
    // Ed25519 hashes internally: no digest (nullptr), and one-shot calls only.
    check(EVP_DigestVerifyInit_ex(ctx.get(), nullptr, nullptr, nullptr, nullptr, key_.get(), nullptr), "EVP_DigestVerifyInit_ex");
    const int rc = EVP_DigestVerify(ctx.get(), signature.data(), signature.size(), message.data(), message.size());
    if (rc != 1) {
        ERR_clear_error();  // a bad signature queues an error entry; it is an answer, not a failure
        return false;
    }
    return true;
}

// ---- PrivateKey ----------------------------------------------------------------

PrivateKey PrivateKey::generate() {
    return PrivateKey(check(EVP_PKEY_Q_keygen(nullptr, nullptr, "ED25519"), "EVP_PKEY_Q_keygen"));
}

PrivateKey PrivateKey::from_pem(std::string_view pem) {
    const Bio bio = memory_bio(pem);
    Pkey key(check(PEM_read_bio_PrivateKey(bio.get(), nullptr, no_password, nullptr), "PEM_read_bio_PrivateKey"));
    return PrivateKey(require_ed25519(std::move(key)));
}

PrivateKey PrivateKey::from_raw(ByteView raw32) {
    return PrivateKey(check(EVP_PKEY_new_raw_private_key(EVP_PKEY_ED25519, nullptr, raw32.data(), raw32.size()),
                            "EVP_PKEY_new_raw_private_key"));
}

std::string PrivateKey::to_pem() const {
    return to_pem_text([&](BIO *bio) {
        return PEM_write_bio_PrivateKey(bio, key_.get(), nullptr, nullptr, 0, nullptr, nullptr);
    });
}

PublicKey PrivateKey::public_key() const {
    // An EVP_PKEY with a private key also holds the public one: share it.
    check(EVP_PKEY_up_ref(key_.get()), "EVP_PKEY_up_ref");
    return PublicKey(key_.get());
}

Bytes PrivateKey::sign(ByteView message) const {
    const MdCtx ctx(check(EVP_MD_CTX_new(), "EVP_MD_CTX_new"));
    check(EVP_DigestSignInit_ex(ctx.get(), nullptr, nullptr, nullptr, nullptr, key_.get(), nullptr), "EVP_DigestSignInit_ex");
    Bytes sig(64);
    std::size_t n = sig.size();
    check(EVP_DigestSign(ctx.get(), sig.data(), &n, message.data(), message.size()), "EVP_DigestSign");
    sig.resize(n);
    return sig;
}

} // namespace ossl
