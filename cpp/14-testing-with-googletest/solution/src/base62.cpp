#include "shorty/base62.hpp"

#include <algorithm>
#include <limits>

namespace shorty {

namespace {
constexpr std::string_view alphabet = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";

int digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'z') return c - 'a' + 10;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 36;
    return -1;
}
} // namespace

std::string encode(std::uint64_t id) {
    std::string out;
    do {
        out.push_back(alphabet[id % 62]);
        id /= 62;
    } while (id != 0);
    std::ranges::reverse(out);
    return out;
}

std::optional<std::uint64_t> decode(std::string_view code) {
    if (code.empty()) {
        return std::nullopt;
    }
    std::uint64_t value = 0;
    for (char c : code) {
        int d = digit(c);
        if (d < 0) {
            return std::nullopt;
        }
        constexpr auto max = std::numeric_limits<std::uint64_t>::max();
        if (value > (max - static_cast<std::uint64_t>(d)) / 62) {
            return std::nullopt;  // value * 62 + d would overflow
        }
        value = value * 62 + static_cast<std::uint64_t>(d);
    }
    return value;
}

} // namespace shorty
