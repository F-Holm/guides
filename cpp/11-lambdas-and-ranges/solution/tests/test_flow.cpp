#include <cstdlib>
#include <print>
#include <string>
#include <vector>

#include "flow/functional.hpp"
#include "flow/sales.hpp"

using namespace flow;

namespace {
int failures = 0;
void check(bool ok, const char *what, int line) {
    if (!ok) {
        std::println(stderr, "FAIL line {}: {}", line, what);
        ++failures;
    }
}
#define CHECK(expr) check(static_cast<bool>(expr), #expr, __LINE__)

void lambdas() {
    auto c1 = make_counter(5);
    auto c2 = c1;  // a copy of the lambda: a copy of its state
    CHECK(c1() == 5 && c1() == 6 && c2() == 5);

    auto inc = [](int x) { return x + 1; };
    auto twice = [](int x) { return x * 2; };
    auto f = compose(inc, twice, inc);  // inc(twice(inc(x)))
    CHECK(f(3) == 9);
    auto shout = compose([](std::string s) { return s + "!"; }, [](const std::string &s) { return s + s; });
    CHECK(shout(std::string("ab")) == "abab!");

    static_assert(fib(10) == 55);  // the recursive lambda is constexpr
    CHECK(fib(20) == 6765);

    long evaluations = 0;
    Memoized<int, std::uint64_t> mfib([&](auto &self, int n) -> std::uint64_t {
        ++evaluations;
        return n < 2 ? static_cast<std::uint64_t>(n) : self(n - 1) + self(n - 2);
    });
    CHECK(mfib(90) == 2880067194370816120ULL);
    CHECK(evaluations == 91 && mfib.calls() == 91);  // each n computed once (plain fib(90) would take ~10^19 calls)

    // Capture modes: [=] copies when the lambda is created, [&] refers to the variable.
    int x = 1;
    auto by_value = [x] { return x; };
    auto by_ref = [&x] { return x; };
    x = 2;
    CHECK(by_value() == 1 && by_ref() == 2);
}

void sales() {
    auto s = parse_sale("2026-01-01,north,widget,3,1.5");
    CHECK(s && s->region == "north" && s->quantity == 3 && s->total() == 4.5);
    CHECK(!parse_sale("2026-01-01,north,widget,3"));
    CHECK(!parse_sale("2026-01-01,north,widget,x,1.5"));
    CHECK(!parse_sale("2026-01-01,north,widget,-3,1.5"));

    auto [sales, bad] = parse_sales("h\n2026-01-01,n,a,1,10\n\n2026-01-01,s,b,2,1\noops\n2026-01-02,n,b,1,1\n");
    CHECK(sales.size() == 3 && bad == 1);

    auto regions = totals_by(sales, &Sale::region);
    CHECK((regions == std::vector<std::pair<std::string, double>>{{"n", 11.0}, {"s", 2.0}}));
    auto days = totals_by(sales, [](const Sale &x) { return x.date; });
    CHECK(days.size() == 2 && days[0].second == 12.0 && days[1].second == 1.0);
    CHECK(totals_by({}, &Sale::region).empty());

    CHECK((running_totals(sales) == std::vector<double>{10, 12, 13}));
    CHECK((changes({5, 8, 6}) == std::vector<double>{3, -2}) && changes({1}).empty());
    CHECK((top_products(sales, 5) == std::vector<std::string>{"1. a", "2. b"}));
}

} // namespace

int main() {
    lambdas();
    sales();
    if (failures == 0) {
        std::println("test_flow: all checks passed");
    }
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
