#include <cstdlib>
#include <print>
#include <sstream>
#include <string>

#include <openssl/err.h>
#include <openssl/pem.h>

#include "ossl/core.hpp"
#include "ossl/crypto.hpp"

using namespace ossl;

namespace {
int failures = 0;
void check_that(bool ok, const char *what, int line) {
    if (!ok) {
        std::println(stderr, "FAIL line {}: {}", line, what);
        ++failures;
    }
}
#define CHECK(expr) check_that(static_cast<bool>(expr), #expr, __LINE__)

template <typename F>
bool throws(F f) {
    try {
        f();
    } catch (const std::exception &) {
        return true;
    }
    return false;
}

template <std::size_t N>
std::array<std::uint8_t, N> array_from_hex(std::string_view hex) {
    std::array<std::uint8_t, N> out{};
    const Bytes b = from_hex(hex);
    std::ranges::copy(b, out.begin());
    return out;
}

// The empty deleter costs nothing; a function-pointer deleter is stored in every handle.
static_assert(sizeof(Handle<EVP_MD_CTX, EVP_MD_CTX_free>) == sizeof(void *));
static_assert(sizeof(std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)>) == 2 * sizeof(void *));

void helpers() {
    CHECK(to_hex(as_bytes("\x01\xab\xff")) == "01abff");
    CHECK(from_hex("01ABff") == Bytes({0x01, 0xab, 0xff}));
    CHECK(throws([] { from_hex("abc"); }));
    CHECK(throws([] { from_hex("zz"); }));
    CHECK(equal(as_bytes("same"), as_bytes("same")) && !equal(as_bytes("same"), as_bytes("diff")) &&
          !equal(as_bytes("a"), as_bytes("ab")));
    const Bytes r1 = random_bytes(32), r2 = random_bytes(32);
    CHECK(r1.size() == 32 && r1 != r2);
}

