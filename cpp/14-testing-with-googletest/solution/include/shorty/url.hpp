// A deliberately small URL parser: scheme://host[:port][/path], http and https only.
#pragma once

#include <cstdint>
#include <expected>
#include <string>
#include <string_view>

namespace shorty {

struct Url {
    std::string scheme;  // "http" or "https", lowercased
    std::string host;    // lowercased
    std::uint16_t port;  // explicit, or 80 / 443
    std::string path;    // "/" when absent
    bool operator==(const Url &) const = default;
};

std::expected<Url, std::string> parse_url(std::string_view text);

// The canonical form: default ports omitted. Equal URLs give equal strings.
std::string to_string(const Url &url);

} // namespace shorty
