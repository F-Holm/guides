#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <print>
#include <string>
#include <unistd.h>

#include "http/handler.hpp"
#include "http/message.hpp"

namespace fs = std::filesystem;
using namespace http;

namespace {
int failures = 0;
void check(bool ok, const char *what, int line) {
    if (!ok) {
        std::println(stderr, "FAIL line {}: {}", line, what);
        ++failures;
    }
}
#define CHECK(expr) check(static_cast<bool>(expr), #expr, __LINE__)

int status_of(std::string_view head) {
    const auto r = parse_head(head, 1024);
    return r ? 0 : r.error().status;
}

void parsing() {
    const auto r = parse_head("GET /docs/a%20b.html?x=1&y HTTP/1.1\r\nHost: example.com\r\n"
                              "Accept:  text/html \r\nconnection: Keep-Alive\r\n\r\n", 1024);
    CHECK(r.has_value());
    CHECK(r->method == "GET" && r->target == "/docs/a%20b.html?x=1&y" && r->minor_version == 1);
    CHECK(r->path == "/docs/a b.html" && r->query == "x=1&y");
    CHECK(r->header("HOST") == "example.com");        // names are case-insensitive
    CHECK(r->header("Accept") == "text/html");        // optional whitespace trimmed
    CHECK(!r->header("Cookie"));
    CHECK(r->keep_alive());

    const auto post = parse_head("POST /api/echo HTTP/1.1\r\nHost: h\r\nContent-Length: 11\r\n\r\n", 1024);
    CHECK(post && post->content_length == 11);
    const auto old = parse_head("GET / HTTP/1.0\r\n\r\n", 1024);  // no Host needed in 1.0
    CHECK(old && old->minor_version == 0 && !old->keep_alive());
    const auto old_ka = parse_head("GET / HTTP/1.0\r\nConnection: keep-alive\r\n\r\n", 1024);
    CHECK(old_ka && old_ka->keep_alive());
    const auto close = parse_head("GET / HTTP/1.1\r\nHost: h\r\nConnection: close\r\n\r\n", 1024);
    CHECK(close && !close->keep_alive());
}

void parse_errors() {
    CHECK(status_of("GET / HTTP/1.1\r\nHost: h\r\n") == 400);                 // no empty line
    CHECK(status_of("GET /  HTTP/1.1\r\nHost: h\r\n\r\n") == 400);            // two spaces
    CHECK(status_of("GET / HTTP/1.1 extra\r\nHost: h\r\n\r\n") == 400);
    CHECK(status_of("G(T / HTTP/1.1\r\nHost: h\r\n\r\n") == 400);             // not a token
    CHECK(status_of("GET / HTTX/1.1\r\nHost: h\r\n\r\n") == 400);
    CHECK(status_of("GET / HTTP/2.0\r\nHost: h\r\n\r\n") == 505);
    CHECK(status_of("GET / HTTP/1.2\r\nHost: h\r\n\r\n") == 505);
    CHECK(status_of("GET http://x/ HTTP/1.1\r\nHost: h\r\n\r\n") == 400);     // absolute-form: proxies only
    CHECK(status_of("GET /a%2 HTTP/1.1\r\nHost: h\r\n\r\n") == 400);          // truncated escape
    CHECK(status_of("GET /a%zz HTTP/1.1\r\nHost: h\r\n\r\n") == 400);
    CHECK(status_of("GET /a%00b HTTP/1.1\r\nHost: h\r\n\r\n") == 400);        // NUL
    CHECK(status_of("GET / HTTP/1.1\r\n\r\n") == 400);                        // 1.1 without Host
    CHECK(status_of("GET / HTTP/1.1\r\nHost: a\r\nHost: b\r\n\r\n") == 400);
    CHECK(status_of("GET / HTTP/1.1\r\nHost : h\r\n\r\n") == 400);            // space before the colon
    CHECK(status_of("GET / HTTP/1.1\r\nHost: h\r\nX-A: 1\r\n  folded\r\n\r\n") == 400);
    CHECK(status_of("GET / HTTP/1.1\r\nHost: h\r\nbroken line\r\n\r\n") == 400);
    CHECK(status_of("POST / HTTP/1.1\r\nHost: h\r\nContent-Length: 1x\r\n\r\n") == 400);
    CHECK(status_of("POST / HTTP/1.1\r\nHost: h\r\nContent-Length: -1\r\n\r\n") == 400);
    CHECK(status_of("POST / HTTP/1.1\r\nHost: h\r\nContent-Length: 3\r\nContent-Length: 4\r\n\r\n") == 400);
    CHECK(status_of("POST / HTTP/1.1\r\nHost: h\r\nContent-Length: 3\r\nContent-Length: 3\r\n\r\n") == 0);
    CHECK(status_of("POST / HTTP/1.1\r\nHost: h\r\nContent-Length: 2000\r\n\r\n") == 413);
    CHECK(status_of("POST / HTTP/1.1\r\nHost: h\r\nTransfer-Encoding: chunked\r\n\r\n") == 501);
}

void helpers() {
    CHECK(percent_decode("a%20b%2Fc%41") == "a b/cA");
    CHECK(percent_decode("100%") == std::nullopt);
    CHECK(percent_decode("plain") == "plain");
    CHECK(mime_type("a/b.HTML") == "text/html; charset=utf-8");
    CHECK(mime_type("x.png") == "image/png");
    CHECK(mime_type("Makefile") == "application/octet-stream");
    using namespace std::chrono;
    CHECK(http_date(sys_days(2026y / December / 11) + 21h + 17min + 24s) == "Fri, 11 Dec 2026 21:17:24 GMT");

    Response r;
    r.status = 404;
    r.set("Content-Type", "text/plain").set("content-type", "text/html");  // replaced, not added
    CHECK(r.headers.size() == 1 && r.header("Content-Type") == "text/html");
    CHECK(r.head() == "HTTP/1.1 404 Not Found\r\nContent-Type: text/html\r\n\r\n");
    CHECK(error_response(405).body == "405 Method Not Allowed\n");
}

// A temporary site: root/index.html, root/sub/page.txt, outside.txt next to root,
// and root/escape, a symlink to outside.txt.
struct Site {
    fs::path base = fs::temp_directory_path() / ("http-test-" + std::to_string(::getpid()));
    fs::path root;
    Site() {
        fs::create_directories(base / "root" / "sub");
        std::ofstream(base / "root" / "index.html") << "<h1>hi</h1>\n";
        std::ofstream(base / "root" / "sub" / "page.txt") << "page\n";
        std::ofstream(base / "outside.txt") << "secret\n";
        fs::create_symlink(base / "outside.txt", base / "root" / "escape");
        fs::create_directory_symlink(base / "root" / "sub", base / "root" / "inside");
        root = fs::canonical(base / "root");
    }
    ~Site() { fs::remove_all(base); }
};

void resolving() {
    Site s;
    CHECK(resolve(s.root, "/") == s.root);
    CHECK(resolve(s.root, "/sub/page.txt") == s.root / "sub" / "page.txt");
    CHECK(resolve(s.root, "/sub/../index.html") == s.root / "index.html");  // stays inside: fine
    CHECK(resolve(s.root, "/inside/page.txt") == s.root / "sub" / "page.txt");  // a symlink inside root
    CHECK(resolve(s.root, "/missing.txt") == s.root / "missing.txt");  // resolve() does not check existence
    CHECK(!resolve(s.root, "/../outside.txt"));
    CHECK(!resolve(s.root, "/sub/../../outside.txt"));
    CHECK(!resolve(s.root, "//etc/passwd"));  // absolute after removing one '/'
    CHECK(!resolve(s.root, "/escape"));      // a symlink pointing outside root
}

Request get(std::string path, std::string extra = "") {
    auto r = parse_head("GET " + path + " HTTP/1.1\r\nHost: h\r\n" + extra + "\r\n", 1024);
    return *r;
}

void handling() {
    Site s;
    Options o;
    o.root = s.root;
    Stats stats;
    stats.connections = 3;
    stats.requests = 7;

    const auto index = handle(get("/"), o, stats);
    CHECK(index.response.status == 200 && index.file == s.root / "index.html");
    CHECK(index.response.header("Content-Type") == "text/html; charset=utf-8");
    CHECK(index.response.header("Content-Length") == "12");
    const auto tag = std::string(*index.response.header("ETag"));
    CHECK(tag.starts_with("\"c-") && tag.ends_with('"') && tag.find('-', 3) == std::string::npos);

    const auto cached = handle(get("/", "If-None-Match: \"x\", " + tag + "\r\n"), o, stats);
    CHECK(cached.response.status == 304 && !cached.file && cached.response.header("ETag") == tag);
    CHECK(handle(get("/", "If-None-Match: W/" + tag + "\r\n"), o, stats).response.status == 304);
    CHECK(handle(get("/", "If-None-Match: \"other\"\r\n"), o, stats).response.status == 200);

    const auto dir = handle(get("/sub?x=1"), o, stats);
    CHECK(dir.response.status == 301 && dir.response.header("Location") == "/sub/");
    CHECK(handle(get("/sub/"), o, stats).response.status == 404);  // no index.html there
    CHECK(handle(get("/sub/page.txt"), o, stats).response.header("Content-Type") == "text/plain; charset=utf-8");
    CHECK(handle(get("/missing"), o, stats).response.status == 404);
    CHECK(handle(get("/escape"), o, stats).response.status == 404);
    CHECK(handle(get("/%2e%2e/outside.txt"), o, stats).response.status == 404);  // decoded before resolving

    auto del = get("/");
    del.method = "DELETE";
    const auto refused = handle(del, o, stats);
    CHECK(refused.response.status == 405 && refused.response.header("Allow") == "GET, HEAD");

    const auto api = handle(get("/api/stats"), o, stats);
    CHECK(api.response.body == "{\"connections\": 3, \"requests\": 7}\n");
    auto echo = *parse_head("POST /api/echo HTTP/1.1\r\nHost: h\r\nContent-Type: text/x-test\r\nContent-Length: 5\r\n\r\n", 1024);
    echo.body = "hello";
    const auto echoed = handle(echo, o, stats);
    CHECK(echoed.response.body == "hello" && echoed.response.header("Content-Type") == "text/x-test");
    CHECK(handle(get("/api/echo"), o, stats).response.header("Allow") == "POST");
}

} // namespace

int main() {
    parsing();
    parse_errors();
    helpers();
    resolving();
    handling();
    if (failures == 0) {
        std::println("test_http: all checks passed");
    }
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
