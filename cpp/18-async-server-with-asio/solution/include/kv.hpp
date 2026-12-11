// A tiny thread-safe key-value store and its line protocol, kept apart from
// the sockets so it can be tested without a network.
//
//   SET key value...   -> OK                 (the value is the rest of the line)
//   GET key            -> VALUE value | NOT_FOUND
//   DEL key            -> DELETED | NOT_FOUND
//   KEYS               -> KEYS k1 k2 ...     (sorted)
//   QUIT               -> BYE                (and the server closes the connection)
//   anything else      -> ERR message
#pragma once

#include <map>
#include <optional>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <vector>

namespace kv {

class Store {
public:
    void set(std::string key, std::string value);
    std::optional<std::string> get(const std::string &key) const;
    bool erase(const std::string &key);
    std::vector<std::string> keys() const;

private:
    mutable std::shared_mutex mutex_;  // many readers (GET, KEYS) or one writer
    std::map<std::string, std::string, std::less<>> data_;
};

struct Reply {
    std::string text;   // one line, without '\n'
    bool close = false; // true after QUIT
};

Reply handle(Store &store, std::string_view line);

} // namespace kv
