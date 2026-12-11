#include <cstdlib>
#include <filesystem>
#include <new>
#include <print>
#include <string>
#include <vector>

#include "conf/conf.hpp"

using namespace conf;

namespace {
int failures = 0;
void check(bool ok, const char *what, int line) {
    if (!ok) {
        std::println(stderr, "FAIL line {}: {}", line, what);
        ++failures;
    }
}
#define CHECK(expr) check(static_cast<bool>(expr), #expr, __LINE__)

bool is_error(const auto &result, ErrorKind kind, std::size_t line) {
    return !result && result.error().kind == kind && result.error().line == line;
}

void parsing() {
    auto c = parse("top = 1\n# comment\n; also a comment\n\n[server]\n  host =  example.org  \r\nport=80");
    CHECK(c && c->size() == 3 && c->at("top") == "1" && c->at("server.host") == "example.org" && c->at("server.port") == "80");
    CHECK(parse("") && parse("")->empty());
    CHECK(is_error(parse("[server]\nhost example\n"), ErrorKind::syntax, 2));
    CHECK(is_error(parse("[server\n"), ErrorKind::syntax, 1));
    CHECK(is_error(parse("[]\n"), ErrorKind::syntax, 1));
    CHECK(is_error(parse("Bad Key = 1\n"), ErrorKind::syntax, 1));
    CHECK(is_error(parse("[a]\nk=1\n[b]\nk=2\n[a]\nk=3\n"), ErrorKind::duplicate_key, 6));
    CHECK(parse("[s]\nk=1\n").error_or(Error{ErrorKind::io, 99, ""}).line == 99);  // error_or: a default when there is no error
    auto e = parse("x\n").error();
    CHECK(e.describe() == "line 1: syntax error: expected 'key = value'");
}

void typed_access() {
    Config c{{"n", "42"}, {"neg", "-3"}, {"bad", "4x"}, {"t", "on"}, {"f", "no"}, {"b", "maybe"}};
    CHECK(get(c, "n") == "42" && !get(c, "zzz"));
    CHECK(get_int(c, "n", 0, 100) == 42);
    CHECK(is_error(get_int(c, "neg", 0, 100), ErrorKind::bad_value, 0));
    CHECK(get_int(c, "bad", 0, 100).error().message == "bad: '4x' is not an integer");
    CHECK(get_int(c, "zzz", 0, 1).error().kind == ErrorKind::missing_key);
    CHECK(get_int(c, "zzz", 0, 1).value_or(7) == 7);
    CHECK(get_bool(c, "t", false) == true && get_bool(c, "f", true) == false && get_bool(c, "zzz", true) == true);
    CHECK(!get_bool(c, "b", false));
}

void settings() {
    auto s = parse("[server]\nhost=h\nport=443\ntls=true\n").and_then(to_settings);
    CHECK(s && s->host == "h" && s->port == 443 && s->tls && s->workers == 1);
    CHECK(parse("[server]\nport=1\n").and_then(to_settings).error().describe() == "missing key: server.host");
    CHECK(parse("[server]\nhost=h\n").and_then(to_settings).error().describe() == "missing key: server.port");
    CHECK(parse("[server]\nhost=h\nport=1\nworkers=0\n").and_then(to_settings).error().kind == ErrorKind::bad_value);
    CHECK(parse("[server]\nhost=h\nport=1\ntls=si\n").and_then(to_settings).error().message == "server.tls: 'si' is not a boolean");
}

void exceptions() {
    const auto dir = std::filesystem::path(CONFIG_DIR);
    CHECK(load_settings_or_throw(dir / "good.conf").workers == 8);
    try {
        load_settings_or_throw(dir / "range.conf");
        CHECK(false);
    } catch (const ConfigError &e) {  // catch by const reference: no copy, no slicing
        CHECK(e.error().kind == ErrorKind::bad_value);
        CHECK(std::string(e.what()) == "bad value: server.port: 70000 is not in [1, 65535]");
    }
    try {
        load_settings_or_throw(dir / "does-not-exist.conf");
        CHECK(false);
    } catch (const std::runtime_error &e) {  // a handler for the base class catches the derived one
        CHECK(std::string(e.what()).ends_with("does-not-exist.conf: No such file or directory"));
    }
}

void strong_guarantee() {
    Config c = *parse("[server]\nhost=h\nport=80\n");
    const Config before = c;
    CHECK(is_error(apply_overrides(c, {"server.port=8080", "server.port=0"}), ErrorKind::bad_value, 0));
    CHECK(c == before);  // the valid first override was not applied either
    CHECK(!apply_overrides(c, {"server.port=8080", "noequals"}) && c == before);
    CHECK(apply_overrides(c, {"server.port=8080", "server.tls=on"}).has_value());
    CHECK(c.at("server.port") == "8080" && c.at("server.tls") == "on");
}

} // namespace

int main() {
    parsing();
    typed_access();
    settings();
    exceptions();
    strong_guarantee();
    if (failures == 0) {
        std::println("test_conf: all checks passed");
    }
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
