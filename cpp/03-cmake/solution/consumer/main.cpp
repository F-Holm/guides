#include <print>

#include "geometry/format.hpp"
#include "geometry/version.hpp"

int main() {
    geometry::Rectangle r(3, 4);
    std::println("consumer built against geometry {}", GEOMETRY_VERSION);
    std::println("{}", geometry::describe(r));
}
