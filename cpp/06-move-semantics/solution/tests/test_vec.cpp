// Vec<T> against std::vector: same results, same number of copies and moves,
// the strong exception guarantee, and no leaked or doubly destroyed elements.
#include <cstdlib>
#include <print>
#include <stdexcept>
#include <string>
#include <vector>

#include "movelab/tracked.hpp"
#include "movelab/vec.hpp"

using namespace movelab;

namespace {
int failures = 0;
void check(bool ok, const char *what, int line) {
    if (!ok) {
        std::println(stderr, "FAIL line {}: {}", line, what);
        ++failures;
    }
}
#define CHECK(expr) check(static_cast<bool>(expr), #expr, __LINE__)

template <typename V>
Counters grow(int n) {
    counters.reset();
    {
        V v;
        for (int i = 0; i < n; ++i) {
            v.emplace_back(std::to_string(i));
        }
    }
    return counters;
}

void same_counts_as_std_vector() {
    for (int n : {1, 2, 3, 8, 100}) {
        Counters mine = grow<Vec<Tracked>>(n), std_ = grow<std::vector<Tracked>>(n);
        CHECK(mine.copies == 0 && mine.moves == std_.moves);  // relocation moves (noexcept)
        Counters mine2 = grow<Vec<ThrowingMoveTracked>>(n), std2 = grow<std::vector<ThrowingMoveTracked>>(n);
        CHECK(mine2.moves == 0 && mine2.copies == std2.copies);  // relocation copies (move may throw)
        CHECK(mine.live == 0 && mine2.live == 0);
    }
}

void overloads() {
    Vec<Tracked> v;
    v.reserve(3);
    Tracked x("x");
    counters.reset();
    v.push_back(x);
    CHECK(counters.copies == 1 && counters.moves == 0);
    v.push_back(std::move(x));
    CHECK(counters.copies == 1 && counters.moves == 1);
    v.emplace_back("built in place");
    CHECK(counters.copies == 1 && counters.moves == 1);
    CHECK(v[0].value() == "x" && v[1].value() == "x" && v[2].value() == "built in place");
}

void self_referencing_push() {
    Vec<std::string> v;
    v.push_back("first");
    for (int i = 0; i < 10; ++i) {
        v.push_back(v[0]);  // the argument lives in the storage being reallocated
    }
    CHECK(v.size() == 11 && v[10] == "first");
}

void strong_guarantee() {
    Vec<ThrowingMoveTracked> v;
    for (int i = 0; i < 4; ++i) {
        v.emplace_back(std::to_string(i));
    }
    CHECK(v.capacity() == 4);
    counters.reset();
    counters.copy_budget = 2;  // the reallocation copies 4 elements: the third copy throws
    bool threw = false;
    try {
        v.emplace_back("4");
    } catch (const std::runtime_error &) {
        threw = true;
    }
    counters.copy_budget = -1;
    CHECK(threw);
    CHECK(v.size() == 4 && v.capacity() == 4);  // unchanged...
    CHECK(v[0].value() == "0" && v[3].value() == "3");  // ...including the elements
    CHECK(counters.live == 0);  // the 2 partial copies and the new element were destroyed
}

void copy_and_move() {
    Vec<std::string> a;
    a.push_back("one");
    a.push_back("two");
    Vec<std::string> b = a;
    b.push_back("three");
    CHECK(a.size() == 2 && b.size() == 3 && b[1] == "two");
    Vec<std::string> c = std::move(b);
    CHECK(c.size() == 3 && b.size() == 0 && b.capacity() == 0);  // NOLINT: moved-from is empty
    a = c;
    CHECK(a.size() == 3 && a[2] == "three");
    bool threw = false;
    try {
        a.at(3);
    } catch (const std::out_of_range &) {
        threw = true;
    }
    CHECK(threw);
}

void copy_constructor_failure_leaks_nothing() {
    counters.reset();
    {
        Vec<Tracked> v;
        for (int i = 0; i < 5; ++i) {
            v.emplace_back("v");
        }
        counters.copy_budget = 3;
        try {
            Vec<Tracked> copy = v;  // the 4th copy throws inside Vec's copy constructor
        } catch (const std::runtime_error &) {
        }
        counters.copy_budget = -1;
        CHECK(counters.live == 5);  // only v's elements remain
    }
    CHECK(counters.live == 0);
}

} // namespace

int main() {
    same_counts_as_std_vector();
    overloads();
    self_referencing_push();
    strong_guarantee();
    copy_and_move();
    copy_constructor_failure_leaks_nothing();
    if (failures == 0) {
        std::println("test_vec: all checks passed");
    }
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
