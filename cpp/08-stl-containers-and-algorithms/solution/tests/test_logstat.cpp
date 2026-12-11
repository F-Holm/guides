#include <cstdlib>
#include <print>
#include <string>
#include <vector>

#include "logstat/logstat.hpp"

using namespace logstat;

namespace {
int failures = 0;
void check(bool ok, const char *what, int line) {
    if (!ok) {
        std::println(stderr, "FAIL line {}: {}", line, what);
        ++failures;
    }
}
#define CHECK(expr) check(static_cast<bool>(expr), #expr, __LINE__)

Request req(std::string path, double ms) { return Request{"ip", "GET", std::move(path), 200, 0, ms}; }
} // namespace

int main() {
    auto r = parse_line("10.0.0.1  GET\t/x 404 12 3.25");
    CHECK(r && r->ip == "10.0.0.1" && r->path == "/x" && r->status == 404 && r->bytes == 12 && r->ms == 3.25);
    CHECK(!parse_line("10.0.0.1 GET /x 404 12"));        // 5 fields
    CHECK(!parse_line("10.0.0.1 GET /x 404 12 3 extra"));
    CHECK(!parse_line("10.0.0.1 GET /x 99 12 3"));        // status out of range
    CHECK(!parse_line("10.0.0.1 GET /x 200 -5 3"));       // unsigned bytes
    CHECK(!parse_line("10.0.0.1 GET /x 200 5 3ms"));

    Counts c{{"b", 5}, {"a", 5}, {"c", 9}, {"d", 1}};
    Ranked top = top_k(c, 3);
    CHECK(top.size() == 3 && top[0].first == "c" && top[1].first == "a" && top[2].first == "b");  // tie: by key
    CHECK(top_k(c, 10).size() == 4 && top_k({}, 3).empty());

    std::vector<double> v{15, 20, 35, 40, 50};
    CHECK(percentile(v, 30) == 20 && percentile(v, 40) == 20 && percentile(v, 50) == 35 && percentile(v, 100) == 50);
    CHECK(percentile(v, 0) == 15 && !percentile({}, 50));
    CHECK(v[0] == 15 && v[4] == 50);  // the caller's vector is untouched (passed by value)

    std::vector<Request> reqs{req("/a", 5), req("/b", 50), req("/c", 1), req("/d", 30), req("/e", 50.5)};
    auto s = slowest(reqs, 3);
    CHECK(s.size() == 3 && s[0].path == "/e" && s[1].path == "/b" && s[2].path == "/d");
    CHECK(slowest(reqs, 0).empty() && slowest(reqs, 10).size() == 5);

    CHECK(drop_if(reqs, [](const Request &x) { return x.ms < 10; }) == 2 && reqs.size() == 3);

    Counts a{{"x", 1}, {"y", 1}, {"z", 1}}, b{{"z", 2}, {"w", 2}, {"x", 2}};
    CHECK((common_keys(a, b) == std::vector<std::string>{"x", "z"}));

    Report rep = build_report({"# comment", "", "1.1.1.1 GET / 200 10 1", "1.1.1.1 GET / 404 20 2", "bad", "2.2.2.2 GET /x 404 5 3"}, 2);
    CHECK(rep.requests == 3 && rep.malformed == 1 && rep.bytes == 35);
    CHECK(rep.by_status.size() == 2 && rep.by_status.at(404) == 2 && rep.by_path.at("/") == 2);
    CHECK((rep.client_errors == std::set<std::string>{"1.1.1.1", "2.2.2.2"}));
    CHECK(rep.slowest.size() == 2 && rep.slowest[0].ms == 3);

    if (failures == 0) {
        std::println("test_logstat: all checks passed");
    }
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
