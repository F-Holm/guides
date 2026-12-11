#include "shorty/url.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <format>

namespace shorty {

namespace {
std::string lower(std::string_view s) {
    std::string out(s);
    std::ranges::transform(out, out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}
} // namespace

std::expected<Url, std::string> parse_url(std::string_view text) {
    const auto sep = text.find("://");
    if (sep == std::string_view::npos) {
        return std::unexpected("missing scheme");
    }
    Url url{lower(text.substr(0, sep)), {}, 0, "/"};
    if (url.scheme != "http" && url.scheme != "https") {
        return std::unexpected(std::format("unsupported scheme '{}'", url.scheme));
    }
    std::string_view rest = text.substr(sep + 3);
    const auto slash = rest.find('/');
    std::string_view authority = rest.substr(0, slash);
    if (slash != std::string_view::npos) {
        url.path = rest.substr(slash);
    }
    if (url.path.find_first_of(" \t\r\n") != std::string::npos) {
        return std::unexpected("whitespace in path");
    }
    std::string_view host = authority;
    url.port = url.scheme == "https" ? 443 : 80;
    if (const auto colon = authority.rfind(':'); colon != std::string_view::npos) {
        host = authority.substr(0, colon);
        std::string_view port = authority.substr(colon + 1);
        unsigned value = 0;
        auto [end, ec] = std::from_chars(port.data(), port.data() + port.size(), value);
        if (port.empty() || ec != std::errc{} || end != port.data() + port.size() || value == 0 || value > 65535) {
            return std::unexpected(std::format("bad port '{}'", port));
        }
        url.port = static_cast<std::uint16_t>(value);
    }
    if (host.empty() || host.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-") !=
                            std::string_view::npos) {
        return std::unexpected(std::format("bad host '{}'", host));
    }
    url.host = lower(host);
    return url;
}

std::string to_string(const Url &url) {
    const bool default_port = (url.scheme == "http" && url.port == 80) || (url.scheme == "https" && url.port == 443);
    return default_port ? std::format("{}://{}{}", url.scheme, url.host, url.path)
                        : std::format("{}://{}:{}{}", url.scheme, url.host, url.port, url.path);
}

} // namespace shorty
