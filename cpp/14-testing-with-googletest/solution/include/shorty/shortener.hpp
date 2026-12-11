// Shortener: maps URLs to short codes, through an abstract Store so that tests
// can replace the storage with a mock.
#pragma once

#include <cstdint>
#include <expected>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace shorty {

class Store {
public:
    virtual ~Store() = default;
    // Stores key -> value if key is not present; returns false if it was.
    virtual bool put_if_absent(const std::string &key, const std::string &value) = 0;
    virtual std::optional<std::string> get(const std::string &key) const = 0;
};

class MemoryStore final : public Store {
public:
    bool put_if_absent(const std::string &key, const std::string &value) override;
    std::optional<std::string> get(const std::string &key) const override;

private:
    std::map<std::string, std::string> data_;
};

class Shortener {
public:
    static constexpr int max_attempts = 3;

    // next_id must not be empty: that is a programming error, and aborts.
    Shortener(Store &store, std::function<std::uint64_t()> next_id);

    // Validates and canonicalizes the URL, then stores it under the base62 code
    // of a fresh id. Retries with a new id on a collision, up to max_attempts.
    std::expected<std::string, std::string> shorten(std::string_view url);

    // Invalid codes are rejected without touching the store.
    std::optional<std::string> resolve(std::string_view code) const;

private:
    Store &store_;
    std::function<std::uint64_t()> next_id_;
};

} // namespace shorty
