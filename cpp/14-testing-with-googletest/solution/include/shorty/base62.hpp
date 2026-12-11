// Base62 encoding of 64-bit ids: 0-9, a-z, A-Z. 0 -> "0", 61 -> "Z", 62 -> "10".
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace shorty {

std::string encode(std::uint64_t id);

// std::nullopt for an empty string, a character outside the alphabet, or a
// value that does not fit in 64 bits.
std::optional<std::uint64_t> decode(std::string_view code);

} // namespace shorty
