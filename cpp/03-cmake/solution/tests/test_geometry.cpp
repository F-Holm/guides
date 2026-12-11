// Unit tests with nothing but assert-style checks (GoogleTest comes in exercise 14).
#include <cmath>
#include <cstdlib>
#include <numbers>
#include <print>
#include <stdexcept>

#include "geometry/shape.hpp"

namespace {

int failures = 0;

void check(bool ok, const char *what, int line) {
    if (!ok) {
        std::println(stderr, "FAIL line {}: {}", line, what);
        ++failures;
    }
}
#define CHECK(expr) check((expr), #expr, __LINE__)

bool near(double a, double b) { return std::abs(a - b) < 1e-9; }

template <typename F>
bool throws_invalid(F f) {
    try {
        f();
    } catch (const std::invalid_argument &) {
        return true;
    }
    return false;
}

} // namespace

int main() {
    using namespace geometry;
    CHECK(near(Circle(1).area(), std::numbers::pi));
    CHECK(near(Circle(2).perimeter(), 4 * std::numbers::pi));
    CHECK(near(Rectangle(2, 3).area(), 6));
    CHECK(near(Rectangle(2, 3).perimeter(), 10));
    CHECK(near(Polygon({{0, 0}, {4, 0}, {4, 3}}).area(), 6));
    CHECK(near(Polygon({{0, 0}, {4, 0}, {4, 3}}).perimeter(), 12));
    CHECK(near(Polygon({{0, 0}, {0, 3}, {4, 0}}).area(), 6));  // clockwise: still positive

    CHECK(parse_shape("  rect 2   3 ")->name() == "rectangle");
    CHECK(near(parse_shape("polygon 0 0 1 0 1 1 0 1")->area(), 1));
    CHECK(throws_invalid([] { Circle c(-1); }));
    CHECK(throws_invalid([] { Circle c(std::nan("")); }));
    CHECK(throws_invalid([] { parse_shape("rect 2"); }));
    CHECK(throws_invalid([] { parse_shape("circle x"); }));
    CHECK(throws_invalid([] { parse_shape("polygon 0 0 1 1"); }));
    CHECK(throws_invalid([] { parse_shape("hexagon 1"); }));

    // Through the base class: the virtual destructor runs ~Polygon (ASan checks the vector is freed).
    std::unique_ptr<Shape> s = std::make_unique<Polygon>(std::vector<Point>{{0, 0}, {1, 0}, {0, 1}});
    CHECK(near(s->area(), 0.5));

    if (failures == 0) {
        std::println("test_geometry: all checks passed");
    }
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
