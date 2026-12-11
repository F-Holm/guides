#include <charconv>
#include <stdexcept>
#include <string>
#include <vector>

#include "geometry/shape.hpp"

namespace geometry {
namespace {

std::vector<std::string_view> split(std::string_view s) {
    std::vector<std::string_view> words;
    while (true) {
        auto start = s.find_first_not_of(" \t\r");
        if (start == std::string_view::npos) {
            return words;
        }
        s.remove_prefix(start);
        auto end = s.find_first_of(" \t\r");
        words.push_back(s.substr(0, end));
        if (end == std::string_view::npos) {
            return words;
        }
        s.remove_prefix(end);
    }
}

double number(std::string_view word) {
    double value = 0;
    auto [end, ec] = std::from_chars(word.data(), word.data() + word.size(), value);
    if (ec != std::errc{} || end != word.data() + word.size()) {
        throw std::invalid_argument("not a number: " + std::string(word));
    }
    return value;
}

} // namespace

std::unique_ptr<Shape> parse_shape(std::string_view line) {
    auto words = split(line);
    if (words.empty()) {
        throw std::invalid_argument("empty line");
    }
    std::string_view kind = words[0];
    auto args = std::vector<std::string_view>(words.begin() + 1, words.end());

    if (kind == "circle" && args.size() == 1) {
        return std::make_unique<Circle>(number(args[0]));
    }
    if (kind == "rect" && args.size() == 2) {
        return std::make_unique<Rectangle>(number(args[0]), number(args[1]));
    }
    if (kind == "polygon" && args.size() % 2 == 0) {
        std::vector<Point> points;
        for (std::size_t i = 0; i < args.size(); i += 2) {
            points.push_back({number(args[i]), number(args[i + 1])});
        }
        return std::make_unique<Polygon>(std::move(points));
    }
    throw std::invalid_argument("unknown shape or wrong number of values: " + std::string(line));
}

} // namespace geometry
