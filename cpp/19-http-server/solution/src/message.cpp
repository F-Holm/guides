#include "http/message.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <format>
#include <map>

namespace http {

namespace {

constexpr std::string_view crlf = "\r\n";

bool is_tchar(char c) {  // characters allowed in a method or a header name (RFC 9110 "token")
    return std::isalnum(static_cast<unsigned char>(c)) || std::string_view("!#$%&'*+-.^_`|~").find(c) != std::string_view::npos;
}

bool is_token(std::string_view s) { return !s.empty() && std::ranges::all_of(s, is_tchar); }

std::string_view trim(std::string_view s) {  // optional whitespace: spaces and tabs
    const auto first = s.find_first_not_of(" \t");
    if (first == std::string_view::npos) {
        return {};
    }
    return s.substr(first, s.find_last_not_of(" \t") - first + 1);
}

int hex_value(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

} // namespace

bool iequals(std::string_view a, std::string_view b) {
    return std::ranges::equal(a, b, [](char x, char y) {
        return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
    });
}

std::optional<std::string> percent_decode(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '%') {
            out += s[i];
            continue;
        }
        if (i + 2 >= s.size()) {
            return std::nullopt;  // "%" or "%4" at the end
        }
        const int hi = hex_value(s[i + 1]), lo = hex_value(s[i + 2]);
        if (hi < 0 || lo < 0) {
            return std::nullopt;
        }
        const char c = static_cast<char>(hi * 16 + lo);
        if (c == '\0') {
            return std::nullopt;  // a NUL would end the path early for C APIs
        }
        out += c;
        i += 2;
    }
    return out;
}

std::optional<std::string_view> Request::header(std::string_view name) const {
    for (const auto &h : headers) {
        if (iequals(h.name, name)) {
            return h.value;
        }
    }
    return std::nullopt;
}

bool Request::keep_alive() const {
    const auto c = header("Connection");
    if (minor_version == 0) {
        return c && iequals(*c, "keep-alive");
    }
    return !(c && iequals(*c, "close"));
}

std::expected<Request, Error> parse_head(std::string_view head, std::size_t max_body) {
    const auto bad = [](std::string msg) { return std::unexpected(Error{400, std::move(msg)}); };
    if (!head.ends_with("\r\n\r\n")) {
        return bad("the head must end with an empty line");
    }
    head.remove_suffix(2);  // keep one CRLF: every line now ends with CRLF

    // Request line: METHOD SP request-target SP HTTP-version
    const auto eol = head.find(crlf);
    const std::string_view line = head.substr(0, eol);
    head.remove_prefix(eol + 2);
    const auto sp1 = line.find(' ');
    const auto sp2 = line.find(' ', sp1 == std::string_view::npos ? sp1 : sp1 + 1);
    if (sp1 == std::string_view::npos || sp2 == std::string_view::npos || line.find(' ', sp2 + 1) != std::string_view::npos) {
        return bad("malformed request line");
    }
    Request req;
    req.method = line.substr(0, sp1);
    req.target = line.substr(sp1 + 1, sp2 - sp1 - 1);
    const std::string_view version = line.substr(sp2 + 1);
    if (!is_token(req.method)) {
        return bad("malformed method");
    }
    if (!version.starts_with("HTTP/") || version.size() != 8 || !std::isdigit(static_cast<unsigned char>(version[5])) ||
        version[6] != '.' || !std::isdigit(static_cast<unsigned char>(version[7]))) {
        return bad("malformed HTTP version");
    }
    if (version[5] != '1' || (version[7] != '0' && version[7] != '1')) {
        return std::unexpected(Error{505, "only HTTP/1.0 and HTTP/1.1 are supported"});
    }
    req.minor_version = version[7] - '0';
    if (!req.target.starts_with('/')) {
        return bad("the target must be an absolute path");  // origin-form only: no proxies, no "*"
    }
    const auto q = req.target.find('?');
    auto decoded = percent_decode(std::string_view(req.target).substr(0, q));
    if (!decoded) {
        return bad("malformed percent-encoding in the path");
    }
    req.path = std::move(*decoded);
    if (q != std::string::npos) {
        req.query = req.target.substr(q + 1);
    }

    // Header fields: name ":" OWS value OWS
    while (!head.empty()) {
        const auto end = head.find(crlf);
        const std::string_view field = head.substr(0, end);
        head.remove_prefix(end + 2);
        if (field.starts_with(' ') || field.starts_with('\t')) {
            return bad("obsolete line folding is not accepted");
        }
        const auto colon = field.find(':');
        if (colon == std::string_view::npos || !is_token(field.substr(0, colon))) {
            return bad("malformed header field");  // also "Name : value": no space before the colon
        }
        req.headers.push_back({std::string(field.substr(0, colon)), std::string(trim(field.substr(colon + 1)))});
    }

    const auto host_count = std::ranges::count_if(req.headers, [](const Header &h) { return iequals(h.name, "Host"); });
    if (req.minor_version == 1 && host_count != 1) {
        return bad("HTTP/1.1 requires exactly one Host header");
    }
    if (req.header("Transfer-Encoding")) {
        return std::unexpected(Error{501, "Transfer-Encoding in requests is not supported"});
    }
    std::optional<std::size_t> length;
    for (const auto &h : req.headers) {
        if (!iequals(h.name, "Content-Length")) {
            continue;
        }
        std::size_t n = 0;
        const auto [ptr, ec] = std::from_chars(h.value.data(), h.value.data() + h.value.size(), n);
        if (ec != std::errc() || ptr != h.value.data() + h.value.size() || h.value.empty() || (length && *length != n)) {
            return bad("malformed Content-Length");  // two different lengths: a request smuggling attempt?
        }
        length = n;
    }
    req.content_length = length.value_or(0);
    if (req.content_length > max_body) {
        return std::unexpected(Error{413, "the body is too large"});
    }
    return req;
}

