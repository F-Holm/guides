#include "ossl/core.hpp"

#include <openssl/err.h>
#include <openssl/rand.h>

namespace ossl {

void throw_error(std::string_view what) {
    std::string message(what);
    while (const unsigned long code = ERR_get_error()) {  // drain the queue: it is per thread and keeps growing
        char text[256];
        ERR_error_string_n(code, text, sizeof text);
        message += "\n  ";
        message += text;
    }
    throw Error(message);
}

std::string to_hex(ByteView data) {
    static constexpr char digits[] = "0123456789abcdef";
    std::string out;
    out.reserve(data.size() * 2);
    for (const std::uint8_t b : data) {
        out += digits[b >> 4];
        out += digits[b & 0x0f];
    }
    return out;
}

Bytes from_hex(std::string_view hex) {
    const auto value = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        throw std::invalid_argument("not a hex digit");
    };
    if (hex.size() % 2 != 0) {
        throw std::invalid_argument("odd number of hex digits");
    }
    Bytes out(hex.size() / 2);
    for (std::size_t i = 0; i < out.size(); ++i) {
        out[i] = static_cast<std::uint8_t>(value(hex[2 * i]) << 4 | value(hex[2 * i + 1]));
    }
    return out;
}

bool equal(ByteView a, ByteView b) {
    return a.size() == b.size() && CRYPTO_memcmp(a.data(), b.data(), a.size()) == 0;
}

Bytes random_bytes(std::size_t n) {
    Bytes out(n);
    check(RAND_bytes(out.data(), static_cast<int>(n)), "RAND_bytes");
    return out;
}

} // namespace ossl
