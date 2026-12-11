// cryptool: hashing, HMAC, password-based file encryption and Ed25519
// signatures, on the ossl wrappers.
//
//   cryptool hash [-a ALGORITHM] FILE...          like sha256sum (default SHA256)
//   cryptool hmac -k KEYFILE [-a ALGORITHM] FILE  HMAC with the raw bytes of KEYFILE
//   cryptool encrypt -p PASSFILE [-i ITERATIONS] IN OUT
//   cryptool decrypt -p PASSFILE IN OUT           OUT appears only if IN is authentic
//   cryptool keygen PRIVATE.pem PUBLIC.pem
//   cryptool sign PRIVATE.pem FILE SIGNATURE      a raw 64-byte signature
//   cryptool verify PUBLIC.pem FILE SIGNATURE     exit 0 if valid, 1 if not
//
// Encrypted file format (all integers big-endian):
//   "CTL1" | iterations (4) | salt (16) | nonce (12) | ciphertext | tag (16)
// The first 36 bytes are the header; they are authenticated as AAD.
#include "ossl/core.hpp"
#include "ossl/crypto.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <print>
#include <span>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;
using namespace ossl;

namespace {

constexpr std::string_view magic = "CTL1";
constexpr std::size_t salt_size = 16;
constexpr std::size_t header_size = 4 + 4 + salt_size + gcm_nonce_size;

struct Usage : std::runtime_error {
    using std::runtime_error::runtime_error;
};

std::string read_file(const fs::path &p) {
    std::ifstream in(p, std::ios::binary);
    if (!in) {
        throw std::runtime_error(p.string() + ": cannot open");
    }
    return {std::istreambuf_iterator<char>(in), {}};
}

SecureBytes read_secret(const fs::path &p) {
    const std::string text = read_file(p);
    SecureBytes out(text.begin(), text.end());
    while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) {
        out.pop_back();  // a trailing newline is not part of a password
    }
    if (out.empty()) {
        throw std::runtime_error(p.string() + ": empty");
    }
    return out;
}

void write_file(const fs::path &p, std::string_view data, fs::perms perms = fs::perms::unknown) {
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
    if (!out.flush()) {
        throw std::runtime_error(p.string() + ": cannot write");
    }
    if (perms != fs::perms::unknown) {
        fs::permissions(p, perms);
    }
}

// A temporary file next to the target, renamed over it by commit(). If the
// object is destroyed without commit() (an exception, a bad tag), the file is
// removed: a failed decryption leaves nothing behind.
class TempFile {
public:
    explicit TempFile(fs::path target) : target_(std::move(target)), temp_(target_) {
        temp_ += ".partial-" + std::to_string(::getpid());
        stream_.open(temp_, std::ios::binary | std::ios::trunc);
        if (!stream_) {
            throw std::runtime_error(temp_.string() + ": cannot create");
        }
    }
    ~TempFile() {
        if (!committed_) {
            stream_.close();
            std::error_code ec;
            fs::remove(temp_, ec);
        }
    }
    TempFile(const TempFile &) = delete;
    TempFile &operator=(const TempFile &) = delete;
    std::ofstream &stream() { return stream_; }
    void commit() {
        if (!stream_.flush()) {
            throw std::runtime_error(temp_.string() + ": cannot write");
        }
        stream_.close();
        fs::rename(temp_, target_);  // atomic on POSIX: readers see the old file or the whole new one
        committed_ = true;
    }

private:
    fs::path target_, temp_;
    std::ofstream stream_;
    bool committed_ = false;
};

AesKey derive(const SecureBytes &password, ByteView salt, std::uint32_t iterations) {
    const SecureBytes k = pbkdf2(password, salt, iterations, 32);
    AesKey key;
    std::ranges::copy(k, key.begin());
    return key;
}

