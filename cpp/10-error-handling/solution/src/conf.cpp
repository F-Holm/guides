#include "conf/conf.hpp"

#include <cerrno>
#include <charconv>
#include <cstring>
#include <format>
#include <fstream>
#include <sstream>

namespace conf {

namespace {

std::string_view trim(std::string_view s) {
    const auto first = s.find_first_not_of(" \t\r");
    if (first == std::string_view::npos) {
        return {};
    }
    const auto last = s.find_last_not_of(" \t\r");
    return s.substr(first, last - first + 1);
}

bool valid_name(std::string_view s) {
    return !s.empty() && s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-") == std::string_view::npos;
}

std::unexpected<Error> fail(ErrorKind kind, std::size_t line, std::string message) {
    return std::unexpected(Error{kind, line, std::move(message)});
}

} // namespace

std::string_view to_string(ErrorKind kind) {
    switch (kind) {
    case ErrorKind::io: return "I/O error";
    case ErrorKind::syntax: return "syntax error";
    case ErrorKind::duplicate_key: return "duplicate key";
    case ErrorKind::missing_key: return "missing key";
    case ErrorKind::bad_value: return "bad value";
    }
    return "unknown error";  // not reached for valid enumerators; keeps -Wreturn-type quiet
}

std::string Error::describe() const {
    if (line == 0) {
        return std::format("{}: {}", to_string(kind), message);
    }
    return std::format("line {}: {}: {}", line, to_string(kind), message);
}

std::expected<Config, Error> parse(std::string_view text) {
    Config cfg;
    std::string section;
    std::size_t lineno = 0;
    while (!text.empty()) {
        const auto nl = text.find('\n');
        std::string_view raw = text.substr(0, nl);
        text = nl == std::string_view::npos ? std::string_view{} : text.substr(nl + 1);
        ++lineno;

        std::string_view line = trim(raw);
        if (line.empty() || line.starts_with('#') || line.starts_with(';')) {
            continue;
        }
        if (line.starts_with('[')) {
            if (!line.ends_with(']') || !valid_name(trim(line.substr(1, line.size() - 2)))) {
                return fail(ErrorKind::syntax, lineno, std::format("bad section header '{}'", line));
            }
            section = trim(line.substr(1, line.size() - 2));
            continue;
        }
        const auto eq = line.find('=');
        if (eq == std::string_view::npos) {
            return fail(ErrorKind::syntax, lineno, "expected 'key = value'");
        }
        std::string_view key = trim(line.substr(0, eq));
        if (!valid_name(key)) {
            return fail(ErrorKind::syntax, lineno, std::format("bad key '{}'", key));
        }
        std::string full = section.empty() ? std::string(key) : section + "." + std::string(key);
        auto [it, inserted] = cfg.try_emplace(full, trim(line.substr(eq + 1)));
        if (!inserted) {
            return fail(ErrorKind::duplicate_key, lineno, std::format("'{}' is already set", full));
        }
    }
    return cfg;
}

std::expected<Config, Error> load(const std::filesystem::path &path) {
    std::ifstream in(path);
    if (!in) {
        return fail(ErrorKind::io, 0, std::format("{}: {}", path.string(), std::strerror(errno)));
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    return parse(ss.str());
}

std::optional<std::string_view> get(const Config &cfg, const std::string &key) {
    if (auto it = cfg.find(key); it != cfg.end()) {
        return it->second;
    }
    return std::nullopt;
}

std::expected<int, Error> get_int(const Config &cfg, const std::string &key, int min, int max) {
    auto text = get(cfg, key);
    if (!text) {
        return fail(ErrorKind::missing_key, 0, key);
    }
    int value = 0;
    auto [end, ec] = std::from_chars(text->data(), text->data() + text->size(), value);
    if (ec != std::errc{} || end != text->data() + text->size()) {
        return fail(ErrorKind::bad_value, 0, std::format("{}: '{}' is not an integer", key, *text));
    }
    if (value < min || value > max) {
        return fail(ErrorKind::bad_value, 0, std::format("{}: {} is not in [{}, {}]", key, value, min, max));
    }
    return value;
}

std::expected<bool, Error> get_bool(const Config &cfg, const std::string &key, bool fallback) {
    auto text = get(cfg, key);
    if (!text) {
        return fallback;
    }
    if (*text == "true" || *text == "yes" || *text == "on") {
        return true;
    }
    if (*text == "false" || *text == "no" || *text == "off") {
        return false;
    }
    return fail(ErrorKind::bad_value, 0, std::format("{}: '{}' is not a boolean", key, *text));
}

std::expected<Settings, Error> to_settings(const Config &cfg) {
    Settings s;
    auto host = get(cfg, "server.host");
    if (!host || host->empty()) {
        return fail(ErrorKind::missing_key, 0, "server.host");
    }
    s.host = *host;

    // Monadic chaining: each step runs only if the previous one succeeded;
    // the first error propagates to the end unchanged.
    return get_int(cfg, "server.port", 1, 65535)
        .transform([&](int port) { s.port = port; })
        .and_then([&] { return get_bool(cfg, "server.tls", false); })
        .transform([&](bool tls) { s.tls = tls; })
        .and_then([&]() -> std::expected<int, Error> {
            // optional key: missing means the default
            if (!get(cfg, "server.workers")) {
                return 1;
            }
            return get_int(cfg, "server.workers", 1, 256);
        })
        .transform([&](int workers) {
            s.workers = workers;
            return s;
        });
}

Settings load_settings_or_throw(const std::filesystem::path &path) {
    auto settings = load(path).and_then(to_settings);
    if (!settings) {
        throw ConfigError(std::move(settings).error());
    }
    return *std::move(settings);
}

std::expected<void, Error> apply_overrides(Config &cfg, const std::vector<std::string> &overrides) {
    Config updated = cfg;  // work on a copy: may throw bad_alloc, but cfg is untouched
    for (const std::string &o : overrides) {
        const auto eq = o.find('=');
        if (eq == std::string::npos || eq == 0) {
            return fail(ErrorKind::syntax, 0, std::format("override '{}' is not key=value", o));
        }
        updated[o.substr(0, eq)] = o.substr(eq + 1);
    }
    if (auto ok = to_settings(updated); !ok) {
        return std::unexpected(ok.error());
    }
    cfg.swap(updated);  // noexcept: the commit point
    return {};
}

} // namespace conf
