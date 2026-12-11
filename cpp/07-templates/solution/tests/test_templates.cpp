// Two kinds of tests: static_assert (checked by the compiler: if this file
// compiles, they passed) and ordinary run-time checks.
#include <cstdlib>
#include <list>
#include <print>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#include "tmpl/algorithms.hpp"
#include "tmpl/ring_buffer.hpp"

using namespace tmpl;

// --- compile time --------------------------------------------------------------------------
consteval bool ring_buffer_wraps() {
    RingBuffer<int, 3> rb;
    for (int i = 1; i <= 5; ++i) {
        rb.push(i);  // keeps the last three: 3 4 5
    }
    return rb.full() && rb.front() == 3 && rb.back() == 5 && rb.pop() == 3 && rb.size() == 2;
}
static_assert(ring_buffer_wraps());

constexpr RingBuffer deduced{10, 20, 30};  // CTAD through the deduction guide
static_assert(std::is_same_v<decltype(deduced), const RingBuffer<int, 3>>);
static_assert(deduced[1] == 20);

static_assert(mean(std::array{1, 2, 3, 4}) == 2.5);
static_assert(!mean(std::array<double, 0>{}).has_value());
static_assert(min_max(deduced)->first == 10 && min_max(deduced)->second == 30);
static_assert(sum(1, 2, 3) == 6);
static_assert(std::is_same_v<decltype(sum(1, 2.5)), double>);
static_assert(std::is_same_v<decltype(sum(1, 2)), int>);

// Concepts as tests: what is (not) accepted. A requires-expression is true if
// its body would compile, but only inside a template: outside one, an invalid
// expression in it is a hard error. Hence these small concepts.
template <typename R>
concept HasMean = requires(const R &r) { mean(r); };
template <typename... Ts>
concept HasSum = requires(Ts... values) { sum(values...); };

static_assert(Number<int> && Number<double> && !Number<bool> && !Number<std::string>);
static_assert(NumberRange<std::vector<int>> && NumberRange<std::list<float>> && NumberRange<RingBuffer<long, 4>>);
static_assert(!NumberRange<std::vector<std::string>> && !NumberRange<int>);
static_assert(HasMean<std::vector<int>>);
static_assert(!HasMean<std::vector<std::string>>);  // rejected by the constraint, not by a deep error
static_assert(HasSum<int, double> && !HasSum<> && !HasSum<int, std::string>);
template <std::size_t N>
concept ValidCapacity = requires { typename RingBuffer<int, N>; };
static_assert(ValidCapacity<1> && !ValidCapacity<0>);  // requires(N > 0)
static_assert(std::ranges::forward_range<RingBuffer<int, 4>>);

// --- run time ------------------------------------------------------------------------------
namespace {
int failures = 0;
void check(bool ok, const char *what, int line) {
    if (!ok) {
        std::println(stderr, "FAIL line {}: {}", line, what);
        ++failures;
    }
}
#define CHECK(expr) check(static_cast<bool>(expr), #expr, __LINE__)
} // namespace

int main() {
    RingBuffer<std::string, 2> names;
    names.push("ada");
    names.push("grace");
    names.push("barbara");
    CHECK(names.front() == "grace" && names.back() == "barbara");
    std::string all;
    for (const auto &n : names) {
        all += n + ";";
    }
    CHECK(all == "grace;barbara;");
    CHECK(names.pop() == "grace" && names.pop() == "barbara" && names.empty());
    bool threw = false;
    try {
        names.pop();
    } catch (const std::out_of_range &) {
        threw = true;
    }
    CHECK(threw);

    std::list<double> l{2.0, -1.5, 4.0};
    CHECK(mean(l) == 1.5);
    CHECK(min_max(l)->first == -1.5 && min_max(l)->second == 4.0);
    CHECK(mean(std::views::iota(1, 101)) == 50.5);  // a view works too

    CHECK(join(", ", 1, "two", 3.5) == "1, two, 3.5");
    CHECK(join("-") == "");
    CHECK(describe(true) == "bool true");
    CHECK(describe(42) == "integer 42 (4 bytes)");
    CHECK(describe(2.0) == "floating 2.000");
    CHECK(describe(std::vector{1, 2, 3}) == "range of 3 elements");
    CHECK(describe(std::string_view("abc")) == "range of 3 elements");

    if (failures == 0) {
        std::println("test_templates: all checks passed (and the static_asserts compiled)");
    }
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
