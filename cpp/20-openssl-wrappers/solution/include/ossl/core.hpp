// The foundation of the wrappers: owning handles for OpenSSL objects, errors
// as exceptions, byte buffers (one that wipes itself), hex, and randomness.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <openssl/crypto.h>

namespace ossl {

// ---- Owning handles ----------------------------------------------------------
// A deleter that calls one specific function. Because the function is a
// template argument, the deleter is an empty type: the unique_ptr stays the
// size of one pointer (a deleter holding a function pointer would double it).
template <auto Free>
struct Deleter {
    template <typename T>
    void operator()(T *p) const noexcept { Free(p); }
};
template <typename T, auto Free>
using Handle = std::unique_ptr<T, Deleter<Free>>;

// ---- Errors ------------------------------------------------------------------
// OpenSSL reports failures through a per-thread queue of error codes. Error
// carries `what` plus every queued entry, and empties the queue.
class Error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};
[[noreturn]] void throw_error(std::string_view what);

// For the many functions that return 1 on success.
inline void check(int rc, std::string_view what) {
    if (rc != 1) {
        throw_error(what);
    }
}
// For functions that return a new object, or nullptr on failure.
template <typename T>
T *check(T *p, std::string_view what) {
    if (p == nullptr) {
        throw_error(what);
    }
    return p;
}

// ---- Bytes -------------------------------------------------------------------
using Bytes = std::vector<std::uint8_t>;
using ByteView = std::span<const std::uint8_t>;

inline ByteView as_bytes(std::string_view s) { return {reinterpret_cast<const std::uint8_t *>(s.data()), s.size()}; }

// An allocator that overwrites memory with zeros before freeing it, so that
// keys and passwords do not linger in freed heap blocks. OPENSSL_cleanse is
// written so that the compiler cannot remove it as a "dead store".
template <typename T>
struct CleansingAllocator {
    using value_type = T;
    CleansingAllocator() noexcept = default;
    template <typename U>
    CleansingAllocator(const CleansingAllocator<U> &) noexcept {}
    T *allocate(std::size_t n) { return std::allocator<T>{}.allocate(n); }
    void deallocate(T *p, std::size_t n) noexcept {
        OPENSSL_cleanse(p, n * sizeof(T));
        std::allocator<T>{}.deallocate(p, n);
    }
    friend bool operator==(const CleansingAllocator &, const CleansingAllocator &) noexcept { return true; }
};
// For secrets. (Only what is in the buffer when it is freed is wiped: a
// reallocation while growing also goes through deallocate, so it is wiped too.)
using SecureBytes = std::vector<std::uint8_t, CleansingAllocator<std::uint8_t>>;

std::string to_hex(ByteView data);
Bytes from_hex(std::string_view hex);  // throws std::invalid_argument

// Constant-time comparison, for MACs and tags: the time taken does not reveal
// how many leading bytes matched.
bool equal(ByteView a, ByteView b);

// Cryptographically secure random bytes (RAND_bytes).
Bytes random_bytes(std::size_t n);

} // namespace ossl
