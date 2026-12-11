#include "net/kv.hpp"

#include <mutex>

namespace kv {

void Store::set(std::string key, std::string value) {
    const std::unique_lock lock(mutex_);
    data_.insert_or_assign(std::move(key), std::move(value));
}

std::optional<std::string> Store::get(const std::string &key) const {
    const std::shared_lock lock(mutex_);
    if (const auto it = data_.find(key); it != data_.end()) {
        return it->second;  // a copy: a reference would outlive the lock
    }
    return std::nullopt;
}

bool Store::erase(const std::string &key) {
    const std::unique_lock lock(mutex_);
    return data_.erase(key) > 0;
}

std::vector<std::string> Store::keys() const {
    const std::shared_lock lock(mutex_);
    std::vector<std::string> out;
    out.reserve(data_.size());
    for (const auto &[key, value] : data_) {
        out.push_back(key);
    }
    return out;
}

namespace {

// Splits off the first space-separated word: "SET a b c" -> "SET", "a b c".
std::pair<std::string_view, std::string_view> split_word(std::string_view s) {
    const auto start = s.find_first_not_of(' ');
    if (start == std::string_view::npos) {
        return {};
    }
    s.remove_prefix(start);
    const auto end = s.find(' ');
    if (end == std::string_view::npos) {
        return {s, {}};
    }
    std::string_view rest = s.substr(end + 1);
    const auto rest_start = rest.find_first_not_of(' ');
    rest.remove_prefix(rest_start == std::string_view::npos ? rest.size() : rest_start);
    return {s.substr(0, end), rest};
}

} // namespace

Reply handle(Store &store, std::string_view line) {
    const auto [command, args] = split_word(line);
    if (command.empty()) {
        return {"ERR empty command"};
    }
    if (command == "QUIT") {
        return {"BYE", true};
    }
    if (command == "KEYS") {
        std::string text = "KEYS";
        for (const auto &key : store.keys()) {
            text += ' ';
            text += key;
        }
        return {text};
    }
    const auto [key, value] = split_word(args);
    if (command == "SET") {
        if (key.empty() || value.empty()) {
            return {"ERR usage: SET key value"};
        }
        store.set(std::string(key), std::string(value));
        return {"OK"};
    }
    if (command == "GET" || command == "DEL") {
        if (key.empty() || !value.empty()) {
            return {"ERR usage: " + std::string(command) + " key"};
        }
        if (command == "GET") {
            const auto found = store.get(std::string(key));
            return {found ? "VALUE " + *found : "NOT_FOUND"};
        }
        return {store.erase(std::string(key)) ? "DELETED" : "NOT_FOUND"};
    }
    return {"ERR unknown command '" + std::string(command) + "'"};
}

} // namespace kv
