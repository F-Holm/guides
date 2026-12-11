#include <cmath>
#include <cstdlib>
#include <print>
#include <stdexcept>

#include "stats.hpp"

namespace {
int failures = 0;
void check(bool ok, const char *what, int line) {
    if (!ok) {
        std::println(stderr, "FAIL line {}: {}", line, what);
        ++failures;
    }
}
#define CHECK(expr) check((expr), #expr, __LINE__)
} // namespace

int main() {
    using nlohmann::json;
    auto doc = json::parse(R"([{"a": 1, "b": "x"}, {"a": 3, "c": 2.5}, {"a": -2, "b": null}])");
    auto s = jsonstat::compute(doc);
    CHECK(s.size() == 2);  // a and c; b is never numeric
    CHECK(s["a"].count == 3 && s["a"].min == -2 && s["a"].max == 3);
    CHECK(std::abs(s["a"].mean() - 2.0 / 3.0) < 1e-12);
    CHECK(s["c"].count == 1 && s["c"].mean() == 2.5);

    auto only = jsonstat::compute(doc, {"c"});
    CHECK(only.size() == 1 && only.contains("c"));
    CHECK(jsonstat::compute(json::array()).empty());

    auto out = jsonstat::to_json(s);
    CHECK(out["a"]["count"] == 3 && out["c"]["max"] == 2.5);

    bool threw = false;
    try {
        jsonstat::compute(json::parse(R"({"a": 1})"));
    } catch (const std::invalid_argument &) {
        threw = true;
    }
    CHECK(threw);

    if (failures == 0) {
        std::println("test_stats: all checks passed");
    }
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
