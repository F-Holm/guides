// A header-only part of the package: an INTERFACE library in CMake terms.
#pragma once

#include <format>
#include <string>

#include "geometry/shape.hpp"

namespace geometry {

inline std::string describe(const Shape &shape) {
    return std::format("{:<10} area {:>10.3f}  perimeter {:>10.3f}", shape.name(), shape.area(), shape.perimeter());
}

} // namespace geometry
