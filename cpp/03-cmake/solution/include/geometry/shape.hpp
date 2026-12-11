#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "geometry/export.hpp"

namespace geometry {

struct Point {
    double x = 0;
    double y = 0;
};

// An abstract base class: an interface with virtual functions.
class GEOMETRY_API Shape {
public:
    virtual ~Shape() = default;  // virtual: deleting through a Shape* must reach the derived destructor
    virtual std::string name() const = 0;
    virtual double area() const = 0;
    virtual double perimeter() const = 0;
};

class GEOMETRY_API Circle final : public Shape {
public:
    explicit Circle(double radius);
    std::string name() const override { return "circle"; }
    double area() const override;
    double perimeter() const override;

private:
    double radius_;
};

class GEOMETRY_API Rectangle final : public Shape {
public:
    Rectangle(double width, double height);
    std::string name() const override { return "rectangle"; }
    double area() const override { return width_ * height_; }
    double perimeter() const override { return 2 * (width_ + height_); }

private:
    double width_;
    double height_;
};

class GEOMETRY_API Polygon final : public Shape {
public:
    explicit Polygon(std::vector<Point> vertices);  // at least 3 vertices
    std::string name() const override { return "polygon"; }
    double area() const override;                   // shoelace formula
    double perimeter() const override;

private:
    std::vector<Point> vertices_;
};

// Parses "circle R", "rect W H" or "polygon X1 Y1 X2 Y2 X3 Y3 ...".
// Throws std::invalid_argument with a readable message on bad input.
GEOMETRY_API std::unique_ptr<Shape> parse_shape(std::string_view line);

} // namespace geometry
