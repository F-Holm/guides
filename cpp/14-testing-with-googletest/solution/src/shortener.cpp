#include "shorty/shortener.hpp"

#include <cstdio>
#include <cstdlib>

#include "shorty/base62.hpp"
#include "shorty/url.hpp"

namespace shorty {

bool MemoryStore::put_if_absent(const std::string &key, const std::string &value) {
    return data_.try_emplace(key, value).second;
}

std::optional<std::string> MemoryStore::get(const std::string &key) const {
    if (auto it = data_.find(key); it != data_.end()) {
        return it->second;
    }
    return std::nullopt;
}

Shortener::Shortener(Store &store, std::function<std::uint64_t()> next_id) : store_(store), next_id_(std::move(next_id)) {
    if (!next_id_) {
        std::fputs("Shortener: next_id is empty\n", stderr);
        std::abort();  // a bug in the caller, not a runtime condition
    }
}

std::expected<std::string, std::string> Shortener::shorten(std::string_view text) {
    auto url = parse_url(text);
    if (!url) {
        return std::unexpected(url.error());
    }
    const std::string canonical = to_string(*url);
    for (int attempt = 0; attempt < max_attempts; ++attempt) {
        std::string code = encode(next_id_());
        if (store_.put_if_absent(code, canonical)) {
            return code;
        }
    }
    return std::unexpected("could not allocate a code");
}

std::optional<std::string> Shortener::resolve(std::string_view code) const {
    if (!decode(code)) {
        return std::nullopt;
    }
    return store_.get(std::string(code));
}

} // namespace shorty
