// shapes: prints the area of each shape, and the total.
#include <iomanip>
#include <iostream>
#include <memory>
#include <numbers>
#include <string>
#include <vector>

namespace {

class Shape {
public:
    virtual ~Shape() = default;
    virtual double area() const { return 0; }
    virtual std::string name() const { return "shape"; }
};

class Circle : public Shape {
public:
    explicit Circle(double r) : r_(r) {}
    double area() const override { return std::numbers::pi * r_ * r_; }
    std::string name() const override { return "circle"; }

private:
    double r_;
};

class Rect : public Shape {
public:
    Rect(double w, double h) : w_(w), h_(h) {}
    double area() const override { return w_ * h_; }
    std::string name() const override { return "rect"; }

private:
    double w_, h_;
};

double report(const std::vector<Shape> &shapes) {
    double total = 0;
    for (const Shape &s : shapes) {
        std::cout << std::setw(8) << s.name() << std::setw(10) << std::fixed << std::setprecision(2) << s.area() << '\n';
        total += s.area();
    }
    return total;
}

} // namespace

int main() {
    std::vector<Shape> shapes;
    shapes.push_back(Circle(1.0));
    shapes.push_back(Rect(2.0, 3.0));
    shapes.push_back(Circle(0.5));
    const double total = report(shapes);
    std::cout << "   total" << std::setw(10) << total << '\n';
}
