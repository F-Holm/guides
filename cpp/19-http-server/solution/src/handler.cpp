#include "http/handler.hpp"

#include <algorithm>
#include <format>
#include <ranges>
#include <system_error>

namespace http {

namespace fs = std::filesystem;

std::optional<fs::path> resolve(const fs::path &root, std::string_view url_path) {
    // url_path starts with '/'. Make it relative: root / "/etc/passwd" would be
    // "/etc/passwd" itself, because operator/ with an absolute right side
    // replaces the left side. "//etc/passwd" is still absolute after one '/'.
    const fs::path rel = fs::path(url_path.substr(1)).lexically_normal();
    if (rel.has_root_path()) {
        return std::nullopt;
    }
    // lexically_normal() removes "a/.." pairs, but keeps a leading "..".
    if (std::ranges::any_of(rel, [](const fs::path &part) { return part == ".."; })) {
        return std::nullopt;
    }
    // Follow symlinks; the result must still be inside root.
    std::error_code ec;
    const fs::path full = fs::weakly_canonical(root / rel, ec);
    if (ec) {
        return std::nullopt;
    }
    const auto [root_end, full_it] = std::ranges::mismatch(root, full);
    if (root_end != root.end()) {
        return std::nullopt;
    }
    return full;
}

std::string etag(std::uintmax_t size, fs::file_time_type mtime) {
    // file_time_type's epoch is unspecified; in libstdc++ it lies in the future, so
    // the count is negative. Its bits, as unsigned, still change with the time.
    const auto ticks = static_cast<std::uint64_t>(mtime.time_since_epoch().count());
    return std::format("\"{:x}-{:x}\"", size, ticks);
}

namespace {

Reply method_not_allowed(std::string allow) {
    Response r = error_response(405);
    r.set("Allow", std::move(allow));
    return {std::move(r), std::nullopt};
}

bool etag_matches(std::string_view if_none_match, std::string_view tag) {
    if (if_none_match == "*") {
        return true;
    }
    for (auto part : if_none_match | std::views::split(',')) {
        std::string_view t(part.begin(), part.end());
        t.remove_prefix(std::min(t.find_first_not_of(' '), t.size()));
        if (t.starts_with("W/")) {
            t.remove_prefix(2);  // weak comparison: W/"x" matches "x"
        }
        if (t.substr(0, t.find_last_not_of(' ') + 1) == tag) {
            return true;
        }
    }
    return false;
}

Reply serve_file(const Request &req, const Options &options) {
    if (req.method != "GET" && req.method != "HEAD") {
        return method_not_allowed("GET, HEAD");
    }
    const auto file = resolve(options.root, req.path);
    if (!file) {
        return {error_response(404), std::nullopt};  // 404, not 403: do not confirm what exists outside root
    }
    std::error_code ec;
    fs::path target = *file;
    const auto st = fs::status(target, ec);
    if (ec || !fs::exists(st)) {
        return {error_response(404), std::nullopt};
    }
    if (fs::is_directory(st)) {
        if (!req.path.ends_with('/')) {
            // Relative links in the index page resolve against the directory
            // only if the URL ends with '/'.
            Response r = error_response(301);
            r.set("Location", req.target.substr(0, req.target.find('?')) + "/");
            return {std::move(r), std::nullopt};
        }
        target /= "index.html";
        if (!fs::is_regular_file(target, ec)) {
            return {error_response(404), std::nullopt};
        }
    } else if (!fs::is_regular_file(st)) {
        return {error_response(404), std::nullopt};  // a socket, a device...
    }
    const auto size = fs::file_size(target, ec);
    const auto mtime = fs::last_write_time(target, ec);
    if (ec) {
        return {error_response(404), std::nullopt};
    }
    Response r;
    const std::string tag = etag(size, mtime);
    r.set("ETag", tag);
    if (const auto inm = req.header("If-None-Match"); inm && etag_matches(*inm, tag)) {
        r.status = 304;  // the client's copy is current: no body
        return {std::move(r), std::nullopt};
    }
    r.set("Content-Type", std::string(mime_type(target)));
    r.set("Content-Length", std::to_string(size));
    return {std::move(r), target};
}

} // namespace

Reply handle(const Request &req, const Options &options, Stats &stats) {
    if (req.path == "/api/stats") {
        if (req.method != "GET" && req.method != "HEAD") {
            return method_not_allowed("GET, HEAD");
        }
        Response r;
        r.body = std::format("{{\"connections\": {}, \"requests\": {}}}\n", stats.connections.load(), stats.requests.load());
        r.set("Content-Type", "application/json");
        r.set("Cache-Control", "no-store");
        return {std::move(r), std::nullopt};
    }
    if (req.path == "/api/echo") {
        if (req.method != "POST") {
            return method_not_allowed("POST");
        }
        Response r;
        r.body = req.body;
        r.set("Content-Type", std::string(req.header("Content-Type").value_or("application/octet-stream")));
        return {std::move(r), std::nullopt};
    }
    return serve_file(req, options);
}

} // namespace http
