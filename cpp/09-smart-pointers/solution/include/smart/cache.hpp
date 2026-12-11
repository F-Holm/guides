// Cache<K, V>: shares loaded values between users without keeping them alive.
// Entries are std::weak_ptr: when the last user drops its std::shared_ptr, the
// value is freed, and the next get() loads it again.
#pragma once

#include <functional>
#include <map>
#include <memory>

namespace smart {

template <typename K, typename V>
class Cache {
public:
    using Loader = std::function<std::shared_ptr<V>(const K &)>;

    explicit Cache(Loader loader) : loader_(std::move(loader)) {}

    std::shared_ptr<const V> get(const K &key) {
        std::weak_ptr<V> &slot = entries_[key];
        if (std::shared_ptr<V> alive = slot.lock()) {  // lock(): a shared_ptr, or empty if expired
            ++hits_;
            return alive;
        }
        ++loads_;
        std::shared_ptr<V> fresh = loader_(key);
        slot = fresh;
        return fresh;
    }

    // Forgets expired entries (their control blocks stay allocated until then).
    std::size_t purge() {
        return std::erase_if(entries_, [](const auto &entry) { return entry.second.expired(); });
    }

    std::size_t size() const { return entries_.size(); }
    long loads() const { return loads_; }
    long hits() const { return hits_; }

private:
    Loader loader_;
    std::map<K, std::weak_ptr<V>> entries_;
    long loads_ = 0;
    long hits_ = 0;
};

} // namespace smart
