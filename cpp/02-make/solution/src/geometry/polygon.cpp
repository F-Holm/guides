#include <cmath>
#include <cstddef>
#include <stdexcept>

#include "geometry/shape.hpp"

namespace geometry {

Rectangle::Rectangle(double width, double height) : width_(width), height_(height) {
    if (!(width > 0) || !(height > 0)) {
        throw std::invalid_argument("rect: width and height must be positive");
    }
}

Polygon::Polygon(std::vector<Point> vertices) : vertices_(std::move(vertices)) {
    if (vertices_.size() < 3) {
        throw std::invalid_argument("polygon: needs at least 3 vertices");
    }
}

double Polygon::area() const {
    double twice = 0;
    for (std::size_t i = 0; i < vertices_.size(); ++i) {
        const Point &a = vertices_[i];
        const Point &b = vertices_[(i + 1) % vertices_.size()];
        twice += a.x * b.y - b.x * a.y;
    }
    return std::abs(twice) / 2;
}

double Polygon::perimeter() const {
    double sum = 0;
    for (std::size_t i = 0; i < vertices_.size(); ++i) {
        const Point &a = vertices_[i];
        const Point &b = vertices_[(i + 1) % vertices_.size()];
        sum += std::hypot(b.x - a.x, b.y - a.y);
    }
    return sum;
}

} // namespace geometry