void put_u32(std::span<std::uint8_t, 4> out, std::uint32_t v) {
    for (int i = 3; i >= 0; --i) {
        out[static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(v & 0xff);
        v >>= 8;
    }
}

std::uint32_t get_u32(std::span<const std::uint8_t, 4> in) {
    std::uint32_t v = 0;
    for (const auto b : in) {
        v = v << 8 | b;
    }
    return v;
}

int cmd_hash(std::string algorithm, const std::vector<std::string> &files) {
    if (files.empty()) {
        throw Usage("hash: no files");
    }
    int rc = 0;
    for (const auto &f : files) {
        std::ifstream in(f, std::ios::binary);
        if (!in) {
            std::println(stderr, "cryptool: {}: cannot open", f);
            rc = 1;
            continue;
        }
        std::println("{}  {}", to_hex(digest_stream(algorithm, in)), f);
    }
    return rc;
}

int cmd_hmac(std::string algorithm, const fs::path &keyfile, const std::vector<std::string> &files) {
    if (files.size() != 1) {
        throw Usage("hmac: one file");
    }
    const std::string key = read_file(keyfile);
    std::ifstream in(files[0], std::ios::binary);
    if (!in) {
        throw std::runtime_error(files[0] + ": cannot open");
    }
    std::println("{}", to_hex(hmac_stream(algorithm, as_bytes(key), in)));
    return 0;
}

int cmd_encrypt(const fs::path &passfile, std::uint32_t iterations, const fs::path &in_path, const fs::path &out_path) {
    const SecureBytes password = read_secret(passfile);
    std::array<std::uint8_t, header_size> header{};
    std::ranges::copy(magic, header.begin());
    put_u32(std::span(header).subspan<4, 4>(), iterations);
    const Bytes salt = random_bytes(salt_size), nonce_bytes = random_bytes(gcm_nonce_size);
    std::ranges::copy(salt, header.begin() + 8);
    std::ranges::copy(nonce_bytes, header.begin() + 8 + salt_size);
    std::array<std::uint8_t, gcm_nonce_size> nonce;
    std::ranges::copy(nonce_bytes, nonce.begin());

    std::ifstream in(in_path, std::ios::binary);
    if (!in) {
        throw std::runtime_error(in_path.string() + ": cannot open");
    }
    const AesKey key = derive(password, salt, iterations);
    TempFile out(out_path);
    out.stream().write(reinterpret_cast<const char *>(header.data()), header.size());
    const auto tag = seal_stream(key, nonce, header, in, out.stream());
    out.stream().write(reinterpret_cast<const char *>(tag.data()), tag.size());
    out.commit();
    return 0;
}

int cmd_decrypt(const fs::path &passfile, const fs::path &in_path, const fs::path &out_path) {
    const SecureBytes password = read_secret(passfile);
    std::ifstream in(in_path, std::ios::binary);
    if (!in) {
        throw std::runtime_error(in_path.string() + ": cannot open");
    }
    const auto size = fs::file_size(in_path);
    std::array<std::uint8_t, header_size> header{};
    if (size < header_size + gcm_tag_size || !in.read(reinterpret_cast<char *>(header.data()), header.size()) ||
        !std::ranges::equal(std::span(header).first(4), as_bytes(magic))) {
        std::println(stderr, "cryptool: {}: not a cryptool file", in_path.string());
        return 1;
    }
    const std::uint32_t iterations = get_u32(std::span<const std::uint8_t>(header).subspan<4, 4>());
    if (iterations == 0 || iterations > 10'000'000) {
        std::println(stderr, "cryptool: {}: corrupt header", in_path.string());  // also bounds an attacker's work factor
        return 1;
    }
    std::array<std::uint8_t, gcm_nonce_size> nonce;
    std::ranges::copy(std::span(header).subspan(8 + salt_size, gcm_nonce_size), nonce.begin());
    std::array<std::uint8_t, gcm_tag_size> tag;
    in.seekg(static_cast<std::streamoff>(size - gcm_tag_size));
    in.read(reinterpret_cast<char *>(tag.data()), tag.size());
    in.seekg(header_size);

    const AesKey key = derive(password, std::span(header).subspan(8, salt_size), iterations);
    TempFile out(out_path);
    if (!open_stream(key, nonce, header, tag, in, size - header_size - gcm_tag_size, out.stream())) {
        std::println(stderr, "cryptool: {}: wrong password, or the file was modified", in_path.string());
        return 1;  // ~TempFile removes the unauthenticated output
    }
    out.commit();
    return 0;
}

int cmd_keygen(const fs::path &priv, const fs::path &pub) {
    const PrivateKey key = PrivateKey::generate();
    write_file(priv, key.to_pem(), fs::perms::owner_read | fs::perms::owner_write);  // 0600: like ssh-keygen
    write_file(pub, key.public_key().to_pem());
    std::println("public key {}", to_hex(key.public_key().raw()));
    return 0;
}

int cmd_sign(const fs::path &priv, const fs::path &file, const fs::path &sig) {
    const PrivateKey key = PrivateKey::from_pem(read_file(priv));
    const Bytes s = key.sign(as_bytes(read_file(file)));  // Ed25519 is one-shot: the whole message at once
    write_file(sig, std::string_view(reinterpret_cast<const char *>(s.data()), s.size()));
    return 0;
}

int cmd_verify(const fs::path &pub, const fs::path &file, const fs::path &sig) {
    const PublicKey key = PublicKey::from_pem(read_file(pub));
    if (key.verify(as_bytes(read_file(file)), as_bytes(read_file(sig)))) {
        std::println("signature OK");
        return 0;
    }
    std::println("signature INVALID");
    return 1;
}

int run(int argc, char **argv) {
    if (argc < 2) {
        throw Usage("no command");
    }
    const std::string command = argv[1];
    std::string algorithm = "SHA256";
    fs::path keyfile, passfile;
    long iterations = 600'000;  // OWASP's 2023 recommendation for PBKDF2-HMAC-SHA256
    optind = 2;
    for (int opt; (opt = ::getopt(argc, argv, "a:k:p:i:")) != -1;) {
        switch (opt) {
        case 'a': algorithm = optarg; break;
        case 'k': keyfile = optarg; break;
        case 'p': passfile = optarg; break;
        case 'i': iterations = std::stol(optarg); break;
        default: throw Usage("bad option");
        }
    }
    const std::vector<std::string> args(argv + optind, argv + argc);
    const auto need = [&](std::size_t n) {
        if (args.size() != n) {
            throw Usage(command + ": wrong number of arguments");
        }
    };
    if (command == "hash") {
        return cmd_hash(algorithm, args);
    }
    if (command == "hmac") {
        if (keyfile.empty()) throw Usage("hmac: -k KEYFILE is required");
        return cmd_hmac(algorithm, keyfile, args);
    }
    if (command == "encrypt" || command == "decrypt") {
        need(2);
        if (passfile.empty()) throw Usage(command + ": -p PASSFILE is required");
        if (iterations < 1 || iterations > 10'000'000) throw Usage("encrypt: -i must be 1 to 10000000");
        return command == "encrypt" ? cmd_encrypt(passfile, static_cast<std::uint32_t>(iterations), args[0], args[1])
                                    : cmd_decrypt(passfile, args[0], args[1]);
    }
    if (command == "keygen") {
        need(2);
        return cmd_keygen(args[0], args[1]);
    }
    if (command == "sign" || command == "verify") {
        need(3);
        return command == "sign" ? cmd_sign(args[0], args[1], args[2]) : cmd_verify(args[0], args[1], args[2]);
    }
    throw Usage("unknown command '" + command + "'");
}

} // namespace

int main(int argc, char **argv) {
    try {
        return run(argc, argv);
    } catch (const Usage &e) {
        std::println(stderr, "cryptool: {}\nusage: cryptool hash|hmac|encrypt|decrypt|keygen|sign|verify ... (see the source header)", e.what());
        return 2;
    } catch (const std::exception &e) {  // ossl::Error, filesystem errors, bad files
        std::println(stderr, "cryptool: {}", e.what());
        return 1;
    }
}
