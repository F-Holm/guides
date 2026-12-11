// What to answer: maps a parsed request to a response, without any I/O on
// sockets. Static files are not read here: the reply names the file, and the
// session streams it.
#pragma once

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string_view>

#include "http/message.hpp"

namespace http {

struct Options {
    std::filesystem::path root;  // canonical: see resolve()
    std::chrono::milliseconds idle{std::chrono::seconds(15)};  // keep-alive and header timeout
    std::size_t max_head = 16 * 1024;
    std::size_t max_body = 1024 * 1024;
    bool log = true;
};

struct Stats {
    std::atomic<std::uint64_t> connections = 0;
    std::atomic<std::uint64_t> requests = 0;
};

struct Reply {
    Response response;
    std::optional<std::filesystem::path> file;  // stream this file as the body
};

// The file under root that a decoded URL path names, or std::nullopt if the
// path would leave root: "..", an absolute path, or a symlink pointing outside.
// root must be canonical (std::filesystem::canonical).
std::optional<std::filesystem::path> resolve(const std::filesystem::path &root, std::string_view url_path);

// A validator that changes whenever the file's size or modification time does.
std::string etag(std::uintmax_t size, std::filesystem::file_time_type mtime);

Reply handle(const Request &req, const Options &options, Stats &stats);

} // namespace http
