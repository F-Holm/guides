// conf: an INI-style configuration parser that reports errors as values
// (std::expected) and, for callers that prefer them, as exceptions.
//
//   # comment
//   [server]
//   host = example.org
//   port = 8443
#pragma once

#include <cstddef>
#include <expected>
#include <filesystem>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace conf {

enum class ErrorKind { io, syntax, duplicate_key, missing_key, bad_value };

std::string_view to_string(ErrorKind kind);

struct Error {
    ErrorKind kind;
    std::size_t line = 0;  // 0 when not tied to a line
    std::string message;

    std::string describe() const;  // "line 3: syntax error: expected 'key = value'"
};

// "section.key" -> value. Keys outside any section have no prefix.
using Config = std::map<std::string, std::string>;

std::expected<Config, Error> parse(std::string_view text);
std::expected<Config, Error> load(const std::filesystem::path &path);

// Typed access. A missing key is not an error for get(): it is an empty optional.
std::optional<std::string_view> get(const Config &cfg, const std::string &key);
std::expected<int, Error> get_int(const Config &cfg, const std::string &key, int min, int max);
std::expected<bool, Error> get_bool(const Config &cfg, const std::string &key, bool fallback);

struct Settings {
    std::string host;
    int port = 0;
    bool tls = false;
    int workers = 1;
};

// Validates a Config into Settings: the first error wins.
std::expected<Settings, Error> to_settings(const Config &cfg);

// The same, with exceptions: throws ConfigError (or std::bad_alloc).
class ConfigError : public std::runtime_error {
public:
    explicit ConfigError(Error e) : std::runtime_error(e.describe()), error_(std::move(e)) {}
    const Error &error() const noexcept { return error_; }

private:
    Error error_;
};

Settings load_settings_or_throw(const std::filesystem::path &path);

// Applies "key=value" overrides with the STRONG guarantee: if any override is
// invalid, cfg is left exactly as it was.
std::expected<void, Error> apply_overrides(Config &cfg, const std::vector<std::string> &overrides);

} // namespace conf