void hashing() {
    // FIPS 180-2 examples.
    CHECK(to_hex(digest("SHA256", as_bytes("abc"))) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(to_hex(digest("SHA256", {})) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(to_hex(digest("SHA3-256", as_bytes("abc"))) == "3a985da74fe225b2045c172d6bd390bd855f086e3e9d525b46bfe24511431532");
    Digest d("SHA256");
    d.update(as_bytes("a")).update(as_bytes("bc"));  // streaming gives the same result
    CHECK(to_hex(d.finish()) == to_hex(digest("SHA256", as_bytes("abc"))));
    CHECK(throws([&] { d.update(as_bytes("x")); }));
    CHECK(Digest("SHA512").size() == 64);
    std::istringstream in(std::string(200'000, 'q'));
    CHECK(digest_stream("SHA256", in) == digest("SHA256", as_bytes(std::string(200'000, 'q'))));

    bool unknown = false;
    try {
        Digest("NO-SUCH-HASH");
    } catch (const Error &e) {
        unknown = std::string(e.what()).starts_with("unknown digest algorithm\n  error:");  // the queued entries follow
    }
    CHECK(unknown);
    CHECK(ERR_peek_error() == 0);  // throw_error emptied the queue
}

void macs_and_kdf() {
    // RFC 4231, test case 2.
    CHECK(to_hex(hmac("SHA256", as_bytes("Jefe"), as_bytes("what do ya want for nothing?"))) ==
          "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
    std::istringstream in("what do ya want for nothing?");
    CHECK(to_hex(hmac_stream("SHA256", as_bytes("Jefe"), in)) == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
    // RFC 7914, section 11: PBKDF2-HMAC-SHA256, P="passwd", S="salt", c=1, 64 bytes.
    const SecureBytes k = pbkdf2(as_bytes("passwd"), as_bytes("salt"), 1, 64);
    CHECK(to_hex(k) == "55ac046e56e3089fec1691c22544b605f94185216dde0465e68b9d57c20dacbc"
                       "49ca9cccf179b645991664b39d77ef317c71b845b1e30bd509112041d3a19783");
}

void gcm() {
    // The GCM specification (McGrew and Viega), test cases 13 and 14: AES-256, zero key and nonce.
    const AesKey zero_key{};
    const std::array<std::uint8_t, gcm_nonce_size> zero_nonce{};
    const Sealed t13 = seal_with_nonce(zero_key, zero_nonce, {});
    CHECK(t13.ciphertext.empty() && to_hex(t13.tag) == "530f8afbc74536b9a963b4f1c4cb738b");
    const Bytes zeros(16, 0);
    const Sealed t14 = seal_with_nonce(zero_key, zero_nonce, zeros);
    CHECK(to_hex(t14.ciphertext) == "cea7403d4d606b6e074ec5d3baf39d18");
    CHECK(to_hex(t14.tag) == "d0d1c8a799996bf0265b98b5d48ab919");

    const AesKey key = array_from_hex<32>(to_hex(random_bytes(32)));
    const Sealed s = seal(key, as_bytes("attack at dawn"), as_bytes("header"));
    const auto opened = open(key, s, as_bytes("header"));
    CHECK(opened && std::string(opened->begin(), opened->end()) == "attack at dawn");
    CHECK(seal(key, as_bytes("x")).nonce != seal(key, as_bytes("x")).nonce);  // random nonces

    CHECK(!open(key, s, as_bytes("other header")));  // the aad is authenticated
    Sealed flipped = s;
    flipped.ciphertext[0] ^= 1;
    CHECK(!open(key, flipped));
    flipped = s;
    flipped.tag[15] ^= 1;
    CHECK(!open(key, flipped, as_bytes("header")));
    AesKey wrong = key;
    wrong[0] ^= 1;
    CHECK(!open(wrong, s, as_bytes("header")));
    CHECK(ERR_peek_error() == 0);  // a failed tag check is an answer, not an error

    // Streaming gives the same bytes as one-shot.
    const std::string big(300'000, 'z');
    std::istringstream in(big);
    std::ostringstream out;
    const auto tag = seal_stream(key, s.nonce, as_bytes("h"), in, out);
    const Sealed one_shot = seal_with_nonce(key, s.nonce, as_bytes(big), as_bytes("h"));
    CHECK(out.str() == std::string(one_shot.ciphertext.begin(), one_shot.ciphertext.end()) && tag == one_shot.tag);
    std::istringstream cin(out.str());
    std::ostringstream plain;
    CHECK(open_stream(key, s.nonce, as_bytes("h"), tag, cin, out.str().size(), plain) && plain.str() == big);
    std::istringstream truncated(out.str().substr(0, 1000));
    std::ostringstream ignored;
    CHECK(!open_stream(key, s.nonce, as_bytes("h"), tag, truncated, out.str().size(), ignored));
}

void ed25519() {
    // RFC 8032, section 7.1, test 1: an empty message.
    const auto sk = PrivateKey::from_raw(from_hex("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60"));
    const PublicKey pk = sk.public_key();
    CHECK(to_hex(pk.raw()) == "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a");
    const Bytes sig = sk.sign({});
    CHECK(to_hex(sig) == "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b");
    CHECK(pk.verify({}, sig));
    CHECK(!pk.verify(as_bytes("x"), sig));
    Bytes bad = sig;
    bad[0] ^= 1;
    CHECK(!pk.verify({}, bad));
    CHECK(!pk.verify({}, Bytes(10)));  // wrong length
    CHECK(ERR_peek_error() == 0);

    // PEM round trips, and copies of a public key share one EVP_PKEY.
    const PrivateKey generated = PrivateKey::generate();
    const std::string pem = generated.to_pem();
    CHECK(pem.starts_with("-----BEGIN PRIVATE KEY-----\n"));
    const PrivateKey reloaded = PrivateKey::from_pem(pem);
    CHECK(reloaded.sign(as_bytes("m")) == generated.sign(as_bytes("m")));  // deterministic signatures
    PublicKey p1 = PublicKey::from_pem(generated.public_key().to_pem());
    PublicKey p2 = p1;  // up_ref
    p1 = pk;            // p1 now shares RFC 8032's key; p2 keeps the generated one
    CHECK(p2.verify(as_bytes("m"), generated.sign(as_bytes("m"))));
    CHECK(p1.raw() == pk.raw());
    PublicKey &self = p1;
    p1 = self;  // self-assignment
    CHECK(p1.raw() == pk.raw());

    CHECK(throws([] { PublicKey::from_pem("not a key"); }));
    CHECK(throws([] { PublicKey::from_raw(Bytes(31)); }));
    CHECK(ERR_peek_error() == 0);

    // A key of another type is refused (here, RSA).
    const Handle<EVP_PKEY, EVP_PKEY_free> rsa(EVP_PKEY_Q_keygen(nullptr, nullptr, "RSA", static_cast<size_t>(2048)));
    std::string rsa_pem;
    {
        const Handle<BIO, BIO_free_all> bio(BIO_new(BIO_s_mem()));
        PEM_write_bio_PUBKEY(bio.get(), rsa.get());
        char *data = nullptr;
        const long n = BIO_get_mem_data(bio.get(), &data);
        rsa_pem.assign(data, static_cast<std::size_t>(n));
    }
    bool refused = false;
    try {
        PublicKey::from_pem(rsa_pem);
    } catch (const Error &e) {
        refused = std::string(e.what()) == "not an Ed25519 key";
    }
    CHECK(refused);
}

} // namespace

int main() {
    helpers();
    hashing();
    macs_and_kdf();
    gcm();
    ed25519();
    if (failures == 0) {
        std::println("test_ossl: all checks passed");
    }
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
