#include "units.hpp"

#include <array>
#include <utility>

#include "legacy.h"

namespace units {
namespace {  // internal linkage: these names are invisible to other translation units

struct LengthInfo {
    Length unit;
    std::string_view symbol;
    double meters;  // how many meters one unit is
};

constexpr std::array<LengthInfo, 4> lengths{{
    {Length::meter, "m", 1.0},
    {Length::kilometer, "km", 1000.0},
    {Length::mile, "mi", 1609.344},
    {Length::foot, "ft", 0.3048},
}};

const LengthInfo &info(Length unit) {
    for (const auto &l : lengths) {
        if (l.unit == unit) {
            return l;
        }
    }
    std::unreachable();  // C++23: every enumerator is in the table
}

double to_celsius(double value, Temperature from) {
    switch (from) {
    case Temperature::celsius: return value;
    case Temperature::fahrenheit: return (value - 32.0) * 5.0 / 9.0;
    case Temperature::kelvin: return value - 273.15;
    }
    std::unreachable();
}

} // namespace

double convert(double value, Length from, Length to) {
    return value * info(from).meters / info(to).meters;
}

double convert(double value, Temperature from, Temperature to) {
    double c = to_celsius(value, from);
    switch (to) {
    case Temperature::celsius: return c;
    case Temperature::fahrenheit: return legacy_celsius_to_fahrenheit(c);  // calls C
    case Temperature::kelvin: return c + 273.15;
    }
    std::unreachable();
}

std::optional<Length> parse_length(std::string_view name) {
    for (const auto &l : lengths) {
        if (l.symbol == name) {
            return l.unit;
        }
    }
    return std::nullopt;
}

std::optional<Temperature> parse_temperature(std::string_view name) {
    if (name == "C") return Temperature::celsius;
    if (name == "F") return Temperature::fahrenheit;
    if (name == "K") return Temperature::kelvin;
    return std::nullopt;
}

std::string_view symbol(Length unit) { return info(unit).symbol; }

std::string_view symbol(Temperature unit) {
    switch (unit) {
    case Temperature::celsius: return "C";
    case Temperature::fahrenheit: return "F";
    case Temperature::kelvin: return "K";
    }
    std::unreachable();
}

} // namespace units

extern "C" double units_km_to_miles(double km) noexcept {
    return units::convert(km, units::Length::kilometer, units::Length::mile);
}