Response &Response::set(std::string name, std::string value) {
    for (auto &h : headers) {
        if (iequals(h.name, name)) {
            h.value = std::move(value);
            return *this;
        }
    }
    headers.push_back({std::move(name), std::move(value)});
    return *this;
}

std::optional<std::string_view> Response::header(std::string_view name) const {
    for (const auto &h : headers) {
        if (iequals(h.name, name)) {
            return h.value;
        }
    }
    return std::nullopt;
}

std::string Response::head() const {
    std::string out = std::format("HTTP/1.1 {} {}\r\n", status, reason(status));
    for (const auto &h : headers) {
        out += std::format("{}: {}\r\n", h.name, h.value);
    }
    out += crlf;
    return out;
}

std::string_view reason(int status) {
    switch (status) {
    case 200: return "OK";
    case 301: return "Moved Permanently";
    case 304: return "Not Modified";
    case 400: return "Bad Request";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 408: return "Request Timeout";
    case 413: return "Content Too Large";
    case 431: return "Request Header Fields Too Large";
    case 500: return "Internal Server Error";
    case 501: return "Not Implemented";
    case 505: return "HTTP Version Not Supported";
    default: return "Unknown";
    }
}

std::string_view mime_type(const std::filesystem::path &file) {
    static const std::map<std::string, std::string_view, std::less<>> types = {
        {".html", "text/html; charset=utf-8"}, {".htm", "text/html; charset=utf-8"},
        {".css", "text/css; charset=utf-8"},   {".js", "text/javascript; charset=utf-8"},
        {".json", "application/json"},         {".txt", "text/plain; charset=utf-8"},
        {".md", "text/markdown; charset=utf-8"}, {".svg", "image/svg+xml"},
        {".png", "image/png"},                 {".jpg", "image/jpeg"},
        {".jpeg", "image/jpeg"},               {".gif", "image/gif"},
        {".ico", "image/x-icon"},              {".pdf", "application/pdf"},
        {".wasm", "application/wasm"},
    };
    std::string ext = file.extension().string();
    std::ranges::transform(ext, ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const auto it = types.find(ext);
    return it == types.end() ? "application/octet-stream" : it->second;
}

std::string http_date(std::chrono::system_clock::time_point t) {
    return std::format("{:%a, %d %b %Y %H:%M:%S} GMT", std::chrono::floor<std::chrono::seconds>(t));
}

Response error_response(int status) {
    Response r;
    r.status = status;
    r.body = std::format("{} {}\n", status, reason(status));
    r.set("Content-Type", "text/plain; charset=utf-8");
    return r;
}

} // namespace http
