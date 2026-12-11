// HTTP/1.1 messages: parsing a request head, building a response head.
// No sockets here: everything can be tested with plain strings.
#pragma once

#include <chrono>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace http {

struct Header {
    std::string name;
    std::string value;
};

struct Request {
    std::string method;  // "GET"
    std::string target;  // "/docs/a%20b.html?x=1", as sent
    std::string path;    // "/docs/a b.html", percent-decoded
    std::string query;   // "x=1", not decoded
    int minor_version = 1;  // HTTP/1.<minor>
    std::vector<Header> headers;
    std::size_t content_length = 0;
    std::string body;

    // The value of the first header with this name (names are case-insensitive).
    std::optional<std::string_view> header(std::string_view name) const;
    // HTTP/1.1 keeps the connection open unless "Connection: close";
    // HTTP/1.0 closes it unless "Connection: keep-alive".
    bool keep_alive() const;
};

// A request that cannot be served: the status to reply with, and why.
struct Error {
    int status;
    std::string message;
};

// Parses everything up to and including the blank line that ends the head.
std::expected<Request, Error> parse_head(std::string_view head, std::size_t max_body);

// "%41b%2Fc" -> "Ab/c". std::nullopt for a malformed escape or a decoded NUL.
std::optional<std::string> percent_decode(std::string_view s);

bool iequals(std::string_view a, std::string_view b);

struct Response {
    int status = 200;
    std::vector<Header> headers;
    std::string body;

    Response &set(std::string name, std::string value);  // replaces a header of that name
    std::optional<std::string_view> header(std::string_view name) const;
    std::string head() const;  // status line, headers, blank line
};

std::string_view reason(int status);
std::string_view mime_type(const std::filesystem::path &file);
std::string http_date(std::chrono::system_clock::time_point t);

// A small plain-text response for errors: "404 Not Found\n".
Response error_response(int status);

} // namespace http
