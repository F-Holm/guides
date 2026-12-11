#include <numbers>
#include <stdexcept>

#include "geometry/shape.hpp"

namespace geometry {

Circle::Circle(double radius) : radius_(radius) {
    if (!(radius > 0)) {  // also rejects NaN
        throw std::invalid_argument("circle: radius must be positive");
    }
}

double Circle::area() const { return std::numbers::pi * radius_ * radius_; }

double Circle::perimeter() const { return 2 * std::numbers::pi * radius_; }

} // namespace geometry
